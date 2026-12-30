#ifndef PLUSSETTINGS_H
#define PLUSSETTINGS_H

// PLUS: what the player sets in the menus and the original does not keep, or keeps only in a save. In plus.cfg in the user's
// folder, a line "name number" each (the room service's address: "rooms ADDRESS"; the player's name online of before there were profiles: "name NAME"), written as soon as something is changed (the save's format stays the game's). Under
// "/stretch" (the original's picture and menus, as the test harness asks for) only the UI offset is read.
namespace PlusSettings
{
enum eSetting {
	eUiOffset,
	eWidth, eHeight,     // the picture's size in full screen, or a window's at the start; 0: the desktop's, or three quarters of it
	eFrameLimit,         // frames per second; 0: the screen's rate, c_noLimit: as many as there can be
	eDrawDistance,       // eDistance_*; not set: what the detail level gives, as in the original
	eRenderer,           // eRenderer_*
	eSfxVolume, eMusicVolume, // thousandths
	eDetail, eQuality, eCompression, // the original's three sliders
	eWindowed,           // 1: start in a window ("/windowed" does so whatever this says)
	eNetName,            // online: the two words that a name was before players could type one; read if there is no Name()
	eSlot,               // the save slot last loaded or written, from 1 (Save Slots.h)
	eLauncher,           // 1: PLAY was chosen in the launcher (port/setup.cpp), which then no longer comes by itself
	eAlien, eTopDown, eMirror, eWideAngle, eSuperSpeed, // the lasting cheats: 0 or 1 (Plus Cheats.h)
	eElo,                // online: this player's rating (port/rating.h)
	eNameTags,           // 0: no names above the other players' cars (port/name_tags.h)
	eVr,                 // 1: in a headset (gfx/Vr.h)
	eCockpit,            // 1: VR: the race from the driver's seat (port/cockpit.h)
	eCount
};
enum { eRenderer_SDL, eRenderer_D3D8 };
enum { eDistance_Near, eDistance_Medium, eDistance_Far, eDistance_Furthest, eDistance_Count };
const int c_noLimit = -1;
const int c_unset = -1000;

int WantsWindow(); // at the start: "/windowed", or the player's choice
int Original(); // "/stretch"
int Get(eSetting p_setting); // c_unset if the player never chose
void Set(eSetting p_setting, int p_value);

int Exists(); // plus.cfg is there: something was chosen before

// Where the room service is, if the player has set another than the built-in one; else "". Net::RoomService has the order.
enum { c_roomsLength = 200 };
const char* Rooms();
void SetRooms(const char* p_address);

// The name for playing online that was kept here before it moved to the profile (port/profile.h), which takes it over; "" if there is none. As it is in
// the file, which anybody can edit: PlayerName::Clean.
enum { c_nameLength = 40 };
const char* Name();

// The game's language (eLanguageType). Not in plus.cfg: the original keeps it by itself, and reads it at the start.
int Language();
void SetLanguage(int p_language);

// The volumes and the three sliders are in a save too: the player's last choice counts, not the save's.
void ApplyToGame();

void ApplyFrameLimit(); // also at the start: vertical sync and Platform::SetFrameLimit
// How far things are drawn before they fade, for cRenderObject; 0 if not set.
int DrawDistance();
int NearestDistance(int p_front); // eDistance_* for a distance

const int c_maxUiOffset = 10;
int UiOffset(); // 0 - c_maxUiOffset: the race HUD comes in from the screen's edges by this many hundredths
void SetUiOffset(int p_offset);
} // namespace PlusSettings

#endif // PLUSSETTINGS_H
