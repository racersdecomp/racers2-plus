#ifndef UNIQUEBRICKS_H
#define UNIQUEBRICKS_H

#include <string.h>
#include "Engine/Objects/Object Control.h"

struct sBrickCreationWrapper; // Brick Creation.h

class cBrickCollisionData;

// One line of UniqueBricks*.txt as parsed by ParseUniqueBricksLine, e.g.
// "game data\objects\bricks\sandy\Chassis\Chassis CG4x4.MD2   SCALE=1.5  ORI=225  OFFSET=0.2".
// SIZE 0x90
struct sUniqueBlockDataFromUBFile {
	sFileName m_Name; // 0x00 model file name; empty for comment and blank lines
	int m_Category;   // 0x80 index into gBrickDirNames (the model's directory), or -1
	float m_Scale;    // 0x84 SCALE=
	int m_Ori;        // 0x88 ORI= (degrees)
	float m_Offset;   // 0x8c OFFSET=
};

class cModel;

// One rotation of a brick: the model, its bounding box and the offset of the model's origin from the brick's
// grid. No declared constructor: the implicit one (folded into 0x409190) is generated at the end of the flush, after
// cLegoUniqueBlocks::GetObjectSize (layout_rules C9).
// SIZE 0x28
struct sUniqueBrickVariant {
	cModel* m_pModel;   // 0x00 (rotation 0 comes from the model cache, the others are copies)
	Vector m_Min;       // 0x04
	Vector m_Max;       // 0x10
	Vector m_Offset;    // 0x1c
};

// One brick of the list.
// SIZE 0x13c
struct sUniqueBlockData {
	int m_InUse;                         // 0x00 UNSURE-NAME: cleared by AddName, set when its model is loaded (IsBlockActive)
	sFileName m_Name;                    // 0x04
	int m_Id;                            // 0x84 UNSURE-NAME: own index (passed to FindSeatPosition)
	int m_Category;                      // 0x88
	sUniqueBrickVariant m_Variants[4];   // 0x8c one per quarter turn (UNSURE-NAME)
	float m_Scale;                       // 0x12c
	int m_Ori;                           // 0x130
	float m_Offset;                      // 0x134
	int m_WorldMask;                     // 0x138 UNSURE-NAME: bit per world (SetUniqueBlockMask, GetWorldMask)
};

struct cRenderGroup;

// The cLegoUniqueBlocks description (name after the PS2 sInit<Class> convention; no PS2 symbol survives): the
// object head, then the brick list settings as plain data - the original runs no sFileName constructor for
// it. Built by cGameFlow (0x4297d0: head only, fields stored after) and cGameManager (0x408bf0: everything).
// The sInitCObject head is the base (PS2 init/desc convention) and cLegoUniqueBlocks takes the one desc pointer,
// reading the names through AsFileName.
// The 8-argument ctor is the gamemgr shape: written as head ctor + stores, the two empty-name temporaries are
// built after the first copy instead of before all copies.
// SIZE 0x1d4
struct sInitLegoUniqueBlocks : public sInitCObject {
	sInitLegoUniqueBlocks(const sInitCObject& p_head) : sInitCObject(p_head) {}
	sInitLegoUniqueBlocks(const sInitCObject& p_head, sBrickCreationWrapper** p_players, int p_count, float p_second,
		float p_scale, const sFileName& p_0, const sFileName& p_1, const sFileName& p_2)
		: sInitCObject(p_head)
	{
		memcpy(m_ListName, p_0.Name, sizeof(m_ListName));
		memcpy(m_GenericList, p_1.Name, sizeof(m_GenericList));
		memcpy(m_WorldList, p_2.Name, sizeof(m_WorldList));
		m_ppCars = p_players;
		m_numCars = p_count;
		m_ppGarageCars = 0;
		m_numGarageCars = 0;
		m_TurnBricks = 0;
		m_UseCollision = 0;
		m_ProgressStart = p_second;
		m_ProgressEnd = p_scale;
	}

	char m_ListName[0x80];               // 0x34
	char m_GenericList[0x80];            // 0xb4
	char m_WorldList[0x80];              // 0x134
	sBrickCreationWrapper** m_ppCars;      // 0x1b4
	int m_numCars;                       // 0x1b8
	sBrickCreationWrapper** m_ppGarageCars; // 0x1bc
	int m_numGarageCars;                 // 0x1c0
	int m_TurnBricks;                    // 0x1c4
	int m_UseCollision;       // 0x1c8
	float m_ProgressStart;               // 0x1cc
	float m_ProgressEnd;                 // 0x1d0
};

// PS2 names the type; the enumerators are ours.
enum tBrickType { tBrickTypeChassis = 0, tBrickTypeSquare = 1, tBrickTypeSloped = 2, tBrickTypeWeird = 3, tBrickTypeWindow = 4, tBrickTypeTrim = 5 };
// UNSURE-ENUM: the six categories = the brick directory names in gBrickDirNames (category < 6 loops in
// Unique Blocks.cpp / Car Builder.cpp); a -1 / count enumerator unattested

// The list of LEGO bricks the car builder can use ("game data\objects\bricks\UniqueBricks.txt",
// "invalid name ID in uniqueblocknames"). Its constructor is inlined at 0x408ec2 and 0x42a11d.
// The name is a guess.
// SIZE 0x27a10
// VTABLE: LEGORACERS2 0x52f68c
class cLegoUniqueBlocks : public cObject {
public:
	static int FindStringInString(char* p_needle, char* p_haystack); // 0x4059a0 (PS2 cLegoUniqueBlocks::FindStringInString)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	// The inline constructor (w/g38, at 0x42a11d): every brick is default-constructed (its name and
	// its four 0x28-byte records, the vector constructor iterator over 0x200 bricks). Everything is in the
	// init list: the original stores m_progressStart / m_progressEnd after the bricks and BEFORE the vptr (hierscan).
	cLegoUniqueBlocks(sInitLegoUniqueBlocks* p_init)
		: cObject(tGeneral, p_init, 0), m_GridWidth(0.4f), m_GridHeight(0.16f), m_FileName(AsFileName(p_init->m_ListName)),
		  m_GenericList(AsFileName(p_init->m_GenericList)), m_WorldList(AsFileName(p_init->m_WorldList)), m_ppCars(p_init->m_ppCars),
		  m_numCars(p_init->m_numCars), m_ppGarageCars(p_init->m_ppGarageCars), m_numGarageCars(p_init->m_numGarageCars),
		  m_TurnBricks(p_init->m_TurnBricks), m_UseCollision(p_init->m_UseCollision),
		  m_ProgressStart(p_init->m_ProgressStart), m_ProgressEnd(p_init->m_ProgressEnd)
	{
	}

	void InitialiseObject();                  // 0x404300: load the list
	void ShutDownObject();                  // 0x404420
	int UpdateObject(float p_time);           // VTable0x18: 0x4047a0
	// FUNCTION: LEGORACERS2 0x409180
	virtual int GetObjectSize() { return sizeof(*this); }

	static int ParseUniqueBricksLine(char** p_cursor, char* p_end, sUniqueBlockDataFromUBFile* p_out, int p_skip);
	void AddName(const sUniqueBlockDataFromUBFile& p_info);
	sFileName* GetName(int p_id, tBrickType& p_category);
	int GetUniqueIDFromName(const sFileName& p_name);
	int IsBlockActive(int p_id);
	float GetBrickScale(int p_id);
	int GetBrickOriIndex(int p_id);
	float GetBrickOffset(int p_id);
	int GetWorldMask(int p_id);

	int SetUniqueBlockMask(const sFileName& p_name, int* p_mask, int p_slot); // marks the bricks listed in a file (PS2 signature; return type ours)
	void RotateUniqueModel(sUniqueBlockData* p_brick, int p_rot);  // turn the copy of the model, rotate its box
	void GridAlignUniqueModel(sUniqueBlockData* p_brick, int p_rot);  // snap the box to the grid, work out the offset
	void CentreUniqueModel(sUniqueBlockData* p_brick);             // bounding box of rotation 0
	int UniquePinTypeTextureExists(cRenderGroup* p_mesh);                 // vertex count of a pin / hole mesh, else 0
	int GetPointOnGridFromRenderGroup(cRenderGroup* p_mesh, Vector& p_out);   // a mesh's stud position
	int UniqueSeatPosTextureExists(cRenderGroup* p_mesh);                 // vertex count of the SEAT_POS mesh, else 0
	void SetWorldMask(int p_world, const sFileName& p_generic, const sFileName& p_list, const sFileName& p_extra); // next unit: loads the lists of a world
	void InitialiseUniqueModelBlocks(int p_turn); // next unit
	void ShutDownUniqueModelBlocks();        // next unit
	cModel* GetUniqueModel(int p_brick, int p_rot); // next unit: the model of a brick in a rotation (Brick Builder.cpp)
	int FindSeatPosition(int p_brick, int p_rot, Vector& p_out, int p_flag); // next unit (Brick Builder.cpp)

	float m_GridWidth;                   // 0x58 0.4, grid cell across (UNSURE-NAME)
	float m_GridHeight;                  // 0x5c 0.16, grid cell height (UNSURE-NAME)
	sFileName m_FileName;                // 0x60 the brick list (UniqueBricks*.txt)
	sFileName m_GenericList;             // 0xe0 UNSURE-NAME: brick list marked for loading (generic / full list)
	sFileName m_WorldList;               // 0x160 UNSURE-NAME: brick list marked for loading (the world's)
	sBrickCreationWrapper** m_ppCars;      // 0x1e0 cars (player slots / the saved-car store)
	int m_numCars;                       // 0x1e4
	sBrickCreationWrapper** m_ppGarageCars; // 0x1e8 more cars (the garage)
	int m_numGarageCars;                 // 0x1ec
	int m_TurnBricks;                    // 0x1f0 UNSURE-NAME: InitialiseUniqueModelBlocks makes the turned copies
	int m_UseCollision;                  // 0x1f4 load the car builder collision data
	int m_Count;                         // 0x1f8
	sUniqueBlockData m_Bricks[0x200];        // 0x1fc
	float m_ProgressStart;               // 0x279fc UNSURE-NAME: loading bar fraction at the start (0.34)
	float m_ProgressEnd;                 // 0x27a00 UNSURE-NAME: loading bar fraction at the end (0.7)
	cBrickCollisionData* m_pCollision;   // 0x27a04
	int m_numTurnedBricks;                    // 0x27a08 UNSURE-NAME
	int m_numModels;                     // 0x27a0c UNSURE-NAME: m_count as of the model load (carbuilder bound check)
};

extern sFileName UniqueBrickNamesFile;


#endif // UNIQUEBRICKS_H
