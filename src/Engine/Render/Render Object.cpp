#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Render/Sub Frame.h" // PLUS
#include "Game Code/Load World.h"
#include "Game Code/Game Control/Plus Settings.h"

// match-only GUARD-PAD (rules D35, D37): 3 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02;
};

// The unit's maths.h 2 pi initialiser is at 0x4a9850 / 0x4a9860 (compiler-generated).

float cRenderObject::DefaultFadeFront = 150.0f;
float cRenderObject::DefaultFadeBack = 200.0f;
float cRenderObject::DistanceScalar = 1.0f;

// cRenderObject::`scalar deleting destructor' (0x43b8a0) is an ICF fold group: paired through the fold pin in
// third_party/strmbase/library_folds.txt, whichever copy the linker keeps.

// FUNCTION: LEGORACERS2 0x4a9870
cRenderObject::~cRenderObject()
{
}

// Whether a model is loaded. The if / return body matters: it adds a value number in Initialise that a plain comparison
// does not.
// UNSURE-NAME: no PS2 symbol
inline int HasModel(const cRenderObject* p_object)
{
	if (p_object->pModel) {
		return 1;
	}

	return 0;
}

// Places a model's box in the world: turns and moves the corners of p_src, then recomputes centre, radius and shape.
// Used by Initialise and after a position or rotation change.
// UNSURE-NAME: no PS2 symbol (MW expands it at all three sites)
inline void TransformBounds(const Vector& p_pos, const Quaternion& p_rot, const cBoundingBox* p_src, cBoundingBox* p_bounds)
{
	Vector* corner = p_bounds->Corners;
	Matrix matrix;
	matrix = p_rot;
	const Vector* from = p_src->Corners;
	for (int i = 0; i < 8; i++, corner++, from++) {
		*corner = *from;
		*corner *= matrix;
		*corner += p_pos;
	}

	p_bounds->Centre = p_bounds->Corners[6];
	p_bounds->Centre -= p_bounds->Corners[1];
	p_bounds->Centre *= 0.5f;
	p_bounds->Centre += p_bounds->Corners[1];
	p_bounds->Radius = p_src->GetRadius();

	p_bounds->CalculateCircular();
}

// FUNCTION: LEGORACERS2 0x4a9880
void cRenderObject::Initialise()
{
	if (!HasModel(this) && Name.Name[0]) {
		cModel* model = cModel::Read(Name.Name, 1, Flags & 1, 0);
		pModel = model;

		if (model->pShadowFaceInfo) {
			Flags |= 6;
			model->SetShadowable(1, 0, 1);
		}

		if (!model->AllowFading || cApplication::GetApp()->IsEditor()) {
			FadeScalar = 0;
			Near = 8192.0f;
			Far = 8192.0f;
		}

		if (model->pBoundingBox) {
			pBounds = new cBoundingBox;
			TransformBounds(Pos, Rot, model->pBoundingBox, pBounds);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4a9b40
void cRenderObject::ShutDown()
{
	if (pBounds) {
		delete pBounds;
		pBounds = 0;
	}

	if ((Flags & 4) == 4) {
		Flags &= ~6;
		pModel->SetShadowable(0, 0, 1);
	}

	if (Flags & 1) {
		if (HasModel(this)) {
			delete pModel;
			pModel = 0;
		}
	}
	else if (HasModel(this)) {
		ModelTracker.DeleteModel(pModel);
		pModel = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4a9bd0
void cRenderObject::Render()
{
	if (HasModel(this)) {
		float distance = Dist;
		ProjectedRadius = gpRenderer->ProjectedSize(distance, pModel->Radius);
		cModel* model = pModel;
		Lights.LightMask = -1;

		if (pBounds) {
			float radius = pBounds->Radius;
			int modelValue = model->GlobalLight;
			gpRenderer->SetupLights(GetCentreOffset(), radius, modelValue, Lights);
		}
		else {
			gpRenderer->SetupLights(&Pos, model->GetRadius(), model->GlobalLight, Lights);
		}

		if (Bit1 == 1 && ProjectedRadius > 0.026666667f) {
			pModel->RenderShadowVolume(*this);
		}

		pModel->Render(*this);
	}
}

// FUNCTION: LEGORACERS2 0x4a9cb0
void cRenderObject::RenderShadow()
{
	if (HasModel(this)) {
		float dist = Dist;
		ProjectedRadius = gpRenderer->ProjectedSize(dist, pModel->Radius);
		if (Bit1 == 1 && ProjectedRadius > 0.026666667f) {
			pModel->RenderShadowVolume(*this);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4a9d20
const Vector* cRenderObject::GetCentreOffset() const
{
	static const Vector Centre = Vector(0.0f, 0.0f, 0.0f); // const on PS2 (.rodata Centre$1049)

	if (pBounds) {
		return &pBounds->Centre;
	}

	return &Centre;
}

// Atexit destructor of the static above, 0x4a9d80 (compiler-generated).

// FUNCTION: LEGORACERS2 0x4a9d90
void cRenderObject::SetPosition(const Vector& p_pos)
{
	SubFrame::Track(&Pos.x, 3, 6.0f); // PLUS: what a tick turns or moves without physics (Xalax's searchlights)
	Pos = p_pos;
	cBoundingBox* bounds = pBounds;

	if (bounds) {
		cBoundingBox* src = pModel->pBoundingBox;
		TransformBounds(Pos, Rot, src, bounds);
	}
}

// FUNCTION: LEGORACERS2 0x4a9ff0
void cRenderObject::SetOrientation(const Quaternion& p_rot)
{
	SubFrame::TrackRotation(&Rot.V.x); // PLUS
	Rot = p_rot;
	cBoundingBox* bounds = pBounds;

	if (bounds) {
		cBoundingBox* src = pModel->pBoundingBox;
		TransformBounds(Pos, Rot, src, bounds);
	}
}

// FUNCTION: LEGORACERS2 0x4aa260
void cRenderObject::SetShadowable(int p_a, char* p_b, int p_c)
{
	Flags = (Flags & ~2) | ((p_a & 1) << 1);

	if (HasModel(this)) {
		pModel->SetShadowable(p_a, p_b, p_c);
	}
}

// FUNCTION: LEGORACERS2 0x4aa2a0
void cRenderObject::SetForcedTexture(cTextureBlend& p_texture)
{
	TextureBlend = p_texture;
	gpRenderer->SetTextureCoordModifier(&TextureBlend, 0);

	UpdateMaterialFlag();
}

// FUNCTION: LEGORACERS2 0x4aa300
void cRenderObject::ChangeDetailLevel(int p_level)
{
	if (p_level < 8) {
		DefaultFadeFront = p_level * 14 + 38;
	}
	else {
		DefaultFadeFront = p_level * 300 - 2250;
	}

	if (PlusSettings::DrawDistance()) {
		DefaultFadeFront = PlusSettings::DrawDistance(); // PLUS: the player's choice
	}

	DefaultFadeBack = DefaultFadeFront + 50.0f;
}

// FUNCTION: LEGORACERS2 0x4aa360
void cRenderObject::SetFading(int p_fading)
{
	if (p_fading == 1) {
		Far = DefaultFadeBack;
		Near = DefaultFadeFront;
		FadeScalar = 1.0f / (DefaultFadeBack - DefaultFadeFront);
	}
	else {
		FadeScalar = 0;
		Near = 8192.0f;
		Far = 8192.0f;
	}
}

// FUNCTION: LEGORACERS2 0x4aa3c0
void cRenderObject::SetDistanceScalar(float p_a, float p_b)
{
	if (p_a < p_b) {
		float ratio = p_b / p_a;
		DistanceScalar = ratio * ratio;
	}
	else {
		DistanceScalar = 1.0f;
	}
}
