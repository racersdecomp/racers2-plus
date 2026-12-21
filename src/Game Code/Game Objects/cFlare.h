#ifndef FLARE_H
#define FLARE_H

#include "Game Code/Game Control/Game Data.h"

#include "Game Code/Effects/Effects Manager.h"
#include "Game Code/Effects/FlareFX.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Core/ClassRegister.h"

#include <math.h>
#include <string.h>

// sInitFlare and the flare list cEffectFlares: FlareFX.h. The owner of the flare list (pointer at
// 0x55449c) is the effects manager (Effects Manager.h).


// FloatToInt: maths.h (PS2 FloatToInt(float), a header inline).

// Description of a cFlare: the sInitCObject head, the position, then the flare's size, colour and texture where a
// placed object has its rotation. UNSURE-NAME: PS2 names no cFlare ctor or desc type, and sInitFlare is the runtime
// flare record StartFlare takes (FlareFX.h).
// SIZE 0x4c
struct sInitFlareObject : public sInitCObject {
	Vector m_Pos;        // 0x34
	float m_Size;        // 0x40
	unsigned char m_R;   // 0x44
	unsigned char m_G;   // 0x45
	unsigned char m_B;   // 0x46
	unsigned char m_A;   // 0x47
	int m_Texture;       // 0x48
};

// Description of a cFlareCircle: head, centre, then the ring's radius, flare count and the flare's size, colour and
// texture. UNSURE-NAME (no PS2 ctor symbol). Was sObjectDesc + the sFlareCircleParams overlay.
// SIZE 0x54
struct sInitFlareCircle : public sInitCObject {
	Vector m_Pos;        // 0x34 centre
	float m_Radius;      // 0x40
	int m_Count;         // 0x44
	float m_Size;        // 0x48
	unsigned char m_R;   // 0x4c
	unsigned char m_G;   // 0x4d
	unsigned char m_B;   // 0x4e
	unsigned char m_A;   // 0x4f
	int m_Texture;       // 0x50
};

// Single flare.
// SIZE 0x5c
// VTABLE: LEGORACERS2 0x531054
class cFlare : public cObject {
public:
	cFlare(sInitFlareObject* p_desc) : cObject(tGeneral, p_desc, 0), m_Handle(-1) {}

	// FUNCTION: LEGORACERS2 0x43c650
	void InitialiseObject()
	{
		if (m_Handle == -1) {
			sInitFlare flare;
			sInitFlareObject* desc = (sInitFlareObject*) pDesc;
			flare.m_Pos = desc->m_Pos;
			flare.m_Size = desc->m_Size;
			flare.m_Color.Red = desc->m_R;
			flare.m_Color.Green = desc->m_G;
			flare.m_Color.Blue = desc->m_B;
			flare.m_Color.Alpha = desc->m_A;
			flare.m_Texture = desc->m_Texture;
			cEffectFlares* list = gTheGameManager.pEffectsManager->m_pFXFlares;
			m_Handle = list->StartFlare(flare);
		}

		cObject::InitialiseObject();
	}
	// FUNCTION: LEGORACERS2 0x43c6e0
	void ShutDownObject()
	{
		cObject::ShutDownObject();

		if (m_Handle != -1) {
			cEffectsManager* owner = gTheGameManager.pEffectsManager;
			if (owner) {
				cEffectFlares* list = owner->m_pFXFlares;
				if (list) {
					list->StopFlare(m_Handle);
				}
			}

			m_Handle = -1;
		}
	}

	int m_Handle; // 0x58
};

// Ring of flares.
// SIZE 0x25c
// VTABLE: LEGORACERS2 0x5310b4
class cFlareCircle : public cObject {
public:
	cFlareCircle(sInitFlareCircle* p_desc) : cObject(tGeneral, p_desc, 0)
	{
		for (int i = 0; i < 0x80; i++) {
			m_Handles[i] = -1;
		}
	}

	// FUNCTION: LEGORACERS2 0x43c7a0
	void InitialiseObject()
	{
		if (m_Handles[0] == -1) {
			sInitFlareCircle* desc = (sInitFlareCircle*) pDesc;
			sInitFlare flare;
			flare.m_Size = desc->m_Size;
			flare.m_Color.Red = desc->m_R;
			flare.m_Color.Green = desc->m_G;
			flare.m_Color.Blue = desc->m_B;
			flare.m_Color.Alpha = desc->m_A;
			flare.m_Texture = desc->m_Texture;

			int count = desc->m_Count;
			m_Count = count;
			if (gpRenderer->GetDetailLevel() < 7) {
				m_Count = FloatToInt((float) (gpRenderer->GetDetailLevel() + 3) * count * (1.0f / 10.0f)); // PORT: times the reciprocal, as VC6 compiled the division
			}

			float step = (g_pi + g_pi) / m_Count;
			float angle = 0.0f;
			for (int i = 0; i < m_Count; i++, angle += step) {
				flare.m_Pos = desc->m_Pos;
				flare.m_Pos.x += cosf(angle) * desc->m_Radius;
				flare.m_Pos.z += sinf(angle) * desc->m_Radius;
				cEffectFlares* list = gTheGameManager.pEffectsManager->m_pFXFlares;
				m_Handles[i] = list->StartFlare(flare);
			}
		}

		cObject::InitialiseObject();
	}
	// FUNCTION: LEGORACERS2 0x43c8d0
	void ShutDownObject()
	{
		cObject::ShutDownObject();

		if (m_Handles[0] != -1 && gTheGameManager.pEffectsManager && gTheGameManager.pEffectsManager->m_pFXFlares) {
			for (int i = 0; i < m_Count; i++) {
				gTheGameManager.pEffectsManager->m_pFXFlares->StopFlare(m_Handles[i]);
				m_Handles[i] = -1;
			}
		}
	}

	int m_Count;          // 0x58
	int m_Handles[0x80];  // 0x5c
};

// VTABLE: LEGORACERS2 0x531044
class cRegisterFlare : public cObjectFactory {
public:
	cRegisterFlare(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x43c600
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cFlare((sInitFlareObject*) p_desc); }
};

// VTABLE: LEGORACERS2 0x5310a4
class cRegisterFlareCircle : public cObjectFactory {
public:
	cRegisterFlareCircle(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x43c750
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cFlareCircle((sInitFlareCircle*) p_desc); }
};

extern cObjectFactory* pRegisterFlare;
extern cObjectFactory* pRegisterFlareCircle;

#endif // FLARE_H
