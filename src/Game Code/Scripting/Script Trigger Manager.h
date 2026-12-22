#ifndef SCRIPT_TRIGGER_MANAGER_H
#define SCRIPT_TRIGGER_MANAGER_H

#include "Engine/Objects/Object Control.h"
struct cOverlay;
class cParticle;

class cSoundVoice;



// Unit 0x47e130 - 0x47e7d0: a singleton object (pointer at 0x572d08, accessor 0x47e360) that
// shows three overlay sprites with a sliding colour wave and plays the looped sound "FFSND";
// cScriptTrigger::UpdateObject and cScriptTrigger::Render reach it through the accessor. The
// class name is not known.


// Four colour bytes; the packed ARGB value is read through a cast.
struct sColorBytes {
	unsigned char m_R;
	unsigned char m_G;
	unsigned char m_B;
	unsigned char m_A;
};

// The singleton. Slot 4 builds the sprites, the sound and the light, slot 7 releases them.
// SIZE 0x84
// VTABLE: LEGORACERS2 0x5331f0
class cTriggerManager : public cObject {
public:
	static void Delete(); // 0x47e3b0 (PS2 cTriggerManager::Delete)
	static cTriggerManager* Instance(); // 0x47e360 (PS2 cTriggerManager::Instance)
	static cTriggerManager* m_pInstance; // PS2 cTriggerManager::m_pInstance (0x572d08)
	cTriggerManager();
	virtual ~cTriggerManager();

	void InitialiseObject();
	int UpdateObject(float p_dt); // VTable0x18
	void ShutDownObject();

	void SetFFEffectEnabled(int p_active);
	void SetFFSoundPitch(float p_pitch);

	int m_PlayerActive;                  // 0x58. UNSURE-NAME
	void* m_pPlayer;                // 0x5c. UNSURE-NAME
	int m_Active;                   // 0x60
	float m_Time;                   // 0x64
	float m_Phase;                  // 0x68
	cOverlay* m_Sprites[3];   // 0x6c
	cSoundVoice* m_pVoice;           // 0x78
	cParticle* m_pNode;       // 0x7c
	int m_Texture;                  // 0x80
};


#endif // SCRIPT_TRIGGER_MANAGER_H
