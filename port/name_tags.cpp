// PLUS: name_tags.h.
#include "Engine/Vehicles/AI System.h"
#include "Engine/Collision/scShell.h" // PLUS
#include "gfx/Vr.h"
#include "port/cockpit.h"
#include "Game Code/Game Control/Race Start.h"
#include "port/name_tags.h"
#include "port/player_name.h"
#include "port/tour_shop.h"

#include "Engine/Core/Net Play.h"
#include "Engine/Core/maths.h"
#include "Engine/Objects/Pause.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Render/Screen Shape.h"
#include "Engine/Render/Sub Frame.h"
#include "Engine/Render/Texture Blend.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Plus Settings.h"
#include "Game Code/Overlay/Text Box.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Game Control/Tour Control.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Game Objects/Plus Special.h"
#include "Game Code/Overlay/Font.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Game Code/Overlay/hud.h"

#include <math.h>
#include <new>
#include <stdio.h>

int HudSide(const void* p_element, float p_x, float p_y, int& p_rise); // hud.cpp

namespace NameTags
{
namespace
{
enum { c_racers = 8 };
const float c_near = 18.0f, c_far = 100.0f;    // from near to far they get smaller
const float c_clear = 110.0f, c_gone = 280.0f; // ... and from clear to gone they fade
const float c_scale = 0.35f, c_farScale = 0.24f;
const float c_most = 2.7f; // heights that one is moved up at most to be clear of the others: of a crowd only the nearest have theirs

struct sTag {
	char name[PlayerName::c_shownSize];
	float x, y;     // the middle of its lower side, in parts of the 4:3 picture that 2D has in this view
	float distance;
	float width, height, scale;
	float lowest; // y before it was moved up for the others
};

float Between(float p_value, float p_from, float p_to) // 0 to 1
{
	float at = (p_value - p_from) / (p_to - p_from);
	return at < 0.0f ? 0.0f : at > 1.0f ? 1.0f : at;
}

cTextString* String()
{
	static double s_memory[(sizeof(cTextString) + 7) / 8]; // of its own: the game's texts are among what a rollback puts back
	static cTextString* s_string;
	if (!s_string) {
		s_string = new (s_memory) cTextString;
	}
	return s_string;
}

// The race's own HUD in this view, while there is racing to be seen: it knows whose view it is.
cHUD* ThisView()
{
	cHUDManager* huds = gTheGameManager.pHUDManager;
	for (int i = 0; huds && i < huds->NumHUDs; i++) {
		cHUD* hud = huds->pHUDs[i];
		if (hud && hud->pCamera == gpCurrentCamera && hud->pRacer && (hud->HudState == HUDStateStartRace || hud->HudState == HUDStateNormal)) {
			return hud;
		}
	}
	return 0;
}

// The players' names here are the ones they gave in the menus.
void Local(int p_racer, char (&p_name)[PlayerName::c_shownSize])
{
	char name[10];
	const wchar_t* from = gpGameData->m_PlayerName[p_racer].Chars;
	int i = 0;
	for (; i < 9 && from[i]; i++) {
		name[i] = from[i] < 0x100 ? (char) from[i] : ' ';
	}
	name[i] = 0;
	char clean[PlayerName::c_size];
	PlayerName::Clean(clean, name, i);
	PlayerName::Plain(p_name, clean, p_racer + 1);
}

// Of the car's top over its middle. (PlusSpecial::Bounds needs the bricks of the menus, which a race has not.)
float Height(int p_racer, const cLegoCar* p_car)
{
	const sBrickCreationWrapper& bricks = gpRaceData->RacerData[p_racer].Bricks;
	float lookUp, eyeUp;
	PlusSpecial::Camera(p_car, lookUp, eyeUp); // which is over the back of the tall ones
	float height = PlusSpecial::KindOf(bricks) >= 0 ? 4.0f + (lookUp > eyeUp ? lookUp : eyeUp) : 4.0f;
	return height < 4.0f ? 4.0f : height > 24.0f ? 24.0f : height;
}

// Where a point is in this view's 2D. 0: behind the camera, or not in the picture.
int Project(const Vector& p_from, sTag& p_tag, float p_marginX, float p_marginY)
{
	const cCamera* camera = gpCurrentCamera;
	Vector local = p_from;
	local -= camera->RenderPos;
	p_tag.distance = local.GetLength();
	Matrix turn, back;
	turn = camera->RenderOri;
	back.Transpose(turn);
	local *= back;
	if (!(local.z > 1.0f)) {
		return 0;
	}
	if (Tour::Mirrored()) {
		local.x = -local.x;
	}
	float x = 0.5f + local.x * 0.5f / (tanf(camera->HorizFOV * 0.5f) * local.z);
	float y = 0.5f - local.y * 0.5f / (tanf(camera->VertFOV * 0.5f) * local.z);
	if (!(x >= 0.0f && x <= 1.0f && y >= 0.0f && y <= 1.0f)) {
		return 0;
	}
	p_tag.x = x * (1.0f + 2.0f * p_marginX) - p_marginX;
	p_tag.y = y * (1.0f + 2.0f * p_marginY) - p_marginY;
	return 1;
}
int Shown(const sTag& p_tag, float p_marginY)
{
	return p_tag.lowest - p_tag.y < c_most * p_tag.height && p_tag.y - p_tag.height >= -p_marginY;
}
// VR: the weapon ring left of the car, the boost bricks over it, the map to its right: things of a size beside the car, at
// its own distance, found every frame where the car is drawn.
Vr::sPlacing s_cards; // the active cards', below the car
int s_docked;

// The place, the times and the speed: where they were on the panel, at this much of their size.
const float c_statsSize = 0.7f;

// p_depth: how far off the rest of the docked HUD is, which they are set out at too; p_view: 2 tan of half the view's angle.
// Where they are and how large stays what it was on the panel, which is 4:3 and as wide as it is far off.
void SmallerStats(cHUD* p_hud, float p_depth, float p_view)
{
	cTextString* texts[9] = {p_hud->pStrings[0]};
	for (int i = 1; i < 9; i++) {
		texts[i] = p_hud->pStrings[3 + i]; // 4 to 11
	}
	float left = 1.0f, top = 1.0f, right = 0.0f, bottom = 0.0f;
	auto take = [&](float p_x, float p_y) {
		left = p_x < left ? p_x : left;
		right = p_x > right ? p_x : right;
		top = p_y < top ? p_y : top;
		bottom = p_y > bottom ? p_y : bottom;
	};
	for (cTextString* text : texts) {
		if (p_hud->m_manager->HUDMode == HUDModeBonusGame && text == p_hud->pStrings[6]) {
			continue; // the score: DockBonus's
		}
		if (text && text->Text[0]) {
			take(text->Desc.Position.m_X, text->Desc.Position.m_Y);
			take(text->Desc.Position.m_X + text->StringWidth, text->Desc.Position.m_Y);
		}
	}
	for (int i = 10; i <= 13; i++) { // the speed's digits, the place's big one
		if (p_hud->pOverlays[i]) {
			take(p_hud->pOverlays[i]->Desc.Positions[0].m_X, p_hud->pOverlays[i]->Desc.Positions[0].m_Y);
			take(p_hud->pOverlays[i]->Desc.Positions[1].m_X, p_hud->pOverlays[i]->Desc.Positions[1].m_Y);
		}
	}
	if (right <= left) {
		return;
	}
	Vr::sPlacing placing = {p_depth, 0, {(left + right) * 0.5f, (top + bottom) * 0.5f}, {0, 0}, c_statsSize * 0.75f / p_view};
	placing.m_to[0] = 0.5f + (placing.m_from[0] - 0.5f) / p_view;
	placing.m_to[1] = 0.5f + (placing.m_from[1] - 0.5f) * 0.75f / p_view;
	for (cTextString* text : texts) {
		if (p_hud->m_manager->HUDMode == HUDModeBonusGame && text == p_hud->pStrings[6]) {
			continue; // the score: DockBonus's
		}
		if (text) {
			Vr::Place(text, placing);
		}
	}
	for (int i = 10; i <= 13; i++) {
		if (p_hud->pOverlays[i]) {
			Vr::Place(&p_hud->pOverlays[i]->Desc, placing);
		}
	}
}

// The bonus game's, as the race's: the score to the car's left with what is carried above it, its map (with what is on
// it, and no larger than the race's) to the right.
void DockBonus(cHUD* p_hud, Vr::sPlacing p_placing, float p_right, float p_mapSize)
{
	const float c_mapScale = 0.55f, c_above = 0.07f; // the map is the larger picture; the carried row's height over the score
	const sOverlayProps& score = p_hud->pOverlays[35]->Desc;
	p_placing.m_from[0] = (score.Positions[0].m_X + score.Positions[1].m_X) * 0.5f;
	p_placing.m_from[1] = (score.Positions[0].m_Y + score.Positions[1].m_Y) * 0.5f;
	Vr::Place(&score, p_placing);
	if (p_hud->pStrings[6]) {
		Vr::Place(p_hud->pStrings[6], p_placing);
	}
	Vr::sPlacing carried = p_placing;
	const sOverlayProps& first = p_hud->pOverlays[36]->Desc;
	const sOverlayProps& last = p_hud->pOverlays[40]->Desc;
	carried.m_from[0] = (first.Positions[0].m_X + last.Positions[1].m_X) * 0.5f;
	carried.m_from[1] = (first.Positions[0].m_Y + first.Positions[1].m_Y) * 0.5f;
	carried.m_to[1] -= c_above;
	for (int i = 36; i <= 40; i++) {
		Vr::Place(&p_hud->pOverlays[i]->Desc, carried);
	}
	const sOverlayProps& map = p_hud->pOverlays[34]->Desc;
	p_placing.m_from[0] = (map.Positions[0].m_X + map.Positions[1].m_X) * 0.5f;
	p_placing.m_from[1] = (map.Positions[0].m_Y + map.Positions[1].m_Y) * 0.5f;
	p_placing.m_to[0] = p_right;
	p_placing.m_scale = p_mapSize * c_mapScale;
	Vr::Place(&map, p_placing);
	for (int i = 41; i < 59; i++) {
		if (p_hud->pOverlays[i]) {
			Vr::Place(&p_hud->pOverlays[i]->Desc, p_placing);
		}
	}
}

void PlaceBox(cTextBox* p_box, const Vr::sPlacing& p_placing)
{
	for (cOverlay* overlay : p_box->pOverlay) {
		if (overlay) {
			Vr::Place(&overlay->Desc, p_placing);
		}
	}
	if (p_box->pNameString) {
		Vr::Place(p_box->pNameString, p_placing);
	}
	for (cTextString* text : p_box->pString) {
		if (text) {
			Vr::Place(text, p_placing);
		}
	}
}

// A speech box goes above the car, wherever the car's camera is in the world: in a race, a bonus game or out driving.
void DockSpeech()
{
	cTextBoxManager* manager = gTheGameManager.pTextBoxManager;
	cTextBox* box = manager ? manager->Boxes[0] : 0;
	cHUDManager* huds = gTheGameManager.pHUDManager;
	cHUD* hud = 0;
	for (int i = 0; box && huds && i < huds->NumHUDs; i++) {
		if (huds->pHUDs[i] && huds->pHUDs[i]->pCamera == gpCurrentCamera && huds->pHUDs[i]->pRacer) {
			hud = huds->pHUDs[i];
		}
	}
	cObject* car = hud ? (cObject*) hud->pRacer->GetCurrentMobile() : 0;
	if (!car || !car->pPhysicsObject || !box->Active || !box->pOverlay[0] || !box->pOverlay[2]) {
		return;
	}
	Vector local = *car->pPhysicsObject->GetPosition();
	const cCamera* camera = gpCurrentCamera;
	local -= camera->RenderPos;
	Matrix turn, back;
	turn = camera->RenderOri;
	back.Transpose(turn);
	local *= back;
	const float left = box->pOverlay[0]->Desc.Positions[0].m_X, right = box->pOverlay[2]->Desc.Positions[1].m_X;
	const int seated = Cockpit::Seated(camera);
	if (!(right > left) || (!seated && !(local.z > 1.0f))) {
		return;
	}
	if (Tour::Mirrored()) {
		local.x = -local.x;
	}
	if (seated) { // the car is all about: ahead, a little up
		const float view = 2.0f * tanf(camera->HorizFOV * 0.5f);
		const Vr::sPlacing ahead = {12.0f, 0, {(left + right) * 0.5f, box->pOverlay[2]->Desc.Positions[1].m_Y},
			{0.5f, 0.5f - 0.08f / view}, fminf(0.4f / view / (right - left), 1.0f)};
		PlaceBox(box, ahead);
		return;
	}
	const float c_wide = 5.0f, c_above = 2.0f; // units: the box's width, its lower edge over the wheels' middle
	const float perX = 0.5f / (tanf(camera->HorizFOV * 0.5f) * local.z);
	const float perY = 0.5f / (tanf(camera->VertFOV * 0.5f) * local.z);
	Vr::sPlacing placing = {local.z, 0, {(left + right) * 0.5f, box->pOverlay[2]->Desc.Positions[1].m_Y},
		{0.5f + local.x * perX, 0.5f - (local.y + c_above) * perY}, fminf(c_wide * perX / (right - left), 1.0f)};
	PlaceBox(box, placing);
}

// Half the car's width in units, of its pieces as it was built (the wheels' places are the same on every car).
float HalfWidth(const cLegoCar* p_car)
{
	const cCarShellManager* shells = p_car->m_pShellManager;
	const float half = shells ? shells->m_plusHalfWidth : 0.0f;
	return half > 1.1f && half < 7.0f ? half : 1.1f;
}

void Dock()
{
	s_docked = 0;
	if (Vr::Wanted()) {
		DockSpeech();
	}
	cHUD* hud = Vr::Wanted() ? ThisView() : 0;
	cObject* car = hud ? (cObject*) hud->pRacer->GetCurrentMobile() : 0;
	cAtomPhysics* body = car ? car->pPhysicsObject : 0;
	const int bonus = body && hud->m_manager->HUDMode == HUDModeBonusGame && hud->pOverlays[34];
	if (!body || (!bonus && (hud->m_manager->HUDMode != HUDModeRace || !hud->pOverlays[14] || !hud->pOverlays[17]))) {
		return;
	}
	Vector before;
	Quaternion unused;
	Vector at = *body->GetPosition();
	body->GetOldPQ(&before, &unused);
	before -= at;
	before *= SubFrame::Back();
	at += before;
	const cCamera* camera = gpCurrentCamera;
	Vector local = at;
	local -= camera->RenderPos;
	Matrix turn, back;
	turn = camera->RenderOri;
	back.Transpose(turn);
	local *= back;
	const int seated = Cockpit::Seated(camera);
	if (!seated && !(local.z > 1.0f)) {
		return;
	}
	if (Tour::Mirrored()) {
		local.x = -local.x;
	}
	float marginX = 0.0f, marginY = 0.0f;
	if (ScreenShape::Get() && ScreenShape::Tiles(camera->WindowCoords.Width)) {
		float width = (float) camera->WindowCoords.Width, height = (float) camera->WindowCoords.Height;
		ScreenShape::Fit(marginX, marginY, width, height);
		marginX /= width;
		marginY /= height;
	}
	// In the seat (cockpit.h) there is no car to be beside: the things lie on the dash, at the tangents of fixed angles from
	// straight ahead, c_dash units off; the times and speed stay as high and as wide as ever, further off.
	const float c_dash = 2.0f, c_aside = 0.36f, c_below = 0.52f, c_cardsBelow = 0.72f, c_larger = 1.35f;
	const float depth = seated ? c_dash : local.z;
	const float perX = 0.5f / (tanf(camera->HorizFOV * 0.5f) * depth) * (1.0f + 2.0f * marginX);
	const float perY = 0.5f / (tanf(camera->VertFOV * 0.5f) * depth) * (1.0f + 2.0f * marginY);
	const float view = 2.0f * tanf(camera->HorizFOV * 0.5f);
	const float middleX = seated ? 0.5f : 0.5f + local.x * perX;
	// The weapon ring's bottom level with the wheels' middle.
	const float middleY = seated ? 0.5f + c_below / view : 0.5f - local.y * perY;
	const float beside = seated ? c_aside * depth : 2.7f; // units to either side
	SmallerStats(hud, seated ? 3.0f * c_dash : local.z, view);

	const float mapSize = seated ? 0.26f : 2.4f / local.z;
	Vr::sPlacing placing = {depth, 0, {0, 0}, {middleX - beside * perX, middleY}, c_statsSize * 0.75f / view * (seated ? c_larger : 1.0f)};
	// Further out beside a wide vehicle: each side's inner edge clear of it. (x in a panel is scaled 4/3 of y.)
	const float clear = seated ? 0.0f : (HalfWidth((const cLegoCar*) car) + 0.5f) * perX;
	const sOverlayProps& map = hud->pOverlays[bonus ? 34 : 17]->Desc;
	const float mapHalf = (map.Positions[1].m_X - map.Positions[0].m_X) * 0.5f * mapSize * (bonus ? 0.55f : 1.0f) * 4.0f / 3.0f;
	const float rightX = middleX + fmaxf(beside * perX, clear + mapHalf);
	const sPoint weapon = *hud->m_manager->GetHUDPosition(0xc);
	const sPoint ring = *hud->m_manager->GetHUDPosition(0xd);
	const float leftX = middleX - fmaxf(beside * perX, clear + ring.m_X * 0.5f * placing.m_scale * 4.0f / 3.0f);
	placing.m_to[0] = leftX;
	if (bonus) {
		DockBonus(hud, placing, rightX, mapSize);
		return;
	}
	placing.m_from[0] = weapon.m_X + ring.m_X * 0.5f;
	placing.m_from[1] = weapon.m_Y + ring.m_Y * 0.5f;
	for (int i = 14; i <= 15; i++) {
		Vr::Place(&hud->pOverlays[i]->Desc, placing);
	}
	const sPoint bricks = *hud->m_manager->GetHUDPosition(6);
	const sPoint row = *hud->m_manager->GetHUDPosition(7);
	placing.m_from[0] = bricks.m_X + row.m_X * 0.5f;
	placing.m_from[1] = bricks.m_Y + row.m_Y * 0.5f;
	placing.m_to[1] = middleY - (ring.m_Y + row.m_Y) * 0.5f * placing.m_scale - 0.005f;
	for (int i = 3; i <= 8; i++) {
		Vr::Place(&hud->pOverlays[i]->Desc, placing);
	}
	placing.m_scale = mapSize;
	placing.m_from[0] = (map.Positions[0].m_X + map.Positions[1].m_X) * 0.5f;
	placing.m_from[1] = (map.Positions[0].m_Y + map.Positions[1].m_Y) * 0.5f;
	placing.m_to[0] = rightX;
	placing.m_to[1] = middleY;
	for (int i = 17; i < 26; i++) {
		if (hud->pOverlays[i]) {
			Vr::Place(&hud->pOverlays[i]->Desc, placing);
		}
	}
	// The homing missile's "targeting" line under the weapon.
	cTextString* target = hud->pStrings[15];
	if (target && target->Text[0]) {
		placing.m_from[0] = target->Desc.Position.m_X + target->StringWidth * 0.5f;
		placing.m_from[1] = target->Desc.Position.m_Y;
		placing.m_to[0] = leftX;
		placing.m_to[1] = middleY + ring.m_Y * 0.5f * placing.m_scale + 0.005f;
		Vr::Place(target, placing);
	}
	// And the cards' row (DrawCards, its middle near the picture's foot) under the car.
	s_cards = placing;
	s_cards.m_from[0] = 0.5f;
	s_cards.m_from[1] = 0.945f;
	s_cards.m_to[0] = middleX;
	s_cards.m_to[1] = seated ? 0.5f + c_cardsBelow / view : middleY + 1.8f * perY;
	s_docked = 1;
}
} // namespace

int On()
{
	return !PlusSettings::Original() && PlusSettings::Get(PlusSettings::eNameTags) != 0;
}

void Set(int p_on)
{
	PlusSettings::Set(PlusSettings::eNameTags, p_on != 0);
}

void DrawDrop()
{
	Dock(); // VR, before any of them is drawn
	cFont* font = gTheGameManager.pFontManager ? gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle] : 0;
	cRaceManager* race = gTheGameManager.pRaceManager;
	if (!font || !gpCurrentCamera->bViewObjects || !race || race->m_IsReplay) {
		return;
	}
	cHUD* hud = ThisView();
	const char* name;
	float left;
	if (!hud || !hud->pOverlays[14] || !Tour::DropState(hud->pRacer, name, left)) {
		return;
	}
	// The weapon ring's place and size in this view; ours is to its right, both standing on one line.
	const sPoint at = *hud->m_manager->GetHUDPosition(0xc);
	const sPoint size = *hud->m_manager->GetHUDPosition(0xd);
	const sPoint small(size.m_X * 0.6f, size.m_Y * 0.6f);
	const sPoint corner(at.m_X + size.m_X * 1.05f, at.m_Y + size.m_Y - small.m_Y);
	const eOverlayCamera view = (eOverlayCamera) gpCurrentCamera->ViewOverlaysType;
	ScreenShape::Side() = HudSide(hud->pOverlays[14], at.m_X, at.m_Y, ScreenShape::Rise()); // wide screens: where that ring goes

	// The ring's own pictures: empty (7), and from all red (15) to nearly none (20).
	int frame = 7;
	if (left > 0.0f) {
		const int gone = (int) ((1.0f - left) * 6.0f);
		frame = 15 + (gone < 0 ? 0 : gone > 5 ? 5 : gone);
	}
	sOverlayProps ring;
	ring.Texture = *gTheGameManager.pOverlayTextureManager->GetTextureRect(frame);
	ring.Transparency = tAdditiveAlphaOptimised;
	ring.Colour = cBGRA(0xffffffffu);
	ring.OverlayCamera = view;
	ring.ClipWindow[0] = sPoint(0.0f, 0.0f);
	ring.ClipWindow[1] = sPoint(1.0f, 1.0f);
	ring.Positions[0] = corner;
	ring.Positions[1] = sPoint(corner.m_X + small.m_X, corner.m_Y + small.m_Y);
	cTextureBlends picture;
	picture.Reset(1);
	picture.AddLayer(0, ring.Texture.Page, 0, 0);
	Vr::sPlacing placing; // PLUS: VR: it goes with the weapon ring, without its label
	const int placed = Vr::Wanted() && Vr::Placed(&hud->pOverlays[14]->Desc, &placing);
	if (placed) {
		Vr::Place(&ring, placing);
	}
	cRenderer::Instance()->RenderOverlay(&ring, picture);
	if (placed) {
		ScreenShape::Side() = 0;
		ScreenShape::Rise() = 0;
		return;
	}

	wchar_t line[96];
	int length = 0;
	for (int i = 0; name[i]; i++) {
		line[length++] = name[i];
	}
	line[length] = 0;

	sTextStringProps props;
	props.m_font = font;
	props.TextFlags = 8;
	props.OverlayCamera = view;
	props.ClipWindow[0] = sPoint(0.0f, 0.0f);
	props.ClipWindow[1] = sPoint(1.0f, 1.0f);
	props.Scale = 0.35f;
	props.Colour = cBGRA(left > 0.0f ? 0x90ffffffu : 0xffffd820u);
	const int low = view != tOverlayCameraFull && gOverlayManager.m_bSplitScreenHorizontal; // the view is half as high
	const float tall = font->GetHeight() * props.Scale * (low ? 2.0f : 1.0f);
	cTextString* text = String();
	text->Flags = 3;
	text->Desc = props;
	text->SetText(line, 8, 0.0f);
	text->SetPosition(sPoint(corner.m_X + small.m_X + 0.008f + text->StringWidth * 0.5f, corner.m_Y + (small.m_Y - tall) * 0.5f), 1);
	cTextureBlends letters;
	letters.Reset(1);
	letters.AddLayer(0, 0, 0, 0);
	text->Render(letters);
	ScreenShape::Side() = 0;
	ScreenShape::Rise() = 0;
}

namespace
{
int s_hideCards;
}

void HideCards(int p_hide)
{
	s_hideCards = p_hide;
}

void DrawCards()
{
	cFont* font = gTheGameManager.pFontManager ? gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle] : 0;
	cRaceManager* race = gTheGameManager.pRaceManager;
	if (!font || !gpCurrentCamera->bViewObjects || !Tour::Active() || !race || race->m_IsReplay || s_hideCards || gPauseMode.m_Paused || Flyover::Flying()) {
		return;
	}
	cHUD* hud = ThisView();
	const int player = hud ? Tour::Player(hud->pRacer) : -1;
	if (player < 0) {
		return;
	}
	int held[tTourCardCount], count = 0, i;
	for (i = Tour::Stats; i < tTourCardCount; i++) {
		if (Tour::Cards(i, player)) {
			held[count++] = i;
		}
	}
	if (!count) {
		return;
	}
	const eOverlayCamera view = (eOverlayCamera) gpCurrentCamera->ViewOverlaysType;
	const int low = view != tOverlayCameraFull && gOverlayManager.m_bSplitScreenHorizontal; // the view is half as high
	const float tall = low ? 2.0f : 1.0f;
	const float step = count > 8 ? 0.46f / (float) count : 0.058f, width = step * 0.72f;
	cTextureBlends flat, letters;
	flat.Reset(1);
	flat.AddLayer(0, -1, 0, 0);
	letters.Reset(1);
	letters.AddLayer(0, 0, 0, 0);
	cTextString* text = String();
	sTextStringProps props;
	props.m_font = font;
	props.TextFlags = 8;
	props.OverlayCamera = view;
	props.ClipWindow[0] = sPoint(0.0f, 0.0f);
	props.ClipWindow[1] = sPoint(1.0f, 1.0f);
	props.Scale = count > 8 ? 0.2f : 0.24f;
	if (s_docked) {
		Vr::Under(&s_cards);
	}
	for (i = 0; i < count; i++) {
		char value[Tour::ValueLength];
		const int working = Tour::Working(hud->pRacer, held[i], value);
		// One that is working stands up, in full colour.
		const float left = 0.5f + step * ((float) i - 0.5f * (float) count) + (step - width) * 0.5f;
		const float high = width * 4.0f / 3.0f * tall, top = 0.985f - high - (working ? 0.012f * tall : 0.0f);
		sOverlayProps box;
		box.Texture = cTextureRect(-1, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
		box.Transparency = tAdditiveAlpha;
		box.OverlayCamera = view;
		box.ClipWindow[0] = sPoint(0.0f, 0.0f);
		box.ClipWindow[1] = sPoint(1.0f, 1.0f);
		const unsigned int colour = TourShop::CardColour(held[i]) & 0xffffffu;
		if (working) { // a yellow edge
			box.Colour = cBGRA(0xffffd820u);
			box.Positions[0] = sPoint(left - 0.003f, top - 0.004f * tall);
			box.Positions[1] = sPoint(left + width + 0.003f, top + high + 0.004f * tall);
			cRenderer::Instance()->RenderOverlay(&box, flat);
		}
		box.Colour = cBGRA((working ? 0xff000000u : 0x60000000u) | colour);
		box.Positions[0] = sPoint(left, top);
		box.Positions[1] = sPoint(left + width, top + high);
		cRenderer::Instance()->RenderOverlay(&box, flat);
		TourShop::DrawIcon(held[i], left + width * 0.12f, top + high * 0.12f, left + width * 0.88f, top + high * 0.88f,
			working ? 0xffffffffu : 0x70ffffffu, view);
		if (!value[0]) {
			continue;
		}
		props.Colour = cBGRA(working ? 0xffffd820u : 0xa0ffffffu);
		text->Flags = 3;
		text->Desc = props;
		text->SetText((unsigned char*) value, 8, 0.0f);
		text->SetPosition(sPoint(left + width * 0.5f, top - font->GetHeight() * props.Scale * tall - 0.004f), 1);
		text->Render(letters);
	}
	Vr::Under(0);
}

void Draw()
{
	cFont* font = gTheGameManager.pFontManager ? gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle] : 0;
	int online = NetRacers();
	if (!font || !gpCurrentCamera->bViewObjects || !On() || (!online && gpRaceData->GameType != tGameTypeSplitScreen)) {
		return;
	}
	cHUD* hud = ThisView();
	if (!hud) {
		return;
	}
	float marginX = 0.0f, marginY = 0.0f; // of the picture beside the part that 2D keeps to
	if (ScreenShape::Get() && ScreenShape::Tiles(gpCurrentCamera->WindowCoords.Width)) {
		float width = (float) gpCurrentCamera->WindowCoords.Width, height = (float) gpCurrentCamera->WindowCoords.Height;
		ScreenShape::Fit(marginX, marginY, width, height);
		marginX /= width;
		marginY /= height;
	}
	cTextString* text = String();
	sTextStringProps props;
	props.m_font = font;
	props.TextFlags = 8;
	props.OverlayCamera = (eOverlayCamera) gpCurrentCamera->ViewOverlaysType;
	props.ClipWindow[0] = sPoint(-marginX, -marginY);
	props.ClipWindow[1] = sPoint(1.0f + marginX, 1.0f + marginY);
	const int half = props.OverlayCamera != tOverlayCameraFull;
	const float tall = half && gOverlayManager.m_bSplitScreenHorizontal ? 2.0f : 1.0f; // a letter, in parts of a view that is so much lower
	text->Flags = 3;

	sTag tags[c_racers];
	int count = 0, i, k;
	for (i = 0; i < gpRaceData->NumberOfRacers && i < c_racers; i++) {
		cLegoRacer* racer = gpRaceData->m_pRacer[i];
		if (!racer || racer == hud->pRacer || racer->HasLeftRace() || (!online && (i > 1 || gpRaceData->RacerData[i].ControlType != tRacerControlHuman))) {
			continue;
		}
		cObject* car = (cObject*) racer->GetCurrentMobile();
		cAtomPhysics* body = car ? car->pPhysicsObject : 0;
		if (!body) {
			continue;
		}
		// Where it is drawn: between its last two ticks.
		Vector before;
		Quaternion unused;
		Vector at = *body->GetPosition();
		body->GetOldPQ(&before, &unused);
		before -= at;
		before *= SubFrame::Back();
		at += before;
		at.y += Height(i, (cLegoCar*) racer->GetCurrentMobile());
		sTag tag;
		if (!Project(at, tag, marginX, marginY) || tag.distance >= c_gone) {
			continue;
		}
		if (online) {
			snprintf(tag.name, sizeof(tag.name), "%s", gpNetplay->RacerName(i));
		}
		else {
			Local(i, tag.name);
		}
		tag.scale = c_scale + (c_farScale - c_scale) * Between(tag.distance, c_near, c_far);
		props.Scale = tag.scale;
		text->Desc = props;
		text->SetText((unsigned char*) tag.name, 8, 0.0f);
		tag.width = text->StringWidth;
		tag.height = font->GetHeight() * tag.scale * tall;
		// The nearest first.
		for (k = count++; k > 0 && tags[k - 1].distance > tag.distance; k--) {
			tags[k] = tags[k - 1];
		}
		tags[k] = tag;
	}
	const float padX = 0.008f * (half && tall == 1.0f ? 2.0f : 1.0f), padY = 0.004f * tall;
	for (i = 0; i < count; i++) {
		sTag& tag = tags[i];
		float top = -marginY + padY * 2.0f;
		if (tag.y - tag.height < top) {
			tag.y = top + tag.height;
		}
		tag.lowest = tag.y;
		// Over those of the cars nearer by.
		for (k = 0; k < i; k++) {
			const sTag& other = tags[k];
			if (Shown(other, marginY) && fabsf(tag.x - other.x) < (tag.width + other.width) * 0.5f + padX * 2.0f && tag.y > other.y - other.height - padY * 3.0f &&
				tag.y - tag.height < other.y + padY * 3.0f) {
				tag.y = other.y - other.height - padY * 3.0f;
				k = -1; // the ones before again: each step goes up, so this ends
			}
		}
	}
	for (i = count - 1; i >= 0; i--) {
		const sTag& tag = tags[i];
		if (!Shown(tag, marginY)) {
			continue;
		}
		float clear = 1.0f - Between(tag.distance, c_clear, c_gone);
		cTextureBlends state;
		state.Reset(1);
		state.AddLayer(0, -1, 0, 0);
		sOverlayProps box;
		box.Texture = cTextureRect(-1, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
		box.Transparency = tAdditiveAlpha;
		box.Colour = cBGRA((unsigned int) (112.0f * clear) << 24 | 0x101828u);
		box.OverlayCamera = props.OverlayCamera;
		box.ClipWindow[0] = props.ClipWindow[0];
		box.ClipWindow[1] = props.ClipWindow[1];
		box.Positions[0] = sPoint(tag.x - tag.width * 0.5f - padX, tag.y - tag.height - padY);
		box.Positions[1] = sPoint(tag.x + tag.width * 0.5f + padX, tag.y + padY);
		cRenderer::Instance()->RenderOverlay(&box, state);
		props.Colour = cBGRA((unsigned int) (255.0f * clear) << 24 | 0xffffffu);
		props.Scale = tag.scale;
		text->Desc = props;
		text->SetText((unsigned char*) tag.name, 8, 0.0f);
		text->SetPosition(sPoint(tag.x, tag.y - tag.height), 1);
		cTextureBlends letters;
		letters.Reset(1);
		letters.AddLayer(0, 0, 0, 0);
		text->Render(letters);
	}
}
} // namespace NameTags

namespace
{
const int c_points = 600;
Vector s_line[c_points + 1]; // the middle of the road, from the grid once round and back
float s_along[c_points + 1];
int s_line_count;

void BuildLine()
{
	s_line_count = 0;
	cLegoRacer* racer = (cLegoRacer*) gpRaceData->m_pRacer[0];
	cAISupervisor* road = racer ? racer->m_pAiSupervisor : 0;
	if (!road || road->m_Count < 1 || !road->m_Sections[0]) {
		return;
	}
	cAISection* section = road->m_Sections[0];
	int quad = 0;
	road->FindWhereIAm(&section, &quad, *((cGeneralMobile*) racer->GetCurrentMobile())->GetPosition());
	const cAISection* first = section;
	const int firstQuad = quad;
	int left = 0;
	while (s_line_count < c_points) {
		s_line[s_line_count++] = section->m_Quads[quad].m_Pos;
		if (++quad == 8) {
			quad = 0;
			int next = 0;
			for (int i = 0; i < 8; i++) {
				const int to = section->m_Next[i];
				if (to && road->m_Sections[to - 1] && (!next || !road->m_Sections[to - 1]->m_Shortcut)) {
					next = to;
					if (!road->m_Sections[to - 1]->m_Shortcut) {
						break;
					}
				}
			}
			if (!next) {
				break;
			}
			section = road->m_Sections[next - 1];
			left = 1;
		}
		if (left && section == first && quad >= firstQuad) {
			break;
		}
	}
	if (s_line_count < 2) {
		s_line_count = 0;
		return;
	}
	s_line[s_line_count] = s_line[0];
	s_along[0] = 0.0f;
	for (int i = 1; i <= s_line_count; i++) {
		Vector step = s_line[i];
		step -= s_line[i - 1];
		s_along[i] = s_along[i - 1] + step.GetLength();
	}
}

// The line at a distance from the grid, round and round, smoothed.
Vector At(float p_distance)
{
	Vector sum(0.0f, 0.0f, 0.0f);
	const float whole = s_along[s_line_count];
	for (int k = -3; k <= 3; k++) {
		float d = fmodf(p_distance + 7.0f * (float) k, whole);
		if (d < 0.0f) {
			d += whole;
		}
		int i = 1;
		while (i < s_line_count && s_along[i] < d) {
			i++;
		}
		const float span = s_along[i] - s_along[i - 1];
		Vector point = s_line[i - 1];
		Vector step = s_line[i];
		step -= point;
		point.AddScaled(step, span > 0.0f ? (d - s_along[i - 1]) / span : 0.0f);
		sum += point;
	}
	sum *= 1.0f / 7.0f;
	return sum;
}
} // namespace

float Flyover::Seconds()
{
	// The harness compares races with the original's frame for frame.
	if (getenv("LR2HOOK_LOG") || getenv("LR2HOOK_DOCS")) {
		return 0.0f;
	}
	const int type = gpRaceData->RaceType;
	return type == tRaceTypeLeague || type == tRaceTypeQuickRace || type == tRaceTypeArcade ? 8.0f : 0.0f;
}

// The flyover's stage of the start, or one just before it.
cStartOfRace* Flyover::Flying()
{
	cRaceManager* race = gTheGameManager.pRaceManager;
	if (gTheGameManager.GetGameState() != tGSRace || !race || race->m_State != tRaceManagerStateCountdown || race->m_IsReplay) {
		return 0;
	}
	cStartOfRace* start = race->m_pStartOfRace;
	return start && start->m_State <= tStartOfRaceStateFlyover && Flyover::Seconds() > 0.0f ? start : 0;
}

int Flyover::Camera(cCamera* p_camera)
{
	cStartOfRace* start = Flying();
	if (!start) {
		return 0;
	}
	const float time = start->m_State == tStartOfRaceStateFlyover ? start->m_Time : 0.0f;
	if (time < 0.1f || !s_line_count) {
		BuildLine();
	}
	if (!s_line_count || s_along[s_line_count] < 1.0f) {
		return 0;
	}
	const float u = time / Seconds(), eased = u * u * (3.0f - 2.0f * u);
	const float at = s_along[s_line_count] * (0.6f * u + 0.4f * eased);
	Vector eye = At(at - 28.0f), target = At(at + 30.0f);
	eye.y += 24.0f;
	target.y += 3.0f;
	p_camera->PointAtThereFromHere(eye, target, Vector(0.0f, 1.0f, 0.0f));
	p_camera->Zoom = 90.0f;
	return 1;
}

void Flyover::DrawTitle()
{
	cFont* font = gTheGameManager.pFontManager ? gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle] : 0;
	if (!font || !gpCurrentCamera->bViewObjects || !Flying()) {
		return;
	}
	static const char* const Worlds[5] = {"SANDY BAY", "ARCTIC", "DINO", "MARS", "XALAX"};
	char name[48];
	if (gpRaceData->TrackID == 5) {
		snprintf(name, sizeof(name), "%s BOSS", Worlds[gpRaceData->WorldID]);
	}
	else {
		snprintf(name, sizeof(name), "%s %d", Worlds[gpRaceData->WorldID], gpRaceData->TrackID);
	}
	char about[80] = "";
	if (Tour::Active()) {
		snprintf(about, sizeof(about), "RACE %d OF %d", Tour::Race(), gpRaceData->NumLeagueRaces);
	}
	const char* conditions = Tour::Now();
	const eOverlayCamera view = (eOverlayCamera) gpCurrentCamera->ViewOverlaysType;
	const float tall = view != tOverlayCameraFull && gOverlayManager.m_bSplitScreenHorizontal ? 2.0f : 1.0f;
	cTextureBlends letters;
	letters.Reset(1);
	letters.AddLayer(0, 0, 0, 0);
	cTextString* text = NameTags::String();
	sTextStringProps props;
	props.m_font = font;
	props.TextFlags = 8;
	props.OverlayCamera = view;
	props.ClipWindow[0] = sPoint(0.0f, 0.0f);
	props.ClipWindow[1] = sPoint(1.0f, 1.0f);
	const char* lines[3] = {about, name, conditions};
	const float scales[3] = {0.35f, 0.7f, 0.4f};
	float top = 0.68f;
	for (int i = 0; i < 3; i++) {
		if (!lines[i][0]) {
			continue;
		}
		props.Scale = scales[i];
		props.Colour = cBGRA(i == 2 ? 0xffffd820u : 0xffffffffu);
		text->Flags = 3;
		text->Desc = props;
		text->SetText((unsigned char*) lines[i], 8, 0.0f);
		text->SetPosition(sPoint(0.5f, top), 1);
		text->Render(letters);
		top += font->GetHeight() * props.Scale * tall + 0.005f;
	}
}
