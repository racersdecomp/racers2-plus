#ifndef WEB_MMSYSTEM_H
#define WEB_MMSYSTEM_H

#include <windows.h>

#define WAVE_FORMAT_PCM 1
#define WAVE_FORMAT_ADPCM 2
#pragma pack(push, 1)
typedef struct tWAVEFORMATEX {
	WORD wFormatTag;
	WORD nChannels;
	DWORD nSamplesPerSec;
	DWORD nAvgBytesPerSec;
	WORD nBlockAlign;
	WORD wBitsPerSample;
	WORD cbSize;
} WAVEFORMATEX, *LPWAVEFORMATEX;
#pragma pack(pop)
typedef const WAVEFORMATEX* LPCWAVEFORMATEX;

// cPCSoundInterface keeps one (CD music: unreachable).
typedef struct tagMCI_OPEN_PARMSA {
	DWORD_PTR dwCallback;
	UINT wDeviceID;
	LPCSTR lpstrDeviceType, lpstrElementName, lpstrAlias;
} MCI_OPEN_PARMS;

#endif
