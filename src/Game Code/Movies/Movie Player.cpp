#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Overlay/HUD Widget.h"
#include "Game Code/Overlay/hud.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Models.h"
#include "Game Code/Movies/Movie Renderer.h"

// The movie player (cGmMoviePlayer, Secondaries.h): a singleton that plays a movie file with the
// display and the memory manager put into the state the movie renderer needs. Unit
// 0x49a390 - 0x49a470; the static's atexit function 0x49a3d0 is a bare ret (the class has no destructor).

// STAND-IN: 8 bytes nothing refers to (0x578630), after the 4 bytes of D3D Display Unused.h's static (0x57862c).
// UNSURE-NAME, UNSURE-TYPE.
double g_movieReserved = 0.0; // UNSURE-NAME

// FUNCTION: LEGORACERS2 0x49a390
cGmMoviePlayer* GetVideoPlayer()
{
	// The guard of s_player.
	// static local at 0x578620
	// ?$S12@?1??GetVideoPlayer@@YAPAVcGmMoviePlayer@@XZ@4EA

	// static local at 0x578624
	// ?s_player@?1??GetVideoPlayer@@YAPAVcGmMoviePlayer@@XZ@4V2@A
	static cGmMoviePlayer s_player;
	return &s_player;
}

// Play the movie: clear the buffers, switch the memory manager to the C runtime allocator while the
// graph runs, play, switch back and clear the buffers again.
// FUNCTION: LEGORACERS2 0x49a3e0
void cGmMoviePlayer::PlayVideo(const char* p_name, int p_loop)
{
	int i;
	for (i = 4; i > 0; i--) {
		gpRenderer->EraseBackSurface(7);
		gpRenderer->DisplayBackSurface();
	}

	g_display.SetClampedTexture(-1);
	cMemorySystem::GetMemorySys()->FreeSpaceRemaining();
	cMemorySystem::GetMemorySys()->m_UseCrt = 1;
	PlayMovieFile(p_name, p_loop);
	cMemorySystem::GetMemorySys()->m_UseCrt = 0;

	for (i = 4; i > 0; i--) {
		gpRenderer->EraseBackSurface(7);
		gpRenderer->DisplayBackSurface();
	}
}

// Out of line: the vtable slots point at the extern copies of these bodies, not the inline ones.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cGmMoviePlayer::StopVideo() {}
// FUNCTION: LEGORACERS2 0x473140 FOLDED
int cGmMoviePlayer::IsVideoPlaying() { return 0; }
