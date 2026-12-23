#ifndef MODELINSTANCE_H
#define MODELINSTANCE_H

#include "Engine/Core/maths.h"
#include "Engine/Render/Models.h"
#include "Engine/Core/Debug Handling.h"
#include "Engine/Core/Misc.h"

class cObject;

// Placed model: a cModel (shared through the model cache unless m_flags bit 0 is set) with its own
// position, rotation, bounding box and fade distances. cObject::pRenderObject points at one; it is
// created by cObject::CreateRenderObject. PS2 cRenderObject: one class, no bases.
// SIZE 0xe4
// VTABLE: LEGORACERS2 0x530f98
class cRenderObject {
public:
	// PS2 cRenderObject(cObject*, const sFileName&, const Vector*, const Quaternion*, int), inline in the
	// header: expanded at 0x4aa410; refused by the budget in 0x4c84c0, whose unit (PS2 "Terrain Generic.cpp")
	// emits the out-of-line copy 0x4c8e90.
	// FUNCTION: LEGORACERS2 0x4c8e90
	cRenderObject(cObject* p_owner, const sFileName& p_name, const Vector* p_pos, const Quaternion* p_rot, int p_flag)
		: pOwner(p_owner), pModel(0), Name(p_name), Rot(*p_rot), Pos(*p_pos), MaterialIndex(-1),
		  Bit0(p_flag), Bit1(0), Bit2(0), Bit3(1), RenderProperties(0), OverrideType(0), Dist(0.0f), Fade(0.0f), // PORT: Dist, unset until IsVisible in the original
		  FadeScalar(1.0f / (DefaultFadeBack - DefaultFadeFront)), Near(DefaultFadeFront), Far(DefaultFadeBack), pBounds(0)
	{
	}
	// At the origin with no rotation, the model file name given as a string (cGoldenBrick, 0x43b550; the PS2
	// goldenbrick expands the same sFileName(const char*) form).
	cRenderObject(cObject* p_owner, const char* p_name)
		: pOwner(p_owner), pModel(0), Name(p_name), Rot(Vector(0.0f, 0.0f, 0.0f), 1.0f), Pos(0.0f, 0.0f, 0.0f),
		  MaterialIndex(-1), Bit0(0), Bit1(0), Bit2(0), Bit3(1), RenderProperties(0), OverrideType(0), Dist(0.0f), Fade(0.0f), // PORT: Dist, unset until IsVisible in the original
		  FadeScalar(1.0f / (DefaultFadeBack - DefaultFadeFront)), Near(DefaultFadeFront), Far(DefaultFadeBack), pBounds(0)
	{
	}

	virtual ~cRenderObject();          // vtable+0x00 (0x4a9870)
	virtual void Render();  // vtable+0x04, draw

	void Initialise();          // load the model
	void ShutDown();          // release the model
	void RenderShadow();
	const Vector* GetCentreOffset() const;        // centre
	void SetPosition(const Vector& p_pos);
	void SetOrientation(const Quaternion& p_rot);
	void SetShadowable(int p_a, char* p_b, int p_c);
	void SetForcedTexture(cTextureBlend& p_texture); // PS2 signature
	// Flag 0x10 = has a forced material or a texture blend. UNSURE-NAME
	// FUNCTION: LEGORACERS2 0x43ff70
	void UpdateMaterialFlag()
	{
		if (MaterialIndex == -1 && TextureBlend.Effect == -1) {
			RenderProperties = 0;
		}
		else {
			RenderProperties = 1;
		}
		// match-only DEAD-DEBUG-PAD: SIZE-FITTED, not evidence. The bytes only fix the helper's inline size: 0x43f9b0 (193..209 IL)
		// and 0x44f250 (202..227) both call it at the first SetForcedMaterial and expand it at the second.
		// Probably stands for a compiled-out report of the forced material and texture blend (UNVERIFIED).
		if (0) {
			MyPrintf("%s: material %d, flags %x, fade %f, near %f, far %f, scale %f, distance %f\n", Name.Name, MaterialIndex, Flags,
				Fade, Near, Far, FadeScalar, Dist);
			MyPrintf("%s: blend %d texture %d coord %d tiling %d\n", Name.Name, TextureBlend.Effect, TextureBlend.TextureIndex,
				TextureBlend.CoordIndex, TextureBlend.TilingInfo);
		}
	}
	void SetForcedMaterial(short p_index) { MaterialIndex = p_index; UpdateMaterialFlag(); } // beside SetForcedTexture. UNSURE-NAME
	void SetOverrideType(int p_override) { OverrideType = p_override; } // PS2 member OverrideType. UNSURE-NAME
	void SetFading(int p_a);
	int IsFading() { if (*(int*) &Fade != 0) { return 1; } return 0; }
	int HasLayer() { if (TextureBlend.Effect != -1) { return 1; } return 0; }
	float GetFadeFront() const { return DistanceScalar * Near; } // PS2 FadeFront, scaled (SetDistanceScalar)
	float GetFadeBack() const { return DistanceScalar * Far; }   // PS2 FadeBack, scaled
	float GetFadeScalar() const { return FadeScalar; } // PS2 FadeScalar
	void SetFade(float p_fade) { Fade = p_fade; } // PS2 Fade

	static void ChangeDetailLevel(int p_level);
	static void SetDistanceScalar(float p_a, float p_b);

	void UpdateBounds(cBoundingBox* p_bounds, const cBoundingBox* p_src);

	// GLOBAL: LEGORACERS2 0x549c74
	static float DefaultFadeFront; // fade start distance

	// GLOBAL: LEGORACERS2 0x549c78
	static float DefaultFadeBack; // fade end distance

	// GLOBAL: LEGORACERS2 0x549c7c
	static float DistanceScalar; // distance scale

	cObject* pOwner;  // 0x04
	cModel* pModel; // 0x08 model
	sFileName Name;  // 0x0c
	Quaternion Rot;  // 0x8c
	Vector Pos;      // 0x9c
	int MaterialIndex;      // 0xa8 material index
	cTextureBlend TextureBlend; // 0xac texture blend
	union {
		unsigned int Flags; // 0xb4
		struct {
			unsigned int Bit0 : 1; // PS2 IsUniqueModel: own copy of the model (not from the model cache)
			unsigned int Bit1 : 1; // PS2 ShadowPresent: casts a shadow
			unsigned int Bit2 : 1; // PS2 ControlShadow: shadow registered
			unsigned int Bit3 : 1; // PS2 NeedsClipping
			unsigned int RenderProperties : 1; // PS2: has a forced material or a texture blend
			unsigned int OverrideType : 1; // PS2
		};
	};
	float Dist;           // 0xb8 distance to the camera
	float ProjectedRadius;        // 0xbc
	float Fade;           // 0xc0
	float FadeScalar;        // 0xc4 1 / (m_far - m_near)
	float Near;           // 0xc8
	float Far;            // 0xcc
	cBoundingBox* pBounds; // 0xd0
	cActiveLights Lights; // 0xd4 PS2 ActiveLights
	void SetModelName(char* p_name); // PS2, unreferenced (no PC code)
};

// Object Control.cpp still uses the old placeholder name for the model.

#endif // MODELINSTANCE_H
