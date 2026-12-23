#ifndef LIMITS_H
#define LIMITS_H

// PLUS: how full the tables of fixed size get, for the tests (tools/vehicles_test.py; the code is port/limits.cpp, so none of
// it is in netplay's snapshots). LR2_LIMITS_LOG=<file>: a line for each new most.
namespace Limits
{
enum eTable {
	eTable_Objects,
	eTable_Sorted,  // links of the three render lists
	eTable_Grouped, // it is drawn when full, so full is not too much
	eTable_Shadows,
	eTable_ShadowGrounds,
	eTable_VertexBuffers,
	eTable_IndexBuffers,
	eTable_VertexPools,
	eTable_Textures,
	eTable_Materials,
	eTable_AnimatedMaterials,
	eTable_AnimatedTextures,
	eTable_ParticleClients,
	eTable_Count
};

// p_used places of p_of are taken. 0: there was no place for one more, or nothing it could go by; it is left out.
void Used(eTable p_table, int p_used, int p_of);
int Room(eTable p_table, int p_used, int p_of); // the same before one is added: whether there is a place
void Refused(eTable p_table);

// Tests: LR2_HEAP_FILL=<byte>: what a new block of the game's heap holds, instead of what was there before. -1: nothing is done.
int HeapFill();
} // namespace Limits

#endif // LIMITS_H
