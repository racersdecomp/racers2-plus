#ifndef PLATFORM_SPECIFIC_ACCELERATOR_H
#define PLATFORM_SPECIFIC_ACCELERATOR_H


class cRenderSkin;

// Platform hook for skinned meshes (PS2 class names): the base does nothing; the one subclass skins the vertices.
// Its only instance is the function-local static of GetPlatformSpecificAccelerator (0x4f5d60).
// VTABLE: LEGORACERS2 0x5370a4
class cPlatformSpecificAccelerator {
public:
	virtual ~cPlatformSpecificAccelerator() {}
	// FUNCTION: LEGORACERS2 0x403900 FOLDED
	virtual int SkeletalPreRender(cRenderSkin*) { return 0; } // 0x403900
};

// UNSURE-NAME: cPS2PlatformSpecificAccelerator on PS2; the .bss place of the instance rules that name out here.
// VTABLE: LEGORACERS2 0x53709c
class cPCPlatformSpecificAccelerator : public cPlatformSpecificAccelerator {
public:
	// Declared in-class (the PS2 map has it multidef): the original emits ??_G (0x4f5da0) before the atexit
	// function of the local static in GetPlatformSpecificAccelerator (0x4f5dc0); the implicit one comes after it.
	~cPCPlatformSpecificAccelerator() {}

	virtual int SkeletalPreRender(cRenderSkin* p_skin); // 0x4f5dd0: skin the vertices and copy them into the meshes
};

cPlatformSpecificAccelerator* GetPlatformSpecificAccelerator();

#endif // PLATFORM_SPECIFIC_ACCELERATOR_H
