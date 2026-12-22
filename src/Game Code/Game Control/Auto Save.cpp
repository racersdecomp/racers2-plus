// PLUS: autosave (Auto Save.h). The original saves only where Sparky offers it, at a jump point. This writes the same file
// whenever the adventure's progress changes: golden bricks, bonus games and their rewards, race results, a new world, a
// new car. The first write of a run keeps the file it replaces as GameSave.bak. "/noautosave" turns it off.

#include "Game Code/Game Control/Auto Save.h"

#include "Engine/Render/Overlay.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Render/Screen Shape.h"
#include "Engine/Render/Texture Blend.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Story Control.h"
#include "platform/Platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace AutoSave
{
namespace
{

sSaveData s_baseline;
int s_haveBaseline;
int s_requested;
int s_backedUp;
int s_newGame;   // not yet written since a new game was started
int s_settled;   // frames in a world before the baseline is taken
unsigned int s_shownAt; // the icon's first frame; 0: not yet drawn
int s_showing;

int Enabled()
{
	static int s_enabled = -1;
	if (s_enabled < 0) {
		// a replayed run (the tests) writes nothing unless asked to
		s_enabled = !HasCommandLineSwitch("/noautosave") && (!getenv("LR2_REPLAY") || HasCommandLineSwitch("/autosave"));
	}
	return s_enabled;
}

// What a save is for: the story block without what changes on the way from place to place.
void Progress(sSaveData& p_out)
{
	memcpy((void*) &p_out, (const void*) static_cast<sSaveData*>(gTheGameManager.pStoryManager), sizeof(sSaveData));
	p_out.m_StoryScript = 0;
	p_out.m_FinishAction = 0;
	p_out.m_TargetJumpPoint = 0;
	p_out.m_FoyerStartSlot = 0;
	p_out.m_DifficultyOffset = 0;
	p_out.m_CheckSum = 0;
}

// In a world that has been loaded, and nothing half done: a file saved here loads.
int Settled()
{
	eGameStateType state = gTheGameManager.GameState;
	if (!gpRaceData || !gpRaceData->AdventureMode || gpRaceData->GameType == tGameTypeNetwork || !gTheGameManager.Waiting
		|| (state != tGSFoyer && state != tGSRace && state != tGSBonus)) {
		return 0;
	}
	cStoryManager* story = gTheGameManager.pStoryManager;
	// between worlds the new world's car is not built yet
	return story && story->m_Valid && story->m_FinishAction != tStoryFinishNewWorld
		&& story->m_FinishAction != tStoryFinishVisitedWorld && story->m_FinishAction != tStoryFinishLoadedGame;
}

// Copies the save to p_path + p_suffix. 1: done, or there is no save.
int KeepOld(const char* p_path, const char* p_suffix)
{
	static unsigned char s_old[0x9df0];
	Platform::sFile* file = Platform::FileOpen(p_path, Platform::eOpen_Read);
	if (!file) {
		return 1; // nothing to keep; our own file must not pass for the old one later
	}
	int size = Platform::FileRead(file, s_old, sizeof(s_old));
	Platform::FileClose(file);
	char backup[1100];
	snprintf(backup, sizeof(backup), "%s%s", p_path, p_suffix);
	return size == (int) sizeof(s_old) && Platform::SaveFile(backup, s_old, sizeof(s_old));
}

int Write()
{
	gTheGameManager.pStoryManager->SaveStoryData();
	memset(LoadSaveDataBuffer, 0, sizeof(LoadSaveDataBuffer));
	gTheGameManager.pSecondaryManager->CopyDataToSaveToBuffer();
	char path[1024];
	gTheGameManager.GetUserDataPath(path, 0, sizeof(path));
	strcat(path, "\\");
	strcat(path, g_savedGamesDir);
	Platform::MakeDirectory(path);
	strcat(path, "\\");
	strcat(path, g_saveFileName);
	if (!s_backedUp) {
		s_backedUp = KeepOld(path, ".bak");
	}
	// a new game replaces the adventure that was saved: that one is kept until the next new game
	if (s_newGame) {
		s_newGame = !KeepOld(path, ".previous");
	}
	return Platform::SaveFile(path, &LoadSaveDataBuffer, 0x9df0);
}

// A rectangle of one colour, in fractions of the viewport's 4:3 part.
void Block(float p_x, float p_y, float p_width, float p_height, unsigned int p_colour, cTextureBlends& p_state)
{
	sOverlayProps quad;
	quad.Texture = cTextureRect(-1, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
	quad.Transparency = tAdditiveAlpha;
	quad.Colour = p_colour;
	quad.Positions[0] = sPoint(p_x, p_y);
	quad.Positions[1] = sPoint(p_x + p_width, p_y + p_height);
	cRenderer::Instance()->RenderOverlay(&quad, p_state);
}

// The loading screen's brick (its "equaliser <world>.tga"): a flat square with two short studs, a colour per world.
// The same shapes in the same proportions, drawn here because that art is only loaded while loading.
unsigned int BrickColour()
{
	switch (gpRaceData->WorldID) { // 0xRRGGBB
	case tWorldSandyBay:
		return 0x0094ff;
	case tWorldArctic:
	case tWorldMars:
		return 0xff9800;
	case tWorldDino:
		return 0xcfd94a;
	case tWorldXalax:
		return 0xff6565;
	default:
		return 0xcbcbcb;
	}
}

// The brick standing on p_bottom, p_squash times its height (and as much wider).
void Brick(float p_centre, float p_bottom, float p_squash, unsigned int p_colour, cTextureBlends& p_state)
{
	const float side = 0.052f; // of the width; the art's body is 40 x 40 texels
	float width = side * (2.0f - p_squash);
	float texelX = width / 40.0f;
	float texelY = side * (4.0f / 3.0f) * p_squash / 40.0f;
	float left = p_centre - width * 0.5f;
	float top = p_bottom - 40.0f * texelY;
	Block(left, top, width, 40.0f * texelY, p_colour, p_state);
	for (int i = 0; i < 2; i++) {
		Block(left + (3.0f + i * 20.0f) * texelX, top - 8.0f * texelY, 14.0f * texelX, 6.0f * texelY, p_colour, p_state);
	}
}

} // namespace

void Request()
{
	s_requested = 1;
}

void NewBaseline(int p_newGame)
{
	s_newGame = p_newGame;
	s_settled = 0;
	s_haveBaseline = 0;
	s_requested = 0;
}

void Update()
{
	if (!Enabled() || !Settled()) {
		return;
	}
	static sSaveData s_now;
	Progress(s_now);
	// a new game still changes its unlocks in its first moments in the world: that is not progress
	if (!s_haveBaseline) {
		if (++s_settled < 90 && !s_requested) {
			return;
		}
		memcpy((void*) &s_baseline, (const void*) &s_now, sizeof(s_now));
		s_haveBaseline = 1;
	}
	if (!s_requested && !memcmp((const void*) &s_now, (const void*) &s_baseline, sizeof(s_now))) {
		return;
	}
	memcpy((void*) &s_baseline, (const void*) &s_now, sizeof(s_now)); // a failed write waits for the next change
	s_requested = 0;
	if (Write()) {
		s_showing = 1;
		s_shownAt = 0;
	}
}

// A brick hops in the bottom right corner and squashes as it lands.
void Draw()
{
	if (!s_showing) {
		return;
	}
	unsigned int now = Platform::Milliseconds();
	if (!s_shownAt) {
		s_shownAt = now ? now : 1; // timed from the first time it is seen, not from a save behind a loading screen
	}
	const unsigned int showFor = 2600, fade = 400, cycle = 750;
	unsigned int age = now - s_shownAt;
	if (age >= showFor) {
		s_showing = 0;
		return;
	}
	unsigned int alpha = showFor - age < fade ? (showFor - age) * 255 / fade : 255;

	float t = (float) (age % cycle) / (float) cycle;
	float lift = 0.0f;
	float squash = 1.0f;
	if (t < 0.7f) {
		float air = t / 0.7f;
		lift = 0.055f * 4.0f * air * (1.0f - air);
	}
	else {
		float ground = (t - 0.7f) / 0.3f;
		squash = 1.0f - 0.2f * 4.0f * ground * (1.0f - ground);
	}

	cTextureBlends state;
	state.Reset(1);
	state.AddLayer(0, -1, 0, 0);
	ScreenShape::Side() = 1; // out to a wide screen's edge, and in by the UI offset, as the map is
	ScreenShape::Rise() = 1;
	Brick(0.962f, 0.975f - lift, squash, (alpha << 24) | BrickColour(), state);
	ScreenShape::Side() = 0;
	ScreenShape::Rise() = 0;
}

} // namespace AutoSave
