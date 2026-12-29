#ifndef CHECKPOINT_H
#define CHECKPOINT_H

class cModel;

#include "Engine/Objects/GenMobile.h"

#include "Engine/Objects/GenStatic.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/ClassRegister.h"

#include <stdio.h>

class cLapTimer;
class cLapTimerManager;

// Race checkpoints (cCheckPoint) and the per-race supervisor that tracks each racer's progress through them
// (cCheckPointSupervisor), with their factories.

class cCheckPointSupervisor;

// Progress of one racer through the checkpoints, 0x44 bytes.
struct cCheckPointObjectInfo {
	cCheckPointObjectInfo(cGeneralMobile* p_racer = 0, int p_checkPoint = 0);
	~cCheckPointObjectInfo(); // 0x479030, the shared empty function

	// UNSURE-NAME: invented helper name.
	void UpdatePos() { ObjWorldPos = *pObject->GetPosition(); }
	const Vector& GetLastPos() const { return ObjWorldPos; }

	Vector* GetCPDir();
	// Progress fields read by other units.
	int GetLap() const { return Lap; }
	float GetTotal() { return (float) GetLap() + LapLinePos; } // laps + lap fraction. UNSURE-NAME
	// UNSURE-NAME: invented helper name.
	void ResetStateFlags() { StateFlags = 0; }
	int GetNumLaps() const { return NumLaps; }
	int GetRacePosition() const { return RacePosition; }
	unsigned int GetStateFlags() const { return StateFlags; }
	void ResetInfo();
	void IncrementLap(int p_laps, int p_loop);

	cGeneralMobile* pObject; // 0x00
	Vector ObjWorldPos;         // 0x04
	int CurrentCPIndex;        // 0x10 last checkpoint passed
	int NearestCPIndex;    // 0x14 nearest next checkpoint
	float NearestCPDist;        // 0x18 to the next checkpoint
	Vector NearestCPDir;   // 0x1c to the next checkpoint
	int NearestCPDirNormalised;    // 0x28
	int Lap;               // 0x2c
	int NumLaps;              // 0x30
	float LapLinePos;        // 0x34
	unsigned int StateFlags;    // 0x38
	int RacePosition;             // 0x3c
	cLapTimer* pTimer;      // 0x40
};

// Gate polygon of a checkpoint (0x94 bytes, copied whole from the description).
struct sCheckPointGate {
	int m_Count;          // 0x00
	Vector m_Verts[8];     // 0x04
	Vector m_Bounds[2];   // 0x64 UNSURE-NAME
	Vector m_Normal;       // 0x7c
	Vector m_Centre;       // 0x88
};

// Description of a cCheckPoint: a cGeneralStatic description (model name at 0x5c) plus these.
struct sInitCheckPoint : public sInitGeneralStatic {
	int m_Index;                 // 0xdc
	int m_Next[4];               // 0xe0
	float m_Weight[4];           // 0xf0
	float m_Progress;            // 0x100
	sCheckPointGate m_Gate;      // 0x104
	float m_Radius;              // 0x198
};

// The grown (0xfc) init data of ConvertInitDataToNewFormat: the 0x3c-byte old form followed by 8 names.
struct sCheckPointGrownDesc : public sInitCObject {
	char m_OldFields[8];    // 0x34 UNSURE-LAYOUT: the rest of the 0x3c-byte old form UNSURE-NAME
	String24 m_Names[8]; // 0x3c
};

// One checkpoint gate. Its parent object is the supervisor, which it registers with.
// SIZE 0x180
// VTABLE: LEGORACERS2 0x53617c cObject
// VTABLE: LEGORACERS2 0x53612c cAtomPhysics
class cCheckPoint : public cGeneralStatic {
public:
	cCheckPoint(sInitCheckPoint& p_desc);

	Vector& GetGateCentre() { return m_Gate.m_Centre; }
	Vector& GetGateNormal() { return m_Gate.m_Normal; }
	float GetRadius() const { return m_Radius; }

	// FUNCTION: LEGORACERS2 0x4bbb00
	virtual int GetObjectSize() { return sizeof(*this); }

	virtual int ReInitialisable() { return 1; } // PS2 overrides it here with cObject's own answer; slot 5: 0x403920
	void InitialiseObject();
	void ShutDownObject();

	int DoObjectToCPCheck(const cCheckPointObjectInfo* p_racer, float p_time, float& p_distSq);

	cCheckPointSupervisor* m_pSupervisor; // 0xb4
	int m_Index;                         // 0xb8 1-based
	int m_Next[4];                       // 0xbc next checkpoints (0 = none)
	float m_Weight[4];                   // 0xcc
	float m_Progress;                    // 0xdc
	sCheckPointGate m_Gate;              // 0xe0
	float m_Radius;                      // 0x174
	cModel* m_pModel;                     // 0x178
	cModel* m_pActiveModel;               // 0x17c
};

// Description of the supervisor: the start checkpoint and the checkpoint count. UNSURE-NAME
struct sInitCheckPointSupervisor : public sInitCObject {
	int m_Start; // 0x34
	int m_Count; // 0x38
};

// Tracks up to 8 racers through the checkpoints; parent of the checkpoints.
// SIZE 0x368
// VTABLE: LEGORACERS2 0x5361d0
class cCheckPointSupervisor : public cObject {
public:
	static int VisualisationOn; // PS2 cCheckPointSupervisor::VisualisationOn (0x67a068)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cCheckPointSupervisor(sInitCheckPointSupervisor& p_desc);
	~cCheckPointSupervisor();

	// FUNCTION: LEGORACERS2 0x4bbff0
	virtual int GetObjectSize() { return sizeof(*this); }

	void InitialiseObject();
	void ShutDownObject();
	int UpdateObject(float p_time); // VTable0x18

	// UNSURE-NAME: invented helper name.
	cCheckPointObjectInfo* FindRacer(cGeneralMobile* p_racer)
	{
		for (int i = 0; i < m_RacerCount; i++) {
			if (m_Racers[i].pObject == p_racer) {
				return &m_Racers[i];
			}
		}

		return 0;
	}

	void ResetCheckPointSystem();
	void RegisterCheckPoint(cCheckPoint* p_checkPoint);
	cCheckPointObjectInfo* RegisterObject(cGeneralMobile* p_racer, int p_human);
	void ChangeRegisteredObject(cGeneralMobile* p_old, cGeneralMobile* p_new);
	void ResetTimers();
	void StartTimers();
	float CalculateLapLinePos(int p_from, int p_to, float p_dist, int p_crossed);
	void VisualiseCPLinks();

	cLapTimerManager* m_pLapTimer;    // 0x58
	int m_Reset;                     // 0x5c
	int m_Laps;                      // 0x60
	int m_Loop;                      // 0x64
	int m_Count;                     // 0x68
	cCheckPoint* m_CheckPoints[50];  // 0x6c, indexed by checkpoint index - 1
	int m_Start;                     // 0x134
	int m_RacerCount;                // 0x138
	int m_HumanCount;                // 0x13c
	cCheckPointObjectInfo m_Racers[8];      // 0x140
	int m_Finished;                  // 0x360
	int m_LeaderIndex;                  // 0x364 UNSURE-NAME
	unsigned int m_Withdrawn;           // PLUS: a bit for each racer who has left the race
	int m_Reversed; // PLUS
	void Reverse(); // PLUS: the gates are passed in the other order
	void WithdrawRacer(cCheckPointObjectInfo* p_racer); // PLUS: he is last from now on, and those behind him move up
	int HasWithdrawn(const cCheckPointObjectInfo* p_racer) const { return m_Withdrawn >> (p_racer - m_Racers) & 1; } // PLUS
	void UnRegisterObject(cGeneralMobile*); // PS2, dead-stripped; STAND-IN body
};

// VTABLE: LEGORACERS2 0x536228
class cRegisterCheckPointSupervisor : public cObjectFactory {
public:
	cRegisterCheckPointSupervisor(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4bcc40
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		return new cCheckPointSupervisor(*(sInitCheckPointSupervisor*) p_desc);
	}
	// FUNCTION: LEGORACERS2 0x4ba110 FOLDED
	int GetVersionNum() { return 3; } // 0x4ba110 (shared)
	// FUNCTION: LEGORACERS2 0x4bcc70
	int ConvertInitDataToNewFormat(void* p_buffer, unsigned int& p_size, int p_c, unsigned int p_bufferSize)
	{
		if (p_c < 2) {
			sObjectDesc* desc = (sObjectDesc*) p_buffer;
			sprintf(desc->ObjName.Name, "CP Supervisor %i", desc->State.LayerNumber);
			return 1;
		}

		return 0;
	}
};

// VTABLE: LEGORACERS2 0x536238
class cRegisterCheckPoint : public cObjectFactory {
public:
	cRegisterCheckPoint(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4bcce0
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		return new cCheckPoint(*(sInitCheckPoint*) p_desc);
	}
	// FUNCTION: LEGORACERS2 0x4bcd10
	int ConvertInitDataToNewFormat(void* p_buffer, unsigned int& p_size, int p_c, unsigned int p_bufferSize)
	{
		if (p_c || p_size != 0x3c || p_bufferSize < 0xfc) {
			return 0;
		}

		String24* names = ((sCheckPointGrownDesc*) p_buffer)->m_Names;
		for (int i = 0; i < 8; i++) {
			names[i] = String24();
		}

		p_size = 0xfc;
		return 1;
	}
};

#include "Game Code/Effects/Secondary Effects Manager.h"
inline cCheckPointObjectInfo::~cCheckPointObjectInfo()
{
	((cSecondaryEffectsManager*) this)->cSecondaryEffectsManager::Render();
}

extern cObjectFactory* pRegisterCheckPoint;
extern cObjectFactory* pRegisterCheckPointSupervisor;

extern cRegisterCheckPointSupervisor gRegisterCheckPointSupervisor;
extern cRegisterCheckPoint gRegisterCheckPoint;

#endif // CHECKPOINT_H
