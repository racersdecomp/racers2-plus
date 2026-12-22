#ifndef CARBUILDER_H
#define CARBUILDER_H

class cModel;

#include "Game Code/Bricks/Brick Creation.h"
#include "Game Code/Bricks/LegoBrick Utils.h"
#include "Game Code/Bricks/Brick Collision.h"
#include "Engine/Core/Misc.h"
#include "Engine/Objects/Object Control.h"
#include "Game Code/Front End/Secondary Manager.h"

class cLegoBrickObject;
class cLegoUniqueBlocks;
class cGeneralStatic;


// The lists of bricks that make up one world's brick set ("UniqueBricks<World>.txt"), one file name
// per world. The static initialiser at 0x4010f0 builds the five normal lists (consecutive in
// memory, indexed by the bits of cBrickManager::m_worlds), the one at 0x401150 the five "Special"
// lists. Each is a single global with a constructor, which is why each gets one initialiser.
// SIZE 0x280
struct sBrickFileList {
	sBrickFileList()
		: m_Sandy("game data\\objects\\bricks\\UniqueBricksSandy.txt"),
		  m_Arctic("game data\\objects\\bricks\\UniqueBricksArctic.txt"),
		  m_Adventure("game data\\objects\\bricks\\UniqueBricksAdventure.txt"),
		  m_Mars("game data\\objects\\bricks\\UniqueBricksMars.txt"),
		  m_CarCraze("game data\\objects\\bricks\\UniqueBricksCarCraze.txt")
	{
	}

	sFileName m_Sandy;     // 0x000
	sFileName m_Arctic;    // 0x080
	sFileName m_Adventure; // 0x100
	sFileName m_Mars;      // 0x180
	sFileName m_CarCraze;  // 0x200
};

// SIZE 0x280
struct sSpecialBrickFileList {
	sSpecialBrickFileList()
		: m_Sandy("game data\\objects\\bricks\\UniqueBricksSpecialSandy.txt"),
		  m_Arctic("game data\\objects\\bricks\\UniqueBricksSpecialArctic.txt"),
		  m_Adventure("game data\\objects\\bricks\\UniqueBricksSpecialAdventure.txt"),
		  m_Mars("game data\\objects\\bricks\\UniqueBricksSpecialMars.txt"),
		  m_CarCraze("game data\\objects\\bricks\\UniqueBricksSpecialCarCraze.txt")
	{
	}

	sFileName m_Sandy;     // 0x000
	sFileName m_Arctic;    // 0x080
	sFileName m_Adventure; // 0x100
	sFileName m_Mars;      // 0x180
	sFileName m_CarCraze;  // 0x200
};

// sBrickCreationInfo / sBrickCreationWrapper: Brick Creation.h.

// One rotation of a brick in cLegoUniqueBlocks (the 0x28-byte records at sUniqueBlockData::m_variants): the
// model and the model's bounding box and offset (seen through the car builder only).
// SIZE 0x28
struct sUniqueBrickRot {
	cModel* m_pModel; // 0x00
	Vector m_Min;            // 0x04
	Vector m_Max;            // 0x10
	Vector m_Offset;         // 0x1c
};

// How a brick fits at a grid cell (CheckBrickCollision, FindBestGridPos). UNSURE-NAME: names from behaviour.
enum eBrickFit {
	eBrickFit_OutOfBounds = 0, // outside the grid (FindBestGridPos: nothing fits)
	eBrickFit_Blocked = 1,     // overlaps a filled voxel
	eBrickFit_AboveGrid = 2,   // fits, but sticks out of the top of the grid
	eBrickFit_Unsupported = 3, // fits, but no pin holds it
	eBrickFit_Supported = 4    // fits on a pin
};

// Chassis lookup, a member object of the game state (0x554470 + 0x6c); the name is a guess.
// Hot state of the game that the builder reads (the object at 0x554470): cSecondaryManager (Secondary Manager.h).

// The description of a car builder (built by cCarBuilderManager::Initialise): the common head,
// then the world mask, the origin and two cell sizes.
// The head is the base as in PS2 sInitAmbientLight (DWARF); PS2 has no cBrickManager ctor (inlined), so its sInit name is
// unknown.
// SIZE 0x4c
struct sCarBuilderDesc : public sInitCObject {
	sCarBuilderDesc(const sInitCObject& p_head, unsigned int p_worlds, const Vector& p_origin, const sBCDGridVector& p_dims, const sBCDGridVector& p_cell)
		: sInitCObject(p_head), m_Worlds(p_worlds), m_Origin(p_origin), m_Dims(p_dims), m_Cell(p_cell)
	{
	}

	unsigned int m_Worlds;    // 0x34
	Vector m_Origin;           // 0x38
	sBCDGridVector m_Dims;        // 0x44 size of the voxel grid
	sBCDGridVector m_Cell;        // 0x48 size of the origin cell
};

// The car builder: a cObject that lets the player pick up, move, rotate and drop bricks on a grid
// of "voxels" (a byte per cell, "Voxel array for brick builder collision"), holds up to 0x24
// bricks ("lego brick array in brickmanager") and saves the result. The name is a guess;
// the constructor (0x467cc9) and destructor (0x467db0) are in the unit at 0x467xxx.
// SIZE 0x550
// VTABLE: LEGORACERS2 0x532930
class cBrickManager : public cObject {
public:
	// INLINE (the only construction is in cCarBuilderManager::Initialise)
	cBrickManager(sCarBuilderDesc* p_desc)
		: cObject(tGeneral, p_desc, 0), m_CellSize(0.4f), m_CellHeight(0.16f), m_Worlds(p_desc->m_Worlds),
		  m_HasCar(0), m_Origin(p_desc->m_Origin), m_OriginCell(p_desc->m_Cell),
		  m_Dims(p_desc->m_Dims)
	{
	}
	virtual ~cBrickManager();                    // 0x467db0 (scalar deleting), Car Builder.cpp
	// FUNCTION: LEGORACERS2 0x467da0
	virtual int GetObjectSize() { return sizeof(*this); } // VTable0x50

	void InitialiseObject();                  // 0x4011b0 slot 4: create the bricks
	void ShutDownObject();                  // 0x401420 slot 7: destroy the bricks

	void Update(float p_time, sEdgeControlData& p_input);
	int ChangeBrickToNewUniqueBlock(int p_brick, int p_rot);
	int ActivateANewBrick(int p_brick, int p_rot);
	void DeselectCurrentBrick();
	int DeactivateCurrentBrick();
	void CycleThruActiveBricks(int p_step);
	void PositionSelectedBrick(const Vector* p_pos, int p_offset);
	void MoveSelectedBrick(int p_dx, int p_dy, int p_dz);
	void RotateSelectedBrick(int p_step);
	void ClearBrickManager();
	int GetCurrentChassisSeatPos(Vector& p_out, int p_absolute);
	int GetCurrentBrickUniqueID();
	void InitialiseGrid();
	void ClearGrid();
	void ShutDownGrid();
	int PlaceCurrentBrick();
	void RemoveCurrentBrick();
	void PositionCurrentBrickInBestPos(const Vector& p_pos, int p_flag);
	void FlagCoveredBricks(int p_brick, int p_rot, const sBCDGridVector& p_cell, int p_add);
	int BricksCoincideInXZ(int p_brickA, int p_rotA, const sBCDGridVector& p_cellA, int p_brickB, int p_rotB, const sBCDGridVector& p_cellB);
	// PS2 cBrickManager::sBrickBounds: cell box of a placed brick (member names ours)
	struct sBrickBounds {
		int m_minX, m_minY, m_minZ;
		int m_maxX, m_maxY, m_maxZ;
	};
	void GetBrickBounds(int p_brick, int p_rot, const sBCDGridVector& p_cell, sBrickBounds& p_out);
	void GetGridPosFromWorldPos(const Vector& p_pos, sBCDGridVector& p_cell);
	void GetWorldPosFromGridPos(Vector& p_pos, const sBCDGridVector& p_cell);
	void AddBrickToGrid(int p_brick, int p_rot, const sBCDGridVector& p_cell);
	void RemoveBrickFromGrid(int p_brick, int p_rot, const sBCDGridVector& p_cell);
	int CheckBrickCollision(int p_brick, int p_rot, const sBCDGridVector& p_cell);
	int FindBestGridPos(int p_brick, int p_rot, sBCDGridVector& p_cell, int p_anyHeight);
	int CheckBrickPins(int p_brick, int p_rot, const sBCDGridVector& p_cell);
	void StoreOutCarCreationData(int p_save);
	void CalcCarBounds(sBrickCreationWrapper* p_car);
	void CreateEscapeList();
	// PS2 cBrickManager::LoadInCarCreationData(const sFileName&, sBrickCreationWrapper*): reads one car file
	// (0x2f4 bytes); called by the secondaries (Secondaries.cpp) and the game manager.
	static void LoadInCarCreationData(const sFileName& p_file, sBrickCreationWrapper* p_data);

	// cLegoBrickObject methods used by the builder are in Lego Bricks.h.
	float m_CellSize;                          // 0x58 horizontal size of a cell
	float m_CellHeight;                        // 0x5c vertical size of a cell
	unsigned int m_Worlds;                     // 0x60 bit mask of the worlds whose brick lists are loaded
	int m_numBricks;                           // 0x64 bricks in m_bricks (0x24)
	int m_numActive;                           // 0x68 bricks placed
	cLegoBrickObject** m_ppBricks;               // 0x6c array of 0x24 bricks
	sBCDGridVector m_Cells[0x24];                  // 0x70 grid position of each brick
	int m_Current;                             // 0x100 index of the brick being moved, or -1
	cLegoBrickObject* m_pCurrentBrick;          // 0x104
	cGeneralStatic* m_Pegs[9][4];              // 0x108 the 36 "peg" bricks of the base plate
	int m_Held;                                // 0x198 index of the brick the player holds, or -1
	cLegoBrickObject* m_pHeldBrick;             // 0x19c
	cLegoUniqueBlocks* m_pUniqueBricks;             // 0x1a0
	int m_HasSavedBricks;                            // 0x1a4 UNSURE-NAME
	sBrickCreationWrapper m_Saved;                         // 0x1a8
	int m_HasCar;                              // 0x49c
	int m_CarCount;                            // 0x4a0
	cLegoBrickObject* m_Car[0x24];             // 0x4a4
	Vector m_Origin;                            // 0x534
	sBCDGridVector m_OriginCell;              // 0x540
	sBCDGridVector m_Dims;                    // 0x544 size of the voxel grid
	int m_VoxelCount;                          // 0x548
	unsigned char* m_pVoxels;                   // 0x54c
	int GetCurrentChassisUniqueID(); // absent from PS2 function list (no PC body; return type assumed)
};

struct sBrickFileList;
extern sFileName UniqueBrickNamesGeneric;
extern sBrickFileList UniqueBrickNamesWorldSpecific;

#endif // CARBUILDER_H
