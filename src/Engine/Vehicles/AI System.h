#ifndef AITRACK_H
#define AITRACK_H

#include "Engine/Objects/GenMobile.h"

#include "Engine/Core/ClassRegister.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Visualization Objects.h"

#include <stdio.h>
#include "Engine/Splines/ControlPoints.h"

class cModel;

// The AI track description and the kill volumes (unit 0x4b4ef0 - 0x4b7530).
//
// AI track: cAISupervisor (one per track, parent of the sections), cAISection (a stretch of track
// with up to 8 predecessors / successors and 8 quads describing its centre line) and cAIQuad (a
// debug quad, drawn as a textured model in development builds). The AI drivers find where they are
// on the track with the cAISupervisor search methods, which update a section / quad pair in place.
//
// Kill volumes: cKillSphere and cKillBox register with cKillSphereSupervisor (looked up by the name
// "KillSphereSupervisor"); TestPosition asks whether a point is inside any of them.

class cAISupervisor;
class cAISection;
class cKillSphere;
class cKillBox;

// ---------------------------------------------------------------------------
// Kill volumes
// ---------------------------------------------------------------------------

// Description of a cAISupervisor (the common head, then four ints).
struct sInitAISupervisor : public sInitCObject { // PS2 name
	int m_AgentLimit;         // 0x34 UNSURE-NAME
	int m_Difficulty;         // 0x38 UNSURE-NAME
	int m_TrackMode;         // 0x3c UNSURE-NAME
	int m_Count;           // 0x40
};

// Description of a cKillSphere (the common head, then the sphere at 0x34).
struct sKillSphereDesc : public sInitCObject {
	Vector m_Pos;          // 0x34
	float m_Radius;       // 0x40
};

// Description of a cKillBox.
struct sKillBoxDesc : public sInitCObject {
	Vector m_Pos;          // 0x34
	Vector m_Size;         // 0x40 full extents
};

// Spherical kill volume. Registers with the supervisor unless the object is flagged 0x800000.
// SIZE 0x70
// VTABLE: LEGORACERS2 0x535ea8
class cKillSphere : public cObject {
public:
	cKillSphere(sKillSphereDesc* p_desc)
		: cObject(tGeneral, p_desc, 0)
	{
		m_Pos = p_desc->m_Pos;
		float r = p_desc->m_Radius;
		m_Radius = r;
		m_RadiusSq = r * r;
		m_Group = p_desc->State.LayerNumber;
	}

	// FUNCTION: LEGORACERS2 0x45fa20 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); } // VTable0x50: 0x45fa20 (shared)

	void InitialiseObject();      // register with the supervisor
	void ShutDownObject();      // unregister
	int UpdateObject(float p_time); // development builds: draw the sphere

	Vector m_Pos;            // 0x58
	float m_Radius;         // 0x64
	float m_RadiusSq;       // 0x68
	unsigned char m_Group;  // 0x6c
};

// Box-shaped kill volume (axis aligned). In development builds it builds a mesh of the box corners.
// SIZE 0x84
// VTABLE: LEGORACERS2 0x535f0c
class cKillBox : public cObject {
public:
	cKillBox(sKillBoxDesc* p_desc)
		: cObject(tGeneral, p_desc, 0), m_pVerts(0)
	{
		m_Pos = p_desc->m_Pos;
		m_Size = p_desc->m_Size;
		m_Group = p_desc->State.LayerNumber;
	}

	// FUNCTION: LEGORACERS2 0x4b6f30
	virtual int GetObjectSize() { return sizeof(*this); }

	void InitialiseObject();      // register with the supervisor, or build the corner mesh
	void ShutDownObject();      // unregister / free the mesh
	int UpdateObject(float p_time); // development builds: draw the box

	int PointInBox(const Vector& p_pos); // 1 if the point is inside the box

	Vector m_Pos;            // 0x58 centre
	Vector m_Size;           // 0x64 full extents
	Vector m_HalfSize;       // 0x70 half extents (set by InitialiseObject)
	unsigned char m_Group;  // 0x7c
	Vector* m_pVerts;        // 0x80 8 corners, development builds only
};

// Holds the kill volumes (64 of each). Found by name ("KillSphereSupervisor") by the volumes.
// SIZE 0x258
// VTABLE: LEGORACERS2 0x535d18
class cKillSphereSupervisor : public cObject {
public:
	cKillSphereSupervisor(sInitCObject& p_desc);

	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14: 0x403910
	// FUNCTION: LEGORACERS2 0x48e510 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); } // VTable0x50: 0x48e510 (shared)

	int UpdateObject(float) { return 0; } // PS2 overrides it here; slot 6: 0x403900
	void InitialiseObject();      // clear the lists
	void ShutDownObject();      // shut down every volume

	void AddSphere(cKillSphere* p_sphere);  // add
	void AddBox(cKillBox* p_box);        // add
	void RemoveSphere(cKillSphere* p_sphere);  // remove
	void RemoveBox(cKillBox* p_box);        // remove
	int TestPosition(const Vector& p_pos);            // 1 if the point is inside a sphere or a box

	cKillSphere* m_Spheres[64]; // 0x58
	cKillBox* m_Boxes[64];      // 0x158
};

// VTABLE: LEGORACERS2 0x535e98
class cRegisterKillSphere : public cObjectFactory {
public:
	cRegisterKillSphere(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4b6df0
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		((sKillSphereDesc*) p_desc)->State.SetUpdateSleep(1);

		return new cKillSphere((sKillSphereDesc*) p_desc);
	}
};

// VTABLE: LEGORACERS2 0x535efc
class cRegisterKillBox : public cObjectFactory {
public:
	cRegisterKillBox(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4b6ea0
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		((sKillBoxDesc*) p_desc)->State.SetUpdateSleep(1);

		return new cKillBox((sKillBoxDesc*) p_desc);
	}
};

// VTABLE: LEGORACERS2 0x535f60
class cRegisterKillSphereSupervisor : public cObjectFactory {
public:
	cRegisterKillSphereSupervisor(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4b6f70
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		return new cKillSphereSupervisor(*(sInitCObject*) p_desc);
	}
};

// ---------------------------------------------------------------------------
// AI track
// ---------------------------------------------------------------------------

// One quad of a section's centre line, 0x24 bytes (9 floats).
struct sAIQuadRec {
	Vector m_Pos;       // 0x00 centre of the quad
	Vector m_Dir;       // 0x0c direction along the track
	float m_Width0;    // 0x18
	float m_Width1;    // 0x1c
	unsigned short m_SlowDown; // 0x20 nonzero: lowers the AI speed limits in this quad (UNSURE-NAME)
	unsigned short m_QuadFlags;  // 0x22 UNSURE-NAME
};

// Description of a cAISection (common head, then these from 0x34).
struct sInitAISection : public sInitCObject { // PS2 name
	int m_Index;          // 0x34 1-based index in the supervisor
	int m_Next[8];        // 0x38 successor section indices (0 = unused)
	int m_Prev[8];        // 0x58 predecessor section indices
	short m_Shortcut;     // 0x78 (cAISection::m_shortcut)
	short m_Priority;      // 0x7a UNSURE-NAME
	float m_SpeedLimit;   // 0x7c (cAISection::m_speedLimit)
	sAIQuadRec m_Quads[8]; // 0x80
};

// Description of a cAIQuad.
struct sInitAIQuad : public sInitCObject { // PS2 name
	Vector m_Corners[4];   // 0x34
	Vector m_Centre;      // 0x64 UNSURE-NAME
	char m_QuadData[0x96 - 0x70]; // 0x70 UNSURE-NAME
	short m_SpeedPercent;      // 0x96 changed from 1 to 100 by cAIQuad::InitialiseObject UNSURE-NAME
};

// A stretch of the AI track. Registers with the supervisor (the parent) in release builds.
// SIZE 0x1c8
// VTABLE: LEGORACERS2 0x535d6c
class cAISection : public cObject {
public:
	cAISection(sInitAISection* p_desc); // 0x4b5680

	// FUNCTION: LEGORACERS2 0x4b56d0
	virtual int GetObjectSize() { return sizeof(*this); }

	void InitialiseObject();      // copy the description, register with the supervisor

	cAISupervisor* m_pSupervisor; // 0x58
	int m_Index;                 // 0x5c 1-based
	int m_Next[8];               // 0x60 successor indices (compact: unused entries are 0)
	int m_Prev[8];               // 0x80 predecessor indices
	short m_Shortcut;            // 0xa0 nonzero: branch taken only by agents that ask for it, else avoided. UNSURE-NAME
	short m_Priority;             // 0xa2 copied from the description, never read UNSURE-NAME
	float m_SpeedLimit;          // 0xa4 speed limit of the section (cCarAIObject). UNSURE-NAME
	sAIQuadRec m_Quads[8];       // 0xa8
};

// A cAIQuad corner: a Vector whose default constructor copies DefaultPosition. The type makes
// m_corners be built by the member-array construction loop, before the vptr store.
struct sAIQuadCorner : public Vector {
	sAIQuadCorner() { *(Vector*) this = DefaultPosition; }
};

// Debug quad of the AI track: four corners drawn as a double-sided textured model.
// SIZE 0xc0
// VTABLE: LEGORACERS2 0x535dc0
class cAIQuad : public cObject {
	static short BitMapNum; // PS2 cAIQuad::BitMapNum (0x679c44)
	static short MaterialIndex; // PS2 cAIQuad::MaterialIndex (0x679bc4)

public:
	cAIQuad(sInitAIQuad* p_desc); // 0x4b57f0
	virtual ~cAIQuad();           // 0x4b5a50 (deleting destructor 0x4b5860)

	// FUNCTION: LEGORACERS2 0x4b5850
	virtual int GetObjectSize() { return sizeof(*this); }

	void InitialiseObject();      // development builds: build the model
	void ShutDownObject();      // development builds: release it
	void MakeModel();      // build the quad model (cModel with one mesh of 4 vertices, 4 triangles)

	cModel* m_pModel;          // 0x58
	sAIQuadCorner m_Corners[4]; // 0x5c each starts as DefaultPosition (member-array construction loop)
	Vector m_Centre;          // 0x8c copied from the description at 0x64, never read UNSURE-NAME
	char m_QuadData[0x28];     // 0x98 not used by this unit UNSURE-NAME
};

// The AI driver objects (cAIObject, Berg AI.h, and its subclasses) are what the supervisor calls agents.
class cAIObject;

// The AI track. Sections are 1-based: m_sections[i - 1] is section i; m_count is the number of
// sections. Section / quad positions are passed around as a (cAISection*, int quad) pair, always by
// pointer so that the search functions can update them in place.
// SIZE 0x90c
// VTABLE: LEGORACERS2 0x535e14
class cAISupervisor : public cObject {
public:
	void SetAIObjectSleeping(cGeneralMobile* p_object, int p_sleeping); // empty on PC (0x489970)
	cAISupervisor(sInitAISupervisor* p_desc); // 0x4b5ff0

	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14: 0x403910
	virtual int UpdateObject(float p_time); // out of line (PS2)

	// FUNCTION: LEGORACERS2 0x4b6050
	virtual int GetObjectSize() { return sizeof(*this); }

	void InitialiseObject();                                       // 0x4b6060: copy the description, clear the tables
	void RegisterAISection(cAISection* p_section);                  // register a section
	cObject* RegisterObject(cGeneralMobile* p_car, String24 p_className, int p_extra); // create an AI agent for a car
	void ChangeRegisteredObject(cGeneralMobile* p_car, cGeneralMobile* p_newCar);                // retarget an agent and clear its list
	cAIObject* GetAIObject(cGeneralMobile* p_car);                         // find the agent of a car

	// Advance the (section, quad) pair p_section / p_quad along the track (forwards when p_forward is
	// set) while the position is past the quad: at most 100 steps.
	void FindNextPoint(cAISection** p_section, int* p_quad, const Vector& p_pos, Vector& p_dir, int p_forward, int p_a6, cGeneralMobile* p_a7);
	// Step to the next / previous section when the quad index overflows: picks the successor whose
	// quad faces p_dir best (p_agent != 0: the one with the shortest route to the agent's section).
	void AdvanceSection(cAISection*& p_section, const Vector& p_pos, Vector& p_dir, int p_forward, int p_flag, cGeneralMobile* p_agent);
	int RecurseDistToSection(cAISection* p_from, cAISection* p_to, int p_dist, int p_depth); // route length in sections
	// Average direction of the next four quads; written to p_out (x and z negated when not forward).
	void GetAverageCurve(cAISection** p_section, int* p_quad, const Vector& p_pos, int p_forward, Vector& p_out, int p_a6, Vector p_dir);
	// Nearest quad to p_pos over all sections (starts from the current pair).
	void FindWhereIAm(cAISection** p_section, int* p_quad, const Vector& p_pos);
	int IsPointInFront(cAISection* p_a, int p_quadA, cAISection* p_b, int p_quadB, int p_unused, int p_flag);
	int RecurseIPIFForward(cAISection* p_from, cAISection* p_to, int p_depth); // steps forwards from p_from to p_to, 9 = not found
	int RecurseIPIFBackward(cAISection* p_from, cAISection* p_to, int p_depth); // steps backwards

	int m_Count;                      // 0x58 number of sections
	cAISection* m_Sections[256];      // 0x5c
	int m_TrackMode;                   // 0x45c description 0x3c, never read UNSURE-NAME
	int m_Difficulty;                   // 0x460 description 0x38, never read UNSURE-NAME
	char m_SectionData[0x400];           // 0x464 UNSURE-NAME
	int m_AgentLimit;                   // 0x864 description 0x34, never read UNSURE-NAME
	float m_Scratch[8];               // 0x868 AdvanceSection's per-neighbour scores
	int m_AgentCount;                 // 0x888
	cAIObject* m_Agents[32];           // 0x88c
	void ResetObject(cGeneralMobile* p_object); // PS2-DECL: no PC code
};

// VTABLE: LEGORACERS2 0x535e68
class cRegisterAISupervisor : public cObjectFactory {
public:
	cRegisterAISupervisor(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4b6c80
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		return new cAISupervisor((sInitAISupervisor*) p_desc);
	}
	// FUNCTION: LEGORACERS2 0x4ba110 FOLDED
	int GetVersionNum() { return 3; } // 0x4ba110 (shared)
	// FUNCTION: LEGORACERS2 0x4b6cb0
	int ConvertInitDataToNewFormat(void* p_buffer, unsigned int& p_size, int p_c, unsigned int p_bufferSize) // "AI Supervisor Layer %i"
	{
		if (p_c < 2) {
			sInitAISupervisor* desc = (sInitAISupervisor*) p_buffer;
			sprintf(desc->ObjName.Name, "AI Supervisor Layer %i", desc->State.LayerNumber);
			return 1;
		}

		return 0;
	}
};

// VTABLE: LEGORACERS2 0x535e78
class cRegisterAISection : public cObjectFactory {
public:
	cRegisterAISection(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4b6d20
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		((sInitAISection*) p_desc)->State.SetUpdateSleep(1);

		return new cAISection((sInitAISection*) p_desc);
	}
};

// VTABLE: LEGORACERS2 0x535e88
class cRegisterAIQuad : public cObjectFactory {
public:
	cRegisterAIQuad(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4b6d90
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		return new cAIQuad((sInitAIQuad*) p_desc);
	}
};

extern cRegisterKillSphere RegisterKillSphere;
extern cRegisterKillBox RegisterKillBox;
extern cRegisterKillSphereSupervisor RegisterKillSphereSupervisor;
extern cRegisterAISection RegisterAISection;
extern cRegisterAISupervisor RegisterAISupervisor;

#endif // AITRACK_H
