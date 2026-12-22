#ifndef LIGHT_H
#define LIGHT_H

#include "Engine/Render/Render Object.h"

#include "Engine/Objects/Object Control.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/RGBA.h"

// Light object descriptions (init/desc hierarchy as PS2 sInitAmbientLight: sInitCObject base + the class's
// fields). The PS2 build inlines these lights' ctors, so the names are ours (UNSURE-NAME, pattern sInit<Class>);
// the layouts are what cLight and each light class read (the front end builds a 0x70-byte directional and the
// start lights a 0x80-byte point light description on the stack).
// SIZE 0x64
struct sInitLight : public sInitCObject {
	sInitLight(const sInitCObject& p_head, const sColour& p_ambient, const sColour& p_diffuse, const sColour& p_specular)
		: sInitCObject(p_head), m_Ambient(p_ambient), m_Diffuse(p_diffuse), m_Specular(p_specular)
	{
	}

	sColour m_Ambient;        // 0x34 (D3DLIGHT8 Ambient, see FillD3DLight)
	sColour m_Diffuse;        // 0x44
	sColour m_Specular;       // 0x54
};

// SIZE 0x70
struct sInitDirectionalLight : public sInitLight {
	sInitDirectionalLight(const sInitCObject& p_head, const sColour& p_ambient, const sColour& p_diffuse,
		const sColour& p_specular, const Vector& p_direction)
		: sInitLight(p_head, p_ambient, p_diffuse, p_specular), m_Direction(p_direction)
	{
	}

	Vector m_Direction;       // 0x64
};

// SIZE 0x80
struct sInitPointLight : public sInitLight {
	sInitPointLight(const sInitCObject& p_head, const sColour& p_ambient, const sColour& p_diffuse,
		const sColour& p_specular, const Vector& p_position, const sColour& p_rangeAttenuation)
		: sInitLight(p_head, p_ambient, p_diffuse, p_specular), m_Position(p_position), m_RangeAttenuation(p_rangeAttenuation)
	{
	}

	Vector m_Position;        // 0x64
	sColour m_RangeAttenuation; // 0x70 x = range, z = linear attenuation. UNSURE-NAME
};

// SIZE 0x98 (world data only; never built in code)
struct sInitSpotLight : public sInitPointLight {
	Vector m_Direction;       // 0x80
	Vector m_Cone;            // 0x8c x = theta, y = phi, z = falloff. UNSURE-NAME
};

// SIZE 0x118 (world data only)
struct sInitModelAndSpotLight : public sInitSpotLight {
	sFileName m_Model;        // 0x98
};

// Second base class of every light object (at 0x58, 0x3c bytes); the constructor is inline. Name and layout: PS2 DWARF cLight.
class cLight {
public:
	cLight(sInitLight* p_desc)
		: AmbientColour(p_desc->m_Ambient), DiffuseColour(p_desc->m_Diffuse), SpecularColour(p_desc->m_Specular)
	{
		SwitchedOn = 0;
		InternalID = -1;
	}
	// The front end's lights are built from an init block (inlined at 0x4297d0).
	cLight(const struct sLightInit* p_init);
	~cLight() { DeleteLight(); }

	void CreateLight();
	void SwitchLight(int p_enable);

	sColour AmbientColour;  // 0x00
	sColour DiffuseColour;  // 0x10
	sColour SpecularColour; // 0x20
	int SwitchedOn;   // 0x30 PS2 cLight::SwitchedOn
	int Pertinent;    // 0x34 PS2 cLight::Pertinent
	int InternalID;   // 0x38 PS2 cLight::InternalID (unsigned int on PS2)
public: // PS2 method names
	void DeleteLight(); // 0x4bed00
};

namespace gfx
{
struct Light; // PORT: was _D3DLIGHT8
}
void FillD3DLight(gfx::Light* p_light, cLight* p_data); // fills a light from the colours of a light object. UNSURE-NAME

// cObject (Object Control.h) declares all 20 of its virtual slots; the light classes add slot 20 on.

// VTABLE: LEGORACERS2 0x530534 cDirectionalLight
class cDirectionalLight : public cObject, public cLight {
public:
	cDirectionalLight(sInitDirectionalLight* p_desc)
		: cObject(tGeneral, p_desc, 0), cLight(p_desc), Direction(p_desc->m_Direction)
	{
		Direction.Normalise();
	}
	cDirectionalLight(sObjectDesc* p_desc, const struct sLightInit* p_init);

	// FUNCTION: LEGORACERS2 0x42a2e0
	void InitialiseObject()
	{
		if (!(GetControl().GetMemAlloced())) {
			CreateLight();
		}

		cObject::InitialiseObject();
		SetLightInfo();
		SwitchLight(!(GetControl().EditorSleepAll | GetControl().GetRenderSleep()));
	}

	void SetLightInfo(); // 0x4bef60

	Vector Direction;  // 0x94
};

// A directional light's settings as the builder scenes store them (tables at 0x5714e8 and 0x570d88): the
// three colours in the order of cLight, then the direction. The tables are built with by-value
// temporaries passed to this inline constructor (dynamic initialisers 0x4677c0 / 0x463ca0).
// SIZE 0x3c
struct sLightInit {
	sLightInit(const sColour& p_ambient, const sColour& p_diffuse, const sColour& p_specular, const Vector& p_direction)
	{
		m_Ambient = p_ambient;
		m_Diffuse = p_diffuse;
		m_Specular = p_specular;
		m_Direction = p_direction;
	}

	sColour m_Ambient;    // 0x00 -> cLight 0x00
	sColour m_Diffuse;    // 0x10 -> 0x10
	sColour m_Specular;   // 0x20 -> 0x20
	Vector m_Direction; // 0x30 -> cDirectionalLight 0x94
};

inline cLight::cLight(const sLightInit* p_init)
	: AmbientColour(p_init->m_Ambient), DiffuseColour(p_init->m_Diffuse), SpecularColour(p_init->m_Specular)
{
	SwitchedOn = 0;
	InternalID = -1;
}

inline cDirectionalLight::cDirectionalLight(sObjectDesc* p_desc, const sLightInit* p_init)
	: cObject(tGeneral, p_desc, 0), cLight(p_init), Direction(p_init->m_Direction)
{
	Direction.Normalise();
}

// VTABLE: LEGORACERS2 0x52f914 cPointLight
class cPointLight : public cObject, public cLight {
public:
	cPointLight(sInitPointLight* p_desc)
		: cObject(tGeneral, p_desc, 0), cLight(p_desc), m_Position(p_desc->m_Position), m_RangeAttenuation(p_desc->m_RangeAttenuation)
	{
	}

	// FUNCTION: LEGORACERS2 0x40f740
	void InitialiseObject()
	{
		if (!(GetControl().GetMemAlloced())) {
			CreateLight();
		}

		cObject::InitialiseObject();
		SetLightInfo();
		SwitchLight(!(GetControl().GetRenderSleep() | GetControl().EditorSleepAll));
	}
	void SetLightInfo();

	Vector m_Position;   // 0x94
	sColour m_RangeAttenuation; // 0xa0 x = range, z = linear attenuation. UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x537364 cSpotLight
class cSpotLight : public cObject, public cLight {
public:
	cSpotLight(sInitSpotLight* p_desc)
		: cObject(tGeneral, p_desc, 0), cLight(p_desc), m_Position(p_desc->m_Position), m_Direction(p_desc->m_Direction),
		  m_RangeAttenuation(p_desc->m_RangeAttenuation), m_Cone(p_desc->m_Cone)
	{
		m_Direction.Normalise();
	}

	void SetLightInfo();

	// FUNCTION: LEGORACERS2 0x4ffd40
	virtual void SetDirection(Vector& p_direction) // vtable+0x50
	{
		m_Direction = p_direction;
	}

	// FUNCTION: LEGORACERS2 0x4ffd60
	virtual void InitialiseObject()
	{
		if (!(GetControl().GetMemAlloced())) {
			CreateLight();
		}

		cObject::InitialiseObject();
		SetLightInfo();
		SwitchLight(!(GetControl().GetRenderSleep() | GetControl().EditorSleepAll));
	}

	Vector m_Position;   // 0x94
	Vector m_Direction;  // 0xa0
	sColour m_RangeAttenuation; // 0xac x = range, z = linear attenuation. UNSURE-NAME
	Vector m_Cone;             // 0xbc x = theta, y = phi, z = falloff. UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x5373c8 cModelAndSpotLight
class cModelAndSpotLight : public cSpotLight {
public:
	cModelAndSpotLight(sInitModelAndSpotLight* p_desc)
		: cSpotLight(p_desc), m_Rotation(Vector(0.0f, 0.0f, 0.0f), 1.0f)
	{
		CreateRenderObject(p_desc->m_Model, &m_Position, &m_Rotation, 0);
	}
	virtual ~cModelAndSpotLight() { DeleteRenderObject(); }

	// FUNCTION: LEGORACERS2 0x4fff70
	virtual void SetDirection(Vector& p_direction)
	{
		m_Direction = p_direction;
		m_Rotation.CreateDirectionOri(m_Direction, m_Up, 0);
		pRenderObject->SetOrientation(m_Rotation);
	}

	// FUNCTION: LEGORACERS2 0x4fffc0
	virtual void InitialiseObject()
	{
		if (m_Direction.x <= 0.5f) {
			m_Up = Vector(1.0f, 0.0f, 0.0f);
		}
		else {
			m_Up = Vector(0.0f, 1.0f, 0.0f);
		}

		m_Rotation.CreateDirectionOri(m_Direction, m_Up, 0);
		pRenderObject->SetPosition(m_Position);
		pRenderObject->SetOrientation(m_Rotation);
		pRenderObject->Initialise();
		cSpotLight::InitialiseObject();
	}

	// An in-class (inline) definition: the PS2 map has it multidef in Lighting.cpp. Being an inline COMDAT,
	// it is not folded with the identical out-of-line cGeneralMobile::ShutDownObject 0x4bcef0.
	// FUNCTION: LEGORACERS2 0x5000c0
	virtual void ShutDownObject()
	{
		cObject::ShutDownObject();
		pRenderObject->ShutDown();
	}

	Quaternion m_Rotation; // 0xc8
	Vector m_Up;       // 0xd8
};

// 0x38 bytes (PS2 sInitAmbientLight: sInitCObject + cRGBA Colour).
// PS2 sInitAmbientLight: the object description head plus the colour.
struct sInitAmbientLight : public sInitCObject {
	sInitAmbientLight(const String24& p_name, const String24& p_parentName, cRGBA p_colour)
		: sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &p_name, &p_parentName), Colour(p_colour)
	{
	}

	cRGBA Colour; // 0x34 (object 0x8c)
};

// VTABLE: LEGORACERS2 0x530584 cAmbientLight
class cAmbientLight : public cObject {
public:
	void SetLightInfo(); // 0x4bedb0: the display's ambient colour from m_desc.m_colour
	cAmbientLight(sInitAmbientLight* p_desc)
		: cObject(tGeneral, p_desc, 0), Desc(*p_desc)
	{
	}

	// FUNCTION: LEGORACERS2 0x42a360
	void InitialiseObject()
	{
		cObject::InitialiseObject();
		if (GetControl().GetEditorSleepAll() == 0) {
			SetLightInfo();
		}
	}

	sInitAmbientLight Desc; // 0x58
};

class cObjectFactory;
extern cObjectFactory* pRegisterLightDir;
extern cObjectFactory* pRegisterLightSpot;
extern cObjectFactory* pRegisterLightPoint;
extern cObjectFactory* pRegisterModelAndSpotLight;

#endif // LIGHT_H
