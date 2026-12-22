#ifndef SKYBOX_H
#define SKYBOX_H

#include "Engine/Core/ClassRegister.h"
#include "Engine/Objects/Object Control.h"

// The sky box's object description (UNSURE-NAME, no PS2 ctor symbol): the sInitCObject head, then the model file name at 0x34 (the
// original passes that address as the sFileName& of CreateRenderObject).
struct sInitSkyBox : public sInitCObject {
	sFileName m_Model; // 0x34
};

// Sky box object ("cSkyBox"), 0x5c bytes. Unit 0x4e8e80 - 0x4e9400.
// SIZE 0x5c
// VTABLE: LEGORACERS2 0x536dd8
class cSkyBox : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cSkyBox(sInitSkyBox* p_desc);
	virtual ~cSkyBox();
	void InitialiseObject();
	void ShutDownObject();

	void SetPosition(const Vector& p_pos);

	int m_EnvTextureId; // 0x58. UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x536e2c
class cRegisterSkyBox : public cObjectFactory {
public:
	cRegisterSkyBox(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4e93d0
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cSkyBox((sInitSkyBox*) p_desc); }
};

extern cObjectFactory* pRegisterSkyBox;

#endif // SKYBOX_H
