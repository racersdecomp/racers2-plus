#ifndef OBJFLAGS_H
#define OBJFLAGS_H

#include "Engine/Core/Misc.h"

// The inline constructor's out-of-line copy (0x404150) is emitted by LegoBrick Utils.cpp.
// sObjectDesc::m_flags. PS2: cObjectControl (Object Control.cpp), ctor (int PhysicsSleep, int RenderSleep,
// int UpdateSleep, int NeedsIniting, unsigned char LayerNumber, int EditorSleepAll, unsigned char AIData,
// int NoAutoDelete, int MemAlloced, int NoRenderInterp); bits: 0 NeedsIniting, 1 PhysicsSleep, 2 UpdateSleep,
// 3 RenderSleep, 4 EditorSleepAll, 5-12 LayerNumber, 13-20 AIData, 21 FixedToTerrain (= 0), 22 NoAutoDelete,
// 23 MemAlloced, 24 StripInGame (= 0), 25 NoRenderInterp, 26-27 EyeCandyness (= 0), 28-31 Padding (= 0).
// It is an inline header ctor (PS2 multidef): called out of line from 0x403fd0 0x4297d0 0x4409a0 0x451d80
// 0x46a940 0x47c090 0x4ce3c0 0x4cfe60 0x4f6f70 0x4fdd30 in the original, expanded elsewhere. Several of those
// callers expand it in our build because their own later inline sites are still missing (ipad3 expected drops).
// The ten-argument ctor is its only constructor (PS2: one out-of-line copy, 94 call sites, all passing the ten
// constants); every object description head builds its flags with it. Member set and names: PS2 DWARF.
// SIZE 0x04
struct cObjectControl {
	// Readers (UNSURE-NAME; PS2 emits cObjectControl::GetEditorSleepAll, so the class reads through getters).
	unsigned int GetNeedsIniting() const { return NeedsIniting; }
	unsigned int GetPhysicsSleep() const { return PhysicsSleep; }
	unsigned int GetUpdateSleep() const { return UpdateSleep; }
	unsigned int GetRenderSleep() const { return RenderSleep; }
	unsigned int GetNoRenderInterp() const { return NoRenderInterp; }
	unsigned int GetNoAutoDelete() const { return NoAutoDelete; }
	unsigned int GetMemAlloced() const { return MemAlloced; }
	unsigned int GetAIData() const { return AIData; }
	void SetAIData(int p_value) { AIData = p_value; }
	void SetNoAutoDelete(int p_value) { NoAutoDelete = p_value; }
	// Guarded setters (the bit is written only when it changes; an int parameter gives the original's
	// `and ecx,4; cmp cl,4`). Names are ours, UNSURE-NAME: PS2 emits no copy. sco16.
	void SetNeedsIniting(int p_value)
	{
		if (NeedsIniting != p_value) {
			NeedsIniting = p_value;
		}
	}
	void SetPhysicsSleep(int p_value)
	{
		if (PhysicsSleep != p_value) {
			PhysicsSleep = p_value;
		}
	}
	void SetUpdateSleep(int p_value)
	{
		if (UpdateSleep != p_value) {
			UpdateSleep = p_value;
		}
	}
	// A render-sleep flag that ends up clear drops the interpolation for the next frame.
	void SetRenderSleep(int p_value)
	{
		if (RenderSleep != p_value) {
			RenderSleep = p_value;
			if (!RenderSleep) {
				NoRenderInterp = 1;
			}
		}
	}
	void SetNoRenderInterp(int p_value)
	{
		if (NoRenderInterp != p_value) {
			NoRenderInterp = p_value;
		}
	}
	void SetEditorSleepAll(int p_sleep); // PS2, dead-stripped; STAND-IN body
	unsigned int GetEditorSleepAll(); // 0x4a3140 (PS2 cObjectControl::GetEditorSleepAll), Object Control.cpp
	void AdjustStateForGame();        // 0x4a3150, Object Control.cpp: outside the editor, clears EditorSleepAll
	void FlipEditorSleepAll();        // PS2, dead-stripped; no PC body
	cObjectControl(int p_PhysicsSleep, int p_RenderSleep, int p_UpdateSleep, int p_NeedsIniting, unsigned char p_LayerNumber, int p_EditorSleepAll, unsigned char p_AIData, int p_NoAutoDelete, int p_MemAlloced, int p_NoRenderInterp);

	unsigned int NeedsIniting : 1;
	unsigned int PhysicsSleep : 1;
	unsigned int UpdateSleep : 1;
	unsigned int RenderSleep : 1; // visible
	unsigned int EditorSleepAll : 1;
	unsigned int LayerNumber : 8;
	unsigned int AIData : 8;
	unsigned int FixedToTerrain : 1;
	unsigned int NoAutoDelete : 1;
	unsigned int MemAlloced : 1;
	unsigned int StripInGame : 1;
	unsigned int NoRenderInterp : 1;
	unsigned int EyeCandyness : 2;
	unsigned int Padding : 4;
public: // PS2-DECL block: PS2 method names; return types unknown (void placeholder), all UNSURE-SIG
};

// FUNCTION: LEGORACERS2 0x404150
inline cObjectControl::cObjectControl(int p_PhysicsSleep, int p_RenderSleep, int p_UpdateSleep, int p_NeedsIniting, unsigned char p_LayerNumber, int p_EditorSleepAll, unsigned char p_AIData, int p_NoAutoDelete, int p_MemAlloced, int p_NoRenderInterp)
{
	NeedsIniting = p_NeedsIniting;
	PhysicsSleep = p_PhysicsSleep;
	UpdateSleep = p_UpdateSleep;
	RenderSleep = p_RenderSleep;
	EditorSleepAll = p_EditorSleepAll;
	LayerNumber = p_LayerNumber;
	AIData = p_AIData;
	FixedToTerrain = 0;
	NoAutoDelete = p_NoAutoDelete;
	MemAlloced = p_MemAlloced;
	StripInGame = 0;
	NoRenderInterp = p_NoRenderInterp;
	EyeCandyness = 0;
	Padding = 0;
}

// PS2 sInitCObject (multidef = inline; out-of-line PS2 copy in Weapon Slizer.cpp): the head of an object
// description - the flag word and the two names, copied from the pointed-to strings.
// SIZE 0x34
struct sInitCObject {
	// FUNCTION: LEGORACERS2 0x4041e0
	sInitCObject(const cObjectControl& p_state, const String24* p_name, const String24* p_parentName)
		: State(p_state), ObjName(*p_name), ParentName(*p_parentName)
	{
	}

	cObjectControl State;   // 0x00 State
	String24 ObjName;         // 0x04 ObjName
	String24 ParentName;   // 0x1c ParentName
};

// PS2 eMainObjType (eObjType::MainType).
enum eMainObjType {
	tUnknown = 0,
	tWorld = 1,
	tSkyBox = 2,
	tCamera = 3,
	tForcePoint = 4,
	tForceUniJoint = 5,
	tForceSpring = 6,
	tGeneralM2 = 7,
	tGeneralM1 = 8,
	tGeneral = 9,
	tGeneralP1 = 10,
	tGeneralP2 = 11,
	tGeneralP3 = 12,
	tGeneralP4 = 13,
	tForceContactControl = 14,
	tViz = 15,
	tObjectLastType = 16,
	ForceDWord = 0xffffff
};

#endif // OBJFLAGS_H
