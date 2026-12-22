// Measures what DirectSound does with volume, pan, frequency and 3D, and what the platform layer's mixer does with the
// same calls: the way to compare the sound output of the two. DirectSound is captured with Windows' process loopback
// (only this program's own sound), the mixer renders without a device. Plays quiet test tones for about half a minute.
//   lr2soundprobe            both, side by side, with the differences
//   lr2soundprobe --real     DirectSound only
//   lr2soundprobe --cases FILE   both, on the cases of FILE: settings read off a `check --sound` log. A line: name (no
//       spaces), 3d, duplicate, 3d interface asked for, volume, pan, min, max, doppler, then source position and
//       velocity, listener position, velocity, front and top (3 numbers each). Differences are printed in dB.
//   lr2soundprobe --together     identical loops started a little apart: do they add in phase, on both?
//   lr2soundprobe --listen PID SECONDS [MS]   how loud another program is (the game), left and right RMS per second,
//       or per MS milliseconds
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <dsound.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#ifndef PROBE_NO_MIXER
#include "platform/Sound.h"
#endif

enum { c_toneRate = 22050, c_toneHz = 700, c_toneAmp = 2000, c_captureRate = 48000 };

// audioclientactivationparams.h (Windows 10 2004), which the toolchain does not have.
struct sLoopbackParams {
	DWORD m_Type; // 1: process loopback
	DWORD m_ProcessId;
	DWORD m_Mode; // 0: this process and its children
};

struct sHandler : public IActivateAudioInterfaceCompletionHandler {
	HANDLE m_Done;
	STDMETHOD(QueryInterface)(REFIID p_iid, void** p_out)
	{
		static const GUID c_agile = {0x94ea2b94, 0xe9cc, 0x49e0, {0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90}};
		if (p_iid == __uuidof(IUnknown) || p_iid == __uuidof(IActivateAudioInterfaceCompletionHandler) ||
			p_iid == c_agile) {
			*p_out = this;
			return S_OK;
		}
		*p_out = 0;
		return E_NOINTERFACE;
	}
	STDMETHOD_(ULONG, AddRef)() { return 1; }
	STDMETHOD_(ULONG, Release)() { return 1; }
	STDMETHOD(ActivateCompleted)(IActivateAudioInterfaceAsyncOperation*)
	{
		SetEvent(m_Done);
		return S_OK;
	}
};

static IAudioCaptureClient* s_capture;
static std::vector<float> s_samples; // stereo

static int StartCapture(DWORD p_process)
{
	typedef HRESULT(WINAPI * tActivate)(LPCWSTR, REFIID, PROPVARIANT*, IActivateAudioInterfaceCompletionHandler*,
		IActivateAudioInterfaceAsyncOperation**);
	tActivate activate = (tActivate) GetProcAddress(LoadLibraryA("mmdevapi.dll"), "ActivateAudioInterfaceAsync");
	if (!activate) {
		return 0;
	}

	sLoopbackParams params = {1, p_process, 0};
	PROPVARIANT prop;
	memset(&prop, 0, sizeof(prop));
	prop.vt = VT_BLOB;
	prop.blob.cbSize = sizeof(params);
	prop.blob.pBlobData = (BYTE*) &params;

	static sHandler handler;
	handler.m_Done = CreateEventA(0, 0, 0, 0);
	IActivateAudioInterfaceAsyncOperation* op = 0;
	HRESULT hr = activate(L"VAD\\Process_Loopback", __uuidof(IAudioClient), &prop, &handler, &op);
	if (FAILED(hr) || WaitForSingleObject(handler.m_Done, 5000) != WAIT_OBJECT_0) {
		printf("capture: activation failed %08lx\n", hr);
		return 0;
	}

	HRESULT result = E_FAIL;
	IUnknown* unknown = 0;
	op->GetActivateResult(&result, &unknown);
	if (FAILED(result) || !unknown) {
		printf("capture: activation result %08lx\n", result);
		return 0;
	}
	IAudioClient* client = (IAudioClient*) unknown;

	WAVEFORMATEX format;
	memset(&format, 0, sizeof(format));
	format.wFormatTag = 3; // float
	format.nChannels = 2;
	format.nSamplesPerSec = c_captureRate;
	format.wBitsPerSample = 32;
	format.nBlockAlign = 8;
	format.nAvgBytesPerSec = c_captureRate * 8;
	static HANDLE event = CreateEventA(0, 0, 0, 0);
	hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
		2000000, 0, &format, 0);
	if (FAILED(hr)) {
		printf("capture: Initialize %08lx\n", hr);
		return 0;
	}
	client->SetEventHandle(event);
	hr = client->GetService(__uuidof(IAudioCaptureClient), (void**) &s_capture);
	if (FAILED(hr) || FAILED(client->Start())) {
		printf("capture: GetService / Start %08lx\n", hr);
		return 0;
	}
	return 1;
}

static void Capture(int p_ms)
{
	DWORD end = GetTickCount() + p_ms;
	do {
		Sleep(5);
		UINT32 frames = 0;
		while (SUCCEEDED(s_capture->GetNextPacketSize(&frames)) && frames) {
			BYTE* data;
			UINT32 got;
			DWORD flags;
			if (FAILED(s_capture->GetBuffer(&data, &got, &flags, 0, 0))) {
				return;
			}
			const float* in = (const float*) data;
			for (UINT32 i = 0; i < got * 2; i++) {
				s_samples.push_back(flags & AUDCLNT_BUFFERFLAGS_SILENT ? 0.0f : in[i]);
			}
			s_capture->ReleaseBuffer(got);
		}
	} while ((int) (end - GetTickCount()) > 0);
}

struct sResult {
	double m_Left, m_Right; // gain against the tone as it is in the buffer
	double m_Hz;
};

// The steady part of what starts at p_from: skip 60 ms after the first sound, measure 150 ms.
static sResult Analyse(const std::vector<float>& p_samples, size_t p_from)
{
	sResult r = {0, 0, 0};
	size_t frames = p_samples.size() / 2;
	// The tone begins where the signal first reaches half of its peak: the capture has faint noise before it.
	float peak = 0;
	for (size_t k = p_from * 2; k < frames * 2; k++) {
		peak = fmaxf(peak, fabsf(p_samples[k]));
	}
	size_t i = p_from;
	while (i < frames && fabsf(p_samples[i * 2]) <= peak / 2 && fabsf(p_samples[i * 2 + 1]) <= peak / 2) {
		i++;
	}
	size_t start = i + c_captureRate * 60 / 1000;
	size_t end = start + c_captureRate * 150 / 1000;
	if (end > frames) {
		return r;
	}

	double sum[2] = {0, 0};
	for (size_t k = start; k < end; k++) {
		sum[0] += (double) p_samples[k * 2] * p_samples[k * 2];
		sum[1] += (double) p_samples[k * 2 + 1] * p_samples[k * 2 + 1];
	}
	double full = c_toneAmp / 32768.0 / sqrt(2.0);
	r.m_Left = sqrt(sum[0] / (end - start)) / full;
	r.m_Right = sqrt(sum[1] / (end - start)) / full;

	int ch = sum[1] > sum[0];
	double first = -1, last = -1;
	int count = 0;
	for (size_t k = start + 1; k < end; k++) {
		float a = p_samples[(k - 1) * 2 + ch];
		float b = p_samples[k * 2 + ch];
		if (a < 0 && b >= 0) {
			double at = k - 1 + a / (double) (a - b);
			if (first < 0) {
				first = at;
			}
			else {
				count++;
			}
			last = at;
		}
	}
	if (count) {
		r.m_Hz = count * (double) c_captureRate / (last - first);
	}
	return r;
}

struct sCase {
	const char* m_Name;
	int m_3d;
	long m_Vol, m_Pan;
	DWORD m_Freq; // 0: as made
	float m_Pos[3], m_Vel[3];
	float m_ListenerPos[3], m_ListenerVel[3], m_Front[3], m_Top[3];
	float m_Min, m_Max, m_Doppler;
	int m_Duplicate; // play a duplicate of the buffer, as the game does
	int m_No3d;      // a 3D buffer nobody asks for its 3D interface (the game's, for a sound without an owner)
};

static sCase Default(const char* p_name, int p_3d)
{
	sCase c;
	memset(&c, 0, sizeof(c));
	c.m_Name = p_name;
	c.m_3d = p_3d;
	c.m_Front[2] = 1;
	c.m_Top[1] = 1;
	c.m_Min = 5;
	c.m_Max = 1000;
	c.m_Doppler = 0.75f; // the game's
	return c;
}

static std::vector<sCase> Cases()
{
	std::vector<sCase> cases;
	static char names[160][48];
	int n = 0;
#define ADD(c, ...)                                                                                                    \
	do {                                                                                                               \
		snprintf(names[n], sizeof(names[n]), __VA_ARGS__);                                                             \
		c.m_Name = names[n++];                                                                                         \
		cases.push_back(c);                                                                                            \
	} while (0)

	const long volumes[] = {0, -600, -2000, -4000};
	for (int i = 0; i < 4; i++) {
		sCase c = Default("", 0);
		c.m_Vol = volumes[i];
		ADD(c, "2d volume %ld", c.m_Vol);
	}
	const long pans[] = {600, -600, 2000, -10000};
	for (int i = 0; i < 4; i++) {
		sCase c = Default("", 0);
		c.m_Pan = pans[i];
		ADD(c, "2d pan %ld", c.m_Pan);
	}
	const DWORD freqs[] = {11025, 33075};
	for (int i = 0; i < 2; i++) {
		sCase c = Default("", 0);
		c.m_Freq = freqs[i];
		ADD(c, "2d frequency %lu", c.m_Freq);
	}

	const float distances[] = {0, 1, 5, 7.5f, 10, 20, 40, 80};
	for (int i = 0; i < 8; i++) {
		sCase c = Default("", 1);
		c.m_Pos[2] = distances[i];
		ADD(c, "3d ahead at %g (min 5)", distances[i]);
	}
	{
		sCase c = Default("", 1);
		c.m_Pos[2] = 80;
		c.m_Max = 20;
		ADD(c, "3d ahead at 80, max 20");
		c.m_Pos[2] = 20;
		c.m_Vol = -600;
		c.m_Min = 10;
		ADD(c, "3d ahead at 20, min 10, volume -600");
	}
	const int angles[] = {15, 30, 45, 60, 75, 90, 120, 150, 180, -30, -90, -150};
	for (int i = 0; i < 12; i++) {
		sCase c = Default("", 1);
		double a = angles[i] * 3.14159265358979 / 180;
		c.m_Pos[0] = (float) (5 * sin(a));
		c.m_Pos[2] = (float) (5 * cos(a));
		ADD(c, "3d azimuth %d at min", angles[i]);
	}
	const int elevations[] = {45, 90};
	for (int i = 0; i < 2; i++) {
		sCase c = Default("", 1);
		double a = elevations[i] * 3.14159265358979 / 180;
		c.m_Pos[1] = (float) (5 * sin(a));
		c.m_Pos[2] = (float) (5 * cos(a));
		ADD(c, "3d elevation %d at min", elevations[i]);
		c.m_Pos[0] = c.m_Pos[1];
		c.m_Pos[1] = 0;
		c.m_Pos[1] = c.m_Pos[2];
		ADD(c, "3d side and up %d", elevations[i]);
	}
	{
		sCase c = Default("", 1);
		c.m_Pos[0] = 20;
		ADD(c, "3d right at 20 (min 5)");
		c.m_ListenerPos[0] = 100;
		c.m_ListenerPos[2] = 50;
		c.m_Pos[0] = 100;
		c.m_Pos[2] = 60;
		ADD(c, "3d listener moved, ahead at 10");
		c.m_Front[0] = 1;
		c.m_Front[2] = 0;
		ADD(c, "3d listener turned right, source left");
	}

	const float speeds[][2] = {{30, 0}, {-30, 0}, {100, 0}, {-100, 0}, {0, 30}, {0, -30}, {50, 50}, {400, 0}, {-400, 0}};
	for (int i = 0; i < 9; i++) {
		sCase c = Default("", 1);
		c.m_Pos[2] = 5;
		c.m_Vel[2] = speeds[i][0];         // away from the listener when positive
		c.m_ListenerVel[2] = speeds[i][1]; // towards the source when positive
		ADD(c, "doppler source %g listener %g", speeds[i][0], speeds[i][1]);
	}
	{
		sCase c = Default("", 1);
		c.m_Pos[2] = 5;
		c.m_Vel[0] = 100;
		ADD(c, "doppler source across 100");
		c.m_Vel[0] = 0;
		c.m_Vel[2] = 100;
		c.m_Doppler = 1.0f;
		ADD(c, "doppler factor 1, source 100");
		c.m_Freq = 44100;
		ADD(c, "doppler factor 1, source 100, 44100 Hz");
	}

	// Finer steps, to read the curves and their rounding off.
	const long more[] = {-1, -5, -10, -25, -50, -100, -150, -300, -700, -1000, -1234, -1500, -3000, -5000, -6000};
	for (int i = 0; i < 15; i++) {
		sCase c = Default("", 0);
		c.m_Vol = more[i];
		ADD(c, "2d volume %ld", c.m_Vol);
	}
	const int fine[] = {1, 2, 3, 5, 10, 20, 25, 35, 40, 50, 55, 65, 70, 80, 82, 85, 87, 88, 89};
	for (int i = 0; i < 19; i++) {
		sCase c = Default("", 1);
		double a = fine[i] * 3.14159265358979 / 180;
		c.m_Pos[0] = (float) (100 * sin(a));
		c.m_Pos[2] = (float) (100 * cos(a));
		c.m_Min = 100;
		c.m_Max = 1000;
		ADD(c, "3d azimuth %d at min", fine[i]);
	}
	const float between[] = {5.02f, 5.05f, 5.1f, 5.5f, 6, 6.3f, 7, 9, 11, 13, 17, 23, 31, 57};
	for (int i = 0; i < 14; i++) {
		sCase c = Default("", 1);
		c.m_Pos[2] = between[i];
		ADD(c, "3d ahead at %g (min 5)", between[i]);
	}
	{
		sCase c = Default("", 1);
		c.m_Pos[0] = 3;
		c.m_Pos[1] = 4;
		ADD(c, "3d right 3 up 4");
		c.m_Pos[0] = 1;
		c.m_Pos[1] = 20;
		c.m_Pos[2] = 1;
		ADD(c, "3d right 1 up 20 ahead 1");
		c.m_Pos[0] = 0;
		c.m_Pos[1] = 5;
		c.m_Pos[2] = 0;
		c.m_Top[0] = 1;
		c.m_Top[1] = 0;
		ADD(c, "3d rolled listener, source above");
		c.m_Top[0] = 0.6f;
		c.m_Top[1] = 0.8f;
		c.m_Pos[0] = 3;
		c.m_Pos[1] = 0;
		c.m_Pos[2] = 4;
		ADD(c, "3d tilted listener, right 3 ahead 4");
		c.m_Top[0] = 0;
		c.m_Top[1] = 1;
		c.m_Front[1] = 0.6f;
		c.m_Front[2] = 0.8f;
		c.m_Pos[0] = 3;
		c.m_Pos[1] = 4;
		c.m_Pos[2] = 0;
		ADD(c, "3d pitched listener, right 3 up 4");
		c = Default("", 1);
		c.m_Front[2] = 7;
		c.m_Top[1] = 0.6f;
		c.m_Top[2] = 0.8f;
		c.m_Pos[0] = 3;
		c.m_Pos[2] = 4;
		ADD(c, "3d long front, leaning top, right 3 ahead 4");
		c = Default("", 1);
		c.m_Pos[0] = 30;
		c.m_Pos[1] = 40;
		c.m_Vel[0] = 60;
		c.m_Vel[1] = 80;
		ADD(c, "doppler diagonal 100");
		c.m_Vel[0] = 0;
		ADD(c, "doppler up 80, source at 30 40");
		c = Default("", 1);
		c.m_Vel[2] = 100;
		ADD(c, "doppler at the listener, 100");
		c.m_Pos[2] = 80;
		c.m_Max = 20;
		ADD(c, "doppler beyond max distance, 100");
		c.m_Pos[2] = 2;
		ADD(c, "doppler inside min distance, 100");
	}
#undef ADD
	return cases;
}

static void Fail(const char* p_what, HRESULT p_hr)
{
	printf("%s: %08lx\n", p_what, p_hr);
	exit(2);
}

static std::vector<sCase> FileCases(const char* p_file)
{
	FILE* file = fopen(p_file, "r");
	if (!file) {
		Fail(p_file, E_FAIL);
	}
	std::vector<sCase> cases;
	char name[64];
	int threeD, duplicate, asked;
	while (fscanf(file, "%63s %d %d %d", name, &threeD, &duplicate, &asked) == 4) {
		sCase c = Default("", threeD);
		c.m_Name = strdup(name);
		c.m_Duplicate = duplicate;
		c.m_No3d = !asked;
		int got = fscanf(file, "%ld %ld %f %f %f", &c.m_Vol, &c.m_Pan, &c.m_Min, &c.m_Max, &c.m_Doppler);
		float* vectors[] = {c.m_Pos, c.m_Vel, c.m_ListenerPos, c.m_ListenerVel, c.m_Front, c.m_Top};
		for (int i = 0; i < 6; i++) {
			got += fscanf(file, "%f %f %f", &vectors[i][0], &vectors[i][1], &vectors[i][2]);
		}
		if (got != 23) {
			Fail("bad case line", E_FAIL);
		}
		cases.push_back(c);
	}
	fclose(file);
	return cases;
}

// Runs the cases on p_ds; after each one's calls p_listen records it.
static std::vector<sResult> Run(IDirectSound8* p_ds, const std::vector<sCase>& p_cases,
	sResult (*p_listen)(IDirectSoundBuffer*))
{
	HRESULT hr = p_ds->SetCooperativeLevel(GetDesktopWindow(), DSSCL_PRIORITY);
	if (FAILED(hr)) {
		Fail("SetCooperativeLevel", hr);
	}
	DSBUFFERDESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
	IDirectSoundBuffer* primary = 0;
	IDirectSound3DListener* listener = 0;
	if (FAILED(hr = p_ds->CreateSoundBuffer(&desc, &primary, 0))) {
		Fail("primary", hr);
	}
	if (FAILED(hr = primary->QueryInterface(IID_IDirectSound3DListener, (void**) &listener))) {
		Fail("listener", hr);
	}

	static short tone[c_toneRate]; // one second, a whole number of cycles
	for (int i = 0; i < c_toneRate; i++) {
		tone[i] = (short) floor(c_toneAmp * sin(2 * 3.14159265358979 * c_toneHz * i / c_toneRate) + 0.5);
	}

	std::vector<sResult> results;
	for (size_t n = 0; n < p_cases.size(); n++) {
		const sCase& c = p_cases[n];
		WAVEFORMATEX format;
		memset(&format, 0, sizeof(format));
		format.wFormatTag = WAVE_FORMAT_PCM;
		format.nChannels = 1;
		format.nSamplesPerSec = c_toneRate;
		format.wBitsPerSample = 16;
		format.nBlockAlign = 2;
		format.nAvgBytesPerSec = c_toneRate * 2;
		memset(&desc, 0, sizeof(desc));
		desc.dwSize = sizeof(desc);
		desc.dwBufferBytes = sizeof(tone);
		desc.lpwfxFormat = &format;
		// The game's flags (cSound3D / cSoundStereo::CreateBuffer).
		// Global focus: the probe has no window in the foreground.
		desc.dwFlags = DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFREQUENCY |
					   (c.m_3d ? DSBCAPS_CTRL3D | DSBCAPS_LOCDEFER : DSBCAPS_CTRLPAN);
		if (c.m_3d) {
			desc.guid3DAlgorithm = DS3DALG_NO_VIRTUALIZATION;
		}
		IDirectSoundBuffer* buffer = 0;
		if (FAILED(hr = p_ds->CreateSoundBuffer(&desc, &buffer, 0))) {
			Fail("buffer", hr);
		}
		void* data;
		DWORD bytes;
		if (FAILED(hr = buffer->Lock(0, sizeof(tone), &data, &bytes, 0, 0, 0))) {
			Fail("lock", hr);
		}
		memcpy(data, tone, bytes);
		buffer->Unlock(data, bytes, 0, 0);
		if (c.m_Duplicate) {
			IDirectSoundBuffer* copy = 0;
			if (FAILED(hr = p_ds->DuplicateSoundBuffer(buffer, &copy))) {
				Fail("duplicate", hr);
			}
			buffer->Release();
			buffer = copy;
		}

		IDirectSound3DBuffer* buffer3d = 0;
		if (c.m_3d && !c.m_No3d) {
			if (FAILED(hr = buffer->QueryInterface(IID_IDirectSound3DBuffer, (void**) &buffer3d))) {
				Fail("3d buffer", hr);
			}
			listener->SetDopplerFactor(c.m_Doppler, DS3D_DEFERRED);
			listener->SetPosition(c.m_ListenerPos[0], c.m_ListenerPos[1], c.m_ListenerPos[2], DS3D_DEFERRED);
			listener->SetVelocity(c.m_ListenerVel[0], c.m_ListenerVel[1], c.m_ListenerVel[2], DS3D_DEFERRED);
			listener->SetOrientation(c.m_Front[0], c.m_Front[1], c.m_Front[2], c.m_Top[0], c.m_Top[1], c.m_Top[2],
				DS3D_DEFERRED);
			buffer3d->SetMinDistance(c.m_Min, DS3D_DEFERRED);
			buffer3d->SetMaxDistance(c.m_Max, DS3D_DEFERRED);
			buffer3d->SetPosition(c.m_Pos[0], c.m_Pos[1], c.m_Pos[2], DS3D_DEFERRED);
			buffer3d->SetVelocity(c.m_Vel[0], c.m_Vel[1], c.m_Vel[2], DS3D_DEFERRED);
			listener->CommitDeferredSettings();
		}
		buffer->SetVolume(c.m_Vol);
		if (!c.m_3d) {
			buffer->SetPan(c.m_Pan);
		}
		if (c.m_Freq) {
			buffer->SetFrequency(c.m_Freq);
		}
		if (FAILED(hr = buffer->Play(0, 0, DSBPLAY_LOOPING))) {
			Fail("play", hr);
		}
		results.push_back(p_listen(buffer));
		if (buffer3d) {
			buffer3d->Release();
		}
		buffer->Release();
	}

	listener->Release();
	primary->Release();
	return results;
}

static sResult ListenReal(IDirectSoundBuffer* p_buffer)
{
	size_t from = s_samples.size() / 2;
	Capture(320);
	p_buffer->Stop();
	Capture(100);
	return Analyse(s_samples, from);
}

#ifndef PROBE_NO_MIXER
static sResult ListenMixer(IDirectSoundBuffer* p_buffer)
{
	std::vector<float> samples(c_captureRate / 1000 * 320 * 2);
	Platform::SoundRender(&samples[0], (int) samples.size() / 2, c_captureRate);
	p_buffer->Stop();
	return Analyse(samples, 0);
}
#endif

// Several copies of one noise loop, started p_gap ms apart, as the game starts one car's engine after another's: RMS against
// one copy. In phase the amplitudes add (6 copies: 15.6 dB up), apart the powers do (7.8 dB).
static double Together(IDirectSound8* p_ds, int p_copies, double p_gap, int p_real)
{
	p_ds->SetCooperativeLevel(GetDesktopWindow(), DSSCL_PRIORITY);
	static short noise[c_toneRate];
	unsigned state = 1;
	for (int i = 0; i < c_toneRate; i++) {
		state = state * 1103515245 + 12345;
		noise[i] = (short) ((int) (state >> 16) % (2 * c_toneAmp) - c_toneAmp);
	}
	WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, c_toneRate, c_toneRate * 2, 2, 16, 0};
	DSBUFFERDESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.dwFlags = DSBCAPS_GLOBALFOCUS | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFREQUENCY;
	desc.dwBufferBytes = sizeof(noise);
	desc.lpwfxFormat = &format;
	std::vector<IDirectSoundBuffer*> buffers(p_copies);
	for (int i = 0; i < p_copies; i++) {
		if (i == 0) {
			void* data;
			DWORD bytes;
			if (FAILED(p_ds->CreateSoundBuffer(&desc, &buffers[0], 0)) ||
				FAILED(buffers[0]->Lock(0, sizeof(noise), &data, &bytes, 0, 0, 0))) {
				Fail("buffer", E_FAIL);
			}
			memcpy(data, noise, bytes);
			buffers[0]->Unlock(data, bytes, 0, 0);
		}
		else if (FAILED(p_ds->DuplicateSoundBuffer(buffers[0], &buffers[i]))) {
			Fail("duplicate", E_FAIL);
		}
	}

	std::vector<float> samples;
	LARGE_INTEGER rate, start, now;
	QueryPerformanceFrequency(&rate);
	size_t from = s_samples.size();
	for (int i = 0; i < p_copies; i++) {
		buffers[i]->Play(0, 0, DSBPLAY_LOOPING);
		if (p_real) {
			QueryPerformanceCounter(&start);
			do {
				QueryPerformanceCounter(&now);
			} while ((now.QuadPart - start.QuadPart) * 1000.0 / rate.QuadPart < p_gap);
		}
#ifndef PROBE_NO_MIXER
		else if (p_gap > 0) {
			std::vector<float> skipped((size_t) (p_gap * c_captureRate / 1000) * 2 + 2);
			Platform::SoundRender(&skipped[0], (int) (p_gap * c_captureRate / 1000), c_captureRate);
		}
#endif
	}
	if (p_real) {
		Capture(500);
		samples.assign(s_samples.begin() + from, s_samples.end());
	}
#ifndef PROBE_NO_MIXER
	else {
		samples.resize(c_captureRate / 2 * 2);
		Platform::SoundRender(&samples[0], c_captureRate / 2, c_captureRate);
	}
#endif
	for (int i = 0; i < p_copies; i++) {
		buffers[i]->Stop();
		buffers[i]->Release();
	}
	if (p_real) {
		Capture(100);
	}
	// The last 200 ms of the loud part.
	size_t last = samples.size();
	while (last >= 2 && samples[last - 2] == 0) {
		last -= 2;
	}
	size_t count = c_captureRate / 5 * 2;
	double sum = 0;
	for (size_t i = last > count ? last - count : 0; i < last; i += 2) {
		sum += (double) samples[i] * samples[i];
	}
	return sqrt(sum / (count / 2));
}

int main(int p_argc, char** p_argv)
{
	CoInitializeEx(0, COINIT_MULTITHREADED);
	if ((p_argc == 4 || p_argc == 5) && !strcmp(p_argv[1], "--listen")) {
		int window = p_argc == 5 ? atoi(p_argv[4]) : 1000;
		if (!StartCapture(strtoul(p_argv[2], 0, 10))) {
			return 2;
		}
		for (int n = 0; n < atoi(p_argv[3]) * 1000 / window; n++) {
			s_samples.clear();
			Capture(window);
			double sum[2] = {0, 0};
			for (size_t i = 0; i < s_samples.size(); i++) {
				sum[i & 1] += (double) s_samples[i] * s_samples[i];
			}
			size_t frames = s_samples.size() / 2 + !s_samples.size();
			printf("%7.2f s: %.6f %.6f (%u frames)\n", n * window / 1000.0, sqrt(sum[0] / frames), sqrt(sum[1] / frames),
				(unsigned) (s_samples.size() / 2));
			fflush(stdout);
		}
		return 0;
	}
	if (p_argc == 2 && !strcmp(p_argv[1], "--together")) {
		IDirectSound8* ds[2] = {0, 0};
		if (FAILED(DirectSoundCreate8(0, &ds[0], 0)) || !StartCapture(GetCurrentProcessId())) {
			return 2;
		}
		int sides = 1;
#ifndef PROBE_NO_MIXER
		Platform::SoundUseDevice(0);
		Platform::SoundCreate(&ds[1]);
		sides = 2;
#endif
		const double gaps[] = {0, 0.05, 0.5, 2, 5, 12, 20, 33};
		double one[2] = {0, 0};
		for (int side = 0; side < sides; side++) {
			one[side] = Together(ds[side], 1, 0, side == 0);
		}
		printf("6 copies against 1, dB: gap ms | DirectSound | mixer\n");
		for (int g = 0; g < 8; g++) {
			for (int take = 0; take < 3; take++) {
				printf("%8.2f |", gaps[g]);
				for (int side = 0; side < sides; side++) {
					printf(" %6.1f", 20 * log10(Together(ds[side], 6, gaps[g], side == 0) / one[side]));
				}
				printf("\n");
				fflush(stdout);
			}
		}
		return 0;
	}
	int fromFile = p_argc == 3 && !strcmp(p_argv[1], "--cases");
	std::vector<sCase> cases = fromFile ? FileCases(p_argv[2]) : Cases();

	IDirectSound8* real = 0;
	HRESULT hr = DirectSoundCreate8(0, &real, 0);
	if (FAILED(hr)) {
		Fail("DirectSoundCreate8", hr);
	}
	if (!StartCapture(GetCurrentProcessId())) {
		return 2;
	}
	std::vector<sResult> a = Run(real, cases, ListenReal);
	real->Release();

#ifndef PROBE_NO_MIXER
	if (p_argc < 2 || strcmp(p_argv[1], "--real")) {
		IDirectSound8* mixer = 0;
		Platform::SoundUseDevice(0);
		if (FAILED(hr = Platform::SoundCreate(&mixer))) {
			Fail("SoundCreate", hr);
		}
		std::vector<sResult> b = Run(mixer, cases, ListenMixer);
		double worstGain = 0, worstHz = 0, worstDb = 0;
		printf("%-40s | DirectSound: left   right      Hz | mixer: left   right      Hz\n", "case");
		for (size_t i = 0; i < cases.size(); i++) {
			printf("%-40s | %18.4f %7.4f %7.1f | %11.4f %7.4f %7.1f\n", cases[i].m_Name, a[i].m_Left, a[i].m_Right,
				a[i].m_Hz, b[i].m_Left, b[i].m_Right, b[i].m_Hz);
			// In dB for what can be measured: a side above -70 dB of the tone on DirectSound.
			const double x[] = {a[i].m_Left, a[i].m_Right}, y[] = {b[i].m_Left, b[i].m_Right};
			for (int side = 0; side < 2; side++) {
				if (x[side] > 0.0003) {
					worstDb = fmax(worstDb, fabs(20 * log10(fmax(y[side], 1e-9) / x[side])));
				}
			}
			double gain = fmax(fabs(a[i].m_Left - b[i].m_Left), fabs(a[i].m_Right - b[i].m_Right));
			worstGain = fmax(worstGain, gain);
			if (a[i].m_Hz && b[i].m_Hz) {
				worstHz = fmax(worstHz, fabs(a[i].m_Hz - b[i].m_Hz) / a[i].m_Hz);
			}
		}
		printf("largest difference: gain %.4f (full scale 1), frequency %.2f%%, level %.2f dB\n", worstGain,
			worstHz * 100, worstDb);
		return 0;
	}
#endif

	printf("%-40s | DirectSound: left   right      Hz\n", "case");
	for (size_t i = 0; i < cases.size(); i++) {
		printf("%-40s | %18.4f %7.4f %7.1f\n", cases[i].m_Name, a[i].m_Left, a[i].m_Right, a[i].m_Hz);
	}
	return 0;
}
