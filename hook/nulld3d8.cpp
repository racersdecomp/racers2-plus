// Headless Direct3D 8 for the runtime harness (worker nd1; notes/workers/nd1.md).
//
// Why: with the laptop panel asleep the real d3d8 enumerates no usable adapter, cDisplay::Init returns 0 and the
// game quits cleanly after ~1.5 s with 0 frames, so every runtime gate fails until a human wakes the screen.
//
// What: lr2hook / lr2tap's Direct3DCreate8 tap returns NdCreate()'s object instead of the real one when
// LR2HOOK_HEADLESS=1. Its adapter answers (adapter count, identifier, caps, display modes, every CheckDevice*
// answer, available texture memory, ValidateDevice) are REPLAYED from a capture file written once on a real device
// (LR2HOOK_D3DCAPTURE=<file>: NdCaptureD3D + NdCaptureDevice), so the game takes exactly the branches it takes on
// this machine's real driver. The device keeps every texture, surface, vertex and index buffer in system memory
// (Lock/LockRect work, so uploads and the hook's content hashes see the same bytes), stores state, and draws
// nothing; Present returns at once. lr2hook's existing Present / draw-trace taps patch this device's vtable
// exactly as they patch the real one, so frame counting, the fixed-step clock, state traces and draw traces
// are unchanged. Back-buffer pixels are all zero: pixel checks need the real display.
//
// Memory: a private Win32 heap (never the game's CRT heap, which our CRT is unified with). Object headers are
// never freed, so a released texture's address is never reused (the draw trace caches texture ids by pointer).
// No CRT calls: this file runs inside the game process after the CRT unification.
#include "nulld3d8.h"

namespace {

tNdLog g_ndLog = 0;
HANDLE g_ndHeap = 0;
int g_ndUnseen = 0;

void* NdAlloc(DWORD p_n)
{
	if (!g_ndHeap)
		g_ndHeap = HeapCreate(0, 0, 0);
	return HeapAlloc(g_ndHeap, HEAP_ZERO_MEMORY, p_n ? p_n : 1);
}

void NdFree(void* p)
{
	if (p)
		HeapFree(g_ndHeap, 0, p);
}

void NdCopy(void* p_dst, const void* p_src, DWORD p_n)
{
	BYTE* d = (BYTE*) p_dst;
	const BYTE* s = (const BYTE*) p_src;
	while (p_n--)
		*d++ = *s++;
}

void NdZero(void* p_dst, DWORD p_n)
{
	BYTE* d = (BYTE*) p_dst;
	while (p_n--)
		*d++ = 0;
}

#define ND_NEW_DELETE                                                  \
	static void* operator new(size_t p_n) { return NdAlloc(p_n); }    \
	static void operator delete(void*) {}

// --- the capture file: one record per line: `<kind> <hr> <nargs> <args...> <bloblen> <hex blob>` (hex numbers) ---
struct sRec {
	char kind[12];
	DWORD hr;
	DWORD nArgs;
	DWORD args[6];
	DWORD blobLen;
	BYTE* blob;
	int used;
};
sRec* g_recs = 0;
int g_nRecs = 0, g_capRecs = 0;
HANDLE g_cap = INVALID_HANDLE_VALUE;

bool StrEq(const char* a, const char* b)
{
	while (*a && *a == *b)
		a++, b++;
	return *a == *b;
}

void CapWrite(const char* p_kind, DWORD p_hr, const DWORD* p_args, int p_n, const void* p_blob, DWORD p_len)
{
	if (g_cap == INVALID_HANDLE_VALUE)
		return;
	char buf[512];
	int n = wsprintfA(buf, "%s %lx %x", p_kind, p_hr, p_n);
	for (int i = 0; i < p_n; i++)
		n += wsprintfA(buf + n, " %lx", p_args[i]);
	n += wsprintfA(buf + n, " %lx ", p_len);
	DWORD w;
	WriteFile(g_cap, buf, n, &w, 0);
	static const char hex[] = "0123456789abcdef";
	const BYTE* b = (const BYTE*) p_blob;
	for (DWORD k = 0; k < p_len;) {
		int m = 0;
		for (; k < p_len && m < 500; k++) {
			buf[m++] = hex[b[k] >> 4];
			buf[m++] = hex[b[k] & 15];
		}
		WriteFile(g_cap, buf, m, &w, 0);
	}
	WriteFile(g_cap, "\r\n", 2, &w, 0);
}

void Cap0(const char* p_kind, DWORD p_hr) { CapWrite(p_kind, p_hr, 0, 0, 0, 0); }
void Cap1(const char* p_kind, DWORD p_hr, DWORD a, const void* p_blob = 0, DWORD p_len = 0)
{
	CapWrite(p_kind, p_hr, &a, 1, p_blob, p_len);
}
void Cap2(const char* p_kind, DWORD p_hr, DWORD a, DWORD b, const void* p_blob = 0, DWORD p_len = 0)
{
	DWORD v[2] = {a, b};
	CapWrite(p_kind, p_hr, v, 2, p_blob, p_len);
}

const char* SkipWs(const char* p)
{
	while (*p == ' ' || *p == '\t')
		p++;
	return p;
}

const char* Hex(const char* p, DWORD* p_out)
{
	p = SkipWs(p);
	DWORD v = 0;
	for (;; p++) {
		char c = *p;
		if (c >= '0' && c <= '9') v = v * 16 + (c - '0');
		else if (c >= 'a' && c <= 'f') v = v * 16 + (c - 'a' + 10);
		else if (c >= 'A' && c <= 'F') v = v * 16 + (c - 'A' + 10);
		else break;
	}
	*p_out = v;
	return p;
}

int HexNib(char c) { return c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0'; }

bool LoadCapture(const char* p_path)
{
	HANDLE h = CreateFileA(p_path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
	if (h == INVALID_HANDLE_VALUE)
		return false;
	DWORD size = GetFileSize(h, 0), got = 0;
	char* text = (char*) NdAlloc(size + 1);
	ReadFile(h, text, size, &got, 0);
	CloseHandle(h);
	text[got] = 0;
	int lines = 1;
	for (char* q = text; *q; q++)
		if (*q == '\n')
			lines++;
	g_recs = (sRec*) NdAlloc(lines * sizeof(sRec));
	for (const char* p = text; *p;) {
		p = SkipWs(p);
		if (*p == '#' || *p == '\r' || *p == '\n') {
			while (*p && *p != '\n')
				p++;
			if (*p)
				p++;
			continue;
		}
		sRec* r = &g_recs[g_nRecs];
		int k = 0;
		while (*p && *p != ' ' && k < 11)
			r->kind[k++] = *p++;
		r->kind[k] = 0;
		p = Hex(p, &r->hr);
		p = Hex(p, &r->nArgs);
		if (r->nArgs > 6)
			r->nArgs = 6;
		for (DWORD i = 0; i < r->nArgs; i++)
			p = Hex(p, &r->args[i]);
		p = Hex(p, &r->blobLen);
		p = SkipWs(p);
		if (r->blobLen) {
			r->blob = (BYTE*) NdAlloc(r->blobLen);
			for (DWORD b = 0; b < r->blobLen && p[0] && p[1] && p[0] != '\r' && p[0] != '\n'; b++, p += 2)
				r->blob[b] = (BYTE) (HexNib(p[0]) * 16 + HexNib(p[1]));
		}
		while (*p && *p != '\n')
			p++;
		if (*p)
			p++;
		if (r->kind[0])
			g_nRecs++;
	}
	NdFree(text);
	return g_nRecs > 0;
}

const sRec* Find(const char* p_kind, const DWORD* p_args, int p_n)
{
	for (int i = 0; i < g_nRecs; i++) {
		const sRec* r = &g_recs[i];
		if ((int) r->nArgs != p_n || !StrEq(r->kind, p_kind))
			continue;
		int k = 0;
		while (k < p_n && r->args[k] == p_args[k])
			k++;
		if (k == p_n)
			return r;
	}
	return 0;
}

void Unseen(const char* p_kind, const DWORD* p_args, int p_n)
{
	if (g_ndUnseen++ < 64 && g_ndLog)
		g_ndLog("ND    UNSEEN %s %lx %lx %lx %lx %lx %lx (not in the capture: answered with a failure)", p_kind,
			p_n > 0 ? p_args[0] : 0, p_n > 1 ? p_args[1] : 0, p_n > 2 ? p_args[2] : 0, p_n > 3 ? p_args[3] : 0,
			p_n > 4 ? p_args[4] : 0, p_n > 5 ? p_args[5] : 0);
}

// hr of a keyed record (blob copied out when p_out); unseen -> p_def
HRESULT Answer(const char* p_kind, const DWORD* p_args, int p_n, void* p_out, DWORD p_outLen, HRESULT p_def)
{
	const sRec* r = Find(p_kind, p_args, p_n);
	if (!r) {
		Unseen(p_kind, p_args, p_n);
		return p_def;
	}
	if (p_out && r->blob)
		NdCopy(p_out, r->blob, r->blobLen < p_outLen ? r->blobLen : p_outLen);
	return (HRESULT) r->hr;
}

// The next record of a sequence kind (texmem, validate): replayed in order, the last one repeats.
const sRec* Seq(const char* p_kind)
{
	const sRec* last = 0;
	for (int i = 0; i < g_nRecs; i++) {
		sRec* r = &g_recs[i];
		if (!StrEq(r->kind, p_kind))
			continue;
		last = r;
		if (!r->used) {
			r->used = 1;
			return r;
		}
	}
	return last;
}

DWORD Probe(DWORD p_which, DWORD p_def)
{
	const sRec* r = Find("probe", &p_which, 1);
	return r ? r->hr : p_def;
}

// --- formats ---
bool IsDxt(D3DFORMAT f)
{
	return f == D3DFMT_DXT1 || f == D3DFMT_DXT2 || f == D3DFMT_DXT3 || f == D3DFMT_DXT4 || f == D3DFMT_DXT5;
}

UINT Bpp(D3DFORMAT f)
{
	switch (f) {
	case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_X8L8V8U8: case D3DFMT_Q8W8V8U8: case D3DFMT_V16U16:
	case D3DFMT_W11V11U10: case D3DFMT_D32: case D3DFMT_D24S8: case D3DFMT_D24X8: case D3DFMT_D24X4S4:
	case D3DFMT_INDEX32:
		return 4;
	case D3DFMT_R8G8B8:
		return 3;
	case D3DFMT_R3G3B2: case D3DFMT_A8: case D3DFMT_P8: case D3DFMT_L8: case D3DFMT_A4L4:
		return 1;
	default:
		return 2;
	}
}

UINT BlockBytes(D3DFORMAT f) { return f == D3DFMT_DXT1 ? 8 : 16; }

void Layout(D3DFORMAT f, UINT w, UINT h, UINT* p_pitch, UINT* p_rows, UINT* p_size)
{
	if (IsDxt(f)) {
		UINT bw = (w + 3) / 4, bh = (h + 3) / 4;
		if (!bw) bw = 1;
		if (!bh) bh = 1;
		*p_pitch = bw * BlockBytes(f);
		*p_rows = bh;
	}
	else {
		*p_pitch = (w * Bpp(f) + 3) & ~3u;
		*p_rows = h;
	}
	*p_size = *p_pitch * *p_rows;
}

bool IsGuid(REFIID p_iid, DWORD p_data1) { return p_iid.Data1 == p_data1; }
const DWORD IID_UNKNOWN_1 = 0x00000000, IID_D3D8_1 = 0x1dd9e8da, IID_DEV8_1 = 0x7385e5df, IID_RES8_1 = 0x1b36bb7b,
	IID_BASETEX8_1 = 0xb4211cfa, IID_TEX8_1 = 0xe4cdd575, IID_CUBE8_1 = 0x3ee5b968, IID_VB8_1 = 0x8aeeeac7,
	IID_IB8_1 = 0x0e689c9a, IID_SURF8_1 = 0xb96eebca;

struct NdD3D;
struct NdDevice;

void LogOnce(int* p_flag, const char* p_what)
{
	if (!*p_flag && g_ndLog) {
		*p_flag = 1;
		g_ndLog("ND    first call of %s (not emulated beyond returning success)", p_what);
	}
}

#define ND_PRIVATE_DATA                                                                                           \
	STDMETHOD(SetPrivateData)(REFGUID, CONST void*, DWORD, DWORD) { return D3D_OK; }                              \
	STDMETHOD(GetPrivateData)(REFGUID, void*, DWORD*) { return D3DERR_NOTFOUND; }                                 \
	STDMETHOD(FreePrivateData)(REFGUID) { return D3D_OK; }

#define ND_RESOURCE(TYPE)                                                                                         \
	STDMETHOD(GetDevice)(IDirect3DDevice8** pp);                                                                  \
	ND_PRIVATE_DATA                                                                                               \
	STDMETHOD_(DWORD, SetPriority)(DWORD p) { DWORD o = m_prio; m_prio = p; return o; }                          \
	STDMETHOD_(DWORD, GetPriority)() { return m_prio; }                                                           \
	STDMETHOD_(void, PreLoad)() {}                                                                                \
	STDMETHOD_(D3DRESOURCETYPE, GetType)() { return TYPE; }

// --- surface ---
struct NdSurface : public IDirect3DSurface8 {
	ND_NEW_DELETE
	LONG m_ref;
	NdDevice* m_dev;
	IUnknown* m_container; // a texture level / cube face: refcount is the container's
	D3DSURFACE_DESC m_desc;
	BYTE* m_bits;
	UINT m_pitch, m_rows;
	BOOL m_lockable, m_dirty;
	DWORD m_hash; // content hash for NdTextureHash, valid while !m_dirty

	void Init(NdDevice* p_dev, IUnknown* p_container, D3DFORMAT p_fmt, D3DRESOURCETYPE p_type, DWORD p_usage,
		D3DPOOL p_pool, UINT p_w, UINT p_h, D3DMULTISAMPLE_TYPE p_ms, BOOL p_lockable)
	{
		m_ref = 1;
		m_dev = p_dev;
		m_container = p_container;
		m_desc.Format = p_fmt;
		m_desc.Type = p_type;
		m_desc.Usage = p_usage;
		m_desc.Pool = p_pool;
		m_desc.MultiSampleType = p_ms;
		m_desc.Width = p_w;
		m_desc.Height = p_h;
		Layout(p_fmt, p_w, p_h, &m_pitch, &m_rows, &m_desc.Size);
		m_bits = (BYTE*) NdAlloc(m_desc.Size);
		m_lockable = p_lockable;
		m_dirty = TRUE;
	}
	DWORD Hash()
	{
		if (m_dirty) {
			DWORD h = 2166136261u;
			if (IsDxt(m_desc.Format)) { // our compressor is not D3DX's: only whether anything was written
				for (UINT i = 0; m_bits && i < m_desc.Size; i++)
					if (m_bits[i]) {
						h ^= m_desc.Format ^ (m_desc.Width << 16) ^ m_desc.Height;
						break;
					}
			}
			else
			for (UINT i = 0; m_bits && i < m_desc.Size / 4; i++)
				h = (h ^ ((const DWORD*) m_bits)[i]) * 16777619u;
			for (UINT i = m_desc.Size & ~3u; m_bits && !IsDxt(m_desc.Format) && i < m_desc.Size; i++)
				h = (h ^ m_bits[i]) * 16777619u;
			m_hash = h;
			m_dirty = FALSE;
		}
		return m_hash;
	}
	void FreeBits()
	{
		NdFree(m_bits);
		m_bits = 0;
	}
	STDMETHOD(QueryInterface)(REFIID p_iid, void** pp)
	{
		if (IsGuid(p_iid, IID_SURF8_1) || IsGuid(p_iid, IID_UNKNOWN_1)) {
			*pp = this;
			AddRef();
			return S_OK;
		}
		*pp = 0;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)()
	{
		if (m_container)
			return m_container->AddRef();
		return ++m_ref;
	}
	STDMETHOD_(ULONG, Release)()
	{
		if (m_container)
			return m_container->Release();
		if (--m_ref == 0)
			FreeBits();
		return m_ref;
	}
	STDMETHOD(GetDevice)(IDirect3DDevice8** pp);
	ND_PRIVATE_DATA
	STDMETHOD(GetContainer)(REFIID p_iid, void** pp)
	{
		if (m_container)
			return m_container->QueryInterface(p_iid, pp);
		return GetDevice((IDirect3DDevice8**) pp);
	}
	STDMETHOD(GetDesc)(D3DSURFACE_DESC* p)
	{
		if (!p)
			return D3DERR_INVALIDCALL;
		*p = m_desc;
		return D3D_OK;
	}
	BYTE* At(UINT p_x, UINT p_y)
	{
		if (IsDxt(m_desc.Format))
			return m_bits + (p_y / 4) * m_pitch + (p_x / 4) * BlockBytes(m_desc.Format);
		return m_bits + p_y * m_pitch + p_x * Bpp(m_desc.Format);
	}
	STDMETHOD(LockRect)(D3DLOCKED_RECT* p_out, CONST RECT* p_rect, DWORD p_flags)
	{
		if (!p_out || !m_lockable || !m_bits)
			return D3DERR_INVALIDCALL;
		if (!(p_flags & D3DLOCK_READONLY))
			m_dirty = TRUE;
		p_out->Pitch = m_pitch;
		p_out->pBits = p_rect ? At(p_rect->left, p_rect->top) : m_bits;
		return D3D_OK;
	}
	STDMETHOD(UnlockRect)() { return D3D_OK; }
};

// --- textures ---
struct NdTexture : public IDirect3DTexture8 {
	ND_NEW_DELETE
	LONG m_ref;
	NdDevice* m_dev;
	DWORD m_prio, m_lod, m_levels;
	NdSurface* m_surf[16];

	STDMETHOD(QueryInterface)(REFIID p_iid, void** pp)
	{
		if (IsGuid(p_iid, IID_TEX8_1) || IsGuid(p_iid, IID_BASETEX8_1) || IsGuid(p_iid, IID_RES8_1)
			|| IsGuid(p_iid, IID_UNKNOWN_1)) {
			*pp = this;
			AddRef();
			return S_OK;
		}
		*pp = 0;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)() { return ++m_ref; }
	STDMETHOD_(ULONG, Release)()
	{
		if (--m_ref == 0)
			for (DWORD i = 0; i < m_levels; i++)
				m_surf[i]->FreeBits();
		return m_ref;
	}
	ND_RESOURCE(D3DRTYPE_TEXTURE)
	STDMETHOD_(DWORD, SetLOD)(DWORD p) { DWORD o = m_lod; m_lod = p; return o; }
	STDMETHOD_(DWORD, GetLOD)() { return m_lod; }
	STDMETHOD_(DWORD, GetLevelCount)() { return m_levels; }
	STDMETHOD(GetLevelDesc)(UINT p_level, D3DSURFACE_DESC* p)
	{
		if (p_level >= m_levels)
			return D3DERR_INVALIDCALL;
		return m_surf[p_level]->GetDesc(p);
	}
	STDMETHOD(GetSurfaceLevel)(UINT p_level, IDirect3DSurface8** pp)
	{
		if (!pp || p_level >= m_levels)
			return D3DERR_INVALIDCALL;
		*pp = m_surf[p_level];
		AddRef();
		return D3D_OK;
	}
	STDMETHOD(LockRect)(UINT p_level, D3DLOCKED_RECT* p_out, CONST RECT* p_rect, DWORD p_flags)
	{
		if (p_level >= m_levels)
			return D3DERR_INVALIDCALL;
		return m_surf[p_level]->LockRect(p_out, p_rect, p_flags);
	}
	STDMETHOD(UnlockRect)(UINT p_level) { return p_level < m_levels ? D3D_OK : D3DERR_INVALIDCALL; }
	STDMETHOD(AddDirtyRect)(CONST RECT*) { return D3D_OK; }
};

struct NdCube : public IDirect3DCubeTexture8 {
	ND_NEW_DELETE
	LONG m_ref;
	NdDevice* m_dev;
	DWORD m_prio, m_lod, m_levels;
	NdSurface* m_surf[6][16];

	STDMETHOD(QueryInterface)(REFIID p_iid, void** pp)
	{
		if (IsGuid(p_iid, IID_CUBE8_1) || IsGuid(p_iid, IID_BASETEX8_1) || IsGuid(p_iid, IID_RES8_1)
			|| IsGuid(p_iid, IID_UNKNOWN_1)) {
			*pp = this;
			AddRef();
			return S_OK;
		}
		*pp = 0;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)() { return ++m_ref; }
	STDMETHOD_(ULONG, Release)()
	{
		if (--m_ref == 0)
			for (int f = 0; f < 6; f++)
				for (DWORD i = 0; i < m_levels; i++)
					m_surf[f][i]->FreeBits();
		return m_ref;
	}
	ND_RESOURCE(D3DRTYPE_CUBETEXTURE)
	STDMETHOD_(DWORD, SetLOD)(DWORD p) { DWORD o = m_lod; m_lod = p; return o; }
	STDMETHOD_(DWORD, GetLOD)() { return m_lod; }
	STDMETHOD_(DWORD, GetLevelCount)() { return m_levels; }
	STDMETHOD(GetLevelDesc)(UINT p_level, D3DSURFACE_DESC* p)
	{
		if (p_level >= m_levels)
			return D3DERR_INVALIDCALL;
		return m_surf[0][p_level]->GetDesc(p);
	}
	STDMETHOD(GetCubeMapSurface)(D3DCUBEMAP_FACES p_face, UINT p_level, IDirect3DSurface8** pp)
	{
		if (!pp || p_level >= m_levels || (UINT) p_face >= 6)
			return D3DERR_INVALIDCALL;
		*pp = m_surf[p_face][p_level];
		AddRef();
		return D3D_OK;
	}
	STDMETHOD(LockRect)(D3DCUBEMAP_FACES p_face, UINT p_level, D3DLOCKED_RECT* p_out, CONST RECT* p_rect, DWORD p_flags)
	{
		if (p_level >= m_levels || (UINT) p_face >= 6)
			return D3DERR_INVALIDCALL;
		return m_surf[p_face][p_level]->LockRect(p_out, p_rect, p_flags);
	}
	STDMETHOD(UnlockRect)(D3DCUBEMAP_FACES, UINT) { return D3D_OK; }
	STDMETHOD(AddDirtyRect)(D3DCUBEMAP_FACES, CONST RECT*) { return D3D_OK; }
};

// --- vertex / index buffers ---
#define ND_BUFFER_BODY(IFACE, IID1, RTYPE, DESC)                                                                  \
	ND_NEW_DELETE                                                                                                 \
	LONG m_ref;                                                                                                   \
	NdDevice* m_dev;                                                                                              \
	DWORD m_prio;                                                                                                 \
	DESC m_desc;                                                                                                  \
	BYTE* m_bits;                                                                                                 \
	STDMETHOD(QueryInterface)(REFIID p_iid, void** pp)                                                            \
	{                                                                                                             \
		if (IsGuid(p_iid, IID1) || IsGuid(p_iid, IID_RES8_1) || IsGuid(p_iid, IID_UNKNOWN_1)) {                   \
			*pp = this;                                                                                           \
			AddRef();                                                                                             \
			return S_OK;                                                                                          \
		}                                                                                                         \
		*pp = 0;                                                                                                  \
		return E_NOINTERFACE;                                                                                     \
	}                                                                                                             \
	STDMETHOD_(ULONG, AddRef)() { return ++m_ref; }                                                               \
	STDMETHOD_(ULONG, Release)()                                                                                  \
	{                                                                                                             \
		if (--m_ref == 0) {                                                                                       \
			NdFree(m_bits);                                                                                       \
			m_bits = 0;                                                                                           \
		}                                                                                                         \
		return m_ref;                                                                                             \
	}                                                                                                             \
	ND_RESOURCE(RTYPE)                                                                                            \
	STDMETHOD(Lock)(UINT p_off, UINT p_size, BYTE** pp, DWORD)                                                    \
	{                                                                                                             \
		if (!pp || !m_bits || p_off > m_desc.Size)                                                                \
			return D3DERR_INVALIDCALL;                                                                            \
		*pp = m_bits + p_off;                                                                                     \
		return D3D_OK;                                                                                            \
	}                                                                                                             \
	STDMETHOD(Unlock)() { return D3D_OK; }                                                                        \
	STDMETHOD(GetDesc)(DESC * p)                                                                                  \
	{                                                                                                             \
		if (!p)                                                                                                   \
			return D3DERR_INVALIDCALL;                                                                            \
		*p = m_desc;                                                                                              \
		return D3D_OK;                                                                                            \
	}

struct NdVB : public IDirect3DVertexBuffer8 {
	ND_BUFFER_BODY(IDirect3DVertexBuffer8, IID_VB8_1, D3DRTYPE_VERTEXBUFFER, D3DVERTEXBUFFER_DESC)
};
struct NdIB : public IDirect3DIndexBuffer8 {
	ND_BUFFER_BODY(IDirect3DIndexBuffer8, IID_IB8_1, D3DRTYPE_INDEXBUFFER, D3DINDEXBUFFER_DESC)
};

// --- the device ---
int s_onceVolume, s_onceSwap, s_onceProcess, s_onceVS, s_oncePS, s_onceSB, s_onceInfo, s_onceCursor, s_oncePatch;

struct NdDevice : public IDirect3DDevice8 {
	ND_NEW_DELETE
	LONG m_ref;
	NdD3D* m_d3d;
	UINT m_adapter;
	D3DDEVTYPE m_type;
	HWND m_focus;
	DWORD m_flags;
	D3DPRESENT_PARAMETERS m_pp;
	NdSurface* m_back;
	NdSurface* m_depth;
	NdSurface* m_rt;
	NdSurface* m_ds;
	DWORD m_rs[256];
	DWORD m_tss[8][32];
	IDirect3DBaseTexture8* m_tex[8];
	D3DMATRIX m_xf[512];
	D3DVIEWPORT8 m_vp;
	D3DMATERIAL8 m_mat;
	D3DLIGHT8 m_light[64];
	BOOL m_lightOn[64];
	float m_clip[8][4];
	D3DCLIPSTATUS8 m_clipStatus;
	IDirect3DVertexBuffer8* m_vb[16];
	UINT m_stride[16];
	IDirect3DIndexBuffer8* m_ib;
	UINT m_baseVertex;
	DWORD m_vs, m_ps, m_nextHandle, m_palette;
	D3DGAMMARAMP m_gamma;
	PALETTEENTRY m_pal[16][256];

	void Init(NdD3D* p_d3d, UINT p_adapter, D3DDEVTYPE p_type, HWND p_focus, DWORD p_flags, D3DPRESENT_PARAMETERS* p_pp);
	void MakeSwapChain(D3DPRESENT_PARAMETERS* p_pp);

	STDMETHOD(QueryInterface)(REFIID p_iid, void** pp)
	{
		if (IsGuid(p_iid, IID_DEV8_1) || IsGuid(p_iid, IID_UNKNOWN_1)) {
			*pp = this;
			AddRef();
			return S_OK;
		}
		*pp = 0;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)() { return ++m_ref; }
	STDMETHOD_(ULONG, Release)() { return --m_ref; } // never destroyed (headers are kept, see the file comment)
	STDMETHOD(TestCooperativeLevel)() { return D3D_OK; }
	STDMETHOD_(UINT, GetAvailableTextureMem)()
	{
		const sRec* r = Seq("texmem");
		if (!r) {
			Unseen("texmem", 0, 0);
			return 64u << 20;
		}
		return r->hr;
	}
	STDMETHOD(ResourceManagerDiscardBytes)(DWORD) { return D3D_OK; }
	STDMETHOD(GetDirect3D)(IDirect3D8** pp);
	STDMETHOD(GetDeviceCaps)(D3DCAPS8* p);
	STDMETHOD(GetDisplayMode)(D3DDISPLAYMODE* p);
	STDMETHOD(GetCreationParameters)(D3DDEVICE_CREATION_PARAMETERS* p)
	{
		if (!p)
			return D3DERR_INVALIDCALL;
		p->AdapterOrdinal = m_adapter;
		p->DeviceType = m_type;
		p->hFocusWindow = m_focus;
		p->BehaviorFlags = m_flags;
		return D3D_OK;
	}
	STDMETHOD(SetCursorProperties)(UINT, UINT, IDirect3DSurface8*) { LogOnce(&s_onceCursor, "cursor"); return D3D_OK; }
	STDMETHOD_(void, SetCursorPosition)(UINT, UINT, DWORD) {}
	STDMETHOD_(BOOL, ShowCursor)(BOOL) { return FALSE; }
	STDMETHOD(CreateAdditionalSwapChain)(D3DPRESENT_PARAMETERS*, IDirect3DSwapChain8** pp)
	{
		LogOnce(&s_onceSwap, "CreateAdditionalSwapChain (fails)");
		if (pp)
			*pp = 0;
		return D3DERR_NOTAVAILABLE;
	}
	STDMETHOD(Reset)(D3DPRESENT_PARAMETERS* p_pp);
	STDMETHOD(Present)(CONST RECT*, CONST RECT*, HWND, CONST RGNDATA*) { return D3D_OK; }
	STDMETHOD(GetBackBuffer)(UINT p_n, D3DBACKBUFFER_TYPE, IDirect3DSurface8** pp)
	{
		if (!pp || p_n >= (m_pp.BackBufferCount ? m_pp.BackBufferCount : 1))
			return D3DERR_INVALIDCALL;
		*pp = m_back;
		m_back->AddRef();
		return D3D_OK;
	}
	STDMETHOD(GetRasterStatus)(D3DRASTER_STATUS* p)
	{
		if (!p)
			return D3DERR_INVALIDCALL;
		p->InVBlank = TRUE;
		p->ScanLine = 0;
		return D3D_OK;
	}
	STDMETHOD_(void, SetGammaRamp)(DWORD, CONST D3DGAMMARAMP* p)
	{
		if (p)
			m_gamma = *p;
	}
	STDMETHOD_(void, GetGammaRamp)(D3DGAMMARAMP* p)
	{
		if (p)
			*p = m_gamma;
	}
	STDMETHOD(CreateTexture)(UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT fmt, D3DPOOL pool, IDirect3DTexture8** pp);
	STDMETHOD(CreateVolumeTexture)(UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DVolumeTexture8** pp)
	{
		LogOnce(&s_onceVolume, "CreateVolumeTexture (fails)");
		if (pp)
			*pp = 0;
		return D3DERR_NOTAVAILABLE;
	}
	STDMETHOD(CreateCubeTexture)(UINT edge, UINT levels, DWORD usage, D3DFORMAT fmt, D3DPOOL pool, IDirect3DCubeTexture8** pp);
	STDMETHOD(CreateVertexBuffer)(UINT len, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer8** pp)
	{
		if (!pp || !len)
			return D3DERR_INVALIDCALL;
		NdVB* b = new NdVB;
		b->m_ref = 1;
		b->m_dev = this;
		b->m_desc.Format = D3DFMT_VERTEXDATA;
		b->m_desc.Type = D3DRTYPE_VERTEXBUFFER;
		b->m_desc.Usage = usage;
		b->m_desc.Pool = pool;
		b->m_desc.Size = len;
		b->m_desc.FVF = fvf;
		b->m_bits = (BYTE*) NdAlloc(len);
		*pp = b;
		return D3D_OK;
	}
	STDMETHOD(CreateIndexBuffer)(UINT len, DWORD usage, D3DFORMAT fmt, D3DPOOL pool, IDirect3DIndexBuffer8** pp)
	{
		if (!pp || !len)
			return D3DERR_INVALIDCALL;
		NdIB* b = new NdIB;
		b->m_ref = 1;
		b->m_dev = this;
		b->m_desc.Format = fmt;
		b->m_desc.Type = D3DRTYPE_INDEXBUFFER;
		b->m_desc.Usage = usage;
		b->m_desc.Pool = pool;
		b->m_desc.Size = len;
		b->m_bits = (BYTE*) NdAlloc(len);
		*pp = b;
		return D3D_OK;
	}
	NdSurface* NewSurface(D3DFORMAT fmt, DWORD usage, D3DPOOL pool, UINT w, UINT h, D3DMULTISAMPLE_TYPE ms, BOOL lockable)
	{
		NdSurface* s = new NdSurface;
		s->Init(this, 0, fmt, D3DRTYPE_SURFACE, usage, pool, w, h, ms, lockable);
		return s;
	}
	STDMETHOD(CreateRenderTarget)(UINT w, UINT h, D3DFORMAT fmt, D3DMULTISAMPLE_TYPE ms, BOOL lockable, IDirect3DSurface8** pp)
	{
		if (!pp)
			return D3DERR_INVALIDCALL;
		*pp = NewSurface(fmt, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, w, h, ms, lockable);
		return D3D_OK;
	}
	STDMETHOD(CreateDepthStencilSurface)(UINT w, UINT h, D3DFORMAT fmt, D3DMULTISAMPLE_TYPE ms, IDirect3DSurface8** pp)
	{
		if (!pp)
			return D3DERR_INVALIDCALL;
		*pp = NewSurface(fmt, D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT, w, h, ms, fmt == D3DFMT_D16_LOCKABLE);
		return D3D_OK;
	}
	STDMETHOD(CreateImageSurface)(UINT w, UINT h, D3DFORMAT fmt, IDirect3DSurface8** pp)
	{
		if (!pp)
			return D3DERR_INVALIDCALL;
		*pp = NewSurface(fmt, 0, D3DPOOL_SYSTEMMEM, w, h, D3DMULTISAMPLE_NONE, TRUE);
		return D3D_OK;
	}
	STDMETHOD(CopyRects)(IDirect3DSurface8* p_src, CONST RECT* p_rects, UINT p_n, IDirect3DSurface8* p_dst, CONST POINT* p_pts);
	STDMETHOD(UpdateTexture)(IDirect3DBaseTexture8* p_src, IDirect3DBaseTexture8* p_dst);
	STDMETHOD(GetFrontBuffer)(IDirect3DSurface8* p_dst) { return p_dst ? D3D_OK : D3DERR_INVALIDCALL; }
	STDMETHOD(SetRenderTarget)(IDirect3DSurface8* p_rt, IDirect3DSurface8* p_ds)
	{
		if (p_rt) {
			p_rt->AddRef();
			if (m_rt)
				m_rt->Release();
			m_rt = (NdSurface*) p_rt;
		}
		if (p_ds)
			p_ds->AddRef();
		if (m_ds)
			m_ds->Release();
		m_ds = (NdSurface*) p_ds;
		return D3D_OK;
	}
	STDMETHOD(GetRenderTarget)(IDirect3DSurface8** pp)
	{
		if (!pp)
			return D3DERR_INVALIDCALL;
		*pp = m_rt;
		m_rt->AddRef();
		return D3D_OK;
	}
	STDMETHOD(GetDepthStencilSurface)(IDirect3DSurface8** pp)
	{
		if (!pp)
			return D3DERR_INVALIDCALL;
		*pp = m_ds;
		if (!m_ds)
			return D3DERR_NOTFOUND;
		m_ds->AddRef();
		return D3D_OK;
	}
	STDMETHOD(BeginScene)() { return D3D_OK; }
	STDMETHOD(EndScene)() { return D3D_OK; }
	STDMETHOD(Clear)(DWORD, CONST D3DRECT*, DWORD, D3DCOLOR, float, DWORD) { return D3D_OK; }
	STDMETHOD(SetTransform)(D3DTRANSFORMSTATETYPE t, CONST D3DMATRIX* m)
	{
		if (!m || (DWORD) t >= 512)
			return D3DERR_INVALIDCALL;
		m_xf[t] = *m;
		return D3D_OK;
	}
	STDMETHOD(GetTransform)(D3DTRANSFORMSTATETYPE t, D3DMATRIX* m)
	{
		if (!m || (DWORD) t >= 512)
			return D3DERR_INVALIDCALL;
		*m = m_xf[t];
		return D3D_OK;
	}
	STDMETHOD(MultiplyTransform)(D3DTRANSFORMSTATETYPE t, CONST D3DMATRIX* m)
	{
		if (!m || (DWORD) t >= 512)
			return D3DERR_INVALIDCALL;
		D3DMATRIX r;
		for (int i = 0; i < 4; i++)
			for (int j = 0; j < 4; j++)
				r.m[i][j] = m->m[i][0] * m_xf[t].m[0][j] + m->m[i][1] * m_xf[t].m[1][j] + m->m[i][2] * m_xf[t].m[2][j]
					+ m->m[i][3] * m_xf[t].m[3][j];
		m_xf[t] = r;
		return D3D_OK;
	}
	STDMETHOD(SetViewport)(CONST D3DVIEWPORT8* p)
	{
		if (!p)
			return D3DERR_INVALIDCALL;
		m_vp = *p;
		return D3D_OK;
	}
	STDMETHOD(GetViewport)(D3DVIEWPORT8* p)
	{
		if (!p)
			return D3DERR_INVALIDCALL;
		*p = m_vp;
		return D3D_OK;
	}
	STDMETHOD(SetMaterial)(CONST D3DMATERIAL8* p)
	{
		if (!p)
			return D3DERR_INVALIDCALL;
		m_mat = *p;
		return D3D_OK;
	}
	STDMETHOD(GetMaterial)(D3DMATERIAL8* p)
	{
		if (!p)
			return D3DERR_INVALIDCALL;
		*p = m_mat;
		return D3D_OK;
	}
	STDMETHOD(SetLight)(DWORD i, CONST D3DLIGHT8* p)
	{
		if (!p)
			return D3DERR_INVALIDCALL;
		if (i < 64)
			m_light[i] = *p;
		return D3D_OK;
	}
	STDMETHOD(GetLight)(DWORD i, D3DLIGHT8* p)
	{
		if (!p || i >= 64)
			return D3DERR_INVALIDCALL;
		*p = m_light[i];
		return D3D_OK;
	}
	STDMETHOD(LightEnable)(DWORD i, BOOL on)
	{
		if (i < 64)
			m_lightOn[i] = on;
		return D3D_OK;
	}
	STDMETHOD(GetLightEnable)(DWORD i, BOOL* p)
	{
		if (!p || i >= 64)
			return D3DERR_INVALIDCALL;
		*p = m_lightOn[i];
		return D3D_OK;
	}
	STDMETHOD(SetClipPlane)(DWORD i, CONST float* p)
	{
		if (!p || i >= 8)
			return D3DERR_INVALIDCALL;
		for (int k = 0; k < 4; k++)
			m_clip[i][k] = p[k];
		return D3D_OK;
	}
	STDMETHOD(GetClipPlane)(DWORD i, float* p)
	{
		if (!p || i >= 8)
			return D3DERR_INVALIDCALL;
		for (int k = 0; k < 4; k++)
			p[k] = m_clip[i][k];
		return D3D_OK;
	}
	STDMETHOD(SetRenderState)(D3DRENDERSTATETYPE s, DWORD v)
	{
		if ((DWORD) s < 256)
			m_rs[s] = v;
		return D3D_OK;
	}
	STDMETHOD(GetRenderState)(D3DRENDERSTATETYPE s, DWORD* p)
	{
		if (!p || (DWORD) s >= 256)
			return D3DERR_INVALIDCALL;
		*p = m_rs[s];
		return D3D_OK;
	}
	STDMETHOD(BeginStateBlock)() { LogOnce(&s_onceSB, "state blocks"); return D3D_OK; }
	STDMETHOD(EndStateBlock)(DWORD* p) { if (p) *p = ++m_nextHandle; return D3D_OK; }
	STDMETHOD(ApplyStateBlock)(DWORD) { LogOnce(&s_onceSB, "state blocks"); return D3D_OK; }
	STDMETHOD(CaptureStateBlock)(DWORD) { return D3D_OK; }
	STDMETHOD(DeleteStateBlock)(DWORD) { return D3D_OK; }
	STDMETHOD(CreateStateBlock)(D3DSTATEBLOCKTYPE, DWORD* p) { LogOnce(&s_onceSB, "state blocks"); if (p) *p = ++m_nextHandle; return D3D_OK; }
	STDMETHOD(SetClipStatus)(CONST D3DCLIPSTATUS8* p) { if (p) m_clipStatus = *p; return D3D_OK; }
	STDMETHOD(GetClipStatus)(D3DCLIPSTATUS8* p) { if (!p) return D3DERR_INVALIDCALL; *p = m_clipStatus; return D3D_OK; }
	STDMETHOD(GetTexture)(DWORD st, IDirect3DBaseTexture8** pp)
	{
		if (!pp || st >= 8)
			return D3DERR_INVALIDCALL;
		*pp = m_tex[st];
		if (m_tex[st])
			m_tex[st]->AddRef();
		return D3D_OK;
	}
	STDMETHOD(SetTexture)(DWORD st, IDirect3DBaseTexture8* t)
	{
		if (st >= 8)
			return D3DERR_INVALIDCALL;
		if (t)
			t->AddRef();
		if (m_tex[st])
			m_tex[st]->Release();
		m_tex[st] = t;
		return D3D_OK;
	}
	STDMETHOD(GetTextureStageState)(DWORD st, D3DTEXTURESTAGESTATETYPE t, DWORD* p)
	{
		if (!p || st >= 8 || (DWORD) t >= 32)
			return D3DERR_INVALIDCALL;
		*p = m_tss[st][t];
		return D3D_OK;
	}
	STDMETHOD(SetTextureStageState)(DWORD st, D3DTEXTURESTAGESTATETYPE t, DWORD v)
	{
		if (st >= 8 || (DWORD) t >= 32)
			return D3DERR_INVALIDCALL;
		m_tss[st][t] = v;
		return D3D_OK;
	}
	STDMETHOD(ValidateDevice)(DWORD* p)
	{
		const sRec* r = Seq("validate");
		if (!r) {
			Unseen("validate", 0, 0);
			if (p)
				*p = 1;
			return D3D_OK;
		}
		if (p)
			*p = r->nArgs ? r->args[0] : 1;
		return (HRESULT) r->hr;
	}
	STDMETHOD(GetInfo)(DWORD, void*, DWORD) { LogOnce(&s_onceInfo, "GetInfo (S_FALSE)"); return S_FALSE; }
	STDMETHOD(SetPaletteEntries)(UINT n, CONST PALETTEENTRY* p)
	{
		if (!p)
			return D3DERR_INVALIDCALL;
		if (n < 16)
			NdCopy(m_pal[n], p, sizeof(m_pal[n]));
		return D3D_OK;
	}
	STDMETHOD(GetPaletteEntries)(UINT n, PALETTEENTRY* p)
	{
		if (!p || n >= 16)
			return D3DERR_INVALIDCALL;
		NdCopy(p, m_pal[n], sizeof(m_pal[n]));
		return D3D_OK;
	}
	STDMETHOD(SetCurrentTexturePalette)(UINT n) { m_palette = n; return D3D_OK; }
	STDMETHOD(GetCurrentTexturePalette)(UINT* p) { if (!p) return D3DERR_INVALIDCALL; *p = m_palette; return D3D_OK; }
	STDMETHOD(DrawPrimitive)(D3DPRIMITIVETYPE, UINT, UINT) { return D3D_OK; }
	STDMETHOD(DrawIndexedPrimitive)(D3DPRIMITIVETYPE, UINT, UINT, UINT, UINT) { return D3D_OK; }
	STDMETHOD(DrawPrimitiveUP)(D3DPRIMITIVETYPE, UINT, CONST void*, UINT) { return D3D_OK; }
	STDMETHOD(DrawIndexedPrimitiveUP)(D3DPRIMITIVETYPE, UINT, UINT, UINT, CONST void*, D3DFORMAT, CONST void*, UINT) { return D3D_OK; }
	STDMETHOD(ProcessVertices)(UINT, UINT, UINT, IDirect3DVertexBuffer8*, DWORD)
	{
		LogOnce(&s_onceProcess, "ProcessVertices (destination left unchanged: draw traces of it can differ)");
		return D3D_OK;
	}
	STDMETHOD(CreateVertexShader)(CONST DWORD*, CONST DWORD*, DWORD* p, DWORD)
	{
		LogOnce(&s_onceVS, "CreateVertexShader");
		if (p)
			*p = (++m_nextHandle << 1) | 1;
		return D3D_OK;
	}
	STDMETHOD(SetVertexShader)(DWORD h) { m_vs = h; return D3D_OK; }
	STDMETHOD(GetVertexShader)(DWORD* p) { if (!p) return D3DERR_INVALIDCALL; *p = m_vs; return D3D_OK; }
	STDMETHOD(DeleteVertexShader)(DWORD) { return D3D_OK; }
	STDMETHOD(SetVertexShaderConstant)(DWORD, CONST void*, DWORD) { return D3D_OK; }
	STDMETHOD(GetVertexShaderConstant)(DWORD, void*, DWORD) { return D3DERR_INVALIDCALL; }
	STDMETHOD(GetVertexShaderDeclaration)(DWORD, void*, DWORD*) { return D3DERR_INVALIDCALL; }
	STDMETHOD(GetVertexShaderFunction)(DWORD, void*, DWORD*) { return D3DERR_INVALIDCALL; }
	STDMETHOD(SetStreamSource)(UINT n, IDirect3DVertexBuffer8* b, UINT stride)
	{
		if (n >= 16)
			return D3DERR_INVALIDCALL;
		if (b)
			b->AddRef();
		if (m_vb[n])
			m_vb[n]->Release();
		m_vb[n] = b;
		m_stride[n] = stride;
		return D3D_OK;
	}
	STDMETHOD(GetStreamSource)(UINT n, IDirect3DVertexBuffer8** pp, UINT* ps)
	{
		if (!pp || !ps || n >= 16)
			return D3DERR_INVALIDCALL;
		*pp = m_vb[n];
		if (m_vb[n])
			m_vb[n]->AddRef();
		*ps = m_stride[n];
		return D3D_OK;
	}
	STDMETHOD(SetIndices)(IDirect3DIndexBuffer8* b, UINT base)
	{
		if (b)
			b->AddRef();
		if (m_ib)
			m_ib->Release();
		m_ib = b;
		m_baseVertex = base;
		return D3D_OK;
	}
	STDMETHOD(GetIndices)(IDirect3DIndexBuffer8** pp, UINT* pb)
	{
		if (!pp || !pb)
			return D3DERR_INVALIDCALL;
		*pp = m_ib;
		if (m_ib)
			m_ib->AddRef();
		*pb = m_baseVertex;
		return D3D_OK;
	}
	STDMETHOD(CreatePixelShader)(CONST DWORD*, DWORD* p)
	{
		LogOnce(&s_oncePS, "CreatePixelShader");
		if (p)
			*p = ++m_nextHandle;
		return D3D_OK;
	}
	STDMETHOD(SetPixelShader)(DWORD h) { m_ps = h; return D3D_OK; }
	STDMETHOD(GetPixelShader)(DWORD* p) { if (!p) return D3DERR_INVALIDCALL; *p = m_ps; return D3D_OK; }
	STDMETHOD(DeletePixelShader)(DWORD) { return D3D_OK; }
	STDMETHOD(SetPixelShaderConstant)(DWORD, CONST void*, DWORD) { return D3D_OK; }
	STDMETHOD(GetPixelShaderConstant)(DWORD, void*, DWORD) { return D3DERR_INVALIDCALL; }
	STDMETHOD(GetPixelShaderFunction)(DWORD, void*, DWORD*) { return D3DERR_INVALIDCALL; }
	STDMETHOD(DrawRectPatch)(UINT, CONST float*, CONST D3DRECTPATCH_INFO*) { LogOnce(&s_oncePatch, "patches"); return D3D_OK; }
	STDMETHOD(DrawTriPatch)(UINT, CONST float*, CONST D3DTRIPATCH_INFO*) { LogOnce(&s_oncePatch, "patches"); return D3D_OK; }
	STDMETHOD(DeletePatch)(UINT) { return D3D_OK; }
};

// --- IDirect3D8 ---
struct NdD3D : public IDirect3D8 {
	ND_NEW_DELETE
	LONG m_ref;

	STDMETHOD(QueryInterface)(REFIID p_iid, void** pp)
	{
		if (IsGuid(p_iid, IID_D3D8_1) || IsGuid(p_iid, IID_UNKNOWN_1)) {
			*pp = this;
			AddRef();
			return S_OK;
		}
		*pp = 0;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)() { return ++m_ref; }
	STDMETHOD_(ULONG, Release)() { return --m_ref; }
	STDMETHOD(RegisterSoftwareDevice)(void*) { return D3DERR_NOTAVAILABLE; }
	STDMETHOD_(UINT, GetAdapterCount)()
	{
		const sRec* r = Find("count", 0, 0);
		if (!r) {
			Unseen("count", 0, 0);
			return 0;
		}
		return r->hr;
	}
	STDMETHOD(GetAdapterIdentifier)(UINT a, DWORD f, D3DADAPTER_IDENTIFIER8* p)
	{
		DWORD k[2] = {a, f};
		if (!p)
			return D3DERR_INVALIDCALL;
		return Answer("ident", k, 2, p, sizeof(*p), D3DERR_INVALIDCALL);
	}
	STDMETHOD_(UINT, GetAdapterModeCount)(UINT a)
	{
		DWORD k[1] = {a};
		const sRec* r = Find("modecount", k, 1);
		if (!r) {
			Unseen("modecount", k, 1);
			return 0;
		}
		return r->hr;
	}
	STDMETHOD(EnumAdapterModes)(UINT a, UINT m, D3DDISPLAYMODE* p)
	{
		DWORD k[2] = {a, m};
		if (!p)
			return D3DERR_INVALIDCALL;
		return Answer("mode", k, 2, p, sizeof(*p), D3DERR_INVALIDCALL);
	}
	STDMETHOD(GetAdapterDisplayMode)(UINT a, D3DDISPLAYMODE* p)
	{
		DWORD k[1] = {a};
		if (!p)
			return D3DERR_INVALIDCALL;
		return Answer("dispmode", k, 1, p, sizeof(*p), D3DERR_INVALIDCALL);
	}
	STDMETHOD(CheckDeviceType)(UINT a, D3DDEVTYPE t, D3DFORMAT df, D3DFORMAT bf, BOOL w)
	{
		DWORD k[5] = {a, t, df, bf, w};
		return Answer("devtype", k, 5, 0, 0, D3DERR_NOTAVAILABLE);
	}
	STDMETHOD(CheckDeviceFormat)(UINT a, D3DDEVTYPE t, D3DFORMAT af, DWORD u, D3DRESOURCETYPE r, D3DFORMAT cf)
	{
		DWORD k[6] = {a, t, af, u, r, cf};
		return Answer("fmt", k, 6, 0, 0, D3DERR_NOTAVAILABLE);
	}
	STDMETHOD(CheckDeviceMultiSampleType)(UINT a, D3DDEVTYPE t, D3DFORMAT sf, BOOL w, D3DMULTISAMPLE_TYPE m)
	{
		DWORD k[5] = {a, t, sf, w, m};
		return Answer("ms", k, 5, 0, 0, D3DERR_NOTAVAILABLE);
	}
	STDMETHOD(CheckDepthStencilMatch)(UINT a, D3DDEVTYPE t, D3DFORMAT af, D3DFORMAT rf, D3DFORMAT df)
	{
		DWORD k[5] = {a, t, af, rf, df};
		return Answer("dsm", k, 5, 0, 0, D3DERR_NOTAVAILABLE);
	}
	STDMETHOD(GetDeviceCaps)(UINT a, D3DDEVTYPE t, D3DCAPS8* p)
	{
		DWORD k[2] = {a, t};
		if (!p)
			return D3DERR_INVALIDCALL;
		return Answer("caps", k, 2, p, sizeof(*p), D3DERR_NOTAVAILABLE);
	}
	STDMETHOD_(HMONITOR, GetAdapterMonitor)(UINT)
	{
		Unseen("monitor", 0, 0); // (not in the VC6 headers; the game never asks)
		return 0;
	}
	STDMETHOD(CreateDevice)(UINT a, D3DDEVTYPE t, HWND focus, DWORD flags, D3DPRESENT_PARAMETERS* pp, IDirect3DDevice8** out)
	{
		if (!out || !pp)
			return D3DERR_INVALIDCALL;
		*out = 0;
		if (a >= GetAdapterCount())
			return D3DERR_INVALIDCALL;
		NdDevice* d = new NdDevice;
		d->Init(this, a, t, focus, flags, pp);
		if (!(flags & D3DCREATE_FPU_PRESERVE)) {
			// as the real runtime: single precision, round to nearest, all exceptions masked (0x027f -> 0x007f,
			// the value lr2hook logs after the real CreateDevice)
			unsigned short cw;
			__asm fnstcw cw
			cw = (unsigned short) ((cw & ~0x0f00) | 0x003f);
			__asm fldcw cw
		}
		*out = d;
		if (g_ndLog)
			g_ndLog("ND    CreateDevice(adapter %u, type %d, flags %08lx) -> null device %08lx, back buffer %ux%u format %d "
					"x%u, windowed %d", a, t, flags, (DWORD) d, pp->BackBufferWidth, pp->BackBufferHeight,
				pp->BackBufferFormat, pp->BackBufferCount, pp->Windowed);
		return D3D_OK;
	}
};

STDMETHODIMP NdSurface::GetDevice(IDirect3DDevice8** pp)
{
	if (!pp)
		return D3DERR_INVALIDCALL;
	*pp = m_dev;
	m_dev->AddRef();
	return D3D_OK;
}
#define ND_GETDEVICE(CLS)                                                                                         \
	STDMETHODIMP CLS::GetDevice(IDirect3DDevice8** pp)                                                            \
	{                                                                                                             \
		if (!pp)                                                                                                  \
			return D3DERR_INVALIDCALL;                                                                            \
		*pp = m_dev;                                                                                              \
		m_dev->AddRef();                                                                                          \
		return D3D_OK;                                                                                            \
	}
ND_GETDEVICE(NdTexture)
ND_GETDEVICE(NdCube)
ND_GETDEVICE(NdVB)
ND_GETDEVICE(NdIB)

void NdDevice::MakeSwapChain(D3DPRESENT_PARAMETERS* pp)
{
	if (pp->Windowed && (!pp->BackBufferWidth || !pp->BackBufferHeight)) {
		RECT rc = {0, 0, 0, 0};
		GetClientRect(pp->hDeviceWindow ? pp->hDeviceWindow : m_focus, &rc);
		if (!pp->BackBufferWidth)
			pp->BackBufferWidth = rc.right ? rc.right : 1;
		if (!pp->BackBufferHeight)
			pp->BackBufferHeight = rc.bottom ? rc.bottom : 1;
	}
	if (pp->Windowed && pp->BackBufferFormat == D3DFMT_UNKNOWN) {
		D3DDISPLAYMODE m;
		if (SUCCEEDED(GetDisplayMode(&m)))
			pp->BackBufferFormat = m.Format;
	}
	if (!pp->BackBufferCount)
		pp->BackBufferCount = 1;
	m_pp = *pp;
	m_back = NewSurface(pp->BackBufferFormat, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, pp->BackBufferWidth,
		pp->BackBufferHeight, pp->MultiSampleType, (pp->Flags & D3DPRESENTFLAG_LOCKABLE_BACKBUFFER) != 0);
	m_depth = 0;
	if (pp->EnableAutoDepthStencil)
		m_depth = NewSurface(pp->AutoDepthStencilFormat, D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT, pp->BackBufferWidth,
			pp->BackBufferHeight, pp->MultiSampleType, pp->AutoDepthStencilFormat == D3DFMT_D16_LOCKABLE);
	m_rt = m_back;
	m_back->AddRef();
	m_ds = m_depth;
	if (m_depth)
		m_depth->AddRef();
	m_vp.X = m_vp.Y = 0;
	m_vp.Width = pp->BackBufferWidth;
	m_vp.Height = pp->BackBufferHeight;
	m_vp.MinZ = 0.0f;
	m_vp.MaxZ = 1.0f;
}

void NdDevice::Init(NdD3D* p_d3d, UINT p_adapter, D3DDEVTYPE p_type, HWND p_focus, DWORD p_flags,
	D3DPRESENT_PARAMETERS* p_pp)
{
	m_ref = 1;
	m_d3d = p_d3d;
	p_d3d->AddRef();
	m_adapter = p_adapter;
	m_type = p_type;
	m_focus = p_focus;
	m_flags = p_flags;
	for (int i = 0; i < 512; i++)
		m_xf[i]._11 = m_xf[i]._22 = m_xf[i]._33 = m_xf[i]._44 = 1.0f;
	MakeSwapChain(p_pp);
}

STDMETHODIMP NdDevice::Reset(D3DPRESENT_PARAMETERS* pp)
{
	if (!pp)
		return D3DERR_INVALIDCALL;
	if (m_rt)
		m_rt->Release();
	if (m_ds)
		m_ds->Release();
	m_back->Release();
	if (m_depth)
		m_depth->Release();
	MakeSwapChain(pp);
	if (g_ndLog)
		g_ndLog("ND    Reset -> back buffer %ux%u", pp->BackBufferWidth, pp->BackBufferHeight);
	return D3D_OK;
}

STDMETHODIMP NdDevice::GetDirect3D(IDirect3D8** pp)
{
	if (!pp)
		return D3DERR_INVALIDCALL;
	*pp = m_d3d;
	m_d3d->AddRef();
	return D3D_OK;
}

STDMETHODIMP NdDevice::GetDeviceCaps(D3DCAPS8* p)
{
	return m_d3d->GetDeviceCaps(m_adapter, m_type, p);
}

STDMETHODIMP NdDevice::GetDisplayMode(D3DDISPLAYMODE* p)
{
	return m_d3d->GetAdapterDisplayMode(m_adapter, p);
}

UINT LevelsFor(UINT w, UINT h, UINT p_levels)
{
	UINT n = 1;
	while (w > 1 || h > 1) {
		w = w > 1 ? w / 2 : 1;
		h = h > 1 ? h / 2 : 1;
		n++;
	}
	if (p_levels && p_levels < n)
		n = p_levels;
	return n > 16 ? 16 : n;
}

// D3D8 lockability: SYSTEMMEM / MANAGED always; DEFAULT pool only as the real runtime answered the capture's probes
// (probe 1: plain DEFAULT texture, probe 5: render-target texture; failure = not lockable).
BOOL Lockable(DWORD p_usage, D3DPOOL p_pool)
{
	if (p_pool != D3DPOOL_DEFAULT)
		return TRUE;
	if (p_usage & D3DUSAGE_RENDERTARGET)
		return SUCCEEDED(Probe(5, D3DERR_INVALIDCALL));
	if (p_usage & D3DUSAGE_DEPTHSTENCIL)
		return FALSE;
	return SUCCEEDED(Probe(1, D3DERR_INVALIDCALL));
}

STDMETHODIMP NdDevice::CreateTexture(UINT w, UINT h, UINT levels, DWORD usage, D3DFORMAT fmt, D3DPOOL pool,
	IDirect3DTexture8** pp)
{
	if (!pp || !w || !h)
		return D3DERR_INVALIDCALL;
	NdTexture* t = new NdTexture;
	t->m_ref = 1;
	t->m_dev = this;
	t->m_levels = LevelsFor(w, h, levels);
	BOOL lockable = Lockable(usage, pool);
	for (DWORD i = 0; i < t->m_levels; i++) {
		t->m_surf[i] = new NdSurface;
		t->m_surf[i]->Init(this, t, fmt, D3DRTYPE_SURFACE, usage, pool, w, h, D3DMULTISAMPLE_NONE, lockable);
		w = w > 1 ? w / 2 : 1;
		h = h > 1 ? h / 2 : 1;
	}
	*pp = t;
	return D3D_OK;
}

STDMETHODIMP NdDevice::CreateCubeTexture(UINT edge, UINT levels, DWORD usage, D3DFORMAT fmt, D3DPOOL pool,
	IDirect3DCubeTexture8** pp)
{
	if (!pp || !edge)
		return D3DERR_INVALIDCALL;
	NdCube* c = new NdCube;
	c->m_ref = 1;
	c->m_dev = this;
	c->m_levels = LevelsFor(edge, edge, levels);
	BOOL lockable = Lockable(usage, pool);
	for (int f = 0; f < 6; f++) {
		UINT e = edge;
		for (DWORD i = 0; i < c->m_levels; i++) {
			c->m_surf[f][i] = new NdSurface;
			c->m_surf[f][i]->Init(this, c, fmt, D3DRTYPE_SURFACE, usage, pool, e, e, D3DMULTISAMPLE_NONE, lockable);
			e = e > 1 ? e / 2 : 1;
		}
	}
	*pp = c;
	return D3D_OK;
}

void CopyBlock(NdSurface* s, const RECT* r, NdSurface* d, LONG dx, LONG dy)
{
	LONG w = r->right - r->left, h = r->bottom - r->top;
	if (w <= 0 || h <= 0 || !s->m_bits || !d->m_bits)
		return;
	UINT rowBytes, rows;
	if (IsDxt(s->m_desc.Format)) {
		rowBytes = ((w + 3) / 4) * BlockBytes(s->m_desc.Format);
		rows = (h + 3) / 4;
	}
	else {
		rowBytes = w * Bpp(s->m_desc.Format);
		rows = h;
	}
	d->m_dirty = TRUE;
	BYTE* src = s->At(r->left, r->top);
	BYTE* dst = d->At(dx, dy);
	for (UINT y = 0; y < rows; y++)
		NdCopy(dst + y * d->m_pitch, src + y * s->m_pitch, rowBytes);
}

STDMETHODIMP NdDevice::CopyRects(IDirect3DSurface8* p_src, CONST RECT* p_rects, UINT p_n, IDirect3DSurface8* p_dst,
	CONST POINT* p_pts)
{
	NdSurface* s = (NdSurface*) p_src;
	NdSurface* d = (NdSurface*) p_dst;
	if (!s || !d || s->m_desc.Format != d->m_desc.Format)
		return D3DERR_INVALIDCALL;
	if (s->m_desc.Pool == D3DPOOL_DEFAULT && d->m_desc.Pool == D3DPOOL_SYSTEMMEM) {
		HRESULT hr = Probe((s->m_desc.Usage & D3DUSAGE_RENDERTARGET) ? 6 : 2, D3D_OK);
		if (FAILED(hr))
			return hr;
	}
	if (!p_rects || !p_n) {
		RECT r = {0, 0, (LONG) s->m_desc.Width, (LONG) s->m_desc.Height};
		CopyBlock(s, &r, d, 0, 0);
		return D3D_OK;
	}
	for (UINT i = 0; i < p_n; i++)
		CopyBlock(s, &p_rects[i], d, p_pts ? p_pts[i].x : p_rects[i].left, p_pts ? p_pts[i].y : p_rects[i].top);
	return D3D_OK;
}

// Copies every level of p_src whose size matches a level of p_dst (the source may have more top levels).
void UpdateLevels(NdSurface** s, DWORD sn, NdSurface** d, DWORD dn)
{
	DWORD off = 0;
	while (off < sn && s[off]->m_desc.Width != d[0]->m_desc.Width)
		off++;
	for (DWORD i = 0; i < dn && off + i < sn; i++) {
		NdSurface* a = s[off + i];
		NdSurface* b = d[i];
		b->m_dirty = TRUE;
		if (a->m_bits && b->m_bits && a->m_desc.Format == b->m_desc.Format)
			NdCopy(b->m_bits, a->m_bits, a->m_desc.Size < b->m_desc.Size ? a->m_desc.Size : b->m_desc.Size);
	}
}

STDMETHODIMP NdDevice::UpdateTexture(IDirect3DBaseTexture8* p_src, IDirect3DBaseTexture8* p_dst)
{
	if (!p_src || !p_dst || p_src->GetType() != p_dst->GetType())
		return D3DERR_INVALIDCALL;
	if (p_src->GetType() == D3DRTYPE_TEXTURE) {
		NdTexture* s = (NdTexture*) (IDirect3DTexture8*) p_src;
		NdTexture* d = (NdTexture*) (IDirect3DTexture8*) p_dst;
		UpdateLevels(s->m_surf, s->m_levels, d->m_surf, d->m_levels);
		return D3D_OK;
	}
	if (p_src->GetType() == D3DRTYPE_CUBETEXTURE) {
		NdCube* s = (NdCube*) (IDirect3DCubeTexture8*) p_src;
		NdCube* d = (NdCube*) (IDirect3DCubeTexture8*) p_dst;
		for (int f = 0; f < 6; f++)
			UpdateLevels(s->m_surf[f], s->m_levels, d->m_surf[f], d->m_levels);
		return D3D_OK;
	}
	return D3DERR_INVALIDCALL;
}

// --- capture (real device) ---
typedef UINT(STDMETHODCALLTYPE* tTexMem)(IDirect3DDevice8*);
typedef HRESULT(STDMETHODCALLTYPE* tValidate)(IDirect3DDevice8*, DWORD*);
tTexMem g_realTexMem = 0;
tValidate g_realValidate = 0;
int g_nValidate = 0;

UINT STDMETHODCALLTYPE CapTexMem(IDirect3DDevice8* p_dev)
{
	UINT v = g_realTexMem(p_dev);
	Cap0("texmem", v);
	return v;
}

HRESULT STDMETHODCALLTYPE CapValidate(IDirect3DDevice8* p_dev, DWORD* p_passes)
{
	HRESULT hr = g_realValidate(p_dev, p_passes);
	if (g_nValidate++ < 4096)
		Cap1("validate", hr, p_passes ? *p_passes : 0);
	return hr;
}

void PatchSlot(void* p_obj, int p_slot, void* p_new, void** p_old)
{
	void** vtbl = *(void***) p_obj;
	if (vtbl[p_slot] == p_new)
		return;
	*p_old = vtbl[p_slot];
	DWORD old;
	if (VirtualProtect(&vtbl[p_slot], 4, PAGE_EXECUTE_READWRITE, &old)) {
		vtbl[p_slot] = p_new;
		VirtualProtect(&vtbl[p_slot], 4, old, &old);
	}
}

const DWORD c_formats[] = {20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 40, 41, 50, 51, 52, 60, 61, 62, 63, 64, 65,
	D3DFMT_UYVY, D3DFMT_YUY2, D3DFMT_DXT1, D3DFMT_DXT2, D3DFMT_DXT3, D3DFMT_DXT4, D3DFMT_DXT5, 70, 71, 73, 75, 77, 79, 80,
	100, 101, 102};
const DWORD c_colour[] = {20, 21, 22, 23, 24, 25, 26, 27, 29, 30};
const DWORD c_depth[] = {70, 71, 73, 75, 77, 79, 80};
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

} // namespace

DWORD NdTextureHash(IDirect3DBaseTexture8* p_t)
{
	if (!p_t)
		return 0;
	DWORD h = 2166136261u;
	if (p_t->GetType() == D3DRTYPE_TEXTURE) {
		NdTexture* t = (NdTexture*) (IDirect3DTexture8*) p_t;
		for (DWORD i = 0; i < t->m_levels; i++)
			h = (((h ^ t->m_surf[i]->m_desc.Width) * 16777619u) ^ t->m_surf[i]->Hash()) * 16777619u;
	}
	else if (p_t->GetType() == D3DRTYPE_CUBETEXTURE) {
		NdCube* t = (NdCube*) (IDirect3DCubeTexture8*) p_t;
		for (int f = 0; f < 6; f++)
			for (DWORD i = 0; i < t->m_levels; i++)
				h = (h ^ t->m_surf[f][i]->Hash()) * 16777619u;
	}
	return h;
}

IDirect3D8* NdCreate(const char* p_data, tNdLog p_log)
{
	g_ndLog = p_log;
	if (!p_data || !*p_data || !LoadCapture(p_data)) {
		if (p_log)
			p_log("ND    capture file \"%s\" missing or empty: headless mode unavailable", p_data ? p_data : "");
		return 0;
	}
	NdD3D* d = new NdD3D;
	d->m_ref = 1;
	if (p_log)
		p_log("ND    null Direct3D 8 (headless): %d records from %s, %u adapters", g_nRecs, p_data, d->GetAdapterCount());
	return d;
}

int NdUnseen() { return g_ndUnseen; }

void NdCaptureD3D(IDirect3D8* d, const char* p_path, tNdLog p_log)
{
	g_ndLog = p_log;
	g_cap = CreateFileA(p_path, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
	if (g_cap == INVALID_HANDLE_VALUE) {
		if (p_log)
			p_log("ND    capture: cannot write %s", p_path);
		return;
	}
	DWORD w;
	const char* head = "# lr2hook null-d3d8 capture (hook/nulld3d8.cpp): kind hr nargs args bloblen blob\r\n";
	WriteFile(g_cap, head, lstrlenA(head), &w, 0);
	UINT count = d->GetAdapterCount();
	Cap0("count", count);
	DWORD n = 0;
	for (UINT a = 0; a < count; a++) {
		D3DADAPTER_IDENTIFIER8 id;
		for (DWORD f = 0; f <= 2; f += 2) {
			NdZero(&id, sizeof(id));
			HRESULT hr = d->GetAdapterIdentifier(a, f, &id);
			Cap2("ident", hr, a, f, &id, sizeof(id));
		}
		D3DCAPS8 caps;
		for (DWORD t = 1; t <= 3; t++) {
			NdZero(&caps, sizeof(caps));
			HRESULT hr = d->GetDeviceCaps(a, (D3DDEVTYPE) t, &caps);
			Cap2("caps", hr, a, t, &caps, sizeof(caps));
		}
		UINT modes = d->GetAdapterModeCount(a);
		Cap1("modecount", modes, a);
		for (UINT m = 0; m < modes; m++) {
			D3DDISPLAYMODE dm;
			NdZero(&dm, sizeof(dm));
			HRESULT hr = d->EnumAdapterModes(a, m, &dm);
			Cap2("mode", hr, a, m, &dm, sizeof(dm));
		}
		D3DDISPLAYMODE cur;
		NdZero(&cur, sizeof(cur));
		HRESULT hr = d->GetAdapterDisplayMode(a, &cur);
		Cap1("dispmode", hr, a, &cur, sizeof(cur));
		DWORD afs[5] = {cur.Format, D3DFMT_X8R8G8B8, D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_A8R8G8B8};
		for (int ai = 0; ai < 5; ai++) {
			int dup = 0;
			for (int aj = 0; aj < ai; aj++)
				dup |= afs[aj] == afs[ai];
			if (dup)
				continue;
			DWORD af = afs[ai];
			for (DWORD t = 1; t <= 3; t++) {
				DWORD k[6];
				for (int bi = 0; bi < (int) COUNT(c_colour); bi++)
					for (DWORD win = 0; win <= 1; win++) {
						k[0] = a, k[1] = t, k[2] = af, k[3] = c_colour[bi], k[4] = win;
						CapWrite("devtype", d->CheckDeviceType(a, (D3DDEVTYPE) t, (D3DFORMAT) af, (D3DFORMAT) c_colour[bi], win),
							k, 5, 0, 0);
						n++;
					}
				static const DWORD usages[] = {0, D3DUSAGE_RENDERTARGET, D3DUSAGE_DEPTHSTENCIL, D3DUSAGE_DYNAMIC};
				static const DWORD rtypes[] = {D3DRTYPE_SURFACE, D3DRTYPE_VOLUME, D3DRTYPE_TEXTURE, D3DRTYPE_VOLUMETEXTURE,
					D3DRTYPE_CUBETEXTURE, D3DRTYPE_VERTEXBUFFER, D3DRTYPE_INDEXBUFFER};
				for (int ui = 0; ui < (int) COUNT(usages); ui++)
					for (int ri = 0; ri < (int) COUNT(rtypes); ri++)
						for (int fi = 0; fi < (int) COUNT(c_formats); fi++) {
							k[0] = a, k[1] = t, k[2] = af, k[3] = usages[ui], k[4] = rtypes[ri], k[5] = c_formats[fi];
							CapWrite("fmt", d->CheckDeviceFormat(a, (D3DDEVTYPE) t, (D3DFORMAT) af, usages[ui],
												 (D3DRESOURCETYPE) rtypes[ri], (D3DFORMAT) c_formats[fi]),
								k, 6, 0, 0);
							n++;
						}
				for (int ri2 = 0; ri2 < (int) COUNT(c_colour); ri2++)
					for (int di = 0; di < (int) COUNT(c_depth); di++) {
						k[0] = a, k[1] = t, k[2] = af, k[3] = c_colour[ri2], k[4] = c_depth[di];
						CapWrite("dsm", d->CheckDepthStencilMatch(a, (D3DDEVTYPE) t, (D3DFORMAT) af, (D3DFORMAT) c_colour[ri2],
											(D3DFORMAT) c_depth[di]),
							k, 5, 0, 0);
						n++;
					}
			}
		}
		for (DWORD t2 = 1; t2 <= 3; t2++)
			for (int si = 0; si < (int) (COUNT(c_colour) + COUNT(c_depth)); si++) {
				DWORD sf = si < (int) COUNT(c_colour) ? c_colour[si] : c_depth[si - COUNT(c_colour)];
				for (DWORD win = 0; win <= 1; win++)
					for (DWORD m = 0; m <= 16; m++) {
						DWORD k[5] = {a, t2, sf, win, m};
						CapWrite("ms", d->CheckDeviceMultiSampleType(a, (D3DDEVTYPE) t2, (D3DFORMAT) sf, win,
											 (D3DMULTISAMPLE_TYPE) m),
							k, 5, 0, 0);
						n++;
					}
			}
	}
	FlushFileBuffers(g_cap);
	if (p_log)
		p_log("ND    capture: %u adapters, %lu format answers written to %s", count, n, p_path);
}

void NdCaptureDevice(IDirect3DDevice8* p_dev)
{
	if (g_cap == INVALID_HANDLE_VALUE || !p_dev)
		return;
	// behaviour probes (each object released at once): 1 LockRect of a DEFAULT texture, 2 CopyRects DEFAULT texture
	// -> image surface, 3 LockRect of the back buffer, 4 LockRect of the depth buffer, 5 LockRect of a render-target
	// texture, 6 CopyRects render-target texture -> image surface
	IDirect3DTexture8* t = 0;
	IDirect3DSurface8* s = 0;
	IDirect3DSurface8* img = 0;
	D3DLOCKED_RECT lr;
	HRESULT hr;
	for (int rt = 0; rt <= 1; rt++) {
		hr = p_dev->CreateTexture(4, 4, 1, rt ? D3DUSAGE_RENDERTARGET : 0, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &t);
		if (SUCCEEDED(hr) && t) {
			hr = t->LockRect(0, &lr, 0, 0);
			if (SUCCEEDED(hr))
				t->UnlockRect(0);
			Cap1("probe", hr, rt ? 5 : 1);
			hr = E_FAIL;
			if (SUCCEEDED(t->GetSurfaceLevel(0, &s)) && SUCCEEDED(p_dev->CreateImageSurface(4, 4, D3DFMT_X8R8G8B8, &img)))
				hr = p_dev->CopyRects(s, 0, 0, img, 0);
			Cap1("probe", hr, rt ? 6 : 2);
			if (img)
				img->Release();
			if (s)
				s->Release();
			t->Release();
			t = 0, s = 0, img = 0;
		}
		else
			Cap2("probefail", hr, rt ? 5 : 1, 0);
	}
	if (SUCCEEDED(p_dev->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &s)) && s) {
		hr = s->LockRect(&lr, 0, D3DLOCK_READONLY);
		if (SUCCEEDED(hr))
			s->UnlockRect();
		Cap1("probe", hr, 3);
		s->Release();
		s = 0;
	}
	if (SUCCEEDED(p_dev->GetDepthStencilSurface(&s)) && s) {
		hr = s->LockRect(&lr, 0, D3DLOCK_READONLY);
		if (SUCCEEDED(hr))
			s->UnlockRect();
		Cap1("probe", hr, 4);
		s->Release();
		s = 0;
	}
	D3DCAPS8 caps;
	NdZero(&caps, sizeof(caps));
	hr = p_dev->GetDeviceCaps(&caps);
	CapWrite("devcaps", hr, 0, 0, &caps, sizeof(caps));
	PatchSlot(p_dev, 4, (void*) CapTexMem, (void**) &g_realTexMem);
	PatchSlot(p_dev, 64, (void*) CapValidate, (void**) &g_realValidate);
	FlushFileBuffers(g_cap);
	if (g_ndLog)
		g_ndLog("ND    capture: device probes written; GetAvailableTextureMem / ValidateDevice recorded from now on");
}
