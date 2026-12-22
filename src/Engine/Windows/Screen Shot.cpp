#include "platform/Platform.h"
#include "Engine/Windows/Screen Shot.h"

#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"
#include "Engine/Core/File Support Generic.h"
#include "Engine/Core/maths.h"
#include "Engine/Windows/Window Setup.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 0x4bb1b0 / 0x4bb1c0: TWOPI initialiser from maths.h (compiler-generated).
// 0x4bb1d0 / 0x4bb1e0: constructor call for g_screenShotDir (compiler-generated).

// Directory the screenshots are written to.
// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x679ef8
char g_screenShotDir[1024]; // PORT: was an sFileName

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x679f80
int g_screenShotPending = 0;


// FUNCTION: LEGORACERS2 0x4bb1f0
void SetScreenShotDirectory(const char* p_dir)
{
	strncpy(g_screenShotDir, p_dir, sizeof(g_screenShotDir) - 1);
	g_screenShotPending = 1;
}

// FUNCTION: LEGORACERS2 0x4bb210
void TakeScreenShot()
{
	gfx::Surface* surface = 0; // PORT: on gfx::Device
	unsigned short screenWidth = GetSystemMetrics(SM_CXSCREEN);
	unsigned short screenHeight = GetSystemMetrics(SM_CYSCREEN);
	unsigned int number = 0;

	if (!g_screenShotPending) {
		return;
	}

	gfx::GetDevice()->CreateImageSurface(screenWidth, screenHeight, D3DFMT_A8R8G8B8, &surface); // PORT: on gfx::Device
	gfx::GetDevice()->GetFrontBuffer(surface);

	int x0;
	int y0;
	int x1;
	int y1;
	RECT rect;

	if (!gpDisplayChars->m_Fullscreen) {
		RECT client;
		GetClientRect(g_appState.m_View, &client);
		unsigned short windowWidth = GetWindowWidth(g_appState.m_View);
		unsigned short windowHeight = GetWindowHeight(g_appState.m_View);
		int border = (windowWidth - client.right) / 2;
		int title = windowHeight - client.bottom - border;
		y0 = title;
		y1 = y0 + client.bottom;
		x0 = border;
		x1 = client.right - border;
		rect.left = (unsigned short) GetWindowLeft(g_appState.m_View) + client.left;
		rect.right = (unsigned short) GetWindowLeft(g_appState.m_View) + client.right;
		rect.bottom = (unsigned short) GetWindowTop(g_appState.m_View) + client.bottom;
		rect.top = (unsigned short) GetWindowTop(g_appState.m_View) + client.top;
	}
	else {
		int width = gpDisplayChars->m_Width;
		int height = gpDisplayChars->m_Height;
		y0 = 0;
		y1 = (unsigned short) height;
		x0 = 0;
		x1 = (unsigned short) width;
		rect.left = 0;
		rect.right = (unsigned short) width;
		rect.bottom = (unsigned short) height;
		rect.top = 0;
	}

	// PORT: the lines read below start at the locked rectangle, so a window at the bottom or right of the screen made the
	// original read past the picture.
	if (rect.top + y1 > screenHeight) {
		y1 = screenHeight - rect.top;
	}
	if (rect.left + x1 > screenWidth) {
		x1 = screenWidth - rect.left;
	}

	D3DLOCKED_RECT locked;
	if (y1 <= y0 || x1 <= x0 || FAILED(gfx::GetDevice()->LockSurface(surface, &locked, &rect, D3DLOCK_READONLY))) {
		if (surface) {
			gfx::GetDevice()->ReleaseSurface(surface);
		}
		return;
	}

	unsigned char* pixels = (unsigned char*) malloc((y1 - y0) * 3 * (x1 - x0));
	unsigned char* dst = pixels;

	for (int y = y1 - 1; y >= y0; y--) {
		unsigned int* src = (unsigned int*) ((char*) locked.pBits + locked.Pitch * y) + x0;
		for (int x = x0; x < x1; x++) {
			unsigned int pixel = *src++;
			*(unsigned short*) dst = pixel;
			dst += 2;
			*dst++ = pixel >> 16;
		}
	}

	BITMAPFILEHEADER fileHeader;
	BITMAPINFOHEADER infoHeader;
	fileHeader.bfType = 0x4d42;
	fileHeader.bfSize = (x1 - x0) * 3 * (y1 - y0) + 0x36;
	fileHeader.bfReserved1 = 0;
	fileHeader.bfReserved2 = 0;
	fileHeader.bfOffBits = 0x36;
	infoHeader.biSize = 0x28;
	infoHeader.biWidth = x1 - x0;
	infoHeader.biHeight = y1 - y0;
	infoHeader.biPlanes = 1;
	infoHeader.biBitCount = 24;
	infoHeader.biCompression = 0;
	infoHeader.biSizeImage = 0;
	infoHeader.biXPelsPerMeter = 0xb12;
	infoHeader.biYPelsPerMeter = 0xb12;
	infoHeader.biClrUsed = 0;
	infoHeader.biClrImportant = 0;

	Platform::MakeDirectory(g_screenShotDir);
	cFileCat::GetFileCat()->SetFlags(1, 1);

	int found = 0;
	char path[1024 + 0x20];
	char name[0x20];
	for (; number < 1000;) {
		strcpy(path, g_screenShotDir);
		sprintf(name, "\\Photo%03d.bmp", number++);
		strcat(path, name);

		if (!cFile::FileExists(path)) {
			found = 1;
			break;
		}
	}

	if (found) {
		cFile file(path, tFileWrite, &found);
		if (found) {
			file.Write(&fileHeader, sizeof(fileHeader));
			file.Write(&infoHeader, sizeof(infoHeader));
			file.Write(pixels, infoHeader.biHeight * infoHeader.biWidth * 3);
		}
		file.CloseFile();
	}

	cFileCat::GetFileCat()->SetFlags(1, 0);
	free(pixels);
	gfx::GetDevice()->UnlockSurface(surface);
	if (surface) {
		gfx::GetDevice()->ReleaseSurface(surface);
	}
}
