#ifndef SURFACEMANAGER_H
#define SURFACEMANAGER_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Render/RGBA.h"

// One surface description, 0x14 bytes: the surface manager's table entries and what
// cAtomPhysics::GetSurfacePropsAtPos fills in. Every contact handler starts from the same defaults: the inline
// default constructor.
struct sPhysicalSurfaceProps {
	sPhysicalSurfaceProps() : m_Grip(1.0f), m_Drag(0.0f), m_EffectScale(0.0f), m_Colour(0, 0, 0, 0), m_Type(0)
	{
		m_flags.m_Bit0 = 0;
		m_flags.m_Bit1 = 1;
		m_flags.m_Rest = 0;
	}

	// Reset of the racer's surface record (cLegoRacer +0xe4) at the start of each physics step and by the
	// minifig's sAISurface.
	// UNSURE-NAME: invented helper name.
	void ResetGrip()
	{
		m_Type = 0;
		m_Drag = 1.0f;
		m_Grip = 1.0f;
	}

	float m_Grip;             // 0x00 UNSURE-NAME: grip factor, 1.0 = full grip
	float m_Drag;          // 0x04 UNSURE-NAME
	float m_EffectScale;      // 0x08 UNSURE-NAME: scales the spark effect colour; below 0.1 no sparks
	cRGBA m_Colour;           // 0x0c
	short m_Type;              // 0x10 priority; 100 = the surface that sets the wheel's m_specialSurfaceFrames to 5
	union {
		unsigned short m_FlagsWord;  // 0x12 UNSURE-NAME: bit 0: ice cracks, bit 1: skid marks
		struct {
			unsigned short m_Bit0 : 1;
			unsigned short m_Bit1 : 1;
			unsigned short m_Rest : 14;
		} m_flags;
	};
};

// The surface table of the object description (PS2 name), copied wholesale by cSurfaceManager's
// init list, so the sPhysicalSurfaceProps elements run no default constructor.
struct sSurfaceManagerData {
	sSurfaceManagerData(); // PS2, unreferenced (Physical Surface Properties.cpp): no PC code
	sPhysicalSurfaceProps m_Surfaces[0x40];     // 0x00
	char m_SurfaceExtra[0x600];    // 0x500 UNSURE-NAME
};

// Description passed to the surface manager's factory: the generic header, then the table.
struct sSurfaceManagerDesc : public sInitCObject { // 0x00 head (flags, names) = PS2 sInitCObject
	sSurfaceManagerData m_Table;  // 0x34
};

class cSurfaceManagerBase;

// Abstract base of the surface manager, 0x58 bytes (a bare cObject): its constructor records the instance in
// pSurfaceManager. The table is cSurfaceManager's member.
// SYNTHETIC: LEGORACERS2 0x4e7e90
// cSurfaceManager::`scalar deleting destructor'

// VTABLE: LEGORACERS2 0x536d64
class cSurfaceManagerBase : public cObject {
public:
	static cSurfaceManagerBase* pSurfaceManager; // PS2 cSurfaceManagerBase::pSurfaceManager (0x6843dc)
	cSurfaceManagerBase(int p_type, sInitCObject* p_desc)
		: cObject(p_type, p_desc, 0)
	{
		cSurfaceManagerBase::pSurfaceManager = this;
	}

	virtual ~cSurfaceManagerBase() { cSurfaceManagerBase::pSurfaceManager = 0; }
	virtual sPhysicalSurfaceProps* GetpSurface(int p_index) = 0; // vtable+0x50
	virtual void CheatMode_RallySurfaces() = 0;               // vtable+0x54
};

// VTABLE: LEGORACERS2 0x536d08
class cSurfaceManager : public cSurfaceManagerBase {
public:
	cSurfaceManager(int p_type, sSurfaceManagerDesc* p_desc)
		: cSurfaceManagerBase(p_type, p_desc), m_Table(p_desc->m_Table)
	{
	}
	virtual sPhysicalSurfaceProps* GetpSurface(int p_index); // vtable+0x50
	virtual void CheatMode_RallySurfaces();     // vtable+0x54: remaps every surface's grip
	// FUNCTION: LEGORACERS2 0x4e7e80
	virtual int GetObjectSize() { return 0xb58; }

	sSurfaceManagerData m_Table; // 0x58
};

class cObjectFactory;
extern cObjectFactory* pRegisterSurfaceManager;

#endif // SURFACEMANAGER_H
