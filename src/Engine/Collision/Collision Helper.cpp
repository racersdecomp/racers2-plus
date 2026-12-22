// Unit 0x5052c0 - 0x5052e0: a unit with no code of its own between Sound Utilities.cpp and scOBBox.cpp.
// All it has is what every includer of maths.h gets: the pi constant in .rdata (0x537510), the 2 pi copy in .bss
// (0x6fc5ac) and its dynamic initialiser 0x5052c0 / 0x5052d0 (compiler-generated, not annotated).

#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"

// LIB-PULL-PAD (track LIB-LINK; temporary scaffolding): an external symbol for the engine-library pull pad (see the
// /include directive naming it). An empty function: /OPT:ICF folds it into an existing identical body, so it adds no bytes.
void CollisionHelperLinkAnchor()
{
}
