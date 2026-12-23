// The mixer behind platform/Sound.h.
//
// Measured from DirectSound (Windows 11, stereo speakers, 3D algorithm DS3DALG_NO_VIRTUALIZATION), port/sound_probe.cpp:
// - volume and pan are hundredths of a decibel; pan turns only the other side down. DirectSound itself is within 0.1 dB
//   of that. -10000 is silence.
// - 3D: a source ahead is 7.8 dB down on both sides. Distance: min/distance, the distance kept between the minimum and
//   the maximum distance.
// - direction: only the horizontal angle in the listener's frame counts (left-handed: right = top x front), front and
//   back alike; the gains by angle are the table below. Sources closer than 2.5 m horizontally are panned less.
// - doppler: the frequency times c / (c + v), c = 360, v = the speed at which source and listener part (along the line
//   between them) times the doppler factor, kept within c / 2.
// - a sum beyond full scale is the system's to limit; resampling keeps the high frequencies (MakeSinc).
// Buffers without DSBCAPS_GLOBALFOCUS are silent while the program's window does not have the focus (documented).
//
// Not the game's heap: SDL_malloc only, the calls come from several threads.
#include "platform/Sound.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <new>
#include <string.h>

namespace
{

const float c_pi = 3.14159265f;
const float c_soundSpeed = 360.0f;
const float c_centre = -7.8f;    // dB, a 3D source ahead
const float c_nearRadius = 2.5f; // m
enum { c_deviceRate = 48000, c_block = 480, c_notifies = 16 };

SDL_Mutex* s_lock;
SDL_AudioStream* s_stream;
#ifdef __EMSCRIPTEN__
int s_open;
#endif
int s_useDevice = 1;
float s_centre = c_centre; // PLUS: Sound3DCentre
float s_limit;             // PLUS: SoundLimit
float s_limitGain = 1;
int s_focus = 1;

struct sLocked {
	sLocked() { SDL_LockMutex(s_lock); }
	~sLocked() { SDL_UnlockMutex(s_lock); }
};

// The streamed source (StreamStart): frames are pulled in blocks and resampled to the device's rate.
struct sStream {
	int (*m_Read)(void*, float*, int); // 0: none
	void* m_User;
	int m_Rate;
	float m_Block[c_block * 2];
	int m_Count, m_Next;       // frames in the block, and the first not taken
	float m_From[2], m_To[2];  // the two frames around the position
	double m_Frac;             // the position between them; 1 or more: take another
};
sStream s_source;

struct sData {
	int m_Refs;
	DWORD m_Bytes;
	BYTE* m_Bits;
};

struct sParams3D {
	D3DVECTOR m_Pos, m_Vel;
	float m_Min, m_Max;
};

struct sListenerParams {
	D3DVECTOR m_Pos, m_Vel, m_Front, m_Top;
	float m_Doppler;
};

sListenerParams s_listener, s_listenerNext;

void ResetListener()
{
	memset(&s_listener, 0, sizeof(s_listener));
	s_listener.m_Front.z = 1;
	s_listener.m_Top.y = 1;
	s_listener.m_Doppler = 1;
	s_listenerNext = s_listener;
}

float Dot(const D3DVECTOR& a, const D3DVECTOR& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

D3DVECTOR Minus(const D3DVECTOR& a, const D3DVECTOR& b)
{
	D3DVECTOR r;
	r.x = a.x - b.x;
	r.y = a.y - b.y;
	r.z = a.z - b.z;
	return r;
}

D3DVECTOR Unit(D3DVECTOR v)
{
	float length = sqrtf(Dot(v, v));
	if (length > 0) {
		v.x /= length;
		v.y /= length;
		v.z /= length;
	}
	return v;
}

D3DVECTOR Vec(float x, float y, float z)
{
	D3DVECTOR v;
	v.x = x;
	v.y = y;
	v.z = z;
	return v;
}

// Resampling: a windowed sinc (Kaiser, 16 samples around the position) at 1024 positions between two samples. DirectSound's
// is flat as far as measured (22050 Hz data, 8 kHz); linear interpolation was 3.5 dB down there.
enum { c_taps = 16, c_phases = 1024 };
float s_sinc[c_phases + 1][c_taps];

// The Bessel function I0, for the window.
double Bessel(double p_x)
{
	double sum = 1, term = 1;
	for (int k = 1; k < 32; k++) {
		term *= p_x * p_x / (4.0 * k * k);
		sum += term;
	}
	return sum;
}

void MakeSinc()
{
	const double beta = 7;
	for (int phase = 0; phase <= c_phases; phase++) {
		double total = 0, h[c_taps];
		for (int k = 0; k < c_taps; k++) {
			double x = k - (c_taps / 2 - 1) - phase / (double) c_phases;
			double edge = x / (c_taps / 2);
			double sinc = x ? sin(c_pi * x) / (c_pi * x) : 1;
			h[k] = sinc * Bessel(beta * sqrt(edge * edge < 1 ? 1 - edge * edge : 0));
			total += h[k];
		}
		for (int k = 0; k < c_taps; k++) {
			s_sinc[phase][k] = (float) (h[k] / total);
		}
	}
}

// Millibels to amplitude.
float Amplitude(LONG p_mb) { return p_mb <= -10000 ? 0.0f : powf(10.0f, p_mb / 2000.0f); }

// The far ear against a source ahead, by the angle from ahead (0) to the side (90 degrees).
float FarGain(float p_angle)
{
	static const float c_table[][2] = {{0, 1}, {5, .9771f}, {10, .9549f}, {15, .9332f}, {20, .9014f}, {25, .8810f},
		{30, .8509f}, {35, .8222f}, {40, .7941f}, {45, .7673f}, {50, .7326f}, {55, .6916f}, {60, .6455f},
		{65, .6026f}, {70, .5494f}, {75, .4840f}, {80, .4025f}, {82, .3630f}, {85, .2884f}, {87, .2264f},
		{88, .1839f}, {89, .1317f}, {90, 0}};
	int i = 1;
	while (c_table[i][0] < p_angle) {
		i++;
	}
	float t = (p_angle - c_table[i - 1][0]) / (c_table[i][0] - c_table[i - 1][0]);
	return c_table[i - 1][1] + t * (c_table[i][1] - c_table[i - 1][1]);
}

struct Buffer;
Buffer* s_buffers;

struct Buffer3D : public IDirectSound3DBuffer {
	Buffer* m_Owner;
	sParams3D m_Now, m_Next;

	STDMETHOD(QueryInterface)(REFIID, void** p_out)
	{
		*p_out = 0;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();
	STDMETHOD(GetAllParameters)(LPDS3DBUFFER) { return E_NOTIMPL; }
	STDMETHOD(GetConeAngles)(LPDWORD, LPDWORD) { return E_NOTIMPL; }
	STDMETHOD(GetConeOrientation)(D3DVECTOR*) { return E_NOTIMPL; }
	STDMETHOD(GetConeOutsideVolume)(LPLONG) { return E_NOTIMPL; }
	STDMETHOD(GetMaxDistance)(D3DVALUE* p_out)
	{
		*p_out = m_Next.m_Max;
		return DS_OK;
	}
	STDMETHOD(GetMinDistance)(D3DVALUE* p_out)
	{
		*p_out = m_Next.m_Min;
		return DS_OK;
	}
	STDMETHOD(GetMode)(LPDWORD) { return E_NOTIMPL; }
	STDMETHOD(GetPosition)(D3DVECTOR* p_out)
	{
		*p_out = m_Next.m_Pos;
		return DS_OK;
	}
	STDMETHOD(GetVelocity)(D3DVECTOR* p_out)
	{
		*p_out = m_Next.m_Vel;
		return DS_OK;
	}
	STDMETHOD(SetAllParameters)(LPCDS3DBUFFER, DWORD) { return E_NOTIMPL; }
	STDMETHOD(SetConeAngles)(DWORD, DWORD, DWORD) { return E_NOTIMPL; }
	STDMETHOD(SetConeOrientation)(D3DVALUE, D3DVALUE, D3DVALUE, DWORD) { return E_NOTIMPL; }
	STDMETHOD(SetConeOutsideVolume)(LONG, DWORD) { return E_NOTIMPL; }
	STDMETHOD(SetMaxDistance)(D3DVALUE p_value, DWORD p_apply)
	{
		sLocked locked;
		m_Next.m_Max = p_value;
		if (p_apply != DS3D_DEFERRED) {
			m_Now.m_Max = p_value;
		}
		return DS_OK;
	}
	STDMETHOD(SetMinDistance)(D3DVALUE p_value, DWORD p_apply)
	{
		sLocked locked;
		m_Next.m_Min = p_value;
		if (p_apply != DS3D_DEFERRED) {
			m_Now.m_Min = p_value;
		}
		return DS_OK;
	}
	STDMETHOD(SetMode)(DWORD, DWORD) { return E_NOTIMPL; }
	STDMETHOD(SetPosition)(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD p_apply)
	{
		sLocked locked;
		m_Next.m_Pos = Vec(x, y, z);
		if (p_apply != DS3D_DEFERRED) {
			m_Now.m_Pos = m_Next.m_Pos;
		}
		return DS_OK;
	}
	STDMETHOD(SetVelocity)(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD p_apply)
	{
		sLocked locked;
		m_Next.m_Vel = Vec(x, y, z);
		if (p_apply != DS3D_DEFERRED) {
			m_Now.m_Vel = m_Next.m_Vel;
		}
		return DS_OK;
	}
};

void CommitAll();

struct Listener : public IDirectSound3DListener {
	STDMETHOD(QueryInterface)(REFIID, void** p_out)
	{
		*p_out = 0;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)() { return 1; } // there is one, for ever
	STDMETHOD_(ULONG, Release)() { return 1; }
	STDMETHOD(GetAllParameters)(LPDS3DLISTENER) { return E_NOTIMPL; }
	STDMETHOD(GetDistanceFactor)(D3DVALUE*) { return E_NOTIMPL; }
	STDMETHOD(GetDopplerFactor)(D3DVALUE* p_out)
	{
		*p_out = s_listenerNext.m_Doppler;
		return DS_OK;
	}
	STDMETHOD(GetOrientation)(D3DVECTOR* p_front, D3DVECTOR* p_top)
	{
		*p_front = s_listenerNext.m_Front;
		*p_top = s_listenerNext.m_Top;
		return DS_OK;
	}
	STDMETHOD(GetPosition)(D3DVECTOR* p_out)
	{
		*p_out = s_listenerNext.m_Pos;
		return DS_OK;
	}
	STDMETHOD(GetRolloffFactor)(D3DVALUE*) { return E_NOTIMPL; }
	STDMETHOD(GetVelocity)(D3DVECTOR* p_out)
	{
		*p_out = s_listenerNext.m_Vel;
		return DS_OK;
	}
	STDMETHOD(SetAllParameters)(LPCDS3DLISTENER, DWORD) { return E_NOTIMPL; }
	STDMETHOD(SetDistanceFactor)(D3DVALUE, DWORD) { return E_NOTIMPL; }
	STDMETHOD(SetDopplerFactor)(D3DVALUE p_value, DWORD p_apply)
	{
		sLocked locked;
		s_listenerNext.m_Doppler = p_value;
		if (p_apply != DS3D_DEFERRED) {
			s_listener.m_Doppler = p_value;
		}
		return DS_OK;
	}
	STDMETHOD(SetRolloffFactor)(D3DVALUE, DWORD) { return E_NOTIMPL; }
	STDMETHOD(SetOrientation)
	(D3DVALUE x, D3DVALUE y, D3DVALUE z, D3DVALUE a, D3DVALUE b, D3DVALUE c, DWORD p_apply)
	{
		sLocked locked;
		s_listenerNext.m_Front = Vec(x, y, z);
		s_listenerNext.m_Top = Vec(a, b, c);
		if (p_apply != DS3D_DEFERRED) {
			s_listener.m_Front = s_listenerNext.m_Front;
			s_listener.m_Top = s_listenerNext.m_Top;
		}
		return DS_OK;
	}
	STDMETHOD(SetPosition)(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD p_apply)
	{
		sLocked locked;
		s_listenerNext.m_Pos = Vec(x, y, z);
		if (p_apply != DS3D_DEFERRED) {
			s_listener.m_Pos = s_listenerNext.m_Pos;
		}
		return DS_OK;
	}
	STDMETHOD(SetVelocity)(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD p_apply)
	{
		sLocked locked;
		s_listenerNext.m_Vel = Vec(x, y, z);
		if (p_apply != DS3D_DEFERRED) {
			s_listener.m_Vel = s_listenerNext.m_Vel;
		}
		return DS_OK;
	}
	STDMETHOD(CommitDeferredSettings)()
	{
		sLocked locked;
		CommitAll();
		return DS_OK;
	}
};

struct Notify : public IDirectSoundNotify {
	Buffer* m_Owner;
	STDMETHOD(QueryInterface)(REFIID, void** p_out)
	{
		*p_out = 0;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();
	STDMETHOD(SetNotificationPositions)(DWORD p_count, LPCDSBPOSITIONNOTIFY p_positions);
};

Listener* s_listenerObject;

struct Buffer : public IDirectSoundBuffer {
	int m_Refs;
	Buffer* m_Link;
	DWORD m_Flags;
	sData* m_Data; // 0: the primary buffer
	int m_Rate, m_Channels, m_Bits;
	LONG m_Volume, m_Pan;
	DWORD m_Frequency;
	double m_At; // the play position in frames
	int m_Playing, m_Loop, m_Fresh;
	float m_Left, m_Right; // the gains the last block ended with
	DSBPOSITIONNOTIFY m_Notifies[c_notifies];
	int m_NotifyCount;
	Buffer3D m_3D;
	Notify m_Notify;

	int Frame() const { return m_Channels * m_Bits / 8; }
	DWORD Frames() const { return m_Data ? m_Data->m_Bytes / Frame() : 0; }

	STDMETHOD(QueryInterface)(REFIID p_iid, void** p_out)
	{
		sLocked locked;
		*p_out = 0;
		if (m_Data && (m_Flags & DSBCAPS_CTRL3D) && IsEqualGUID(p_iid, IID_IDirectSound3DBuffer)) {
			*p_out = &m_3D;
		}
		else if (!m_Data && (m_Flags & DSBCAPS_CTRL3D) && IsEqualGUID(p_iid, IID_IDirectSound3DListener)) {
			*p_out = s_listenerObject;
			return S_OK;
		}
		else if (m_Data && (m_Flags & DSBCAPS_CTRLPOSITIONNOTIFY) && IsEqualGUID(p_iid, IID_IDirectSoundNotify)) {
			*p_out = &m_Notify;
		}
		else {
			return E_NOINTERFACE;
		}
		m_Refs++;
		return S_OK;
	}
	STDMETHOD_(ULONG, AddRef)()
	{
		sLocked locked;
		return ++m_Refs;
	}
	STDMETHOD_(ULONG, Release)()
	{
		sLocked locked;
		int refs = --m_Refs;
		if (!refs) {
			Buffer** link = &s_buffers;
			while (*link && *link != this) {
				link = &(*link)->m_Link;
			}
			if (*link) {
				*link = m_Link;
			}
			if (m_Data && !--m_Data->m_Refs) {
				SDL_free(m_Data->m_Bits);
				SDL_free(m_Data);
			}
			SDL_free(this);
		}
		return refs;
	}
	STDMETHOD(GetCaps)(LPDSBCAPS) { return E_NOTIMPL; }
	// Where the mixer is: the device is behind by what is queued, and the write position is 15 ms on, as DirectSound's.
	STDMETHOD(GetCurrentPosition)(LPDWORD p_play, LPDWORD p_write)
	{
		sLocked locked;
		if (!m_Data) {
			return DSERR_INVALIDCALL;
		}
		DWORD play = (DWORD) m_At * Frame();
		if (p_play) {
			*p_play = play;
		}
		if (p_write) {
			*p_write = m_Playing && m_Data->m_Bytes ? (play + m_Rate * 15 / 1000 * Frame()) % m_Data->m_Bytes : play;
		}
		return DS_OK;
	}
	STDMETHOD(GetFormat)(LPWAVEFORMATEX p_out, DWORD p_size, LPDWORD p_written)
	{
		WAVEFORMATEX format;
		memset(&format, 0, sizeof(format));
		format.wFormatTag = WAVE_FORMAT_PCM;
		format.nChannels = (WORD) m_Channels;
		format.nSamplesPerSec = m_Rate;
		format.wBitsPerSample = (WORD) m_Bits;
		format.nBlockAlign = (WORD) Frame();
		format.nAvgBytesPerSec = m_Rate * Frame();
		if (p_out) {
			memcpy(p_out, &format, p_size < sizeof(format) ? p_size : sizeof(format));
		}
		if (p_written) {
			*p_written = sizeof(format);
		}
		return DS_OK;
	}
	STDMETHOD(GetVolume)(LPLONG p_out)
	{
		*p_out = m_Volume;
		return DS_OK;
	}
	STDMETHOD(GetPan)(LPLONG p_out)
	{
		*p_out = m_Pan;
		return DS_OK;
	}
	STDMETHOD(GetFrequency)(LPDWORD p_out)
	{
		*p_out = m_Frequency;
		return DS_OK;
	}
	STDMETHOD(GetStatus)(LPDWORD p_out)
	{
		sLocked locked;
		*p_out = m_Playing ? DSBSTATUS_PLAYING | (m_Loop ? DSBSTATUS_LOOPING : 0) : 0;
		return DS_OK;
	}
	STDMETHOD(Initialize)(LPDIRECTSOUND, LPCDSBUFFERDESC) { return DSERR_ALREADYINITIALIZED; }
	STDMETHOD(Lock)
	(DWORD p_at, DWORD p_bytes, LPVOID* p_1, LPDWORD p_n1, LPVOID* p_2, LPDWORD p_n2, DWORD p_flags)
	{
		DWORD size = m_Data ? m_Data->m_Bytes : 0;
		if (p_flags & DSBLOCK_ENTIREBUFFER) {
			p_bytes = size;
		}
		if (!size || p_at >= size || p_bytes > size) {
			return DSERR_INVALIDPARAM;
		}
		DWORD first = p_bytes < size - p_at ? p_bytes : size - p_at;
		*p_1 = m_Data->m_Bits + p_at;
		*p_n1 = first;
		if (p_2) {
			*p_2 = p_bytes > first ? m_Data->m_Bits : 0;
		}
		if (p_n2) {
			*p_n2 = p_bytes - first;
		}
		return DS_OK;
	}
	STDMETHOD(Play)(DWORD, DWORD, DWORD p_flags)
	{
		sLocked locked;
		m_Loop = (p_flags & DSBPLAY_LOOPING) != 0;
		if (!m_Playing) {
			m_Playing = m_Data != 0;
			m_Fresh = 1;
		}
		return DS_OK;
	}
	STDMETHOD(SetCurrentPosition)(DWORD p_at)
	{
		sLocked locked;
		if (!m_Data || p_at >= m_Data->m_Bytes) {
			return DSERR_INVALIDPARAM;
		}
		m_At = p_at / Frame();
		return DS_OK;
	}
	STDMETHOD(SetFormat)(LPCWAVEFORMATEX) { return DS_OK; } // the primary buffer's: the device has its own
	STDMETHOD(SetVolume)(LONG p_value)
	{
		sLocked locked;
		if (p_value > DSBVOLUME_MAX || p_value < DSBVOLUME_MIN) {
			return DSERR_INVALIDPARAM;
		}
		m_Volume = p_value;
		return DS_OK;
	}
	STDMETHOD(SetPan)(LONG p_value)
	{
		sLocked locked;
		if (p_value > DSBPAN_RIGHT || p_value < DSBPAN_LEFT) {
			return DSERR_INVALIDPARAM;
		}
		m_Pan = p_value;
		return DS_OK;
	}
	STDMETHOD(SetFrequency)(DWORD p_value)
	{
		sLocked locked;
		if (p_value && (p_value < DSBFREQUENCY_MIN || p_value > 200000)) {
			return DSERR_INVALIDPARAM;
		}
		m_Frequency = p_value ? p_value : m_Rate;
		return DS_OK;
	}
	STDMETHOD(Stop)()
	{
		sLocked locked;
		m_Playing = 0;
		return DS_OK;
	}
	STDMETHOD(Unlock)(LPVOID, DWORD, LPVOID, DWORD) { return DS_OK; }
	STDMETHOD(Restore)() { return DS_OK; }

	// The gains of each side and the factor on the frequency, from the settings as they are.
	void Target(float* p_left, float* p_right, float* p_ratio)
	{
		float gain = Amplitude(m_Volume);
		*p_ratio = 1;
		if (!s_focus && !(m_Flags & DSBCAPS_GLOBALFOCUS)) {
			gain = 0;
		}
		if (!(m_Flags & DSBCAPS_CTRL3D)) {
			*p_left = gain * (m_Pan > 0 ? Amplitude(-m_Pan) : 1);
			*p_right = gain * (m_Pan < 0 ? Amplitude(m_Pan) : 1);
			return;
		}

		const sParams3D& p = m_3D.m_Now;
		D3DVECTOR to = Minus(p.m_Pos, s_listener.m_Pos);
		float distance = sqrtf(Dot(to, to));
		float kept = distance < p.m_Min ? p.m_Min : distance > p.m_Max ? p.m_Max : distance;
		if (kept > 0) {
			gain *= p.m_Min / kept;
		}
		gain *= powf(10.0f, s_centre / 20);

		const D3DVECTOR& top = s_listener.m_Top;
		const D3DVECTOR& front = s_listener.m_Front;
		D3DVECTOR right = Unit(Vec(top.y * front.z - top.z * front.y, top.z * front.x - top.x * front.z,
			top.x * front.y - top.y * front.x));
		float x = Dot(to, right);
		float z = Dot(to, Unit(front));
		float angle = atan2f(fabsf(x), fabsf(z)) * 180 / c_pi;
		float w = sqrtf(x * x + z * z) / c_nearRadius;
		if (w < 1) {
			angle = angle * w + (angle > 45 ? 8.3f * sinf(c_pi * w) * (angle - 45) / 45 : 0);
		}
		angle = angle > 90 ? 90 : angle;
		float nearer = gain * powf(10.0f, angle * (2.9f / 90) / 20);
		float farther = gain * FarGain(angle);
		*p_left = x > 0 ? farther : nearer;
		*p_right = x > 0 ? nearer : farther;

		if (distance > 0) {
			float apart = Dot(Minus(p.m_Vel, s_listener.m_Vel), to) / distance * s_listener.m_Doppler;
			float most = c_soundSpeed / 2;
			apart = apart > most ? most : apart < -most ? -most : apart;
			*p_ratio = c_soundSpeed / (c_soundSpeed + apart);
		}
		// A position or speed that is no number (DirectSound refuses those) must not reach the play position, which
		// indexes the samples.
		if (!isfinite(*p_ratio) || !isfinite(*p_left) || !isfinite(*p_right)) {
			*p_left = *p_right = 0;
			*p_ratio = 1;
		}
	}

	float Sample(DWORD p_frame, int p_channel) const
	{
		const BYTE* at = m_Data->m_Bits + p_frame * Frame();
		return m_Bits == 16 ? ((const short*) at)[p_channel] / 32768.0f : (at[p_channel] - 128) / 128.0f;
	}

	// Both sides at the play position. A loop goes round; what does not loop is silent outside its samples.
	void Resample(DWORD p_frames, float* p_l, float* p_r) const
	{
		int at = (int) m_At;
		const float* h = s_sinc[(int) ((m_At - at) * c_phases + 0.5)];
		if (m_Bits == 16 && m_Channels == 1 && at >= c_taps / 2 - 1 && at + c_taps / 2 < (int) p_frames) {
			// Nearly every sample of the game: no end of the data near. Four sums, which a compiler does at once.
			const short* from = (const short*) m_Data->m_Bits + at - (c_taps / 2 - 1);
			float sum[4] = {0, 0, 0, 0};
			for (int k = 0; k < c_taps; k += 4) {
				for (int j = 0; j < 4; j++) {
					sum[j] += h[k + j] * (float) from[k + j];
				}
			}
			*p_l = *p_r = (sum[0] + sum[1] + sum[2] + sum[3]) / 32768.0f;
			return;
		}
		float l = 0, r = 0;
		for (int k = 0; k < c_taps; k++) {
			int i = at + k - (c_taps / 2 - 1);
			if (i < 0 || i >= (int) p_frames) {
				if (!m_Loop) {
					continue;
				}
				i %= (int) p_frames;
				i += i < 0 ? p_frames : 0;
			}
			l += h[k] * Sample(i, 0);
			if (m_Channels > 1) {
				r += h[k] * Sample(i, 1);
			}
		}
		*p_l = l;
		*p_r = m_Channels > 1 ? r : l;
	}

	// Signals the positions in [p_from, p_to) of bytes.
	void Passed(double p_from, double p_to)
	{
		for (int i = 0; i < m_NotifyCount; i++) {
			double at = m_Notifies[i].dwOffset / Frame();
			if (at >= p_from && at < p_to) {
				SetEvent(m_Notifies[i].hEventNotify);
			}
		}
	}

	void Mix(float* p_out, int p_frames, int p_rate)
	{
		DWORD frames = Frames();
		if (!frames) {
			return;
		}

		float left, right, ratio;
		Target(&left, &right, &ratio);
		if (m_Fresh) {
			m_Left = left;
			m_Right = right;
			m_Fresh = 0;
		}
		// Reach the new gains over the block: a step would click.
		float stepLeft = (left - m_Left) / p_frames;
		float stepRight = (right - m_Right) / p_frames;
		double step = (double) m_Frequency * ratio / p_rate;
		double from = m_At;
		const float c_unheard = 1e-5f; // -100 dB: only the position moves
		bool heard = left > c_unheard || right > c_unheard || m_Left > c_unheard || m_Right > c_unheard;

		for (int i = 0; i < p_frames; i++) {
			if (heard) {
				float l, r;
				Resample(frames, &l, &r);
				m_Left += stepLeft;
				m_Right += stepRight;
				p_out[i * 2] += l * m_Left;
				p_out[i * 2 + 1] += r * m_Right;
			}

			m_At += step;
			if (m_At >= frames) {
				Passed(from, frames);
				if (!m_Loop) {
					m_Playing = 0;
					m_At = 0;
					return;
				}
				m_At = fmod(m_At, frames);
				from = 0;
			}
		}

		Passed(from, m_At);
		m_Left = left;
		m_Right = right;
	}
};

ULONG Buffer3D::AddRef() { return m_Owner->AddRef(); }
ULONG Buffer3D::Release() { return m_Owner->Release(); }
ULONG Notify::AddRef() { return m_Owner->AddRef(); }
ULONG Notify::Release() { return m_Owner->Release(); }

HRESULT Notify::SetNotificationPositions(DWORD p_count, LPCDSBPOSITIONNOTIFY p_positions)
{
	sLocked locked;
	if (p_count > c_notifies) {
		return DSERR_INVALIDPARAM;
	}
	memcpy(m_Owner->m_Notifies, p_positions, p_count * sizeof(*p_positions));
	m_Owner->m_NotifyCount = p_count;
	return DS_OK;
}

void CommitAll()
{
	s_listener = s_listenerNext;
	for (Buffer* b = s_buffers; b; b = b->m_Link) {
		b->m_3D.m_Now = b->m_3D.m_Next;
	}
}

Buffer* NewBuffer(DWORD p_flags, sData* p_data)
{
	Buffer* b = new (SDL_malloc(sizeof(Buffer))) Buffer;
	b->m_Refs = 1;
	b->m_Flags = p_flags;
	b->m_Data = p_data;
	b->m_Rate = 22050;
	b->m_Channels = 1;
	b->m_Bits = 16;
	b->m_Volume = b->m_Pan = 0;
	b->m_Frequency = b->m_Rate;
	b->m_At = 0;
	b->m_Playing = b->m_Loop = b->m_Fresh = 0;
	b->m_Left = b->m_Right = 0;
	b->m_NotifyCount = 0;
	b->m_3D.m_Owner = b;
	memset(&b->m_3D.m_Now, 0, sizeof(sParams3D));
	b->m_3D.m_Now.m_Min = DS3D_DEFAULTMINDISTANCE;
	b->m_3D.m_Now.m_Max = DS3D_DEFAULTMAXDISTANCE;
	b->m_3D.m_Next = b->m_3D.m_Now;
	b->m_Notify.m_Owner = b;
	b->m_Link = s_buffers;
	s_buffers = b;
	return b;
}

struct Device : public IDirectSound8 {
	int m_Refs;

	STDMETHOD(QueryInterface)(REFIID, void** p_out)
	{
		*p_out = 0;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)() { return ++m_Refs; }
	STDMETHOD_(ULONG, Release)();
	STDMETHOD(CreateSoundBuffer)(LPCDSBUFFERDESC p_desc, LPDIRECTSOUNDBUFFER* p_out, LPUNKNOWN)
	{
		sLocked locked;
		*p_out = 0;
		if (p_desc->dwFlags & DSBCAPS_PRIMARYBUFFER) {
			*p_out = NewBuffer(p_desc->dwFlags, 0);
			return DS_OK;
		}

		const WAVEFORMATEX* format = p_desc->lpwfxFormat;
		if (!format || format->wFormatTag != WAVE_FORMAT_PCM || format->nChannels < 1 || format->nChannels > 2 ||
			(format->wBitsPerSample != 8 && format->wBitsPerSample != 16) || !p_desc->dwBufferBytes ||
			((p_desc->dwFlags & DSBCAPS_CTRL3D) && format->nChannels != 1)) {
			return DSERR_INVALIDPARAM;
		}

		sData* data = (sData*) SDL_malloc(sizeof(sData));
		BYTE* bits = (BYTE*) SDL_malloc(p_desc->dwBufferBytes);
		if (!data || !bits) {
			SDL_free(data);
			SDL_free(bits);
			return DSERR_OUTOFMEMORY;
		}
		data->m_Refs = 1;
		data->m_Bytes = p_desc->dwBufferBytes;
		data->m_Bits = bits;
		memset(data->m_Bits, format->wBitsPerSample == 8 ? 128 : 0, data->m_Bytes);
		Buffer* b = NewBuffer(p_desc->dwFlags, data);
		b->m_Rate = format->nSamplesPerSec;
		b->m_Channels = format->nChannels;
		b->m_Bits = format->wBitsPerSample;
		b->m_Frequency = b->m_Rate;
		*p_out = b;
		return DS_OK;
	}
	STDMETHOD(GetCaps)(LPDSCAPS) { return E_NOTIMPL; }
	STDMETHOD(DuplicateSoundBuffer)(LPDIRECTSOUNDBUFFER p_of, LPDIRECTSOUNDBUFFER* p_out)
	{
		sLocked locked;
		Buffer* of = (Buffer*) p_of;
		*p_out = 0;
		if (!of->m_Data) {
			return DSERR_INVALIDCALL;
		}
		of->m_Data->m_Refs++;
		Buffer* b = NewBuffer(of->m_Flags, of->m_Data);
		b->m_Rate = of->m_Rate;
		b->m_Channels = of->m_Channels;
		b->m_Bits = of->m_Bits;
		b->m_Volume = of->m_Volume;
		b->m_Pan = of->m_Pan;
		b->m_Frequency = of->m_Frequency;
		*p_out = b;
		return DS_OK;
	}
	STDMETHOD(SetCooperativeLevel)(HWND, DWORD) { return DS_OK; }
	STDMETHOD(Compact)() { return DS_OK; }
	STDMETHOD(GetSpeakerConfig)(LPDWORD) { return E_NOTIMPL; }
	STDMETHOD(SetSpeakerConfig)(DWORD) { return E_NOTIMPL; }
	STDMETHOD(Initialize)(LPCGUID) { return DSERR_ALREADYINITIALIZED; }
	STDMETHOD(VerifyCertification)(LPDWORD) { return E_NOTIMPL; }
};

Device* s_device;

#ifdef __EMSCRIPTEN__
} // namespace
extern "C" int WebSoundStart(); // port/web/web_sound.cpp
extern "C" void WebSoundStop();
namespace
{

void CloseOutput()
{
	if (s_open && !s_device && !s_source.m_Read) {
		WebSoundStop();
		s_open = 0;
	}
}

int OpenOutput()
{
	if (!s_open && s_useDevice) {
		s_open = WebSoundStart();
	}
	return s_open || !s_useDevice;
}
#else
void CloseOutput()
{
	if (s_stream && !s_device && !s_source.m_Read) {
		SDL_DestroyAudioStream(s_stream); // waits for the callback
		s_stream = NULL;
		SDL_QuitSubSystem(SDL_INIT_AUDIO); // SDL counts to 255
	}
}
#endif

// The last release takes the buffers with it, as DirectSound's does, and closes the audio device.
ULONG Device::Release()
{
	int refs = --m_Refs;
	if (!refs) {
		s_device = 0;
		CloseOutput();
		sLocked locked;
		while (s_buffers) {
			s_buffers->m_Refs = 1;
			s_buffers->Release();
		}
		SDL_free(this);
	}
	return refs;
}

bool SDLCALL FocusWatch(void*, SDL_Event* p_event)
{
	if (!s_useDevice) {
		return true; // a replay hears itself whatever window is in front
	}
	if (p_event->type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
		s_focus = 1;
	}
	else if (p_event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
		s_focus = 0;
	}
	return true;
}

#ifndef __EMSCRIPTEN__
void SDLCALL Feed(void*, SDL_AudioStream* p_stream, int p_more, int)
{
	float block[c_block * 2];
	while (p_more > 0) {
		int frames = p_more / (int) (2 * sizeof(float));
		frames = frames < 1 ? 1 : frames > c_block ? c_block : frames;
		Platform::SoundRender(block, frames, c_deviceRate);
		SDL_PutAudioStreamData(p_stream, block, frames * 2 * sizeof(float));
		p_more -= frames * 2 * (int) sizeof(float);
	}
}
#endif

void Setup()
{
	if (!s_lock) {
		s_lock = SDL_CreateMutex();
		MakeSinc();
		s_listenerObject = new (SDL_malloc(sizeof(Listener))) Listener;
		SDL_AddEventWatch(FocusWatch, NULL);
		ResetListener();
	}
}

#ifndef __EMSCRIPTEN__
// The audio device, shared by the game's sound and the streamed source. 0 if there is none to be had.
int OpenOutput()
{
	if (s_stream || !s_useDevice) {
		return 1;
	}
	SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, c_deviceRate};
	if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
		return 0;
	}
	s_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, Feed, NULL);
	if (!s_stream) {
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		return 0;
	}
	SDL_ResumeAudioStreamDevice(s_stream);
	return 1;
}
#endif

// PLUS: a peak limiter over a block of at most c_block frames: down within 1 ms, back up over about a fifth of a second.
void Limit(float* p_out, int p_frames, int p_rate)
{
	float peak = 0;
	for (int i = 0; i < p_frames * 2; i++) {
		peak = fabsf(p_out[i]) > peak ? fabsf(p_out[i]) : peak;
	}
	float most = peak > s_limit ? s_limit / peak : 1.0f;
	float target = s_limitGain + (1 - s_limitGain) * (1 - expf(-5.0f * p_frames / p_rate));
	int ramp = p_frames;
	if (target > most) {
		target = most;
		if (target < s_limitGain) {
			ramp = SDL_min(p_rate / 1000, p_frames);
		}
	}
	float step = (target - s_limitGain) / ramp;
	for (int i = 0; i < p_frames; i++) {
		s_limitGain = i < ramp ? s_limitGain + step : target;
		p_out[i * 2] *= s_limitGain;
		p_out[i * 2 + 1] *= s_limitGain;
	}
	s_limitGain = target;
}

void MixStream(float* p_out, int p_frames, int p_rate)
{
	sStream& s = s_source;
	double step = (double) s.m_Rate / p_rate;
	for (int i = 0; i < p_frames; i++) {
		while (s.m_Frac >= 1) {
			if (s.m_Next == s.m_Count) {
				s.m_Count = s.m_Read(s.m_User, s.m_Block, c_block);
				s.m_Next = 0;
				if (s.m_Count <= 0) {
					s.m_Count = 0;
					return; // nothing left: silence
				}
			}
			s.m_From[0] = s.m_To[0];
			s.m_From[1] = s.m_To[1];
			s.m_To[0] = s.m_Block[s.m_Next * 2];
			s.m_To[1] = s.m_Block[s.m_Next * 2 + 1];
			s.m_Next++;
			s.m_Frac -= 1;
		}
		float t = (float) s.m_Frac;
		p_out[i * 2] += s.m_From[0] + t * (s.m_To[0] - s.m_From[0]);
		p_out[i * 2 + 1] += s.m_From[1] + t * (s.m_To[1] - s.m_From[1]);
		s.m_Frac += step;
	}
}

} // namespace

namespace Platform
{

int StreamStart(int p_rate, int (*p_read)(void*, float*, int), void* p_user)
{
	Setup();
	if (p_rate <= 0 || !OpenOutput()) {
		return 0;
	}
	sLocked locked;
	memset(&s_source, 0, sizeof(s_source));
	s_source.m_User = p_user;
	s_source.m_Rate = p_rate;
	s_source.m_Frac = 2; // take the first two frames
	s_source.m_Read = p_read;
	return 1;
}

void StreamStop(void* p_user)
{
	if (!s_lock) {
		return;
	}
	{
		sLocked locked;
		if (!s_source.m_Read || s_source.m_User != p_user) {
			return;
		}
		s_source.m_Read = NULL;
	}
	CloseOutput(); // not under the lock: it waits for the mixer's thread
}

void Sound3DCentre(float p_db)
{
	s_centre = p_db;
}

void SoundUseDevice(int p_use)
{
	s_useDevice = p_use;
}

HRESULT SoundCreate(IDirectSound8** p_out)
{
	*p_out = 0;
	if (s_device) {
		s_device->m_Refs++;
		*p_out = s_device;
		return DS_OK;
	}

	Setup();
	{
		sLocked locked;
		ResetListener();
	}
	if (!OpenOutput()) {
		return DSERR_NODRIVER;
	}

	s_device = new (SDL_malloc(sizeof(Device))) Device;
	s_device->m_Refs = 1;
	*p_out = s_device;
	return DS_OK;
}

static unsigned int Hash(unsigned int p_hash, const void* p_data, size_t p_bytes)
{
	for (size_t i = 0; i < p_bytes; i++) {
		p_hash = (p_hash ^ ((const unsigned char*) p_data)[i]) * 16777619u;
	}
	return p_hash;
}

unsigned int SoundStateHash()
{
	unsigned int hash = 2166136261u;
	if (!s_lock) {
		return hash;
	}

	sLocked locked;
	hash = Hash(hash, &s_listener, sizeof(s_listener));
	for (Buffer* b = s_buffers; b; b = b->m_Link) {
		if (b->m_NotifyCount || !b->m_Data) {
			continue;
		}
		const int controls[] = {b->m_Playing, b->m_Loop, (int) b->m_Volume, (int) b->m_Pan, (int) b->m_Frequency,
			(int) b->m_Data->m_Bytes};
		hash = Hash(hash, controls, sizeof(controls));
		hash = Hash(hash, &b->m_3D.m_Now, sizeof(b->m_3D.m_Now));
	}
	return hash;
}

void SoundLimit(float p_peak)
{
	s_limit = p_peak;
}

int SoundPlaying()
{
	if (!s_lock) {
		return 0;
	}
	sLocked locked;
	int count = 0;
	for (Buffer* b = s_buffers; b; b = b->m_Link) {
		count += b->m_Playing && !b->m_NotifyCount;
	}
	return count;
}

void SoundRender(float* p_out, int p_frames, int p_rate)
{
	memset(p_out, 0, p_frames * 2 * sizeof(float));
	if (!s_lock) {
		return;
	}

	sLocked locked;
	for (int done = 0; done < p_frames; done += c_block) {
		int frames = p_frames - done < c_block ? p_frames - done : c_block;
		for (Buffer* b = s_buffers; b; b = b->m_Link) {
			if (b->m_Playing) {
				b->Mix(p_out + done * 2, frames, p_rate);
			}
		}
		if (s_source.m_Read) {
			MixStream(p_out + done * 2, frames, p_rate);
		}
		if (s_limit) {
			Limit(p_out + done * 2, frames, p_rate);
		}
	}
	// Not clipped: a loud sum goes to the system above full scale, and Windows' limiter holds it down there, as it does
	// DirectSound's (clipped here it came out up to 2.7 dB louder, and distorted).
}

} // namespace Platform
