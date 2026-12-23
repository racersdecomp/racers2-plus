#include "Game Code/Game Objects/Plus Walker.h" // PLUS
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "Engine/Core/Text Case.h" // PLUS
#include "Engine/Core/Speed Conversion.h"
#include "Engine/Objects/CheckPoint.h"
#include "Engine/Objects/GenMobile.h"
#include "Engine/Objects/Object Flags.h"
#include "Game Code/Load World.h"
#include "Engine/Render/Visualization Objects.h"
#include "Engine/Objects/LapTimer.h"
#include "Engine/Collision/scInterface.h"
#include "Game Code/AI/Berg AI.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Net Play.h" // PLUS

#include <math.h>
#include <stdio.h>

// Static initialisers: 0x4bb9d0/0x4bb9e0 (2 pi, from maths.h); 0x4bcc10/0x4bcc20 and
// 0x4bccb0/0x4bccc0 build the factories. 0x4bcd80 is the compiler-generated cAtomPhysics adjustor
// thunk for the deleting destructor (sub ecx, 0x58; jmp 0x4391c0).

// Defined further down, where the original has its initialiser 0x4bcc20: its name string follows the
// strings of the functions before it (D14).

// GLOBAL: LEGORACERS2 0x54a3dc
cObjectFactory* pRegisterCheckPointSupervisor = &gRegisterCheckPointSupervisor;

// Defined further down, where the original has its initialiser 0x4bccc0: its name string follows the
// strings of the functions before it (D14).

// GLOBAL: LEGORACERS2 0x54a3e0
cObjectFactory* pRegisterCheckPoint = &gRegisterCheckPoint;

// Nonzero: draw the links between checkpoints (VisualiseCPLinks). Explicit zero initialiser: the original has it
// after UpdateObject's RacePositions, at the end of the unit's .bss (rule D10 part b).
// GLOBAL: LEGORACERS2 0x67a068
int cCheckPointSupervisor::VisualisationOn = 0;

// FUNCTION: LEGORACERS2 0x4bb9f0
cCheckPoint::cCheckPoint(sInitCheckPoint& p_desc)
	: cGeneralStatic(9, &p_desc), m_Index(p_desc.m_Index), m_Progress(p_desc.m_Progress), m_Gate(p_desc.m_Gate),
	  m_Radius(p_desc.m_Radius), m_pModel(0), m_pActiveModel(0)
{
	int i;
	for (i = 3; i >= 0; i--) {
		m_Next[i] = p_desc.m_Next[i];
	}

	for (i = 3; i >= 0; i--) {
		m_Weight[i] = p_desc.m_Weight[i];
	}

	unsigned char group = p_desc.State.LayerNumber;
	cLayerMask mask;
	unsigned int fill = 0;
	if (group == 0xfc) {
		fill = 0xffffffff;
	}

	for (i = 0; i < 8; i++) {
		mask.Bits[i] = fill;
	}

	if (group != 0xfc) {
		mask.FlipLayer(group);
	}

	m_pSupervisor = (cCheckPointSupervisor*) cObject::GetcObject(p_desc.ParentName, 1, &mask);
	m_pSupervisor->RegisterCheckPoint(this);
}

static const char c_startGate[] = "game data\\common\\models\\start lights\\start_lights.md2"; // PLUS
static const char c_tallStartGate[] = "game data\\common\\models\\start lights\\start_lights_mech.md2";

// FUNCTION: LEGORACERS2 0x4bbb10
void cCheckPoint::InitialiseObject()
{
	sFileName& name = pRenderObject->Name;
	if (StrCompareNoCase(name.Name, c_startGate) == 0 && PlusSpecial::TallGate()) {
		name = sFileName(c_tallStartGate); // PLUS: the boss race's on Mars, for a big walker to go under
	}
	cGeneralStatic::InitialiseObject();
	GetControl().SetAIData(tAIDataCheckpoint);
	cModel* model = pRenderObject->pModel;
	m_pModel = model;
	m_pActiveModel = model;
	cCollisionSystem::EnableCollisions(GetCollisionObject());
}

// FUNCTION: LEGORACERS2 0x4bbb50
void cCheckPoint::ShutDownObject()
{
	pRenderObject->pModel = m_pModel;
	cGeneralStatic::ShutDownObject(); // folded with cGeneralMobile::ShutDownObject at 0x4bcef0
}

// The gate tests' own vector helpers (no PS2 counterpart): the difference returns a derived type by value and the
// dot sums (x + y) + z. Written out in place, the `-=` of the
// distance check is expanded where the original calls it. UNSURE-NAME
struct sGateVec : public Vector {};

static inline sGateVec GateSub(const Vector& p_a, const Vector& p_b) // HELPER-FIT
{
	sGateVec r;
	r.Vector::operator=(p_a);
	r -= p_b;
	return r;
}

static inline float GateDot(const Vector& p_a, const Vector& p_b) // HELPER-FIT
{
	return FADD(FADD(p_a.x * p_b.x, p_a.y * p_b.y), p_a.z * p_b.z);
}

// Tells whether the racer crossed the gate since its last position: the point where the segment from the
// last position to the current one meets the gate's plane must lie inside the gate's polygon.

// FUNCTION: LEGORACERS2 0x4bbb70
int cCheckPoint::DoObjectToCPCheck(const cCheckPointObjectInfo* p_racer, float p_time, float& p_distSq)
{
	cGeneralMobile* racer = p_racer->pObject;
	float distSq = GetPos(*racer->cObject::pPhysicsObject)->DistanceSquared(m_Gate.m_Centre);
	// PLUS: a played walker's origin rides high enough to pass over a gate: near it, only the flat position counts
	float rise = PlusWalker::Body == racer ? GetPos(*racer->cObject::pPhysicsObject)->y - m_Gate.m_Centre.y : 100.0f;
	int flat = rise < 25.0f && rise > -25.0f;
	if (flat) {
		distSq -= rise * rise;
	}
	p_distSq = distSq;

	if (distSq > GetRadius() * GetRadius()) {
		return 0;
	}

	Vector p = p_racer->GetLastPos();
	const Vector& pos = *GetPos(*racer->cObject::pPhysicsObject); // UNSURE-REF: reference local reproduces original order; author intent unverified
	Vector cur = pos;
	if (flat) { // PLUS
		p.y = m_Gate.m_Centre.y;
		cur.y = m_Gate.m_Centre.y;
	}
	Vector da_v = GateSub(GetGateCentre(), p);
	const Vector& gn = GetGateNormal(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	float da = GateDot(da_v, gn);
	Vector db_v = GateSub(m_Gate.m_Centre, cur);
	float db = GateDot(db_v, m_Gate.m_Normal);

	Vector hit;
	if (da == 0.0f) {
		if (db == 0.0f) {
			hit = p;
			hit.x = p.x + cur.x;
			hit.y += cur.y;
			hit.z += cur.z;
			hit *= 0.5f;
		}
		else {
			hit = p;
		}
	}
	else if (db == 0.0f) {
		hit = pos;
	}
	else {
		if ((da < 0.0f && db > 0.0f) || (da > 0.0f && db < 0.0f)) {
			Vector dir = GateSub(cur, p); // PLUS: cur is pos but for a played walker
			hit = p;
			float t = da / GateDot(dir, m_Gate.m_Normal);
			hit.AddScaled(dir, t);
		}
		else {
			return 0;
		}
	}

	int count = m_Gate.m_Count;
	Vector* vert = m_Gate.m_Verts;
	Vector* prev = &vert[count - 1];
	for (int i = 0; i < count; i++, vert++) {
		Vector u = GateSub(*prev, hit);
		Vector v = GateSub(*vert, hit);
		Vector n;
		n.Cross(u, v);
		if (GateDot(n, m_Gate.m_Normal) < 0.0f) {
			return 0;
		}

		prev = vert;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4bbf60
cCheckPointSupervisor::cCheckPointSupervisor(sInitCheckPointSupervisor& p_desc)
	: cObject(tGeneral, &p_desc, 0), m_pLapTimer(0), m_Reset(1), m_Laps(1), m_Loop(0),
	  m_Count(p_desc.m_Count),
	  m_Start(p_desc.m_Start),
	  m_RacerCount(0), m_HumanCount(0), m_Finished(0), m_LeaderIndex(0),
	  m_Withdrawn(0)
{
	for (int i = 0; i < 50; i++) {
		m_CheckPoints[i] = 0;
	}
}

// SYNTHETIC: LEGORACERS2 0x4bc000
// cCheckPointSupervisor::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4bc020
cCheckPointSupervisor::~cCheckPointSupervisor()
{
}

// FUNCTION: LEGORACERS2 0x4bc050
void cCheckPointSupervisor::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced()) && !cApplication::GetApp()->IsEditor()) {
		sInitCObject desc(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Lap Timer Manager"), &String24(""));
		m_pLapTimer = new cLapTimerManager(&desc);
		m_pLapTimer->GetControl().SetNoAutoDelete(1);
	}

	cObject::InitialiseObject();

	if (!cApplication::GetApp()->IsEditor()) {
		m_pLapTimer->InitialiseObject();
	}
}

// FUNCTION: LEGORACERS2 0x4bc110
void cCheckPointSupervisor::ShutDownObject()
{
	if (!cApplication::GetApp()->IsEditor()) {
		m_pLapTimer->ShutDownObject();
	}

	cObject::ShutDownObject();

	if (!cApplication::GetApp()->IsEditor()) {
		delete m_pLapTimer;
	}
}

// FUNCTION: LEGORACERS2 0x4bc160
void cCheckPointSupervisor::ResetCheckPointSystem()
{
	for (int i = 0; i < m_RacerCount; i++) {
		m_Racers[i].ResetInfo();
	}

	m_Finished = 0;
	m_Reset = 1;
	m_Withdrawn = 0; // PLUS
}

// PLUS
void cCheckPointSupervisor::WithdrawRacer(cCheckPointObjectInfo* p_racer)
{
	int which = (int) (p_racer - m_Racers);
	if (which < 0 || which >= m_RacerCount || (m_Withdrawn >> which & 1)) {
		return;
	}
	int i, last = m_RacerCount;
	for (i = 0; i < m_RacerCount; i++) {
		if (!m_Racers[i].RacePosition) {
			m_Racers[i].RacePosition = i + 1; // as UpdateObject takes it
		}
		last -= m_Withdrawn >> i & 1;
	}
	for (i = 0; i < m_RacerCount; i++) {
		if (!(m_Withdrawn >> i & 1) && m_Racers[i].RacePosition > p_racer->RacePosition) {
			m_Racers[i].RacePosition--;
		}
	}
	p_racer->RacePosition = last;
	p_racer->ResetStateFlags();
	m_Withdrawn |= 1u << which;
}

// FUNCTION: LEGORACERS2 0x4bc1c0
int cCheckPointSupervisor::UpdateObject(float p_time)
{
	static int RacePositions[8]; // racer indices in race order (0x67a048; PS2 function-local RacePositions)
	if (!m_Count) {
		return 0;
	}

	if (cCheckPointSupervisor::VisualisationOn) {
		VisualiseCPLinks();
	}

	if (!m_Reset) {
		m_Finished = 0;
		int last = 0;
		cCheckPointObjectInfo* racer = m_Racers;
		int i;

		int racing = m_HumanCount; // PLUS: those who have left stay last, outside the order
		for (i = 0; i < m_RacerCount; i++, racer++) {
			if (m_Withdrawn >> i & 1) { // PLUS
				racing--;
				continue;
			}
			racer->ResetStateFlags(); // inline setter: keeps the store before the lap load

			int lap = racer->GetLap();
			if (lap > racer->GetNumLaps()) {
				m_Finished++;
				if (racer->GetRacePosition() >= last) {
					last = racer->GetRacePosition();
				}
			}
			else {
				int place = racer->GetRacePosition();
				if (!place) {
					place = i + 1;
				}

				RacePositions[place - 1] = i;

				int from = racer->CurrentCPIndex;
				int* next;
				int nextCount;
				if (!from) {
					next = &m_Start;
					nextCount = 1;
				}
				else {
					nextCount = 4;
					next = m_CheckPoints[from - 1]->m_Next;
				}

				int crossed = 0;
				int best = 0;
				float bestDist = 1e12f;

				for (int j = 0; j < nextCount; j++, next++) {
					if (*next) {
						float dist;
						cCheckPoint* cp = m_CheckPoints[*next - 1];
						if (cp->DoObjectToCPCheck(racer, p_time, dist)) {
							racer->CurrentCPIndex = *next;
							crossed = 1;
							racer->StateFlags |= 1;
							best = *next;
							bestDist = 0.0f;
							break;
						}

						if (dist >= 1e12f) {
							dist = 1e12f;
						}

						if (dist < bestDist) {
							best = *next;
							bestDist = dist;
						}
					}
				}

				racer->NearestCPIndex = best;
				racer->NearestCPDist = sqrtf(bestDist);
				Vector& dir = racer->NearestCPDir; // UNSURE-REF: reference local reproduces original order; author intent unverified
				dir = m_CheckPoints[best - 1]->m_Gate.m_Centre;
				Vector* pos = racer->pObject->GetPosition();
				dir.x -= pos->x;
				dir.y -= pos->y;
				dir.z -= pos->z;
				cCheckPointObjectInfo* state = racer;
				state->NearestCPDirNormalised = 0;
				state->LapLinePos = CalculateLapLinePos(from, best, state->NearestCPDist, crossed);

				if (crossed && best == m_Start) {
					racer->IncrementLap(m_Laps, m_Loop);
				}
			}
		}

		if (racing > 0) { // PLUS: here and below, m_HumanCount
			for (i = last; i <= racing - 1; i++) {
				if (i == racing - 1) {
					m_Racers[RacePositions[i]].RacePosition = racing;
					break;
				}

				int b = RacePositions[i + 1];
				int a = RacePositions[i];
				if (m_Racers[b].GetTotal() > m_Racers[a].GetTotal()) {
					RacePositions[i] = b;
					RacePositions[i + 1] = a;
				}

				m_Racers[RacePositions[i]].RacePosition = i + 1;
			}
		}

		if (m_HumanCount) {
			for (i = 1; i <= m_Count; i++) {
				cCheckPoint* cp = m_CheckPoints[i - 1];
				cp->pRenderObject->pModel = cp->m_pModel;
			}

			int local = LocalRacer(); // PLUS: the markers show this player's way
			if (m_Racers[local].GetLap() <= m_Laps) {
				int* next;
				int nextCount;
				if (!m_Racers[local].CurrentCPIndex) {
					next = &m_Start;
					nextCount = 1;
				}
				else {
					nextCount = 4;
					next = m_CheckPoints[m_Racers[local].CurrentCPIndex - 1]->m_Next;
				}

				for (int j = nextCount; j > 0; j--, next++) {
					if (*next) {
						cCheckPoint* cp = m_CheckPoints[*next - 1];
						cp->pRenderObject->pModel = cp->m_pActiveModel;
					}
				}
			}
		}
	}

	cCheckPointObjectInfo* r = m_Racers;
	for (int k = 0; k < m_RacerCount; k++, r++) {
		if (r->pObject) {
			r->ObjWorldPos = *r->pObject->GetPosition();
		}
	}

	m_Reset = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4bc580
void cCheckPointSupervisor::RegisterCheckPoint(cCheckPoint* p_checkPoint)
{
	m_CheckPoints[p_checkPoint->m_Index - 1] = p_checkPoint;
}

// FUNCTION: LEGORACERS2 0x4bc5a0
cCheckPointObjectInfo* cCheckPointSupervisor::RegisterObject(cGeneralMobile* p_racer, int p_human)
{
	int found = 1;
	cCheckPointObjectInfo* racer = FindRacer(p_racer);
	if (!racer) {
		racer = &m_Racers[m_RacerCount];
		found = 0;
	}

	racer->pObject = p_racer;
	if (p_racer) {
		racer->UpdatePos();
	}

	racer->CurrentCPIndex = 0;
	racer->Lap = 0;
	racer->NumLaps = m_Laps;
	racer->LapLinePos = 0;

	if (!found) {
		racer->RacePosition = 0;

		int laps = m_Laps;
		int a = laps / 2 + 1;
		if (a >= 5) {
			a = 5;
		}

		if (laps >= 9) {
			laps = 9;
		}

		racer->pTimer = m_pLapTimer->GetLapTimer(laps, a);
		m_RacerCount++;

		if (p_human) {
			m_HumanCount++;
		}
	}

	return racer;
}

// FUNCTION: LEGORACERS2 0x4bc690
void cCheckPointSupervisor::ChangeRegisteredObject(cGeneralMobile* p_old, cGeneralMobile* p_new)
{
	cCheckPointObjectInfo* racer = FindRacer(p_old);
	if (racer) {
		racer->pObject = p_new;
		if (p_new) {
			racer->UpdatePos();
		}
	}
}

// STAND-IN, size fitted: PS2 cCheckPointSupervisor::UnRegisterObject is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (160 bytes, 9 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cCheckPointSupervisor::UnRegisterObject(cGeneralMobile* p_racer)
{
	rand(); rand(); rand(); rand(); rand(); rand();
	rand(); rand(); rand();

	for (int i = 0; i < m_RacerCount; i++) {
		if (m_Racers[i].pObject == p_racer) {
			m_RacerCount--;
			for (int j = i; j < m_RacerCount; j++) {
				m_Racers[j] = m_Racers[j + 1];
			}

			return;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4bc700
void cCheckPointSupervisor::ResetTimers()
{
	for (int i = 0; i < m_RacerCount; i++) {
		cLapTimer* timer = m_Racers[i].pTimer;
		if (timer) {
			timer->Reset();
			if (!timer->Paused) {
				timer->Paused = 1;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4bc760
void cCheckPointSupervisor::StartTimers()
{
	for (int i = 0; i < m_RacerCount; i++) {
		cLapTimer* timer = m_Racers[i].pTimer;
		if (timer && timer->Paused) {
			timer->Paused = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4bc7a0
float cCheckPointSupervisor::CalculateLapLinePos(int p_from, int p_to, float p_dist, int p_crossed)
{
	float progress;

	if (!p_from) {
		progress = 1.0f - p_dist * 0.0001f;
		if (progress < 0.0f) {
			return 0.0f;
		}
	}
	else {
		progress = m_CheckPoints[p_to - 1]->m_Progress;
		if (!p_crossed) {
			if (p_to == m_Start) {
				progress = 1.0f;
			}

			cCheckPoint* from = m_CheckPoints[p_from - 1];
			float base = from->m_Progress;
			int i;
			for (i = 0; i < 4; i++) {
				if (from->m_Next[i] == p_to) {
					break;
				}
			}

			float weight = from->m_Weight[i];
			float t = 1.0f - p_dist * weight;
			if (t < 0.0f) {
				t = 0.0f;
			}

			progress = (progress - base) * t + base;
		}
	}

	return progress;
}

// FUNCTION: LEGORACERS2 0x4bc860
void cCheckPointSupervisor::VisualiseCPLinks()
{
	if (m_Count && cApplication::GetApp()->IsEditor()) {
		{
			cRGBA colour;
			colour.Blue = 0;
			colour.Red = 0xff;
			colour.Green = 0xff;
			colour.Alpha = 0xff;
			vizSetColour(colour);
		}

		for (int i = 1; i <= m_Count; i++) {
			cCheckPoint* cp = m_CheckPoints[i - 1];
			Vector from = *cp->cObject::pPhysicsObject->GetPosition();
			from += Vector(0.0f, 3.0f, 0.0f);

			int* next = cp->m_Next;
			for (int j = 4; j != 0; j--, next++) {
				if (*next && *next <= m_Count) {
					Vector to = *m_CheckPoints[*next - 1]->cObject::pPhysicsObject->GetPosition();
					to += Vector(0.0f, 3.0f, 0.0f);

					Vector a = from;
					a -= to;
					float distSq = a.x * a.x + (a.y * a.y + a.z * a.z);

					if (distSq >= 0.01f) {
						to.x -= from.x;
						to.y -= from.y;
						to.z -= from.z;
						to.Normalise();
						vizAddCylinder(from, to, 0.2f, sqrtf(distSq));
					}
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4bca20
cCheckPointObjectInfo::cCheckPointObjectInfo(cGeneralMobile* p_racer, int p_checkPoint)
	: pObject(p_racer), CurrentCPIndex(p_checkPoint), NearestCPIndex(0), NearestCPDist(0), NearestCPDir(0, 0, 0), NearestCPDirNormalised(0), Lap(0),
	  LapLinePos(0), StateFlags(0), RacePosition(0), pTimer(0)
{
	if (p_racer && pObject) {
		UpdatePos();
	}
}

// FUNCTION: LEGORACERS2 0x4bca80
Vector* cCheckPointObjectInfo::GetCPDir()
{
	if (!NearestCPDirNormalised) {
		if (NearestCPDist > 0.001f) {
			float inv = 1.0f / NearestCPDist;
			NearestCPDir *= inv;
			NearestCPDirNormalised = 1;
		}
		else {
			Vector up;
			up.x = 0;
			up.y = 0;
			up.z = 1.0f;
			NearestCPDirNormalised = 1;
			NearestCPDir = up;
		}
	}

	return &NearestCPDir;
}

// FUNCTION: LEGORACERS2 0x4bcb10
void cCheckPointObjectInfo::ResetInfo()
{
	if (pObject) {
		UpdatePos();
	}

	Vector zero;
	zero.x = 0;
	zero.y = 0;
	zero.z = 0;
	CurrentCPIndex = 0;
	NearestCPDir = zero;
	NearestCPDist = 0;
	Lap = 0;
	LapLinePos = 0;
	RacePosition = 0;

	if (pTimer) {
		pTimer->Reset();
	}
}

// FUNCTION: LEGORACERS2 0x4bcba0
void cCheckPointObjectInfo::IncrementLap(int p_laps, int p_loop)
{
	if (Lap > 0) {
		StateFlags |= 4;
		if (pTimer->NewLap()) {
			StateFlags |= 8;
		}
	}
	else {
		StateFlags |= 2;
	}

	if (++Lap > p_laps) {
		if (p_loop) {
			Lap = 1;
			return;
		}

		if (!pTimer->Paused) {
			pTimer->Paused = 1;
		}
	}
}

// GLOBAL: LEGORACERS2 0x67a028
cRegisterCheckPointSupervisor gRegisterCheckPointSupervisor = cRegisterCheckPointSupervisor("cCheckPointSupervisor");

// GLOBAL: LEGORACERS2 0x67a008
cRegisterCheckPoint gRegisterCheckPoint = cRegisterCheckPoint("cCheckPoint");
