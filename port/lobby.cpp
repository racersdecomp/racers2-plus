// PLUS: the multiplayer lobby (PLUS.md, NETWORKING.md "The lobby"): the checks on what the other side chose, and the
// page in the game's menu: mode and track (the host's), the car builder and driver builder, ready, leave, and both
// players' cars. port/netplay.cpp does the network and starts the races.
#include "Engine/Render/Camera.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Car Builder/Car Display.h"
#include "Game Code/Front End/Menu.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Front End/Select Car.h"
#include "Game Code/Front End/Select Racer.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"
#include "Game Code/Overlay/Font.h"

#include "lobby.h"

#include <stdio.h>
#include <string.h>

namespace
{
using namespace Lobby;

enum eRow { eRowMode, eRowTrack, eRowDriver, eRowCar, eRowReady, eRowLeave };
enum eBuilding { eBuildNothing, eBuildDriver, eBuildCar };

sState s_state;
eBuilding s_building;

// The page's models: the own car, the other car, the other driver.
cCarSelect* s_cars[2];
cMiniFigSelect* s_driver;
sBrickCreationWrapper s_shown[2];
int s_shownSet[2];
sCharacterInfo s_shownDriver;
int s_shownDriverSet;
char s_text[11][96]; // the menu keeps the pointers

int Held(const int* p_cards)
{
	int sum = 0;
	for (int i = 0; i < tTourCardCount; i++) {
		sum += p_cards[i];
	}
	return sum;
}

void Offered(int* p_offered)
{
	Tour::NetOffer(s_state.series.seed, s_state.series.round, s_state.host ? 0 : 1, s_state.me.cards, p_offered);
}

const char* const c_worlds[5] = {"SANDY BAY", "ARCTIC", "DINO", "MARS", "XALAX"};

int Finite(float p_value, float p_limit)
{
	return p_value >= -p_limit && p_value <= p_limit; // false for a NaN
}

int FiniteVector(const Vector& p_value)
{
	return Finite(p_value.x, 100.0f) && Finite(p_value.y, 100.0f) && Finite(p_value.z, 100.0f);
}

int ValidBricks(const sBrickCreationWrapper& p_car, cLegoUniqueBlocks* p_bricks)
{
	if (p_car.ActiveBricks < 1 || p_car.ActiveBricks > 0x24 || p_car.VersionNumber < 0 || p_car.VersionNumber > 0xff ||
		p_car.ChassisIndex < 0 || p_car.ChassisIndex >= 41 || !FiniteVector(p_car.CarMinBound) ||
		!FiniteVector(p_car.CarMaxBound)) {
		return 0;
	}
	for (int i = 0; i < p_car.ActiveBricks; i++) {
		const sBrickCreationInfo& brick = p_car.BrickData[i];
		if (brick.UniqueID < 0 || brick.UniqueID >= p_bricks->m_Count || brick.UniqueRotation < 0 ||
			brick.UniqueRotation > 3 || !FiniteVector(brick.Position)) {
			return 0;
		}
		const sUniqueBlockData& unique = p_bricks->m_Bricks[brick.UniqueID];
		// The last brick is the chassis, the car's body; no other one is.
		if (!unique.m_Variants[brick.UniqueRotation].m_pModel ||
			(unique.m_Category == tBrickTypeChassis) != (i == p_car.ActiveBricks - 1)) {
			return 0;
		}
	}
	return 1;
}

int ValidCharacter(const sCharacterInfo& p_who)
{
	cBodypartManager* parts = gTheGameManager.pBodypartManager;
	if (!parts || p_who.LegsID < 0 || p_who.LegsID >= parts->m_LegCount || p_who.HeadID < 0 || p_who.TorsoID < 0) {
		return 0;
	}
	if (p_who.FaceID == -1) {
		return p_who.HeadID < parts->m_AlienHeadCount && p_who.TorsoID < parts->m_AlienTorsoCount;
	}
	if (p_who.FaceID == -2) {
		return p_who.HeadID < parts->m_RamaHeadCount && p_who.TorsoID < parts->m_RamaTorsoCount;
	}
	// A human head's model must be one that is loaded ahead.
	return p_who.FaceID >= 0 && p_who.FaceID < parts->m_FaceGroupCount && p_who.HeadID < parts->m_HeadCount &&
		p_who.TorsoID < parts->m_TorsoCount && (parts->m_pHeads[p_who.HeadID].m_Flags & 1);
}

int s_changed; // a text was set again: it lost its size and place

void Set(cMenuManager* p_menu, int p_string, const char* p_text)
{
	char* to = s_text[p_string < 6 ? p_string : p_string - 3];
	if (strcmp(to, p_text) || !p_menu->pStrings[p_string]->Text[0]) {
		snprintf(to, sizeof(s_text[0]), "%s", p_text);
		p_menu->pStrings[p_string]->SetText((unsigned char*) to, 0, 0);
		s_changed = 1;
	}
}

void Rows(cMenuManager* p_menu)
{
	const sSeries& series = s_state.series;
	char text[96];
	static const char* const Modes[eModeCount] = {"SINGLE RACE", "LEAGUE", "TOUR"};
	snprintf(text, sizeof(text), "MODE: %s", Modes[series.mode]);
	Set(p_menu, eRowMode, text);
	if (SeriesRunning(series)) {
		const sRace& race = series.races[series.round];
		if (race.world == tWorldXalax && race.track == 5) {
			snprintf(text, sizeof(text), "RACE %d OF %d: ROCKET RACER", series.round + 1, series.count);
		}
		else {
			snprintf(text, sizeof(text), "RACE %d OF %d: %s %d", series.round + 1, series.count, c_worlds[race.world],
				race.track);
		}
	}
	else if (series.mode == eModeTour) {
		snprintf(text, sizeof(text), "FIVE RACES, ONE PER WORLD");
	}
	else if (series.mode == eModeLeague) {
		snprintf(text, sizeof(text), "WORLD: %s (4 RACES)", c_worlds[series.world]);
	}
	else {
		snprintf(text, sizeof(text), "TRACK: %s %d", c_worlds[series.world], series.track);
	}
	if (Picking()) {
		// Three rows are the cards until one is taken.
		int offered[Tour::CardsOffered];
		Offered(offered);
		Set(p_menu, eRowTrack, "PICK AN UPGRADE CARD");
		for (int i = 0; i < Tour::CardsOffered; i++) {
			snprintf(text, sizeof(text), "CARD: %s", Tour::CardName(offered[i]));
			Set(p_menu, eRowDriver + i, text);
		}
	}
	else {
		Set(p_menu, eRowTrack, text);
		Set(p_menu, eRowDriver, "BUILD DRIVER");
		Set(p_menu, eRowCar, "CHOOSE OR BUILD CAR");
		Set(p_menu, eRowReady, s_state.me.ready ? "READY - WAITING" : "READY?");
	}
	Set(p_menu, eRowLeave, "LEAVE");
}

// Rows that only the host may change, and not while a series runs.
void Grey(cMenuManager* p_menu)
{
	int grey = !s_state.host || SeriesRunning(s_state.series);
	p_menu->GreyedOutOptions[eRowMode] = grey;
	p_menu->GreyedOutOptions[eRowTrack] = grey || s_state.series.mode == eModeTour;
	for (int i = eRowMode; i <= eRowTrack; i++) {
		if (p_menu->GreyedOutOptions[i]) {
			p_menu->pStrings[i]->SetColour(cBGRA(0xff808080u));
		}
		else if (p_menu->Selected(p_menu->MenuDepth) != i) {
			p_menu->pStrings[i]->SetColour(cBGRA(0xffffffffu));
		}
	}
}

void Lines(cMenuManager* p_menu)
{
	char text[96];
	const char* note = s_state.note;
	if (!note) {
		note = !s_state.connected ? (s_state.host ? "WAITING FOR PLAYER 2" : "CONNECTING TO THE HOST")
			: s_state.peer.ready  ? "THE OTHER PLAYER IS READY"
								  : "CONNECTED";
	}
	int row = p_menu->Selected(p_menu->MenuDepth);
	if (Picking() && !s_state.note && row >= eRowDriver && row <= eRowReady) {
		int offered[Tour::CardsOffered];
		Offered(offered);
		note = Tour::CardText(offered[row - eRowDriver]);
	}
	Set(p_menu, 9, note);
	snprintf(text, sizeof(text), "YOU (%s)", s_state.me.loadout.name);
	Set(p_menu, 10, text);
	if (s_state.connected && s_state.peerLoadout) {
		snprintf(text, sizeof(text), "PLAYER %d (%s): %s", s_state.host ? 2 : 1, s_state.peer.loadout.name,
			s_state.peer.ready ? "READY" : "NOT READY");
	}
	else {
		snprintf(text, sizeof(text), "-");
	}
	Set(p_menu, 11, text);
	const sSeries& series = s_state.series;
	if (series.count > 0 && series.round > 0) {
		int mine = series.points[s_state.host ? 0 : 1], theirs = series.points[s_state.host ? 1 : 0];
		if (SeriesRunning(series)) {
			snprintf(text, sizeof(text), "POINTS  YOU %d - %d THEM", mine, theirs);
		}
		else {
			snprintf(text, sizeof(text), "%s  %d - %d",
				mine > theirs ? "YOU WIN" : mine < theirs ? "THEY WIN" : "A DRAW", mine, theirs);
			if (series.mode == eModeTour) {
				int length = (int) strlen(text);
				snprintf(text + length, sizeof(text) - length, "  (ROCKET RACER %d)", series.points[c_players]);
			}
		}
	}
	else {
		text[0] = ' ';
		text[1] = 0;
	}
	if (series.mode == eModeTour && Held(s_state.me.cards) > 0) {
		int length = (int) strlen(text);
		length += snprintf(text + length, sizeof(text) - length, "   CARDS:");
		for (int i = 0; i < tTourCardCount && length < (int) sizeof(text) - 1; i++) {
			if (s_state.me.cards[i]) {
				length += snprintf(text + length, sizeof(text) - length, s_state.me.cards[i] > 1 ? " %s X%d" : " %s",
					Tour::CardName(i), s_state.me.cards[i]);
			}
		}
	}
	Set(p_menu, 12, text);
}

void Place(cMenuManager* p_menu, int p_string, float p_x, float p_y, float p_scale)
{
	cTextString* text = p_menu->pStrings[p_string];
	text->SetScale(p_scale);
	text->SetPosition(sPoint(p_x, p_y), 1);
	text->SetClipWindow(sPoint(0.0f, 0.0f), sPoint(1.0f, 1.0f));
}

void Arrange(cMenuManager* p_menu)
{
	Place(p_menu, 6, 0.5f, 0.07f, 0.9f);
	for (int i = 0; i < 6; i++) {
		Place(p_menu, i, 0.5f, 0.18f + 0.052f * (float) i, 0.6f);
	}
	Place(p_menu, 9, 0.5f, 0.505f, 0.55f);
	Place(p_menu, 10, 0.25f, 0.565f, 0.5f);
	Place(p_menu, 11, 0.7f, 0.565f, 0.5f);
	Place(p_menu, 12, 0.5f, 0.9f, 0.45f);
	s_changed = 0;
}

// The car of a display, away from the other one: both cameras look into the same scene.
void ShowCar(int p_slot, const sBrickCreationWrapper& p_car)
{
	s_shown[p_slot] = p_car;
	s_shownSet[p_slot] = 1;
	Quaternion rot(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	s_cars[p_slot]->m_pView->SetNewCar(&s_shown[p_slot], Vector(100.0f, 0.0f, 200.0f * (float) p_slot), rot, 1);
}

void Models()
{
	if (!s_cars[0]) {
		return;
	}
	if (!s_shownSet[0] || memcmp(&s_shown[0], &s_state.me.loadout.bricks, sizeof(s_shown[0]))) {
		ShowCar(0, s_state.me.loadout.bricks);
	}
	if (!s_state.connected || !s_state.peerLoadout) {
		// Nobody there: nothing of theirs on the screen.
		if (s_shownSet[1]) {
			s_cars[1]->m_pView->DestroyCar();
			s_shownSet[1] = 0;
		}
		if (s_driver) {
			s_driver->End();
			s_driver->ShutDown();
			delete s_driver;
			s_driver = 0;
		}
	}
	else {
		if (!s_shownSet[1] || memcmp(&s_shown[1], &s_state.peer.loadout.bricks, sizeof(s_shown[1]))) {
			ShowCar(1, s_state.peer.loadout.bricks);
		}
		if (!s_driver) {
			s_driver = new cMiniFigSelect;
			s_driver->Initialise(gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle]);
			s_driver->Begin(0, sPoint(0.83f, 0.6f), 0.62f, 1, 0, 0);
			s_shownDriverSet = 0;
		}
		if (!s_shownDriverSet || memcmp(&s_shownDriver, &s_state.peer.loadout.character, sizeof(s_shownDriver))) {
			s_shownDriver = s_state.peer.loadout.character;
			s_shownDriverSet = 1;
			s_driver->m_Count = 0;
			s_driver->AddMiniFig(s_shownDriver);
			s_driver->SetCurrMiniFig(0);
		}
	}
}
} // namespace

namespace Lobby
{

sState& State()
{
	return s_state;
}

int FrontEnd()
{
	cSecondaryManager* menu = gTheGameManager.pSecondaryManager;
	return gTheGameManager.GameState == tGSSecondaries && menu && menu->m_FrontEndStarted && menu->pUniqueBlocksManager;
}

int Valid(const sLoadout& p_loadout)
{
	cSecondaryManager* menu = gTheGameManager.pSecondaryManager;
	if (!menu || !menu->pUniqueBlocksManager || (p_loadout.male != 0 && p_loadout.male != 1) ||
		p_loadout.name[sizeof(p_loadout.name) - 1]) {
		return 0;
	}
	for (int i = 0; p_loadout.name[i]; i++) {
		if (p_loadout.name[i] < 0x20 || p_loadout.name[i] > 0x7e || i >= c_nameSize - 1) {
			return 0;
		}
	}
	return ValidBricks(p_loadout.bricks, menu->pUniqueBlocksManager) && ValidCharacter(p_loadout.character);
}

static int ValidRace(const sRace& p_race)
{
	return p_race.world >= 0 && p_race.world <= 4 && p_race.track >= 1 &&
		p_race.track <= (p_race.world == tWorldXalax ? 5 : 4) && p_race.laps >= 1 && p_race.laps <= 99;
}

int ValidSeries(const sSeries& p_series)
{
	if (p_series.mode < 0 || p_series.mode >= eModeCount || p_series.world < 0 || p_series.world > 4 ||
		p_series.track < 1 || p_series.track > 4 || p_series.count < 0 || p_series.count > c_maxRaces ||
		p_series.round < 0 || p_series.round > p_series.count) {
		return 0;
	}
	for (int i = 0; i < p_series.count; i++) {
		if (!ValidRace(p_series.races[i])) {
			return 0;
		}
	}
	for (int k = 0; k <= c_players; k++) {
		if (p_series.points[k] < 0 || p_series.points[k] > 1000) {
			return 0;
		}
	}
	return 1;
}

int SeriesRunning(const sSeries& p_series)
{
	return p_series.round < p_series.count && p_series.round > 0;
}

int ValidCards(const int* p_cards)
{
	for (int i = 0; i < tTourCardCount; i++) {
		if (p_cards[i] < 0 || p_cards[i] > Tour::CardMax(i)) {
			return 0;
		}
	}
	return Held(p_cards) < c_maxRaces;
}

int Picking()
{
	const sSeries& series = s_state.series;
	return series.mode == eModeTour && SeriesRunning(series) && Held(s_state.me.cards) < series.round;
}

void Pick(int p_slot)
{
	if (Picking() && p_slot >= 0 && p_slot < Tour::CardsOffered) {
		int offered[Tour::CardsOffered];
		Offered(offered);
		s_state.me.cards[offered[p_slot]]++;
	}
}

void StartSeries(sSeries& p_series, unsigned int p_seed, int p_laps)
{
	if (SeriesRunning(p_series)) {
		return;
	}
	p_series.count = p_series.mode == eModeRace ? 1 : p_series.mode == eModeLeague ? 4 : 5;
	p_series.round = 0;
	p_series.seed = p_seed;
	memset(p_series.points, 0, sizeof(p_series.points));
	unsigned int random = p_seed;
	static const int Worlds[c_maxRaces] = {tWorldSandyBay, tWorldArctic, tWorldDino, tWorldMars, tWorldXalax};
	for (int i = 0; i < p_series.count; i++) {
		sRace& race = p_series.races[i];
		race.world = p_series.world;
		race.track = p_series.mode == eModeRace ? p_series.track : i + 1;
		if (p_series.mode == eModeTour) {
			// As the one-player tour draws: a track of each world, then Rocket Racer's.
			random = random * 1103515245u + 12345u;
			race.world = Worlds[i];
			race.track = i == c_maxRaces - 1 ? 5 : 1 + (int) ((random >> 16) % 4);
		}
		race.laps = p_laps > 0 && p_laps < 100 ? p_laps : DefaultNumberOfLapsPerTrack[race.world * 5 + race.track - 1];
	}
}

void Default(sLoadout& p_loadout, int p_place, int p_car)
{
	sBrickCreationWrapper** cars = gTheGameManager.pSecondaryManager->pCarCreationData;
	if (p_car < 0 || p_car >= 0x2e || !cars[p_car]) {
		p_car = p_place;
	}
	memset(&p_loadout, 0, sizeof(p_loadout));
	p_loadout.bricks = *cars[p_car];
	p_loadout.character = gpGameData->m_StoredCharacters[p_place];
	if (!ValidCharacter(p_loadout.character)) {
		// None built yet: one of the racer menu's ready-made drivers.
		const cBodypartManager* parts = gTheGameManager.pBodypartManager;
		p_loadout.character = sCharacterInfo(parts->m_HeadCount - 8 + p_place, parts->m_FaceGroupCount - 8 + p_place,
			parts->m_TorsoCount - 8 + p_place, parts->m_LegCount - 8 + p_place);
	}
	p_loadout.male = p_loadout.character.FaceID < 5 ? 1 : 0;
	const wchar_t* name = gpGameData->m_PlayerName[0].Chars;
	int length = 0;
	while (length < c_nameSize - 1 && name[length] >= 0x20 && name[length] <= 0x7e && name[length] != '-') {
		p_loadout.name[length] = (char) name[length];
		length++;
	}
	if (!length) {
		snprintf(p_loadout.name, sizeof(p_loadout.name), "PLAYER %d", p_place + 1);
	}
}

void MenuText(cMenuManager* p_menu)
{
	memset(s_text, 0, sizeof(s_text));
	p_menu->pStrings[6]->SetText((unsigned char*) "LOBBY", 0, 0);
	Rows(p_menu);
	int grey = !s_state.host || SeriesRunning(s_state.series);
	p_menu->GreyedOutOptions[eRowMode] = grey;
	p_menu->GreyedOutOptions[eRowTrack] = grey || s_state.series.mode == eModeTour;
}

void MenuLayout(cMenuManager* p_menu)
{
	sInitRacerData& racer = gpRaceData->RacerData[0];
	if (s_building != eBuildNothing) {
		// Back from a builder: take what it left, if it is a car or a driver.
		sLoadout built = s_state.me.loadout;
		if (s_building == eBuildDriver) {
			built.character = racer.Character;
			built.male = racer.bMale != 0;
		}
		else {
			built.bricks = racer.Bricks;
		}
		if (Valid(built)) {
			s_state.me.loadout = built;
		}
		s_building = eBuildNothing;
	}

	cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle];
	Lines(p_menu);
	Arrange(p_menu);
	p_menu->HighlightItem(p_menu->Selected(p_menu->MenuDepth), 1);

	Close();
	for (int k = 0; k < 2; k++) {
		s_cars[k] = new cCarSelect;
		s_cars[k]->Initialise(font);
		s_cars[k]->Begin(0, sPoint(k ? 0.6f : 0.25f, 0.6f), 0.62f, 1, k == 0, 0);
		s_shownSet[k] = 0;
		cCamera* camera = s_cars[k]->m_pCamera;
		Vector eye(116.0f, 8.4f, 10.0f + 200.0f * (float) k);
		Vector target = eye;
		target += Vector(-16.2f, -6.0f, -10.0f);
		camera->PointAtThereFromHere(eye, target, Vector(0.0f, 1.0f, 0.0f));
	}
	Models();

	p_menu->MenuBoundMin = sPoint(0.08f, 0.05f);
	p_menu->MenuBoundMax = sPoint(0.92f, 0.94f);
}

void Refresh(cMenuManager* p_menu)
{
	Rows(p_menu);
	Grey(p_menu);
	Lines(p_menu);
	if (s_changed) {
		Arrange(p_menu);
	}
	Models();
}

void Remove(cMenuManager* p_menu)
{
	if (s_cars[0]) {
		for (int i = 0; i < 14; i++) {
			if (i < 6 || i > 8) {
				p_menu->pStrings[i]->SetScale(1.0f);
			}
		}
		Close();
	}
}

void Close()
{
	for (int k = 0; k < 2; k++) {
		if (s_cars[k]) {
			s_cars[k]->End();
			s_cars[k]->ShutDown();
			delete s_cars[k];
			s_cars[k] = 0;
		}
	}
	if (s_driver) {
		s_driver->End();
		s_driver->ShutDown();
		delete s_driver;
		s_driver = 0;
	}
}

int MenuSelect(cMenuManager* p_menu, int p_item)
{
	sSeries& series = s_state.series;
	int own = s_state.host && !SeriesRunning(series);
	if (Picking() && p_item >= eRowDriver && p_item <= eRowReady) {
		Pick(p_item - eRowDriver);
		return 1;
	}
	switch (p_item) {
	case eRowMode:
		if (!own) {
			return 0;
		}
		series.mode = (series.mode + 1) % eModeCount;
		series.count = series.round = 0;
		s_state.me.ready = 0;
		return 1;
	case eRowTrack:
		if (!own || series.mode == eModeTour) {
			return 0;
		}
		if (series.mode == eModeRace && series.track < 4) {
			series.track++;
		}
		else {
			series.track = 1;
			series.world = (series.world + 1) % 5;
		}
		series.count = series.round = 0;
		s_state.me.ready = 0;
		return 1;
	case eRowDriver: {
		s_state.me.ready = 0;
		sInitRacerData& racer = gpRaceData->RacerData[0];
		racer.Character = s_state.me.loadout.character;
		racer.bMale = s_state.me.loadout.male;
		s_building = eBuildDriver;
		p_menu->FinishMenu(0);
		p_menu->MenuReturnVal = tMenuReturnCharacterBuilder;
		return 1;
	}
	case eRowCar:
		s_state.me.ready = 0;
		gpRaceData->RacerData[0].Bricks = s_state.me.loadout.bricks; // going back changes nothing
		gpRaceData->RaceType = tRaceTypeInvalid;
		s_building = eBuildCar;
		p_menu->PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
		return 1;
	case eRowReady:
		s_state.me.ready = !s_state.me.ready;
		s_state.me.round = series.round < series.count ? series.round : 0;
		return 1;
	case eRowLeave:
		s_state.leave = 1;
		return 1;
	}
	return 0;
}

} // namespace Lobby
