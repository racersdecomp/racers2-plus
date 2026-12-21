// Null DirectSound 8 for the runtime harness (queue 24): LR2HOOK_SOUNDLOG=<file>. Nothing is played; every call that
// changes what would be heard is one line, "<frame> <op> #<buffer> ...", and play positions follow the harness clock (not
// the audio device), so both exes get the same answers. #<buffer> counts buffers in creation order; `play` names the
// sound by a hash of the samples it holds then. Floats are their bit patterns (tools/port.py prints them as numbers).
// Calls come from the main thread: the music stream's thread waits for notifications, which never arrive here.
// Included by hookmain.cpp.
#include <dsound.h>

namespace
{

HANDLE g_soundOut = INVALID_HANDLE_VALUE;
char g_soundBuf[1 << 16];
int g_soundLen = 0;
DWORD g_soundFrame = 0, g_soundBuffers = 0;
DWORD g_soundStepUs = 0; // the fixed clock's step; 0: wall time (positions are then not repeatable)

void SoundFlush()
{
	DWORD w;
	if (g_soundLen && g_soundOut != INVALID_HANDLE_VALUE)
		WriteFile(g_soundOut, g_soundBuf, g_soundLen, &w, 0);
	g_soundLen = 0;
}

void SoundLog(const char* p_fmt, ...)
{
	if (g_soundLen > (int) sizeof(g_soundBuf) - 1100)
		SoundFlush();
	va_list va;
	va_start(va, p_fmt);
	g_soundLen += wsprintfA(g_soundBuf + g_soundLen, "%lu ", g_soundFrame);
	g_soundLen += wvsprintfA(g_soundBuf + g_soundLen, p_fmt, va);
	va_end(va);
	g_soundBuf[g_soundLen++] = '\n';
}

// Called at every Present, with the number of frames presented.
void NdSoundFrame(DWORD p_frame)
{
	SoundFlush();
	g_soundFrame = p_frame;
}

LONGLONG SoundNowUs()
{
	return g_soundStepUs ? (LONGLONG) g_soundFrame * g_soundStepUs : (LONGLONG) GetTickCount() * 1000;
}

DWORD Bits(float p_v) { return *(DWORD*) &p_v; }

#define SND_UNKNOWN                                                                                                    \
	LONG m_ref;                                                                                                        \
	STDMETHOD_(ULONG, AddRef)() { return ++m_ref; }
#define SND_OK(NAME, ARGS)                                                                                             \
	STDMETHOD(NAME) ARGS { return DS_OK; }
#define SND_GET(NAME, TYPE)                                                                                            \
	STDMETHOD(NAME)(TYPE * p)                                                                                          \
	{                                                                                                                  \
		ZeroMemory(p, sizeof(*p));                                                                                     \
		return DS_OK;                                                                                                  \
	}

struct sSoundData {
	LONG ref;
	DWORD bytes;
	BYTE* bits;
};

struct NdDsBuffer;

struct NdDs3dBuffer : public IDirectSound3DBuffer {
	SND_UNKNOWN
	DWORD m_id;
	STDMETHOD(QueryInterface)(REFIID, void** pp) { *pp = 0; return E_NOINTERFACE; }
	STDMETHOD_(ULONG, Release)() { return --m_ref; } // lives in its buffer
	SND_GET(GetAllParameters, DS3DBUFFER)
	STDMETHOD(GetConeAngles)(LPDWORD, LPDWORD) { return DS_OK; }
	SND_GET(GetConeOrientation, D3DVECTOR)
	SND_OK(GetConeOutsideVolume, (LPLONG))
	SND_GET(GetMaxDistance, D3DVALUE)
	SND_GET(GetMinDistance, D3DVALUE)
	SND_OK(GetMode, (LPDWORD))
	SND_GET(GetPosition, D3DVECTOR)
	SND_GET(GetVelocity, D3DVECTOR)
	SND_OK(SetAllParameters, (LPCDS3DBUFFER, DWORD))
	SND_OK(SetConeAngles, (DWORD, DWORD, DWORD))
	SND_OK(SetConeOrientation, (D3DVALUE, D3DVALUE, D3DVALUE, DWORD))
	SND_OK(SetConeOutsideVolume, (LONG, DWORD))
	STDMETHOD(SetMaxDistance)(D3DVALUE v, DWORD) { SoundLog("maxdist #%lu %08lx", m_id, Bits(v)); return DS_OK; }
	STDMETHOD(SetMinDistance)(D3DVALUE v, DWORD) { SoundLog("mindist #%lu %08lx", m_id, Bits(v)); return DS_OK; }
	STDMETHOD(SetMode)(DWORD m, DWORD) { SoundLog("mode #%lu %lu", m_id, m); return DS_OK; }
	STDMETHOD(SetPosition)(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
	{
		SoundLog("pos #%lu %08lx %08lx %08lx", m_id, Bits(x), Bits(y), Bits(z));
		return DS_OK;
	}
	STDMETHOD(SetVelocity)(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
	{
		SoundLog("vel #%lu %08lx %08lx %08lx", m_id, Bits(x), Bits(y), Bits(z));
		return DS_OK;
	}
};

struct NdDsListener : public IDirectSound3DListener {
	SND_UNKNOWN
	STDMETHOD(QueryInterface)(REFIID, void** pp) { *pp = 0; return E_NOINTERFACE; }
	STDMETHOD_(ULONG, Release)() { return --m_ref; }
	SND_GET(GetAllParameters, DS3DLISTENER)
	SND_GET(GetDistanceFactor, D3DVALUE)
	SND_GET(GetDopplerFactor, D3DVALUE)
	STDMETHOD(GetOrientation)(D3DVECTOR*, D3DVECTOR*) { return DS_OK; }
	SND_GET(GetPosition, D3DVECTOR)
	SND_GET(GetRolloffFactor, D3DVALUE)
	SND_GET(GetVelocity, D3DVECTOR)
	SND_OK(SetAllParameters, (LPCDS3DLISTENER, DWORD))
	STDMETHOD(SetDistanceFactor)(D3DVALUE v, DWORD) { SoundLog("listener distance %08lx", Bits(v)); return DS_OK; }
	STDMETHOD(SetDopplerFactor)(D3DVALUE v, DWORD) { SoundLog("listener doppler %08lx", Bits(v)); return DS_OK; }
	STDMETHOD(SetRolloffFactor)(D3DVALUE v, DWORD) { SoundLog("listener rolloff %08lx", Bits(v)); return DS_OK; }
	STDMETHOD(SetOrientation)(D3DVALUE x, D3DVALUE y, D3DVALUE z, D3DVALUE a, D3DVALUE b, D3DVALUE c, DWORD)
	{
		SoundLog("listener orient %08lx %08lx %08lx %08lx %08lx %08lx", Bits(x), Bits(y), Bits(z), Bits(a), Bits(b),
			Bits(c));
		return DS_OK;
	}
	STDMETHOD(SetPosition)(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
	{
		SoundLog("listener pos %08lx %08lx %08lx", Bits(x), Bits(y), Bits(z));
		return DS_OK;
	}
	STDMETHOD(SetVelocity)(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
	{
		SoundLog("listener vel %08lx %08lx %08lx", Bits(x), Bits(y), Bits(z));
		return DS_OK;
	}
	STDMETHOD(CommitDeferredSettings)() { return DS_OK; }
};

struct NdDsNotify : public IDirectSoundNotify {
	SND_UNKNOWN
	STDMETHOD(QueryInterface)(REFIID, void** pp) { *pp = 0; return E_NOINTERFACE; }
	STDMETHOD_(ULONG, Release)() { return --m_ref; }
	STDMETHOD(SetNotificationPositions)(DWORD, LPCDSBPOSITIONNOTIFY) { return DS_OK; }
};

NdDsListener g_dsListener;

struct NdDsBuffer : public IDirectSoundBuffer {
	SND_UNKNOWN
	DWORD m_id, m_flags;
	sSoundData* m_data;
	WAVEFORMATEX m_fmt;
	LONG m_vol, m_pan;
	DWORD m_freq, m_pos; // m_pos: the play position at m_since
	BOOL m_playing, m_loop;
	LONGLONG m_since;
	NdDs3dBuffer m_3d;
	NdDsNotify m_notify;

	void Init(DWORD p_flags, const WAVEFORMATEX* p_fmt, sSoundData* p_data)
	{
		m_ref = 1;
		m_id = ++g_soundBuffers;
		m_flags = p_flags;
		m_data = p_data;
		ZeroMemory(&m_fmt, sizeof(m_fmt));
		if (p_fmt)
			CopyMemory(&m_fmt, p_fmt, sizeof(PCMWAVEFORMAT));
		m_vol = m_pan = 0;
		m_freq = m_fmt.nSamplesPerSec;
		m_pos = 0;
		m_playing = m_loop = FALSE;
		m_3d.m_ref = 0;
		m_3d.m_id = m_id;
		m_notify.m_ref = 0;
	}
	// Moves m_pos to now; a sound that does not loop stops at its end.
	void Advance()
	{
		LONGLONG now = SoundNowUs();
		if (m_playing && m_data->bytes) {
			DWORD align = m_fmt.nBlockAlign ? m_fmt.nBlockAlign : 1;
			LONGLONG p = m_pos + (now - m_since) * m_freq / 1000000 * align;
			if (m_loop)
				m_pos = (DWORD) (p % m_data->bytes);
			else if (p < m_data->bytes)
				m_pos = (DWORD) p;
			else {
				m_pos = 0;
				m_playing = FALSE;
			}
		}
		m_since = now;
	}
	STDMETHOD(QueryInterface)(REFIID p_iid, void** pp)
	{
		if (p_iid.Data1 == 0x279afa86) {
			m_3d.m_ref++;
			*pp = &m_3d;
		}
		else if (p_iid.Data1 == 0x279afa84) {
			g_dsListener.m_ref++;
			*pp = &g_dsListener;
		}
		else if (p_iid.Data1 == 0xb0210783) {
			m_notify.m_ref++;
			*pp = &m_notify;
		}
		else {
			*pp = 0;
			return E_NOINTERFACE;
		}
		return S_OK;
	}
	STDMETHOD_(ULONG, Release)()
	{
		ULONG ref = --m_ref;
		if (!ref) {
			SoundLog("release #%lu", m_id);
			if (!--m_data->ref) {
				HeapFree(GetProcessHeap(), 0, m_data->bits);
				HeapFree(GetProcessHeap(), 0, m_data);
			}
			HeapFree(GetProcessHeap(), 0, this);
		}
		return ref;
	}
	SND_GET(GetCaps, DSBCAPS)
	STDMETHOD(GetCurrentPosition)(LPDWORD p_play, LPDWORD p_write)
	{
		Advance();
		if (p_play)
			*p_play = m_pos;
		if (p_write)
			*p_write = m_pos;
		return DS_OK;
	}
	STDMETHOD(GetFormat)(LPWAVEFORMATEX p, DWORD p_size, LPDWORD p_written)
	{
		if (p)
			CopyMemory(p, &m_fmt, p_size < sizeof(m_fmt) ? p_size : sizeof(m_fmt));
		if (p_written)
			*p_written = sizeof(m_fmt);
		return DS_OK;
	}
	STDMETHOD(GetVolume)(LPLONG p) { *p = m_vol; return DS_OK; }
	STDMETHOD(GetPan)(LPLONG p) { *p = m_pan; return DS_OK; }
	STDMETHOD(GetFrequency)(LPDWORD p) { *p = m_freq; return DS_OK; }
	STDMETHOD(GetStatus)(LPDWORD p)
	{
		Advance();
		*p = m_playing ? DSBSTATUS_PLAYING | (m_loop ? DSBSTATUS_LOOPING : 0) : 0;
		return DS_OK;
	}
	STDMETHOD(Initialize)(LPDIRECTSOUND, LPCDSBUFFERDESC) { return DS_OK; }
	STDMETHOD(Lock)(DWORD p_at, DWORD p_bytes, LPVOID* p1, LPDWORD n1, LPVOID* p2, LPDWORD n2, DWORD p_flags)
	{
		DWORD size = m_data->bytes;
		if (p_flags & DSBLOCK_ENTIREBUFFER)
			p_bytes = size;
		if (!size || p_at >= size || p_bytes > size)
			return DSERR_INVALIDPARAM;
		DWORD first = p_bytes < size - p_at ? p_bytes : size - p_at;
		*p1 = m_data->bits + p_at;
		*n1 = first;
		if (p2)
			*p2 = p_bytes > first ? m_data->bits : 0;
		if (n2)
			*n2 = p_bytes - first;
		return DS_OK;
	}
	STDMETHOD(Play)(DWORD, DWORD, DWORD p_flags)
	{
		Advance();
		DWORD h = 2166136261u;
		for (DWORD i = 0; i < m_data->bytes; i++)
			h = (h ^ m_data->bits[i]) * 16777619u;
		m_loop = (p_flags & DSBPLAY_LOOPING) != 0;
		m_playing = TRUE;
		SoundLog("play #%lu data %08lx bytes %lu %lu Hz x%u %u bit loop %d at %lu vol %ld pan %ld freq %lu", m_id, h,
			m_data->bytes, m_fmt.nSamplesPerSec, m_fmt.nChannels, m_fmt.wBitsPerSample, m_loop, m_pos, m_vol, m_pan,
			m_freq);
		return DS_OK;
	}
	STDMETHOD(SetCurrentPosition)(DWORD p)
	{
		Advance();
		m_pos = p;
		SoundLog("seek #%lu %lu", m_id, p);
		return DS_OK;
	}
	STDMETHOD(SetFormat)(LPCWAVEFORMATEX p)
	{
		CopyMemory(&m_fmt, p, sizeof(PCMWAVEFORMAT));
		SoundLog("format #%lu %lu Hz x%u %u bit", m_id, p->nSamplesPerSec, p->nChannels, p->wBitsPerSample);
		return DS_OK;
	}
	STDMETHOD(SetVolume)(LONG v) { m_vol = v; SoundLog("vol #%lu %ld", m_id, v); return DS_OK; }
	STDMETHOD(SetPan)(LONG v) { m_pan = v; SoundLog("pan #%lu %ld", m_id, v); return DS_OK; }
	STDMETHOD(SetFrequency)(DWORD f)
	{
		Advance();
		m_freq = f ? f : m_fmt.nSamplesPerSec;
		SoundLog("freq #%lu %lu", m_id, f);
		return DS_OK;
	}
	STDMETHOD(Stop)()
	{
		Advance();
		SoundLog("stop #%lu%s", m_id, m_playing ? "" : " (not playing)");
		m_playing = FALSE;
		return DS_OK;
	}
	STDMETHOD(Unlock)(LPVOID, DWORD, LPVOID, DWORD) { return DS_OK; }
	STDMETHOD(Restore)() { return DS_OK; }
};

// The buffer is heap memory with its vtables set by copying a prototype: the tap DLL has no operator new.
NdDsBuffer g_dsProto;

NdDsBuffer* NewDsBuffer(DWORD p_flags, const WAVEFORMATEX* p_fmt, sSoundData* p_data)
{
	NdDsBuffer* b = (NdDsBuffer*) HeapAlloc(GetProcessHeap(), 0, sizeof(NdDsBuffer));
	CopyMemory((void*) b, (const void*) &g_dsProto, sizeof(NdDsBuffer));
	b->Init(p_flags, p_fmt, p_data);
	return b;
}

struct NdDs : public IDirectSound8 {
	SND_UNKNOWN
	STDMETHOD(QueryInterface)(REFIID, void** pp) { *pp = 0; return E_NOINTERFACE; }
	STDMETHOD_(ULONG, Release)() { return --m_ref; }
	STDMETHOD(CreateSoundBuffer)(LPCDSBUFFERDESC p_desc, LPDIRECTSOUNDBUFFER* pp, LPUNKNOWN)
	{
		sSoundData* d = (sSoundData*) HeapAlloc(GetProcessHeap(), 0, sizeof(sSoundData));
		d->ref = 1;
		d->bytes = p_desc->dwBufferBytes;
		d->bits = (BYTE*) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, d->bytes ? d->bytes : 1);
		NdDsBuffer* b = NewDsBuffer(p_desc->dwFlags, p_desc->lpwfxFormat, d);
		SoundLog("create #%lu bytes %lu flags %lx %lu Hz", b->m_id, d->bytes, p_desc->dwFlags, b->m_fmt.nSamplesPerSec);
		*pp = b;
		return DS_OK;
	}
	SND_GET(GetCaps, DSCAPS)
	STDMETHOD(DuplicateSoundBuffer)(LPDIRECTSOUNDBUFFER p_of, LPDIRECTSOUNDBUFFER* pp)
	{
		NdDsBuffer* of = (NdDsBuffer*) p_of;
		of->m_data->ref++;
		NdDsBuffer* b = NewDsBuffer(of->m_flags, &of->m_fmt, of->m_data);
		b->m_vol = of->m_vol;
		b->m_pan = of->m_pan;
		b->m_freq = of->m_freq;
		SoundLog("duplicate #%lu of #%lu", b->m_id, of->m_id);
		*pp = b;
		return DS_OK;
	}
	SND_OK(SetCooperativeLevel, (HWND, DWORD))
	SND_OK(Compact, ())
	SND_OK(GetSpeakerConfig, (LPDWORD))
	SND_OK(SetSpeakerConfig, (DWORD))
	SND_OK(Initialize, (LPCGUID))
	SND_OK(VerifyCertification, (LPDWORD))
};

NdDs g_ds;

HRESULT WINAPI NdDirectSoundCreate8(LPCGUID, IDirectSound8** pp, LPUNKNOWN)
{
	g_ds.m_ref++;
	*pp = &g_ds;
	SoundLog("device");
	return DS_OK;
}

} // namespace
