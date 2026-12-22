// PORT: the movies, drawn through gfx::Device. The decoder and the sound are the platform layer's (platform/Movie.h).
// As the original's DirectShow renderer: the picture fills the 4:3 screen, whatever its own shape, and each new picture is
// drawn as one textured quad and presented. PLUS: on a screen of another shape it keeps to the 4:3 part, black around.
#include "Game Code/Movies/Movie Renderer.h"

#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Render/BGRA.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Screen Shape.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "gfx/Device.h"
#include "platform/Movie.h"
#include "platform/Platform.h"
#include "platform/Replay.h"

#include <stdlib.h>
#include <string.h>

// One corner of the picture's screen-space quad (FVF 0x1c4: XYZRHW | DIFFUSE | SPECULAR | TEX1).
struct sMovieVertex {
	float m_X;
	float m_Y;
	float m_Z;
	float m_Rhw;
	unsigned int m_Diffuse;
	unsigned int m_Specular;
	float m_Tu;
	float m_Tv;
};

enum { c_movieFvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1 };

// The picture's textures: filled in system memory, copied to the one that is drawn.
struct sMovieScreen {
	gfx::Texture* m_pSystem;
	gfx::Texture* m_pTexture;
	sMovieVertex m_Vertices[4];
	gfx::Viewport m_Whole; // PLUS: the back buffer
};

// 0 if the textures cannot be made.
static int OpenScreen(sMovieScreen* p_screen, int p_width, int p_height)
{
	gfx::Device* device = gfx::GetDevice();
	int textureWidth = p_width;
	int textureHeight = p_height;
	g_display.ClampTextureSize(&textureWidth, &textureHeight, 0);
	p_screen->m_pSystem = NULL;
	p_screen->m_pTexture = NULL;
	if (textureWidth < p_width || textureHeight < p_height) {
		return 0;
	}
	if (device->CreateTexture(textureWidth, textureHeight, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM,
							  &p_screen->m_pSystem) != 0 ||
		device->CreateTexture(textureWidth, textureHeight, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT,
							  &p_screen->m_pTexture) != 0) {
		return 0;
	}

	// Black all over: filtering reads a texel past the picture.
	gfx::Surface* surface = NULL;
	gfx::LockedRect locked;
	device->GetSurfaceLevel(p_screen->m_pSystem, 0, &surface);
	if (device->LockSurface(surface, &locked, NULL, 0) == 0) {
		for (int row = 0; row < textureHeight; row++) {
			memset((char*) locked.pBits + row * locked.Pitch, 0, textureWidth * 4);
		}
		device->UnlockSurface(surface);
	}
	device->ReleaseSurface(surface);

	gfx::SurfaceDesc desc;
	gfx::Surface* target = NULL;
	device->GetRenderTarget(&target);
	device->GetSurfaceDesc(target, &desc);
	device->ReleaseSurface(target);

	p_screen->m_Whole.X = p_screen->m_Whole.Y = 0;
	p_screen->m_Whole.Width = desc.Width;
	p_screen->m_Whole.Height = desc.Height;
	p_screen->m_Whole.MinZ = 0.0f;
	p_screen->m_Whole.MaxZ = 1.0f;
	float left = 0.0f;
	float top = 0.0f;
	float right = (float) desc.Width;
	float bottom = (float) desc.Height;
	if (ScreenShape::Get()) { // PLUS: widescreen
		float width = right;
		float height = bottom;
		ScreenShape::Fit(left, top, width, height);
		right = left + width;
		bottom = top + height;
	}
	float u = (float) p_width / (float) textureWidth;
	float v = (float) p_height / (float) textureHeight;
	for (int i = 0; i < 4; i++) {
		sMovieVertex& vertex = p_screen->m_Vertices[i];
		vertex.m_X = i & 1 ? right : left;
		vertex.m_Y = i & 2 ? bottom : top;
		vertex.m_Z = 0.5f;
		vertex.m_Rhw = 2.0f;
		vertex.m_Diffuse = 0xffffffff;
		vertex.m_Specular = 0;
		vertex.m_Tu = i & 1 ? u : 0.0f;
		vertex.m_Tv = i & 2 ? v : 0.0f;
	}
	return 1;
}

static void CloseScreen(sMovieScreen* p_screen)
{
	gfx::Device* device = gfx::GetDevice();
	if (p_screen->m_pTexture) {
		device->ReleaseTexture(p_screen->m_pTexture);
	}
	if (p_screen->m_pSystem) {
		device->ReleaseTexture(p_screen->m_pSystem);
	}
}

static void ShowPicture(sMovieScreen* p_screen, const Platform::sMovie* p_movie)
{
	gfx::Device* device = gfx::GetDevice();
	gfx::Surface* surface = NULL;
	gfx::LockedRect locked;
	device->GetSurfaceLevel(p_screen->m_pSystem, 0, &surface);
	if (device->LockSurface(surface, &locked, NULL, 0) == 0) {
		Platform::MoviePicture(p_movie, (unsigned char*) locked.pBits, locked.Pitch);
		device->UnlockSurface(surface);
		device->UpdateTexture(p_screen->m_pSystem, p_screen->m_pTexture);
	}
	device->ReleaseSurface(surface);

	if (device->BeginScene() == 0) {
		if (ScreenShape::Get()) { // PLUS: black beside the picture
			device->SetViewport(&p_screen->m_Whole);
			device->Clear(D3DCLEAR_TARGET, 0xff000000, 1.0f, 0);
		}
		g_display.SetZBuffer(0);
		g_display.SetTransparency(tNotTransparent);
		g_display.SetRenderState(D3DRS_ALPHATESTENABLE, 0);

		g_display.m_StreamSource = 0;
		if (g_display.m_VertexShader != c_movieFvf) {
			g_display.m_VertexShader = c_movieFvf;
			device->SetVertexShader(c_movieFvf);
		}

		device->SetTexture(0, p_screen->m_pTexture);
		device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, p_screen->m_Vertices, sizeof(sMovieVertex));
		device->SetTexture(0, NULL);
		device->EndScene();
	}
	gpRenderer->DisplayBackSurface();
}

int PlayMovieFile(const char* p_file, int p_skippable)
{
	// PORT: a replay run skips movies, as the harness's fast start, unless LR2_REPLAY_MOVIES is set (port_asan.py)
	if (Replay::Active() && !getenv("LR2_REPLAY_MOVIES")) {
		return 1;
	}

	if (HasCommandLineSwitch(g_cheatSwitch)) {
		p_skippable = 1;
	}

	Platform::sMovie* movie = Platform::MovieOpen(p_file);
	if (!movie) {
		return 1;
	}

	int width, height;
	Platform::MovieSize(movie, &width, &height);
	sMovieScreen screen;
	if (OpenScreen(&screen, width, height)) {
		Platform::KeyHit(Platform::eKey_Escape); // forget an earlier press
		Platform::PadHit();
		unsigned int start = Platform::Milliseconds();
		Platform::MoviePlay(movie);

		for (;;) {
			int state = Platform::MovieUpdate(movie, (Platform::Milliseconds() - start) / 1000.0);
			if (state < 0) {
				break;
			}
			if (state > 0) {
				ShowPicture(&screen, movie);
			}
			// KeyHit takes the system's events too, so the window stays alive.
			int escape = Platform::KeyHit(Platform::eKey_Escape) | Platform::PadHit();
			if ((p_skippable == 1 && escape) || Platform::CloseRequested()) {
				break;
			}
			Platform::Delay(5);
		}
	}

	CloseScreen(&screen);
	Platform::MovieClose(movie);
	return 1;
}
