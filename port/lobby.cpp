// PLUS: the multiplayer lobby (PLUS.md, NETWORKING.md "The lobby"): the checks on what the others chose, and the pages in the
// game's menu: the one before a room (ONLINE), the one on the way into it (with CANCEL), the main one (the room's code and invite link; mode and
// track, the leader's; ready; leave), YOUR RACER (the player's profile: name, driver and car, each in the screen the game has for it; the names
// above the cars; from ONLINE too) and
// PLAYERS (look at one; the leader passes the lead on or puts somebody out). The list of the players is beside every page.
// port/netplay_room.cpp does the network, port/netplay.cpp starts the races.
#include "Engine/Render/Camera.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Car Builder/Car Display.h"
#include "Game Code/Front End/Plus Cheats.h"
#include "Game Code/Front End/Menu.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Front End/Name Entry.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Front End/Select Car.h"
#include "Game Code/Front End/Select Racer.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Plus Settings.h"
#include "Game Code/Game Control/Story Control.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"
#include "Game Code/Game Objects/Plus Special.h"
#include "Game Code/Overlay/Font.h"

#include "lobby.h"
#include "netplay_screen.h"
#include "netplay_transport.h"
#include "port/name_tags.h"
#include "port/profile.h"
#include "platform/Platform.h"

#include <stdio.h>
#include <string.h>

namespace
{
using namespace Lobby;

enum ePage { ePageMain, ePageRacer, ePagePlayers, ePageDoor, ePageWait };
enum { eRowMode, eRowTrack, eRowRacer, eRowPlayers, eRowReady, eRowLeave, eRowInvite /* beside the code */ }; // the main page
enum { c_cardRow = eRowTrack, c_rerollRow = eRowReady }; // while a card is to be picked
enum { eRowName, eRowDriver, eRowCar, eRowAlien, eRowTags, eRowBack }; // YOUR RACER
enum { eRowWho, eRowLead, eRowKick };                                          // PLAYERS
enum { eRowOpen, eRowCode, eRowJoin, eRowProfile };                                         // ONLINE
enum { eDriver = 1, eCar = 2, eName = 3 }; // to choose, in the screens the adventure has for it
enum { c_drivers = 8, c_cars = 36, c_firstSpecial = 100 }; // the racer menu's ready-made drivers; the five worlds' prebuilt cars

sState s_state;
ePage s_page;
int s_choosing;
int s_early;        // YOUR RACER was opened on the page ONLINE: there is no room
int s_looking = -1; // whose car and driver the page shows, -1: the own
int s_letter = -1; // of c_letters: what left and right have made of the next one of the code, -1: nothing yet
const char* const c_letters = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"; // rooms/worker.js

// A page that came by itself takes no choice for a moment: the second press of somebody who pressed twice was for the one before.
enum { c_quiet = 400 };
unsigned int s_quietUntil;
int s_up;       // the page is laid out
int s_copying;  // to the clipboard: 1 the room's code, 2 the invite link
const char* s_told; // about that
unsigned int s_toldUntil;

unsigned int Now() { return (unsigned int) NetSystem::Ms(); }

// The page to be shown: s_page unless something has happened.
ePage Proper()
{
	if (s_state.door) {
		return s_page == ePageRacer && s_early ? ePageRacer : ePageDoor;
	}
	return !s_state.connected ? ePageWait : s_page == ePageDoor || s_page == ePageWait ? ePageMain : s_page;
}

int InRoomByCode() { return s_state.connected && s_state.room && s_state.room[0]; }

// The page's models.
cCarSelect* s_carView;
cMiniFigSelect* s_driverView;
sBrickCreationWrapper s_shownCar;
sCharacterInfo s_shownDriver;
int s_shownCarSet, s_shownDriverSet;
char s_text[10][96]; // the menu keeps the pointers: seven rows, the title, the line about the connection and the series'

const char* const c_first[c_nameWords] = {"TURBO", "LUCKY", "MIGHTY", "SPEEDY", "COSMIC", "ROCKY", "SNEAKY", "BOUNCY", "FROSTY",
	"GOLDEN", "RAPID", "WILD", "BRAVE", "DIZZY", "SANDY", "JOLLY", "SHINY", "SUPER", "NIFTY", "SILENT", "STORMY", "ZIPPY",
	"BOLD", "HAPPY"};
const char* const c_second[c_nameWords] = {"BRICK", "FOX", "COMET", "SHARK", "ROBOT", "PILOT", "DINO", "YETI", "PIRATE", "KNIGHT",
	"ROCKET", "TIGER", "WIZARD", "TURTLE", "CACTUS", "PENGUIN", "FALCON", "BADGER", "MARTIAN", "DRAGON", "WHEEL", "PARROT",
	"MAMMOTH", "RACER"};

// One reroll a race: of which series and race it was taken, and at how many cards held.
unsigned int s_rerollSeed;
int s_rerollRound = -1, s_rerollHeld;

int CanReroll() { return s_rerollSeed != s_state.series.seed || s_rerollRound != s_state.series.round; }

void Reroll()
{
	if (CanReroll()) {
		s_rerollSeed = s_state.series.seed;
		s_rerollRound = s_state.series.round;
		s_rerollHeld = Held(Mine().cards);
	}
}

// -> how many there are: whoever leads chooses from two
int Offered(int* p_offered)
{
	// By the cards held, not the round: somebody who came later picks several, one after the other.
	const int held = Held(Mine().cards);
	const int again = !CanReroll() && held == s_rerollHeld ? 64 : 0;
	Tour::NetOffer(s_state.series.seed, held + 1 + again, s_state.me, Mine().cards, p_offered);
	if (s_state.series.leader != s_state.me) {
		return Tour::CardsOffered;
	}
	p_offered[1] = p_offered[1 + (s_state.series.round & 1)];
	return Tour::CardsForLeader;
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

enum { c_title = 7, c_note = 8, c_result = 9 }; // of s_text
const int c_strings[10] = {0, 1, 2, 3, 4, 5, 6, 10, 9, 12}; // of the menu's texts. 6 is other pages' title: Fonts()

// The menu's title and rows have different fonts; the seventh row takes the title's text, the title another one. Remove() puts them back.
void Fonts(cMenuManager* p_menu)
{
	cFont** fonts = gTheGameManager.pFontManager->m_pFonts;
	p_menu->pStrings[eRowInvite]->SetFont(*fonts[FontHandleMenu]);
	p_menu->pStrings[c_strings[c_title]]->SetFont(*fonts[FontHandleMenuTitle]);
}

void Set(cMenuManager* p_menu, int p_which, const char* p_text)
{
	char* to = s_text[p_which];
	cTextString* text = p_menu->pStrings[c_strings[p_which]];
	if (strcmp(to, p_text) || (!text->Text[0] && p_text[0])) {
		snprintf(to, sizeof(s_text[0]), "%s", p_text);
		text->SetText((unsigned char*) to, 0, 0);
	}
}

int Looking()
{
	return s_looking >= 0 && s_state.players[s_looking].present ? s_looking : s_state.me;
}

void Other(int p_step) // the PLAYERS page: the next one but me
{
	int at = s_looking < 0 ? s_state.me : s_looking;
	for (int i = 0; i < c_players; i++) {
		at = (at + p_step + c_players) % c_players;
		if (at != s_state.me && s_state.players[at].present) {
			s_looking = at;
			return;
		}
	}
	s_looking = -1;
}

int SameDriver(const sCharacterInfo& p_a, const sCharacterInfo& p_b)
{
	return !memcmp(&p_a, &p_b, sizeof(p_a));
}

sCharacterInfo ReadyMade(int p_index)
{
	const cBodypartManager* parts = gTheGameManager.pBodypartManager;
	return sCharacterInfo(parts->m_HeadCount - c_drivers + p_index, parts->m_FaceGroupCount - c_drivers + p_index,
		parts->m_TorsoCount - c_drivers + p_index, parts->m_LegCount - c_drivers + p_index);
}

int ByChance(const char* p_name) // it is two of the words, not one that he typed
{
	for (int i = 0; i < c_nameWords; i++) {
		int length = (int) strlen(c_first[i]);
		for (int k = 0; k < c_nameWords && !strncmp(p_name, c_first[i], length) && p_name[length] == ' '; k++) {
			if (!strcmp(p_name + length + 1, c_second[k])) {
				return 1;
			}
		}
	}
	return 0;
}

// The profile (port/profile.h), as it is in the file or will be. Not simply the loadout: /netcar changes only that.
Profile::sProfile s_profile;
int s_strange; // there is a file, but not all of it could be read: it is put aside before another one is written
typedef char CarHasThatManyWords[sizeof(sBrickCreationWrapper) == sizeof(s_profile.car) ? 1 : -1];

void ProfilePath(char* p_path, int p_size, const char* p_name)
{
	gTheGameManager.GetUserDataPath(p_path, 0, p_size);
	Platform::MakeDirectory(p_path);
	strcat(p_path, p_name);
}

void KeepProfile()
{
	if (PlusSettings::Original()) {
		return;
	}
	char path[1024], text[Profile::c_textSize];
	ProfilePath(path, sizeof(path), "\\profile.cfg");
	if (s_strange) {
		char old[1024];
		ProfilePath(old, sizeof(old), "\\profile.old");
		if (!Platform::PathExists(old) && !Platform::RenameFile(path, old)) { // the first one put aside is the one that is kept
			return;
		}
		s_strange = 0;
	}
	int length = Profile::Write(s_profile, text);
	Platform::SaveFile(path, text, length);
}

int CarNumber(int p_index) // of the prebuilt cars, which are not all beside each other
{
	for (int world = 0; world < 5; world++) {
		if (p_index < NumCarsPerWorld[world]) {
			return FirstCarsPerWorld[world] + p_index;
		}
		p_index -= NumCarsPerWorld[world];
	}
	return 0;
}

int SameCar(const sBrickCreationWrapper& p_a, const sBrickCreationWrapper* p_b)
{
	return p_b && !memcmp((const void*) &p_a, (const void*) p_b, sizeof(p_a));
}

// The world a car belongs to, or PlusSpecial::Category: where it is found again when another one is chosen.
int WhichCar(const sBrickCreationWrapper& p_car, char* p_out, int p_size)
{
	int special = PlusSpecial::KindOf(p_car);
	if (special >= 0 && special < PlusSpecial::Kinds()) {
		snprintf(p_out, p_size, "%s", PlusSpecial::Title(special));
		return PlusSpecial::Category;
	}
	int own = -1;
	for (int world = 0; world < 5; world++) {
		for (int i = 0; i < NumCarsPerWorld[world]; i++) {
			if (SameCar(p_car, gTheGameManager.pSecondaryManager->pCarCreationData[FirstCarsPerWorld[world] + i])) {
				snprintf(p_out, p_size, "%s %d", c_worlds[world], i + 1);
				return world;
			}
		}
		for (int k = 0; k < 8; k++) {
			own = SameCar(p_car, &gpGameData->m_GarageCars[world * 8 + k]) ? world : own;
		}
		own = SameCar(p_car, gTheGameManager.pStoryManager->GetCarCreationData(0, world)) ? world : own;
	}
	special = PlusSpecial::Chosen(p_car);
	if (special >= 0) { // one of the brick cars found nowhere else
		snprintf(p_out, p_size, "%s", PlusSpecial::Title(special));
		return PlusSpecial::Category;
	}
	snprintf(p_out, p_size, "YOUR OWN");
	return own < 0 ? s_profile.world : own; // no longer in this save: where it was
}

// The driver and the car of the profile are copies: whatever becomes of the save that they are from, they stay as they are.
void DriverToProfile(const sLoadout& p_loadout)
{
	const sCharacterInfo& who = p_loadout.character;
	const int driver[5] = {who.HeadID, who.FaceID, who.TorsoID, who.LegsID, p_loadout.male};
	memcpy(s_profile.driver, driver, sizeof(driver));
	s_profile.hasDriver = 1;
}

void CarToProfile(const sLoadout& p_loadout)
{
	char name[40];
	int world = WhichCar(p_loadout.bricks, name, sizeof(name));
	s_profile.vehicle[0] = 0;
	s_profile.hasCar = world != PlusSpecial::Category;
	if (s_profile.hasCar) {
		s_profile.world = world;
		memcpy(s_profile.car, (const void*) &p_loadout.bricks, sizeof(s_profile.car));
	}
	else { // by its title: a later version may build it of other bricks
		snprintf(s_profile.vehicle, sizeof(s_profile.vehicle), "%s", name);
	}
}

// What of the profile is a name, a driver, a car -> p_loadout; the rest of it stays as it is there, and goes into the profile.
void FromProfile(sLoadout& p_loadout)
{
	char path[1024], text[Profile::c_textSize] = "";
	ProfilePath(path, sizeof(path), "\\profile.cfg");
	int none = !Platform::PathExists(path);
	Platform::sFile* file = none ? 0 : Platform::FileOpen(path, Platform::eOpen_Read);
	int length = file ? Platform::FileRead(file, text, sizeof(text)) : 0;
	Platform::FileClose(file);
	text[length > 0 && length < (int) sizeof(text) ? length : 0] = 0; // none is as long as that
	int partly = Profile::Read(s_profile, text) != Profile::eRead_Good;

	if (s_profile.name[0]) {
		memcpy(p_loadout.name, s_profile.name, sizeof(p_loadout.name));
	}
	sLoadout had = p_loadout;
	if (s_profile.hasDriver) {
		const int* d = s_profile.driver;
		had.character = sCharacterInfo(d[0], d[1], d[2], d[3]);
		had.male = d[4];
	}
	if (s_profile.hasDriver && Valid(had)) {
		p_loadout = had;
	}
	else {
		partly = 1;
	}
	had = p_loadout;
	int found = s_profile.hasCar;
	if (found) {
		memcpy((void*) &had.bricks, s_profile.car, sizeof(had.bricks));
	}
	for (int i = 0; i < PlusSpecial::Kinds() && s_profile.vehicle[0] && !found; i++) {
		if (!strcmp(PlusSpecial::Title(i), s_profile.vehicle)) {
			had.bricks = *PlusSpecial::Set(i);
			found = 1;
		}
	}
	if (found && Valid(had)) {
		p_loadout = had;
	}
	else {
		partly = 1;
	}
	memcpy(s_profile.name, p_loadout.name, sizeof(s_profile.name));
	DriverToProfile(p_loadout);
	CarToProfile(p_loadout);
	s_strange = partly && !none;
	if (none) {
		KeepProfile(); // from now on he is who he is now
	}
}

sBrickCreationWrapper s_kept; // KeptCar's

int MayChoose() { return Leads() && !SeriesRunning(s_state.series); }

void MainRows(cMenuManager* p_menu)
{
	const sSeries& series = s_state.series;
	char text[96];
	static const char* const Modes[eModeCount] = {"SINGLE RACE", "LEAGUE", "TOUR"};
	snprintf(text, sizeof(text), "MODE: %s", Modes[series.mode]);
	Set(p_menu, eRowMode, text);
	if (SeriesRunning(series)) {
		const sRace& race = series.races[series.round];
		if (series.mode == eModeTour && series.round == series.count - 1) {
			snprintf(text, sizeof(text), "LAST RACE: POINTS COUNT X%d", series.count);
		}
		else if (race.world == tWorldXalax && race.track == 5) {
			snprintf(text, sizeof(text), "RACE %d OF %d: ROCKET RACER'S TRACK", series.round + 1, series.count);
		}
		else {
			snprintf(text, sizeof(text), "RACE %d OF %d: %s %d", series.round + 1, series.count, c_worlds[race.world],
				race.track);
		}
	}
	else if (series.mode == eModeTour) {
		snprintf(text, sizeof(text), "LENGTH: %d RACES", series.tourRaces);
	}
	else if (series.mode == eModeLeague) {
		snprintf(text, sizeof(text), "WORLD: %s (4 RACES)", c_worlds[series.world]);
	}
	else {
		snprintf(text, sizeof(text), "TRACK: %s %d", c_worlds[series.world], series.track);
	}
	if (Picking()) {
		// The rows below the first are the cards until one is taken, and the reroll.
		int offered[Tour::CardsOffered];
		const int count = Offered(offered);
		for (int i = 0; i < Tour::CardsOffered; i++) {
			snprintf(text, sizeof(text), "%s", i < count ? Tour::CardName(offered[i]) : "");
			Set(p_menu, c_cardRow + i, text);
		}
		Set(p_menu, c_rerollRow, CanReroll() ? "NEW CARDS" : "NEW CARDS (USED)");
	}
	else {
		Set(p_menu, eRowTrack, text);
		Set(p_menu, eRowRacer, "NAME, DRIVER, CAR");
		Set(p_menu, eRowPlayers, "PLAYERS");
		Set(p_menu, eRowReady, s_state.locked ? "HERE WE GO" : Mine().ready ? "YOU ARE READY" : "READY?");
	}
	Set(p_menu, eRowLeave, "LEAVE");
}

const char* OwnName() { return Mine().loadout.name[0] ? Mine().loadout.name : NameOf(s_state.me); }

void DoorRows(cMenuManager* p_menu)
{
	char text[96];
	int length = (int) strlen(s_state.code);
	Set(p_menu, c_title, "ONLINE");
	Set(p_menu, eRowOpen, "OPEN A ROOM");
	int at = snprintf(text, sizeof(text), "ROOM CODE: ");
	for (int i = 0; i < c_code; i++) {
		if (i == length && s_letter >= 0) {
			at += snprintf(text + at, sizeof(text) - at, "(%c) ", c_letters[s_letter]);
		}
		else {
			at += snprintf(text + at, sizeof(text) - at, "%c ", i < length ? s_state.code[i] : '-');
		}
	}
	Set(p_menu, eRowCode, text);
	Set(p_menu, eRowJoin, "JOIN THIS ROOM");
	snprintf(text, sizeof(text), "YOUR RACER: %s", OwnName());
	Set(p_menu, eRowProfile, text);
	Set(p_menu, 4, "");
	Set(p_menu, eRowBack, "BACK");
}

void Rows(cMenuManager* p_menu)
{
	char text[96];
	if (s_page != ePageMain) {
		Set(p_menu, eRowInvite, "");
	}
	if (s_page == ePageDoor) {
		DoorRows(p_menu);
	}
	else if (s_page == ePageWait) {
		snprintf(text, sizeof(text), s_state.opening ? "OPENING A ROOM" : s_state.room ? "JOINING ROOM %s" : "JOINING", s_state.room);
		Set(p_menu, c_title, text);
		for (int i = 0; i < eRowBack; i++) {
			Set(p_menu, i, "");
		}
		Set(p_menu, eRowBack, "CANCEL");
	}
	else if (s_page == ePageMain) {
		if (InRoomByCode()) { // wide apart, to be read out
			int at = 0;
			for (const char* c = s_state.room; *c && at < 80; c++) {
				at += snprintf(text + at, sizeof(text) - at, at ? " %c" : "%c", *c);
			}
			Set(p_menu, c_title, text);
		}
		else {
			Set(p_menu, c_title, "LOBBY");
		}
		Set(p_menu, eRowInvite, InRoomByCode() && *Net::Invite() ? Screen::Shares() ? "SEND INVITE LINK" : "COPY INVITE LINK" : "");
		MainRows(p_menu);
	}
	else if (s_page == ePageRacer) {
		Set(p_menu, c_title, "YOUR RACER");
		snprintf(text, sizeof(text), "NAME: %s", OwnName());
		Set(p_menu, eRowName, text);
		Set(p_menu, eRowDriver, "CHOOSE DRIVER");
		char car[40];
		WhichCar(Mine().loadout.bricks, car, sizeof(car));
		snprintf(text, sizeof(text), "CHOOSE CAR (%s)", car);
		Set(p_menu, eRowCar, text);
		Set(p_menu, eRowAlien, Mine().loadout.alien ? "ALWAYS ALIEN: ON" : "ALWAYS ALIEN: OFF");
		Set(p_menu, eRowTags, NameTags::On() ? "NAME TAGS: ON" : "NAME TAGS: OFF");
		Set(p_menu, eRowBack, "BACK");
	}
	else {
		Set(p_menu, c_title, "PLAYERS");
		if (Looking() == s_state.me) {
			Other(1); // he has gone
		}
		if (Looking() != s_state.me) {
			snprintf(text, sizeof(text), "PLAYER: %s", NameOf(Looking()));
		}
		else {
			snprintf(text, sizeof(text), "NOBODY ELSE IS HERE");
		}
		Set(p_menu, eRowWho, text);
		Set(p_menu, eRowLead, "MAKE LEADER");
		Set(p_menu, eRowKick, "REMOVE FROM THE ROOM");
		Set(p_menu, 3, "");
		Set(p_menu, 4, "");
		Set(p_menu, eRowBack, "BACK");
	}
}

void Greyed(int* p_grey)
{
	memset(p_grey, 0, 5 * sizeof(int));
	if (s_page == ePageMain) {
		p_grey[eRowMode] = !MayChoose();
		p_grey[eRowTrack] = !MayChoose() || (s_state.series.mode == eModeTour && SeriesRunning(s_state.series));
	}
	if (s_page == ePageMain && Picking()) { // the card page
		int offered[Tour::CardsOffered];
		const int count = Offered(offered);
		for (int i = 0; i < Tour::CardsOffered; i++) {
			p_grey[c_cardRow + i] = i >= count;
		}
		p_grey[c_rerollRow] = !CanReroll();
	}
	else if (s_page == ePageDoor) {
		p_grey[eRowJoin] = strlen(s_state.code) != c_code;
	}
	else if (s_page == ePagePlayers) {
		int nobody = Looking() == s_state.me;
		p_grey[eRowWho] = nobody;
		p_grey[eRowLead] = p_grey[eRowKick] = nobody || !Leads();
	}
}

// What may not be chosen now, and the selection off it.
void Grey(cMenuManager* p_menu)
{
	int grey[5];
	Greyed(grey);
	int& selected = p_menu->Selected(p_menu->MenuDepth);
	for (int i = 0; i < 5; i++) {
		p_menu->GreyedOutOptions[i] = grey[i];
		if (grey[i]) {
			p_menu->pStrings[i]->SetColour(cBGRA(0xff808080u));
		}
		else if (selected != i) {
			int ready = s_page == ePageMain && i == eRowReady && Mine().ready && !Picking();
			p_menu->pStrings[i]->SetColour(cBGRA(ready ? 0xff60ff60u : 0xffffffffu));
		}
	}
	if (selected != eRowInvite) {
		p_menu->pStrings[eRowInvite]->SetColour(cBGRA(0xffffffffu));
	}
	if (!p_menu->IsOptionValid(selected)) {
		p_menu->HighlightItem(selected, 0);
		for (int k = 0; k < 6 && !p_menu->IsOptionValid(selected); k++) {
			selected = (selected + 1) % 6;
		}
		p_menu->HighlightItem(selected, 1);
	}
}

void Lines(cMenuManager* p_menu)
{
	char text[96];
	const char* note = s_state.note;
	int i;
	if (s_page == ePageDoor) {
		Set(p_menu, c_note, note ? note : "");
		Set(p_menu, c_result, note && s_state.detail ? s_state.detail : "");
		return;
	}
	if (s_page == ePageWait) {
		Set(p_menu, c_note, note ? note : "PLEASE WAIT");
		Set(p_menu, c_result, "");
		return;
	}
	if (s_state.door) { // YOUR RACER
		Set(p_menu, c_note, "");
		Set(p_menu, c_result, "");
		return;
	}
	if (s_told && (int) (Now() - s_toldUntil) < 0) {
		note = s_told;
	}
	if (!note) {
		if (Count() < 2) {
			note = "WAITING FOR OTHER PLAYERS";
		}
		else {
			int waiting = 0, last = 0, racing = 0;
			for (i = 0; i < c_players; i++) {
				racing |= s_state.players[i].present && s_state.players[i].away;
				if (s_state.players[i].present && !s_state.players[i].ready) {
					waiting++;
					last = i;
				}
			}
			if (racing) {
				snprintf(text, sizeof(text), "THE OTHERS ARE STILL RACING");
			}
			else if (waiting == 1 && last != s_state.me) {
				snprintf(text, sizeof(text), "WAITING FOR %s", NameOf(last));
			}
			else if (waiting) {
				snprintf(text, sizeof(text), "%d OF %d ARE READY", Count() - waiting, Count());
			}
			else {
				snprintf(text, sizeof(text), "EVERYBODY IS READY");
			}
			note = text;
		}
	}
	int row = p_menu->Selected(p_menu->MenuDepth);
	Set(p_menu, c_note, note);
	const sSeries& series = s_state.series;
	text[0] = ' ';
	text[1] = 0;
	if (series.count > 0 && series.round >= series.count) {
		int best = -1, draw = 0;
		for (i = 0; i < c_players; i++) {
			if (s_state.players[i].present && (best < 0 || series.points[i] >= series.points[best])) {
				draw = best >= 0 && series.points[i] == series.points[best];
				best = i;
			}
		}
		if (best >= 0) {
			snprintf(text, sizeof(text), draw ? "A DRAW" : "%s WINS!", NameOf(best));
		}
	}
	Set(p_menu, c_result, s_state.note && s_state.detail && *s_state.detail ? s_state.detail : text);
}

void Place(cMenuManager* p_menu, int p_which, float p_x, float p_y, float p_scale, int p_align)
{
	cTextString* text = p_menu->pStrings[c_strings[p_which]];
	text->SetScale(p_scale);
	text->SetPosition(sPoint(p_x, p_y), p_align);
	text->SetClipWindow(sPoint(0.0f, 0.0f), sPoint(1.0f, 1.0f));
}

// A name of wide letters: smaller. (On the left of its row; a centred one has its middle where it was.)
void Narrow(cTextString* p_text, float p_most)
{
	if (p_text->StringWidth > p_most) {
		int centred = p_text->Desc.TextFlags & 1;
		sPoint at = p_text->Desc.Position;
		at.m_X += centred ? p_text->StringWidth * 0.5f : 0.0f;
		p_text->SetScale(p_text->GetScale() * p_most / p_text->StringWidth);
		p_text->SetPosition(at, centred);
	}
}

const float c_top = 0.2f; // of the rows and of the players

// The cards to pick from: over the whole page, side by side. They are the rows from c_cardRow.
const float c_cardStep = 0.3f, c_cardNameY = 0.25f, c_rerollY = 0.79f, c_leaveY = 0.94f;
float CardX(int p_card, int p_count) { return 0.5f + c_cardStep * ((float) p_card - 0.5f * (float) (p_count - 1)); }

const unsigned int c_cardColours[tTourCardCount] = {0xff8c1c18u, 0xff1c6c30u, 0xff55606cu, 0xff1c4c9cu, 0xff33281cu,
	0xff1c7488u, 0xff94500cu,
	0xff7a1c50u, 0xff4c6418u, 0xffa02c10u, 0xff6c4434u, 0xff5c2c94u, 0xff245c6cu, 0xff2c7c54u, 0xff8c2430u,
	0xff74388cu, 0xffa0600cu, 0xff1c6c8cu, 0xff3c4c7cu, 0xff6c6018u};

// The cards somebody holds, each a chip of its colour, from p_top down: in rows of p_across.
void DrawHeld(const int* p_cards, float p_top, int p_across, float p_height)
{
	int shown = 0, total = 0, i;
	for (i = 0; i < tTourCardCount; i++) {
		total += p_cards[i] > 0;
	}
	const int rows = (total + p_across - 1) / p_across;
	const float line = rows * 0.038f > p_height ? p_height / (float) rows : 0.038f;
	for (i = 0; i < tTourCardCount; i++) {
		if (!p_cards[i]) {
			continue;
		}
		const int left = total - shown / p_across * p_across; // in this row and those below
		const float x = 0.5f + 0.156f * ((float) (shown % p_across) - 0.5f * (float) ((left < p_across ? left : p_across) - 1));
		const float y = p_top + line * (float) (shown / p_across);
		char text[48];
		snprintf(text, sizeof(text), p_cards[i] > 1 ? "%s X%d" : "%s", Tour::CardName(i), p_cards[i]);
		Screen::Box(x - 0.074f, y, x + 0.074f, y + line - 0.004f, c_cardColours[i]);
		Screen::Text(text, x, y + 0.11f * line, line < 0.03f ? 0.22f : 0.27f, 0xffffffffu, Screen::eCentre, 0.14f);
		shown++;
	}
}

int OnCards() { return s_page == ePageMain && !s_state.door && Picking(); }

void Select(cMenuManager* p_menu, int p_row)
{
	int& selected = p_menu->Selected(p_menu->MenuDepth);
	p_menu->HighlightItem(selected, 0);
	selected = p_row;
	p_menu->HighlightItem(selected, 1);
}

// Cards that came by themselves: the first is marked, and the confirm that was pressed again for the results takes none.
void NewCards(cMenuManager* p_menu)
{
	static int s_held = -1; // the cards held when the ones on show came
	int held = OnCards() ? Held(Mine().cards) : -1;
	if (held != s_held && held >= 0) {
		Select(p_menu, c_cardRow);
		s_quietUntil = Now() + c_quiet;
	}
	s_held = held;
}

void DrawCards()
{
	cMenuManager* menu = gTheGameManager.pMenuManager;
	const int selected = menu->Selected(menu->MenuDepth);
	const sSeries& series = s_state.series;
	int offered[Tour::CardsOffered];
	const int count = Offered(offered);
	char text[128];
	Screen::Box(0.0f, 0.0f, 1.0f, 1.0f, 0xff0c1424u);
	Screen::Text("PICK AN UPGRADE", 0.5f, 0.05f, 0.9f, 0xffffd820u, Screen::eCentre);
	int due = Due(series, s_state.me) - Held(Mine().cards);
	snprintf(text, sizeof(text), due > 1 ? "NEXT RACE: %s  -  %d PICKS LEFT" : "NEXT RACE: %s",
		series.races[series.round].track == 5 ? "ROCKET RACER" : c_worlds[series.races[series.round].world], due);
	Screen::Text(text, 0.5f, 0.13f, 0.4f, 0xffc0c0c0u, Screen::eCentre, 0.9f);
	for (int i = 0; i < count; i++) {
		const int card = offered[i], held = Mine().cards[card], on = selected == c_cardRow + i;
		const float x = CardX(i, count);
		if (on) {
			Screen::Box(x - 0.138f, 0.19f, x + 0.138f, 0.74f, 0xffffd820u);
		}
		Screen::Box(x - 0.13f, 0.2f, x + 0.13f, 0.73f, c_cardColours[card]);
		Screen::Box(x - 0.13f, 0.34f, x + 0.13f, 0.56f, 0x90000000u);
		Screen::Text(Tour::CardName(card), x, c_cardNameY, 0.55f, on ? 0xffffd820u : 0xffffffffu, Screen::eCentre, 0.23f);
		char gain[Tour::StatLength], total[Tour::StatLength];
		Tour::CardStats(card, held, gain, total);
		Screen::Text(gain, x, 0.385f, 0.55f, 0xff80ff80u, Screen::eCentre, 0.235f);
		Screen::Text(total, x, 0.47f, 0.4f, 0xffffffffu, Screen::eCentre, 0.235f);
		snprintf(text, sizeof(text), "LEVEL %d OF %d", held + 1, Tour::CardMax(card));
		Screen::Text(text, x, 0.6f, 0.35f, 0xffffffffu, Screen::eCentre, 0.23f);
		// A stud for each level: those held, the one on offer, those to come.
		const int most = Tour::CardMax(card);
		for (int k = 0; k < most; k++) {
			const float at = x + 0.036f * ((float) k - 0.5f * (float) (most - 1));
			Screen::Box(at - 0.013f, 0.66f, at + 0.013f, 0.695f, k < held ? 0xffffffffu : k == held ? 0xffffd820u : 0x50ffffffu);
		}
	}
	const int may = CanReroll();
	Screen::Text(may ? "NEW CARDS" : "NEW CARDS (USED)", 0.5f, c_rerollY, 0.45f,
		!may ? 0xff606060u : selected == c_rerollRow ? 0xffffd820u : 0xffffffffu, Screen::eCentre);
	DrawHeld(Mine().cards, 0.853f, 6, 0.08f);
	Screen::Text("LEAVE", 0.5f, c_leaveY, 0.45f, selected == eRowLeave ? 0xffffd820u : 0xff808080u, Screen::eCentre);
}
float const c_codeX = 0.36f; // the code's middle; the invite link is at its right

void Arrange(cMenuManager* p_menu)
{
	int i;
	Place(p_menu, c_result, 0.5f, 0.9f, 0.42f, 1);
	if (s_page == ePageDoor || s_page == ePageWait) { // large: there is nothing else
		static const float c_rows[6] = {0.32f, 0.45f, 0.53f, 0.655f, 0.5f, 0.735f};
		p_menu->MenuBoundMin = sPoint(0.08f, 0.15f);
		p_menu->MenuBoundMax = sPoint(0.92f, 0.8f);
		Place(p_menu, c_title, 0.5f, 0.18f, s_page == ePageWait ? 0.85f : 1.0f, 1);
		for (i = 0; i < 6; i++) {
			Place(p_menu, i, 0.5f, c_rows[i], 0.75f, 1);
		}
		Place(p_menu, c_note, 0.5f, s_page == ePageWait ? 0.4f : 0.598f, s_page == ePageWait ? 0.6f : 0.5f, 1);
		Narrow(p_menu->pStrings[eRowProfile], 0.78f);
		return;
	}
	p_menu->MenuBoundMin = sPoint(0.08f, 0.05f);
	p_menu->MenuBoundMax = sPoint(0.92f, 0.94f);
	if (s_page == ePageMain && InRoomByCode()) {
		Place(p_menu, c_title, c_codeX, 0.064f, 1.15f, 1);
		Place(p_menu, eRowInvite, 0.8f, 0.1f, 0.5f, 1);
	}
	else {
		Place(p_menu, c_title, 0.5f, 0.07f, 0.9f, 1);
	}
	for (i = 0; i < 6; i++) {
		Place(p_menu, i, 0.07f, c_top + 0.05f * (float) i, 0.5f, 0);
	}
	if (s_state.door) { // YOUR RACER, without the list
		for (i = 0; i < 6; i++) {
			Place(p_menu, i, 0.5f, 0.19f + 0.06f * (float) i, 0.65f, 1);
		}
		Narrow(p_menu->pStrings[eRowName], 0.78f);
	}
	else if (s_page != ePageMain) {
		Narrow(p_menu->pStrings[s_page == ePageRacer ? (int) eRowName : (int) eRowWho], 0.325f); // the list is beside it
	}
	Place(p_menu, c_note, 0.5f, 0.53f, 0.5f, 1);
	if (OnCards()) {
		int offered[Tour::CardsOffered];
		const int count = Offered(offered);
		for (i = 0; i < count; i++) {
			Place(p_menu, c_cardRow + i, CardX(i, count), c_cardNameY, 0.55f, 1);
		}
		Place(p_menu, c_rerollRow, 0.5f, c_rerollY, 0.45f, 1);
		Place(p_menu, eRowLeave, 0.5f, c_leaveY, 0.45f, 1);
	}
}

void MakeViews()
{
	cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle];
	s_carView = new cCarSelect;
	s_carView->Initialise(font);
	s_carView->Begin(0, sPoint(0.36f, 0.57f), 0.7f, 1, 1, 0);
	Vector eye(116.0f, 8.4f, 10.0f);
	Vector target = eye;
	target += Vector(-16.2f, -6.0f, -10.0f);
	s_carView->m_pCamera->PointAtThereFromHere(eye, target, Vector(0.0f, 1.0f, 0.0f));
	s_driverView = new cMiniFigSelect;
	s_driverView->Initialise(font);
	s_driverView->Begin(0, sPoint(0.7f, 0.57f), 0.7f, 1, 0, 0);
	s_shownCarSet = s_shownDriverSet = 0;
}

void Models()
{
	if (s_page == ePageDoor || s_page == ePageWait || OnCards()) { // models are drawn over everything
		Close();
		return;
	}
	if (!s_carView) {
		MakeViews();
	}
	const sPlayer& player = s_state.players[Looking()];
	if (!player.known) {
		if (s_shownCarSet) {
			s_carView->m_pView->DestroyCar();
			s_shownCarSet = 0;
		}
		return; // the driver of before stays until this one is here
	}
	if (!s_shownCarSet || memcmp((const void*) &s_shownCar, (const void*) &player.loadout.bricks, sizeof(s_shownCar))) {
		s_shownCar = player.loadout.bricks;
		s_shownCarSet = 1;
		Quaternion rot(Vector(0.0f, 0.0f, 0.0f), 1.0f);
		s_carView->m_pView->SetNewCar(&s_shownCar, Vector(100.0f, 0.0f, 0.0f), rot, 1);
	}
	const sCharacterInfo& driver = player.loadout.alien ? PlusCheats::AlienCharacter() : player.loadout.character;
	if (!s_shownDriverSet || !SameDriver(s_shownDriver, driver)) {
		s_shownDriver = driver;
		s_shownDriverSet = 1;
		s_driverView->m_Count = 0;
		s_driverView->AddMiniFig(s_shownDriver);
		s_driverView->SetCurrMiniFig(0);
	}
}

void ToPage(cMenuManager* p_menu, ePage p_page, int p_row)
{
	s_page = p_page;
	s_looking = -1;
	if (p_page == ePagePlayers) {
		Other(1);
	}
	p_menu->HighlightItem(p_menu->Selected(p_menu->MenuDepth), 0);
	Rows(p_menu);
	Grey(p_menu);
	p_menu->HighlightItem(p_menu->Selected(p_menu->MenuDepth), 0); // Grey may have moved it
	int row = p_row;
	for (int k = 0; k < 6 && !p_menu->IsOptionValid(row); k++) {
		row = (row + 1) % 6;
	}
	p_menu->Selected(p_menu->MenuDepth) = row;
	p_menu->HighlightItem(row, 1);
}

// The row beside the code: the page that opens the room goes to the clipboard, or to whom the player picks in the browser's share sheet.
void Invite()
{
	char link[128];
	snprintf(link, sizeof(link), "%s%s", Net::Invite(), s_state.room);
	Screen::Copy(link, 1);
	s_copying = 2;
}

// The room's code to the clipboard: C, or a click on it.
void Copying(cMenuManager* p_menu)
{
	static unsigned char s_wasDown;
	unsigned char keys[Platform::eKey_Count];
	Platform::ReadKeyboard(keys);
	int down = keys[0x2e] != 0, asked = down && !s_wasDown;
	s_wasDown = (unsigned char) down;
	const cMouseControl* mouse = gTheGameManager.pSecondaryManager->pMouseControl;
	static unsigned int s_wasPressed;
	if (mouse && mouse->m_Active) {
		asked |= (mouse->Buttons & ~s_wasPressed & 1) && mouse->IsCursorWithinStringBounds(p_menu->pStrings[c_strings[c_title]]);
		s_wasPressed = mouse->Buttons;
	}
	if (asked && s_page == ePageMain && InRoomByCode()) {
		Screen::Copy(s_state.room, 0);
		s_copying = 1;
	}
	if (s_copying && Screen::Copied()) {
		int done = Screen::Copied(), link = s_copying == 2;
		s_copying = 0;
		s_told = done > 0 ? (link ? "INVITE LINK COPIED" : "CODE COPIED") : link ? "COULD NOT COPY THE LINK" : "COULD NOT COPY THE CODE";
		s_toldUntil = done == Screen::eShared ? Now() : Now() + 3000; // the share sheet has said it
	}
}

// A step on a row that is a choice. 1: it was one.
int Change(int p_item, int p_step)
{
	sSeries& series = s_state.series;
	if (s_state.locked) {
		return 0;
	}
	if (s_page == ePageDoor) {
		int length = (int) strlen(s_state.code), letters = (int) strlen(c_letters);
		if (p_item != eRowCode || length >= c_code) {
			return 0;
		}
		s_letter = s_letter < 0 ? (p_step > 0 ? 0 : letters - 1) : (s_letter + p_step + letters) % letters;
		s_state.note = 0;
		return 1;
	}
	if (s_page == ePageMain) {
		if (!MayChoose() || Picking()) {
			return 0;
		}
		if (p_item == eRowMode) {
			series.mode = (series.mode + p_step + eModeCount) % eModeCount;
		}
		else if (p_item == eRowTrack && series.mode == eModeRace) {
			int at = (series.world * 4 + series.track - 1 + p_step + 20) % 20;
			series.world = at / 4;
			series.track = at % 4 + 1;
		}
		else if (p_item == eRowTrack && series.mode == eModeTour && !SeriesRunning(series)) {
			const int kinds = Tour::MostRaces - Tour::LeastRaces + 1;
			series.tourRaces = Tour::LeastRaces + (series.tourRaces - Tour::LeastRaces + p_step + kinds) % kinds;
		}
		else if (p_item == eRowTrack && series.mode == eModeLeague) {
			series.world = (series.world + p_step + 5) % 5;
		}
		else {
			return 0;
		}
		series.count = series.round = 0;
		Mine().ready = 0;
		return 1;
	}
	if (s_page == ePagePlayers) {
		if (p_item == eRowWho && Looking() != s_state.me) {
			Other(p_step);
			return 1;
		}
		return 0;
	}
	if (p_item == eRowAlien) {
		PlusCheats::Set(tLegoCheatBeMartian, !Mine().loadout.alien); // Refresh takes it from there
		return 1;
	}
	if (p_item == eRowTags) {
		NameTags::Set(!NameTags::On());
		return 1;
	}
	return 0;
}

// The driver in the character builder, the car in the car builder's row of cars, its world before that. Whoever comes back
// (MenuLayout) has what was chosen in the racer's data; going back out changes nothing.
void StartChoosing(cMenuManager* p_menu, int p_what)
{
	sInitRacerData& racer = gpRaceData->RacerData[0];
	Mine().ready = 0;
	racer.Character = Mine().loadout.character;
	racer.bMale = Mine().loadout.male;
	racer.Bricks = Mine().loadout.bricks;
	gpRaceData->RaceType = tRaceTypeInvalid;
	s_choosing = p_what;
	char name[40];
	p_menu->CarsFrom = WhichCar(racer.Bricks, name, sizeof(name));
	if (p_what == eCar) {
		p_menu->PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
		return;
	}
	p_menu->FinishMenu(0);
	p_menu->MenuReturnVal = tMenuReturnCharacterBuilder;
}

void StartNaming(cMenuManager* p_menu)
{
	Mine().ready = 0;
	s_choosing = eName;
	p_menu->PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
}

void AddLetter(char p_letter)
{
	int length = (int) strlen(s_state.code);
	if (length < c_code) {
		s_state.code[length] = p_letter;
		s_state.code[length + 1] = 0;
	}
	s_letter = -1;
	s_state.note = 0;
}

int TakeLetterBack()
{
	int length = (int) strlen(s_state.code);
	if (s_letter < 0 && !length) {
		return 0;
	}
	if (s_letter >= 0) {
		s_letter = -1;
	}
	else {
		s_state.code[length - 1] = 0;
	}
	s_state.note = 0;
	return 1;
}
} // namespace

namespace Lobby
{

int IsCharacter(const sCharacterInfo& p_who)
{
	return ValidCharacter(p_who);
}

sState& State()
{
	return s_state;
}

int Leads()
{
	return s_state.connected && s_state.leader == s_state.me;
}

int Count()
{
	int count = 0;
	for (int i = 0; i < c_players; i++) {
		count += s_state.players[i].present;
	}
	return count;
}

int Held(const int* p_cards)
{
	int sum = 0;
	for (int i = 0; i < tTourCardCount; i++) {
		sum += p_cards[i];
	}
	return sum;
}

const char* NameOf(int p_slot)
{
	static char s_name[::PlayerName::c_shownSize];
	const char* names[c_players];
	int numbers[c_players];
	for (int i = 0; i < c_players; i++) {
		numbers[i] = i + 1;
		names[i] = s_state.players[i].present || i == p_slot ? s_state.players[i].loadout.name : 0;
	}
	::PlayerName::Shown(s_name, names, numbers, c_players, p_slot);
	return s_name;
}

wchar_t* NameToEnter()
{
	static wchar_t s_name[::PlayerName::c_size];
	if (s_choosing != eName) {
		return 0;
	}
	// One that the player never chose is not in the way of his own.
	const char* own = ByChance(s_profile.name) ? "" : s_profile.name;
	int length = (int) strlen(own);
	for (int i = 0; i < ::PlayerName::c_size; i++) {
		s_name[i] = i < length ? (unsigned char) own[i] : 0;
	}
	return s_name;
}

void NameEntered(const wchar_t* p_name)
{
	char typed[::PlayerName::c_size] = "", name[::PlayerName::c_size];
	for (int i = 0; i < ::PlayerName::c_size - 1 && p_name[i]; i++) {
		typed[i] = p_name[i] < 0x100 ? (char) p_name[i] : ' ';
	}
	::PlayerName::Clean(name, typed, sizeof(typed));
	if (name[0]) {
		memcpy(Mine().loadout.name, name, sizeof(name));
		memcpy(s_profile.name, name, sizeof(name));
		KeepProfile();
	}
}

sBrickCreationWrapper* KeptCar() { return &s_kept; }

int OfferKeptCar(int p_world)
{
	char name[40];
	if (s_choosing != eCar || p_world != s_profile.world || WhichCar(Mine().loadout.bricks, name, sizeof(name)) != p_world || strcmp(name, "YOUR OWN")) {
		return 0;
	}
	for (int i = 0; i < 8; i++) { // it stands there already
		if (SameCar(Mine().loadout.bricks, &gpGameData->m_GarageCars[p_world * 8 + i])) {
			return 0;
		}
	}
	if (SameCar(Mine().loadout.bricks, gTheGameManager.pStoryManager->GetCarCreationData(0, p_world))) {
		return 0;
	}
	s_kept = Mine().loadout.bricks;
	return 1;
}

int ChoosingDriver() { return s_choosing == eDriver; }

int Naming()
{
	cMenuManager* menu = gTheGameManager.pMenuManager;
	return s_choosing == eName && menu && menu->CurrMenuType == tMenuEnterName;
}

void Move(int p_slot)
{
	if (p_slot != s_state.me) {
		memcpy((void*) &s_state.players[p_slot], (const void*) &s_state.players[s_state.me], sizeof(sPlayer));
		memset((void*) &s_state.players[s_state.me], 0, sizeof(sPlayer));
		s_state.me = p_slot;
	}
	s_state.players[p_slot].present = 1;
	s_state.kick = s_state.promote = s_looking = -1;
}

void Come(int p_slot)
{
	memset((void*) &s_state.players[p_slot], 0, sizeof(sPlayer));
	s_state.players[p_slot].present = 1;
	s_state.series.points[p_slot] = s_state.series.extra[p_slot] = 0;
	if (s_state.series.leader == p_slot) {
		s_state.series.leader = -1;
	}
}

void Go(int p_slot)
{
	memset((void*) &s_state.players[p_slot], 0, sizeof(sPlayer));
}

void Reset()
{
	Mine().ready = 0;
	memset(Mine().cards, 0, sizeof(Mine().cards));
	s_state.series.count = s_state.series.round = 0;
	memset(s_state.series.points, 0, sizeof(s_state.series.points));
	memset(s_state.series.extra, 0, sizeof(s_state.series.extra));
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
		(p_loadout.alien != 0 && p_loadout.alien != 1)) {
		return 0;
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
		p_series.tourRaces < Tour::LeastRaces || p_series.tourRaces > Tour::MostRaces ||
		p_series.round < 0 || p_series.round > p_series.count || p_series.leader < -1 || p_series.leader >= c_players) {
		return 0;
	}
	for (int i = 0; i < p_series.count; i++) {
		if (!ValidRace(p_series.races[i])) {
			return 0;
		}
	}
	for (int k = 0; k < c_players; k++) {
		if (p_series.points[k] < 0 || p_series.points[k] > 1000 || p_series.extra[k] < 0 || p_series.extra[k] >= c_maxRaces ||
			p_series.extra[k] > p_series.round) {
			return 0;
		}
	}
	return 1;
}

void TakeSeries(const sSeries& p_series)
{
	const sSeries& own = s_state.series;
	// Ready was for what was shown: a change takes it back.
	// (A series that begins is not one.)
	if (p_series.mode != own.mode || p_series.world != own.world || p_series.track != own.track ||
		p_series.tourRaces != own.tourRaces ||
		(SeriesRunning(p_series) ? p_series.round : 0) != (SeriesRunning(own) ? own.round : 0)) {
		Mine().ready = 0;
	}
	if (!SeriesRunning(p_series) && !s_state.locked) {
		memset(Mine().cards, 0, sizeof(Mine().cards));
	}
	s_state.series = p_series;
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
	return Held(p_cards) <= 2 * (c_maxRaces - 1);
}

int Picking()
{
	const sSeries& series = s_state.series;
	return series.mode == eModeTour && SeriesRunning(series) && Held(Mine().cards) < Due(series, s_state.me);
}

int Due(const sSeries& p_series, int p_slot)
{
	return p_series.round + p_series.extra[p_slot];
}

void CatchUp(sSeries& p_series, const int* p_order, int p_count)
{
	if (p_count < 2) {
		return;
	}
	p_series.leader = p_order[0];
	for (int k = 1; k < p_count; k++) { // of two with the same points the one who was ahead in this race
		if (p_series.points[p_order[k]] > p_series.points[p_series.leader]) {
			p_series.leader = p_order[k];
		}
	}
	unsigned int taken = 0;
	for (int k = Tour::BottomThird(p_count); k > 0; k--) {
		int last = -1;
		for (int i = 0; i < p_count; i++) { // of two with the same points the one who was behind in this race
			if (!(taken >> i & 1) && (last < 0 || p_series.points[p_order[i]] <= p_series.points[p_order[last]])) {
				last = i;
			}
		}
		taken |= 1u << last;
		p_series.extra[p_order[last]]++;
	}
}

void Pick(int p_slot)
{
	int offered[Tour::CardsOffered];
	if (Picking() && p_slot >= 0 && p_slot < Offered(offered)) {
		Mine().cards[offered[p_slot]]++;
	}
}

void StartSeries(sSeries& p_series, unsigned int p_seed, int p_laps)
{
	if (SeriesRunning(p_series)) {
		return;
	}
	p_series.count = p_series.mode == eModeRace ? 1 : p_series.mode == eModeLeague ? 4 : p_series.tourRaces;
	p_series.round = 0;
	p_series.seed = p_seed;
	p_series.leader = -1;
	memset(p_series.points, 0, sizeof(p_series.points));
	memset(p_series.extra, 0, sizeof(p_series.extra));
	unsigned int random = p_seed;
	int worlds[c_maxRaces], tracks[c_maxRaces];
	if (p_series.mode == eModeTour) { // as the one-player tour draws
		Tour::DrawRaces(random, p_series.count, worlds, tracks);
	}
	for (int i = 0; i < p_series.count; i++) {
		sRace& race = p_series.races[i];
		race.world = p_series.mode == eModeTour ? worlds[i] : p_series.world;
		race.track = p_series.mode == eModeRace ? p_series.track : p_series.mode == eModeTour ? tracks[i] : i + 1;
		race.laps = p_laps > 0 && p_laps < 100 ? p_laps : DefaultNumberOfLapsPerTrack[race.world * 5 + race.track - 1];
	}
}

void Default(sLoadout& p_loadout, int p_car, unsigned int p_random)
{
	sBrickCreationWrapper** cars = gTheGameManager.pSecondaryManager->pCarCreationData;
	memset((void*) &p_loadout, 0, sizeof(p_loadout));
	p_loadout.bricks = *cars[CarNumber((int) (p_random % c_cars))];
	p_loadout.character = gpGameData->m_StoredCharacters[0];
	if (!ValidCharacter(p_loadout.character)) {
		p_loadout.character = ReadyMade((int) (p_random / 64 % c_drivers)); // none built yet
	}
	p_loadout.male = p_loadout.character.FaceID < 5 ? 1 : 0;
	p_loadout.alien = PlusCheats::On(tLegoCheatBeMartian);
	::PlayerName::Clean(p_loadout.name, PlusSettings::Name(), PlusSettings::c_nameLength);
	if (!p_loadout.name[0]) { // two words until he types one
		int words = PlusSettings::Get(PlusSettings::eNetName);
		if (words < 0 || words >= c_nameWords * c_nameWords) {
			words = (int) (p_random / 1024 % (c_nameWords * c_nameWords));
		}
		snprintf(p_loadout.name, sizeof(p_loadout.name), "%s %s", c_first[words / c_nameWords], c_second[words % c_nameWords]);
	}
	FromProfile(p_loadout);
	// For this run only:
	int special = p_car - c_firstSpecial;
	if (special >= 0 && special < PlusSpecial::Kinds()) {
		p_loadout.bricks = *PlusSpecial::Set(special);
	}
	else if (p_car >= 0 && p_car < 0x2e && cars[p_car]) {
		p_loadout.bricks = *cars[p_car];
	}
	Mine().known = 1;
}

void MenuText(cMenuManager* p_menu)
{
	memset(s_text, 0, sizeof(s_text));
	Fonts(p_menu);
	if (!s_choosing) {
		s_page = ePageMain;
		s_page = Proper();
		s_looking = -1;
	}
	Rows(p_menu);
	Greyed(p_menu->GreyedOutOptions);
}

void MenuLayout(cMenuManager* p_menu)
{
	sInitRacerData& racer = gpRaceData->RacerData[0];
	if (s_choosing == eName) {
		s_choosing = 0;
	}
	if (s_choosing) {
		// Take what was chosen, if it is a driver and a car.
		sLoadout chosen = Mine().loadout;
		chosen.character = racer.Character;
		chosen.male = racer.bMale != 0;
		if (s_choosing == eDriver && Valid(chosen) && (chosen.male != Mine().loadout.male || !SameDriver(chosen.character, Mine().loadout.character))) {
			Mine().loadout = chosen;
			DriverToProfile(chosen);
			KeepProfile();
		}
		chosen = Mine().loadout;
		chosen.bricks = racer.Bricks;
		if (s_choosing == eCar && Valid(chosen) && !SameCar(chosen.bricks, &Mine().loadout.bricks)) {
			Mine().loadout = chosen;
			CarToProfile(chosen);
			KeepProfile();
		}
		s_choosing = 0;
	}

	p_menu->pStrings[c_strings[c_title]]->SetColour(p_menu->pStrings[eRowInvite]->Desc.Colour); // the menu coloured its own title
	Rows(p_menu);
	Lines(p_menu);
	Arrange(p_menu);
	p_menu->HighlightItem(p_menu->Selected(p_menu->MenuDepth), 1);

	Close();
	Models();
	s_up = 1;
}

int Choosing()
{
	return s_choosing;
}

void Door()
{
	s_state.door = 1;
	s_state.wish = eWishNothing;
	s_state.room = 0;
	s_state.connected = 0;
	s_early = 0;
	s_letter = -1;
}

int Typing()
{
	cMenuManager* menu = gTheGameManager.pMenuManager;
	return s_state.door && s_page == ePageDoor && !s_choosing && menu && menu->Selected(menu->MenuDepth) == eRowCode;
}

void Typed(unsigned int p_char)
{
	if (Naming()) {
		unsigned int letter = p_char == '\b' ? p_char : ::PlayerName::Letter(p_char);
		if (letter) {
			((cNameEntry*) gTheGameManager.pMenuManager->pMenuItems[12])->Typed((wchar_t) letter);
		}
		return;
	}
	if (p_char >= 'a' && p_char <= 'z') {
		p_char -= 'a' - 'A';
	}
	if (p_char == '\b') {
		TakeLetterBack();
	}
	else if (p_char > ' ' && p_char < 128 && strchr(c_letters, (int) p_char)) {
		if (strlen(s_state.code) >= c_code) {
			s_state.code[0] = 0; // another one
		}
		AddLetter((char) p_char);
	}
}

void Refresh(cMenuManager* p_menu)
{
	ePage page = Proper();
	if (page != s_page) {
		ToPage(p_menu, page, page == ePageDoor && s_state.code[0] ? eRowCode : 0); // to mend a wrong code
		s_quietUntil = Now() + c_quiet;
	}
	Copying(p_menu);
	if (!s_state.locked) {
		Mine().loadout.alien = PlusCheats::On(tLegoCheatBeMartian); // a button code may have changed it
	}
	if (s_state.connected && s_page != ePageMain && Picking()) {
		ToPage(p_menu, ePageMain, c_cardRow); // the card first
	}
	Rows(p_menu);
	Grey(p_menu);
	Lines(p_menu);
	NewCards(p_menu);
	Arrange(p_menu); // every frame: a text that is set again loses its size and place, and the menu cuts it while it slides in
	Models();
}

void Remove(cMenuManager* p_menu)
{
	if (s_up) {
		s_up = 0;
		for (int i = 0; i < 14; i++) {
			if (i < 6 || i > 8) {
				p_menu->pStrings[i]->SetScale(1.0f);
			}
		}
		p_menu->FixUpFonts();
		Close();
	}
}

void Close()
{
	if (s_carView) {
		s_carView->End();
		s_carView->ShutDown();
		delete s_carView;
		s_carView = 0;
	}
	if (s_driverView) {
		s_driverView->End();
		s_driverView->ShutDown();
		delete s_driverView;
		s_driverView = 0;
	}
}

int MenuSide(cMenuManager* p_menu, int p_item, int p_step)
{
	if (OnCards() && p_item >= c_cardRow && p_item < c_cardRow + Tour::CardsOffered) {
		int offered[Tour::CardsOffered];
		const int count = Offered(offered);
		Select(p_menu, c_cardRow + (p_item - c_cardRow + p_step + count) % count);
		return 1;
	}
	return Change(p_item, p_step);
}

int MenuBack(cMenuManager* p_menu)
{
	if (s_page == ePageWait) {
		s_state.wish = eWishCancel;
		return 1;
	}
	if (s_page == ePageDoor) {
		if (p_menu->Selected(p_menu->MenuDepth) != eRowCode || !TakeLetterBack()) {
			s_state.leave = 1;
		}
		return 1;
	}
	if (s_page == ePageMain) {
		return 0;
	}
	if (s_state.door) {
		s_early = 0;
		ToPage(p_menu, ePageDoor, eRowProfile);
		return 1;
	}
	ToPage(p_menu, ePageMain, s_page == ePageRacer ? eRowRacer : eRowPlayers);
	return 1;
}

int MenuSelect(cMenuManager* p_menu, int p_item)
{
	if (s_state.locked || (int) (Now() - s_quietUntil) < 0) {
		return 0;
	}
	if (s_page == ePageWait) {
		return MenuBack(p_menu);
	}
	if (s_page == ePageMain && Picking() && p_item >= c_cardRow && p_item <= c_rerollRow) {
		if (p_item == c_rerollRow) {
			if (CanReroll()) {
				Reroll();
				Select(p_menu, c_cardRow);
				s_quietUntil = Now() + c_quiet;
			}
		}
		else {
			Pick(p_item - c_cardRow);
		}
		return 1;
	}
	if (s_page == ePageDoor) {
		if (p_item == eRowOpen) {
			s_state.wish = eWishOpen;
		}
		else if (p_item == eRowBack) {
			s_state.leave = 1;
		}
		else if (p_item == eRowProfile) {
			s_early = 1;
			s_letter = -1; // of the room's code: only looked at, not chosen
			ToPage(p_menu, ePageRacer, eRowName);
		}
		else if (p_item == eRowCode && strlen(s_state.code) < c_code) {
			if (s_letter < 0) {
				return Change(p_item, 1);
			}
			AddLetter(c_letters[s_letter]);
			s_letter = strlen(s_state.code) < c_code ? 0 : -1;
		}
		else {
			s_state.wish = eWishJoin;
		}
		return 1;
	}
	if (p_item == eRowBack && s_page != ePageMain) {
		return MenuBack(p_menu);
	}
	if (s_page == ePagePlayers) {
		int who = Looking();
		if (p_item == eRowWho) {
			return Change(p_item, 1);
		}
		if (who == s_state.me || !Leads()) {
			return 0;
		}
		(p_item == eRowLead ? s_state.promote : s_state.kick) = who;
		return 1;
	}
	if (s_page == ePageRacer) {
		switch (p_item) {
		case eRowName:
			StartNaming(p_menu);
			return 1;
		case eRowDriver:
			StartChoosing(p_menu, eDriver);
			return 1;
		case eRowCar:
			StartChoosing(p_menu, eCar);
			return 1;
		}
		return Change(p_item, 1);
	}
	switch (p_item) {
	case eRowRacer:
		ToPage(p_menu, ePageRacer, eRowName);
		return 1;
	case eRowPlayers:
		ToPage(p_menu, ePagePlayers, eRowWho);
		return 1;
	case eRowReady:
		Mine().ready = !Mine().ready;
		Mine().round = s_state.series.round < s_state.series.count ? s_state.series.round : 0;
		return 1;
	case eRowLeave:
		s_state.leave = 1;
		return 1;
	case eRowInvite:
		Invite();
		return 1;
	}
	return Change(p_item, 1);
}

// A line for each player: name, who leads, what he does, the connection, the points.
void Draw()
{
	if (s_page == ePageWait) {
		// Something moves: the game has not stopped.
		unsigned int step = Now() / 180 % 5;
		for (unsigned int k = 0; k < 5; k++) {
			float x = 0.5f + 0.045f * ((float) k - 2.0f);
			Screen::Box(x - 0.014f, 0.54f, x + 0.014f, 0.577f, k == step ? 0xffffd820u : 0x50ffffffu);
		}
	}
	if (s_state.door || s_page == ePageWait) {
		return;
	}
	if (OnCards()) {
		DrawCards();
		return;
	}
	if (s_page == ePageMain && InRoomByCode()) {
		Screen::Text("ROOM CODE", c_codeX, 0.032f, 0.4f, 0xffffffffu, Screen::eCentre);
	}
	const sSeries& series = s_state.series;
	int points = series.count > 0 && series.round > 0;
	float y = c_top;
	for (int i = 0; i < c_players; i++) {
		const sPlayer& player = s_state.players[i];
		if (!player.present) {
			continue;
		}
		char text[64];
		unsigned int colour = i == s_state.me ? 0xffffd820u : 0xffffffffu;
		if (s_page == ePagePlayers && i == Looking()) {
			Screen::Box(0.405f, y - 0.004f, 0.945f, y + 0.036f, 0x60ffffffu);
		}
		snprintf(text, sizeof(text), i == s_state.leader ? "%d %s *" : "%d %s", i + 1, NameOf(i));
		Screen::Text(text, 0.41f, y + 0.001f, 0.285f, colour, Screen::eLeft, 0.262f);
		if (player.rating) {
			snprintf(text, sizeof(text), "%d", player.rating);
			Screen::Text(text, 0.738f, y + 0.002f, 0.27f, colour, Screen::eRight);
		}
		int ready = player.ready && !player.away;
		if (ready) {
			Screen::Box(0.75f, y - 0.004f, 0.865f, y + 0.032f, 0xff108030u);
		}
		const char* what = player.away ? "RACING" : i != s_state.me && !player.linked ? "CONNECTING" : ready ? "READY" : "NOT READY";
		Screen::Text(what, 0.807f, y + 0.002f, 0.27f, ready ? 0xffffffffu : 0xffc0c0c0u, Screen::eCentre);
		if (points) {
			snprintf(text, sizeof(text), "%d", series.points[i]);
			Screen::Text(text, 0.94f, y, 0.38f, colour, Screen::eRight);
		}
		else if (i != s_state.me && player.rtt > 0) {
			snprintf(text, sizeof(text), "%d MS", player.rtt);
			Screen::Text(text, 0.94f, y + 0.003f, 0.25f, player.rtt > 150 ? 0xffff8060u : 0xffc0c0c0u, Screen::eRight);
		}
		y += 0.039f;
	}
	if (s_page == ePageMain && series.mode == eModeTour && Held(Mine().cards) > 0) {
		// One under the other, between the car and the driver.
		Screen::Text("YOUR CARDS", 0.5f, 0.575f, 0.3f, 0xffc0c0c0u, Screen::eCentre);
		DrawHeld(Mine().cards, 0.608f, 1, 0.3f);
	}
}

} // namespace Lobby
