#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Effects/Camera Shaker.h"

#include "Engine/Core/maths.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Random.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Input/Control Generic.h"
#include "Engine/Input/Input Device.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Render/Camera.h"
#include <math.h>
#include "Engine/Render/Sub Frame.h" // PLUS

#define AT(T, p, off) (*(T*) ((char*) (p) + (off)))

// Compiler-generated: the maths.h 2 pi initialiser (0x46fab0/0x46fac0, TWOPI at 0x571c68).

// Member inline for squared length in z,y,x order.
struct sShakerVec : Vector {
	float LengthSqZyx() const { return (z * z + y * y) + x * x; }
};

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cEffectCameraShaker::Initialise()
{
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cEffectCameraShaker::Shutdown()
{
}

// FUNCTION: LEGORACERS2 0x46fb50
void cEffectCameraShaker::Update(float p_time)
{
	int i;

	// Age the entries and drop the expired ones.
	sCamShake* item = m_Items;
	for (i = 0; i < m_Count; i++, item++) {
		item->TimeLeft -= p_time;
		if (item->TimeLeft < 0.0f) {
			StopAShake(i);
			item--;
			i--;
		}
	}

	// Scale and accelerate the velocities.
	for (i = 0; i < m_Count; i++) {
		item = &m_Items[i];
		switch (item->Type) {
		case tShakeGlobalConstant:
		case tShakeLocalConstant:
			item->CurrentMag = item->InitialMag;
			break;
		default:
			item->CurrentMag = (item->TimeLeft / item->TTL) * item->InitialMag;
			break;
		}

		float scale = item->CurrentMag * 0.01f;
		cRandom* rnd = cRandom::GetRandomWrapper();
		float r = rnd->m_Float1.rand();
		item->Shaker.x = ((r * scale + r * scale) - scale) + item->Shaker.x;

		cRandqfloat& f1 = cRandom::GetRandomWrapper()->m_Float1; // named: orders the seed multiply as the original // UNSURE-REF: reference local reproduces original order; author intent unverified
		float r2 = f1.Next01() * scale;
		item->Shaker.y = ((r2 + r2) - scale) + item->Shaker.y;

		float r3 = (cRandom::GetRandomWrapper()->m_Float1.Next01()) * scale;
		item->Shaker.z = ((r3 + r3) - scale) + item->Shaker.z;

		item->Shaker *= 0.8f;
	}

	// Sum the push on each car.
	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		cLegoRacer* kart = gpRaceData->m_pRacer[i];
		if (kart) {
			cCamera* car = kart->m_pCamera;
			if (car) {
				// zeroed by the constructor: sum's pieces are numbered at the add below, after push's
				Vector sum(0.0f, 0.0f, 0.0f);
				for (int j = 0; j < m_Count; j++) {
					sCamShake* item = &m_Items[j];
					sShakerVec push;
					if (item->Type >= tShakeLocalFading && item->Type <= tShakeLocalConstant) {
						sShakerVec d;
						d.Vector::operator=(item->Pos);
						Vector* pos = car->GetPosition();
						d -= *pos;
						float dist = d.LengthSqZyx();
						dist = (float) sqrt(dist);
						if (!(dist < item->Radius)) {
							continue;
						}

						float f = (item->Radius - dist) / item->Radius;
						push.Vector::operator=(item->Shaker);
						push *= item->CurrentMag;
						push *= f;
					}
					else {
						float s = item->CurrentMag;
						push.Vector::operator=(item->Shaker);
						push *= s;
					}

					sum += push;

					// Rumble on the first frame of an entry.
					if (kart->GetRacerControl() == 1) {
						cController* record = gpControlInterface->GetController(kart, 0, 0, 1);
						if (record) {
							cInputDevice* device = record->GetRealDevice();
							if (device && device->IsAForceFeedbackDevice()) {
								if (p_time + item->TimeLeft == item->TTL) {
									cInputDevice* rumble = kart->m_ForceFeedback.m_pDevice;
									float life = item->TTL;
									if (rumble) {
										float mag = (float) sqrt(push.LengthSqZyx());
										if (mag >= 0.05f) {
											float t = (mag - 0.05f) * 1.0526316f;
											if (t < 0.3f) {
												t = 0.3f;
											}
											else if (t > 1.0f) {
												t = 1.0f;
											}

											rumble->ApplyRumble(FSUB(80.0f, t * 40.0f), t, life);
										}
									}
								}
							}
						}
					}
				}

				SubFrame::Track(&car->m_ShakeDelta.x, 3); // PLUS
				car->m_ShakeDelta = sum;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x46ff90
void cEffectCameraShaker::StartGlobalShake(float p_a, float p_b, cLegoRacer* p_c)
{
	sCamShake* item = GetNextShake();
	if (item) {
		item->TimeLeft = item->TTL = p_a;
		item->CurrentMag = item->InitialMag = p_b;
		item->Type = tShakeGlobalFading;
		Vector zero;
		zero.x = 0;
		zero.y = 0;
		zero.z = 0;
		item->Shaker = zero;
		item->pExclude = p_c;
	}
}

// FUNCTION: LEGORACERS2 0x470000
void cEffectCameraShaker::MakeAShake(int p_kind, Vector& p_pos, float p_a, float p_b, float p_c, cLegoRacer* p_d)
{
	sCamShake* item = GetNextShake();
	if (item) {
		Vector zero;
		zero.x = 0;
		zero.y = 0;
		zero.z = 0;
		item->Type = p_kind;
		item->Pos = p_pos;
		item->TTL = p_a;
		item->TimeLeft = p_a;
		item->Radius = p_b;
		item->InitialMag = p_c;
		item->CurrentMag = p_c;
		item->Shaker = zero;
		item->pExclude = p_d;
	}
}

// FUNCTION: LEGORACERS2 0x470090
sCamShake* cEffectCameraShaker::GetNextShake()
{
	if (m_Count == 32) {
		return 0;
	}

	return &m_Items[m_Count++];
}

// FUNCTION: LEGORACERS2 0x4700b0
void cEffectCameraShaker::StopAShake(int p_index)
{
	m_Count--;
	m_Items[p_index] = m_Items[m_Count];
}
