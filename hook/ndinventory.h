// State inventory of the null Direct3D 8 device (PORTING.md "Graphics"), included by nulld3d8.cpp only.
// LR2HOOK_INVENTORY=<file>: every distinct thing the game asks of the device becomes one line "<count> <key>";
// the file is rewritten at each Present that added a key, and every 256 presents. tools/gfx_inventory.py runs the
// scenarios and merges the files. No CRT calls (see nulld3d8.cpp).

struct sInvEntry {
	DWORD hash;
	DWORD count;
	char* key;
};
const int INV_SLOTS = 1 << 16;
sInvEntry* g_inv = 0;
int g_invUsed = 0, g_invState = 0; // 0 not asked yet, 1 on, 2 off
bool g_invNew = false;
char g_invPath[MAX_PATH];
DWORD g_invPresents = 0, g_invDraws = 0, g_invVerts = 0, g_invMaxDraws = 0, g_invMaxVerts = 0;

bool InvOn()
{
	if (!g_invState) {
		g_invState = 2;
		if (GetEnvironmentVariableA("LR2HOOK_INVENTORY", g_invPath, sizeof(g_invPath))) {
			g_inv = (sInvEntry*) NdAlloc(INV_SLOTS * sizeof(sInvEntry));
			g_invState = 1;
		}
	}
	return g_invState == 1;
}

void Inv(const char* p_fmt, ...)
{
	if (!InvOn())
		return;
	char key[1100];
	va_list va;
	va_start(va, p_fmt);
	wvsprintfA(key, p_fmt, va);
	va_end(va);
	DWORD h = 2166136261u;
	for (const char* p = key; *p; p++)
		h = (h ^ (BYTE) *p) * 16777619u;
	for (DWORD i = h;; i++) {
		sInvEntry* e = &g_inv[i & (INV_SLOTS - 1)];
		if (!e->key) {
			if (g_invUsed >= INV_SLOTS * 3 / 4)
				return;
			g_invUsed++;
			e->hash = h;
			e->count = 1;
			e->key = (char*) NdAlloc(lstrlenA(key) + 1);
			lstrcpyA(e->key, key);
			g_invNew = true;
			return;
		}
		if (e->hash == h && !lstrcmpA(e->key, key)) {
			e->count++;
			return;
		}
	}
}

void InvDump()
{
	HANDLE f = CreateFileA(g_invPath, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
	if (f == INVALID_HANDLE_VALUE)
		return;
	const DWORD CAP = 1 << 16;
	char* buf = (char*) NdAlloc(CAP);
	DWORD n = wsprintfA(buf, "%lu frames\n%lu maxdraws\n%lu maxverts\n", g_invPresents, g_invMaxDraws, g_invMaxVerts), w;
	for (int i = 0; i < INV_SLOTS; i++)
		if (g_inv[i].key) {
			if (n + 1200 > CAP) {
				WriteFile(f, buf, n, &w, 0);
				n = 0;
			}
			n += wsprintfA(buf + n, "%lu %s\n", g_inv[i].count, g_inv[i].key);
		}
	WriteFile(f, buf, n, &w, 0);
	CloseHandle(f);
	NdFree(buf);
}

void InvPresent()
{
	if (!InvOn())
		return;
	g_invPresents++;
	if (g_invDraws > g_invMaxDraws)
		g_invMaxDraws = g_invDraws;
	if (g_invVerts > g_invMaxVerts)
		g_invMaxVerts = g_invVerts;
	g_invDraws = g_invVerts = 0;
	if (g_invNew || !(g_invPresents & 255)) {
		g_invNew = false;
		InvDump();
	}
}

void InvDesc(const char* p_what, const D3DSURFACE_DESC& d, DWORD p_levels)
{
	bool pow2 = !(d.Width & (d.Width - 1)) && !(d.Height & (d.Height - 1));
	Inv("%s fmt=%u usage=%lx pool=%u levels=%lu %ux%u%s", p_what, d.Format, d.Usage, d.Pool, p_levels, d.Width, d.Height,
		pow2 ? "" : " npot");
}

void InvPresentParams(const char* p_what, const D3DPRESENT_PARAMETERS& p)
{
	Inv("%s %ux%u fmt=%u count=%u ms=%u swap=%u windowed=%u autodepth=%u depthfmt=%u flags=%lx hz=%u interval=%lx", p_what,
		p.BackBufferWidth, p.BackBufferHeight, p.BackBufferFormat, p.BackBufferCount, p.MultiSampleType, p.SwapEffect,
		p.Windowed, p.EnableAutoDepthStencil, p.AutoDepthStencilFormat, p.Flags, p.FullScreen_RefreshRateInHz,
		p.FullScreen_PresentationInterval);
}
