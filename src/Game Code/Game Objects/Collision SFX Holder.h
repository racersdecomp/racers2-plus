#ifndef IMPACTSOUNDS_H
#define IMPACTSOUNDS_H

#include "Engine/Objects/Object Control.h"

class cSoundVoice;


struct sInitCObject;
// Plays the collision sounds "Game Data\Sounds\impacts\Col01.vag" - "Col14.vag". Created with new
// by 0x409130 (not through a factory); the pointer is at 0x5544c8 (used by 0x4457bb). The name
// is a guess.
// SIZE 0xdc
// VTABLE: LEGORACERS2 0x531120
class cCollisionSFXManager : public cObject {
public:
	cCollisionSFXManager(sInitCObject* p_desc);

	void InitialiseObject();
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	virtual int UpdateObject(float p_time); // out of line (PS2)
	void ShutDownObject();
	// FUNCTION: LEGORACERS2 0x43ca00
	virtual int GetObjectSize() { return sizeof(*this); }

	void StartCollSFX(int p_index, Vector* p_pos, float p_speed, int p_racer); // PLUS: p_racer
	float CalculateImpactVolume(float p_speed);

	int m_Count;                  // 0x58
	cSoundVoice* m_Voices[0x20];  // 0x5c
	// PLUS: more of each sound: all cars share this object, and one car's impact cut off another's
	enum { c_more = 3 };
	cSoundVoice* m_More[c_more][14];
	void CalculateSlideVolume(float); // PS2, dead-stripped; STAND-IN body
};

#endif // IMPACTSOUNDS_H
