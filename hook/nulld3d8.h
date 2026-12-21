// Headless Direct3D 8 for the runtime harness (worker nd1). See nulld3d8.cpp.
#ifndef NULLD3D8_H
#define NULLD3D8_H

#include <windows.h>
#include <d3d8.h>

typedef void (*tNdLog)(const char* p_fmt, ...);

// A null IDirect3D8 that answers every adapter query from the capture file p_data (written by NdCapture on a
// real device) and creates a device that keeps all resources in system memory and draws nothing.
// Returns 0 (and logs why) when the file is missing or unreadable.
IDirect3D8* NdCreate(const char* p_data, tNdLog p_log);

// Content hash of a null-device texture (all levels); only for textures the null device created.
DWORD NdTextureHash(IDirect3DBaseTexture8* p_t);

// Capture: writes every adapter query answer of p_real (and a few behaviour probes) to p_path.
void NdCaptureD3D(IDirect3D8* p_real, const char* p_path, tNdLog p_log);
// Capture, device part: records GetAvailableTextureMem / ValidateDevice answers (vtable taps) into the same file.
void NdCaptureDevice(IDirect3DDevice8* p_dev);

// Number of queries the null device could not answer from the capture (each one is logged as "ND    UNSEEN").
int NdUnseen();

#endif
