#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/NVR system.h"

#include "Engine/Core/maths.h"

// 0x4c1cb0 / 0x4c1cc0: maths.h initialiser thunk (not annotated).

// FUNCTION: LEGORACERS2 0x4c1cd0
cPS2NVRInterface::cPS2NVRInterface()
{
}

// 0x4c1ce0: scalar deleting destructor, shared by both vtables (compiler-generated).

// Inline (pick-any): it never ICF-folds with its identical extern twin 0x4ac0e0
// (cDisplay::InitialisePlatformSpecificGeometry), which the original keeps apart. Defined after the
// constructor, so it is emitted here, after the constructor's scalar deleting destructor.
// FUNCTION: LEGORACERS2 0x4c1d00
inline int cPS2NVRInterface::CreateResource(const char*, const char*, const char*, int, int, const char*)
{
	return 0;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cPS2NVRInterface::ResourceSync() {}

// FUNCTION: LEGORACERS2 0x489970 FOLDED
void cPS2NVRInterface::InterrorgateNVRDevice(int, int) {}

// Out of line: the vtable slots point at the extern copies of these bodies, not the inline ones.
// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cPS2NVRInterface::OnBootCheck(int) {}

// FUNCTION: LEGORACERS2 0x4c1d10
int cPS2NVRInterface::GetNVRStatusInfo(int, int, int, int)
{
	return 0;
}

// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cPS2NVRInterface::OpenNVRFile(int) {}

// FUNCTION: LEGORACERS2 0x4c1d20 FOLDED
void cPS2NVRInterface::SeekNVRFile(int, int, int)
{
}

// Identical to SeekNVRFile; the linker folded them into 0x4c1d20.
// FUNCTION: LEGORACERS2 0x4c1d20 FOLDED
void cPS2NVRInterface::ReadNVRFile(int, int, int)
{
}

// Identical to SeekNVRFile; the linker folded them into 0x4c1d20.
// FUNCTION: LEGORACERS2 0x4c1d20 FOLDED
void cPS2NVRInterface::WriteNVRFile(int, int, int)
{
}

// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cPS2NVRInterface::FormatNVRDevice(int) {}

// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cPS2NVRInterface::CloseNVRFile(int) {}

// FUNCTION: LEGORACERS2 0x4c1d30
cNVRInterface* cNVRInterface::GetNVRSystem()
{
	static cPS2NVRInterface NVRInterface;
	return &NVRInterface;
}

// 0x4c1d70: atexit destructor of NVRInterface (compiler-generated).

// SYNTHETIC: LEGORACERS2 0x4c1ce0
// cNVRInterface::`scalar deleting destructor'
