#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Utilities/Material Animators.h"

#include "Game Code/Ensure Objects Linked.h"
#include "Engine/Core/maths.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Core/Random.h"
#include "Game Code/Game Control/Game Data.h" // cGameManager (0x5543f8)

#include <math.h>
#include "Engine/Render/BGRA.h"
#include "Engine/Render/Sub Frame.h" // PLUS

// match-only GUARD-PAD (rules D35, D37): 98 unused class-static declarations move 5 of 6 guards of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16, s_pad17, s_pad18, s_pad19,
		s_pad20, s_pad21, s_pad22, s_pad23, s_pad24, s_pad25, s_pad26, s_pad27, s_pad28, s_pad29,
		s_pad30, s_pad31, s_pad32, s_pad33, s_pad34, s_pad35, s_pad36, s_pad37, s_pad38, s_pad39,
		s_pad40, s_pad41, s_pad42, s_pad43, s_pad44, s_pad45, s_pad46, s_pad47, s_pad48, s_pad49,
		s_pad50, s_pad51, s_pad52, s_pad53, s_pad54, s_pad55, s_pad56, s_pad57, s_pad58, s_pad59,
		s_pad60, s_pad61, s_pad62, s_pad63, s_pad64, s_pad65, s_pad66, s_pad67, s_pad68, s_pad69,
		s_pad70, s_pad71, s_pad72, s_pad73, s_pad74, s_pad75, s_pad76, s_pad77, s_pad78, s_pad79,
		s_pad80, s_pad81, s_pad82, s_pad83, s_pad84, s_pad85, s_pad86, s_pad87, s_pad88, s_pad89,
		s_pad90, s_pad91, s_pad92, s_pad93, s_pad94, s_pad95, s_pad96, s_pad97;
};

// Unit 0x45e010 - 0x45f750. 0x45e010 / 0x45e020 are the maths.h 2 pi initialiser; 0x45e030 / 0x45e040
// and 0x45e060 / 0x45e070 initialise RS_PowerOptimumTime and RS_PowerDownInv below.

// GLOBAL: LEGORACERS2 0x532590
const float c_crystalBaseBrightness = 0.45f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532594
const float c_materialSpinStep = 0.004f; // UNSURE-NAME
// 0x5325a4 (65536.0) is shared with other units: it is not annotated.

// The unused globals the two dynamic initialisers fill.

// A fade table entry: the model instance and the opacity SHIELD / MSHIELD give its material.
// SIZE 0x08
struct sFxFade {
	sFxFade() : m_key(0), m_value(0.0f) {}

	cRenderObject* m_key; // 0x00
	float m_value;   // 0x04

	// UNSURE-NAME: invented helper name.
	float GetValue() const { return m_value; }
};

// A scrolling texture: the model instance, the body whose speed drives it, the position and the texture.
// SIZE 0x10
struct sFxTrack {
	sFxTrack() : m_key(0), m_body(0), m_param(-1) {}

	cRenderObject* m_key;     // 0x00
	cMobilePhysics* m_body; // 0x04
	int m_acc;           // 0x08 position, 16.16
	int m_param;         // 0x0c texture id
};

// CRYSTL / CRYSTL1: the material pulses between dark and bright while its texture rotates.
// FUNCTION: LEGORACERS2 0x45e090
int CrystalMaterialAnimator(cMaterial* p_material, int p_mode)
{
	static Matrix RotationMatrix;
	static Vector Translation(0.0f, 0.0f, 0.0f);
	static Vector Rotation(0.0f, 0.0f, 0.0f);
	static float Intensity = 0.0f;

	if (p_mode == tMaterialCallbackDraw) {
		gpRenderer->SetMapTypeTransform(1, &RotationMatrix, &Translation);
		gpRenderer->SetMapTypeTransform(9, &RotationMatrix, &Translation);
		return 1;
	}
	if (p_mode == tMaterialCallbackUpdate) {
		Rotation.x += 0.0013f;
		Rotation.y = Rotation.y + 0.0025f;
		Rotation.z += c_materialSpinStep;
		SubFrame::Track(&RotationMatrix.m[0][0], 9); // PLUS
		RotationMatrix.RotAnglesToMatrix(Rotation);
		Intensity = (g_pi + g_pi) / (int) (cAtomPhysics::PhysicsFPS * 8) + Intensity;
		ExtFloat wave = sinf(Intensity); // PORT: not rounded, as in the original
		float dark = wave * 0.15f + c_crystalBaseBrightness;
		sColour diffuse;
		diffuse.Red = dark;
		diffuse.Green = dark;
		diffuse.Blue = dark;
		diffuse.Alpha = dark;
		p_material->m_Diffuse = diffuse;
		float bright = (0.5f * wave) + 0.5f;
		sColour ambient;
		ambient.Red = bright;
		ambient.Green = bright;
		ambient.Blue = bright;
		ambient.Alpha = bright;
		p_material->m_Ambient = ambient;
	}
	return 1;
}

// CRYSTL1 is the same callback.
// FUNCTION: LEGORACERS2 0x45e2b0
int CrystalMaterialAnimator1(cMaterial* p_material, int p_mode)
{
	return CrystalMaterialAnimator(p_material, p_mode);
}

// CRYSTL2: a slower, brighter variant.
// FUNCTION: LEGORACERS2 0x45e2d0
int CrystalMaterialAnimator2(cMaterial* p_material, int p_mode)
{
	static Matrix RotationMatrix;
	static Vector Translation(0.0f, 0.0f, 0.0f);
	static Vector Rotation(0.0f, 0.0f, 0.0f);
	static float Intensity = 0.0f;

	if (p_mode == tMaterialCallbackDraw) {
		gpRenderer->SetMapTypeTransform(1, &RotationMatrix, &Translation);
		gpRenderer->SetMapTypeTransform(9, &RotationMatrix, &Translation);
		return 1;
	}
	if (p_mode == tMaterialCallbackUpdate) {
		Rotation.x += 0.0013f;
		Rotation.y = Rotation.y + 0.0025f;
		Rotation.z += c_materialSpinStep;
		SubFrame::Track(&RotationMatrix.m[0][0], 9); // PLUS
		RotationMatrix.RotAnglesToMatrix(Rotation);
		Intensity = (g_pi + g_pi) / (int) (cAtomPhysics::PhysicsFPS << 4) + Intensity;
		ExtFloat wave = sinf(Intensity); // PORT: not rounded, as in the original
		float dark = wave * 0.15f + c_crystalBaseBrightness;
		sColour diffuse;
		diffuse.Red = dark;
		diffuse.Green = dark;
		diffuse.Blue = dark;
		diffuse.Alpha = dark;
		p_material->m_Diffuse = diffuse;
		float bright = (0.3f * wave) + 0.7f;
		sColour ambient;
		ambient.Red = bright;
		ambient.Green = bright;
		ambient.Blue = bright;
		ambient.Alpha = bright;
		p_material->m_Ambient = ambient;
	}
	return 1;
}

// 0x45e4f0 / 0x45e500 construct ShieldLinks.
// GLOBAL: LEGORACERS2 0x570490
sFxFade ShieldLinks[0xbe];

// GLOBAL: LEGORACERS2 0x570c20
int NumShieldLinks = 0;

// SHIELD: rotating texture, emissive colour cycling through the hues, opacity from the fade table.
// A colour as four bytes (red, green, blue, alpha).
struct sFxRgba {
	unsigned char m_r;
	unsigned char m_g;
	unsigned char m_b;
	unsigned char m_a;
};

static inline void FxSetRgba(sFxRgba* p_out, const cBGRA& p_c)
{
	p_out->m_r = p_c.Red;
	p_out->m_g = p_c.Green;
	p_out->m_b = p_c.Blue;
	p_out->m_a = p_c.Alpha;
}

static inline float FxFadeValue(const sFxFade* p_e)
{
	return p_e->m_value;
}

// FUNCTION: LEGORACERS2 0x45e520
int ShieldMaterialAnimator(cMaterial* p_material, int p_mode)
{
	static Matrix RotationMatrix;
	static Vector Translation(0.0f, 0.0f, 0.0f);
	static Vector Rotation(0.0f, 0.0f, 0.0f);
	static unsigned int ShieldColour = 0;
	static unsigned int ShieldColourDelta = 0x1680000 / (int) (cAtomPhysics::PhysicsFPS * 5);

	if (p_mode == tMaterialCallbackDraw) {
		cRenderer* renderer = gpRenderer;
		cRenderObject* instance = renderer->pLastRenderObject;
		renderer->SetMapTypeTransform(1, &RotationMatrix, &Translation);
		int i;
		sFxFade* fade = ShieldLinks;
		for (i = 0; i < NumShieldLinks; i++, fade++) {
			if (fade->m_key == instance) {
				p_material->m_Transparency = FxFadeValue(fade);
				return 1;
			}
		}
	}
	else if (p_mode == tMaterialCallbackUpdate) {
		Rotation.x = Rotation.x + 0.03f;
		Rotation.y = Rotation.y + 0.05f;
		Rotation.z = Rotation.z + 0.02f;
		SubFrame::Track(&RotationMatrix.m[0][0], 9); // PLUS
		RotationMatrix.RotAnglesToMatrix(Rotation);
		ShieldColour = ShieldColour + ShieldColourDelta;
		sFxRgba colour;
		FxSetRgba(&colour, gpRenderer->ConvertHSVToBGR((int) (ShieldColour >> 16) % 360, 0x3ff, 0x3ff));
		sColour* em = &p_material->m_Emissive;
		em->Red = (float) colour.m_r * 0.003921569f;
		em->Green = (float) colour.m_g * 0.003921569f;
		em->Blue = (float) colour.m_b * 0.003921569f;
		em->Alpha = (float) colour.m_a * 0.003921569f;
	}
	return 1;
}

// MSHIELD: the same fade table, no colour cycling.
// FUNCTION: LEGORACERS2 0x45e7a0
int MechShieldMaterialAnimator(cMaterial* p_material, int p_mode)
{
	static Matrix RotationMatrix;
	static Vector Translation(0.0f, 0.0f, 0.0f);
	static Vector Rotation(0.0f, 0.0f, 0.0f);

	if (p_mode == tMaterialCallbackDraw) {
		cRenderer* renderer = gpRenderer;
		cRenderObject* instance = renderer->pLastRenderObject;
		renderer->SetMapTypeTransform(1, &RotationMatrix, &Translation);
		sFxFade* fade = ShieldLinks;
		for (int i = 0; i < NumShieldLinks; i++, fade++) {
			if (fade->m_key == instance) {
				p_material->m_Transparency = fade->GetValue();
				return 1;
			}
		}
	}
	else if (p_mode == tMaterialCallbackUpdate) {
		Rotation.x = Rotation.x + 0.03f;
		Rotation.y = Rotation.y + 0.05f;
		Rotation.z = Rotation.z + 0.02f;
		SubFrame::Track(&RotationMatrix.m[0][0], 9); // PLUS
		RotationMatrix.RotAnglesToMatrix(Rotation);
	}
	return 1;
}

// Adds a model to the fade table (value = the opacity as raw float bits).
// FUNCTION: LEGORACERS2 0x45e930
void cGameManager::AddToShieldAnimator(cRenderObject* p_model, float p_value)
{
	int count = NumShieldLinks;
	if (count != 0xbe) {
		sFxFade* fade = &ShieldLinks[count];
		NumShieldLinks++;
		fade->m_key = p_model;
		fade->m_value = p_value;
	}
}

// Removes every entry of a model (the last entry moves into the hole).
// FUNCTION: LEGORACERS2 0x45e960
void cGameManager::RemoveFromShieldAnimator(cRenderObject* p_model)
{
	int i;
	for (i = 0; i < NumShieldLinks; i++) {
		if (ShieldLinks[i].m_key == p_model) {
			NumShieldLinks--;
			ShieldLinks[i] = ShieldLinks[NumShieldLinks];
			i--;
		}
	}
}

// Sets the opacity of a model's entries.
// FUNCTION: LEGORACERS2 0x45e9b0
void cGameManager::SetShieldAnimator(cRenderObject* p_model, float p_value)
{
	int i;
	for (i = 0; i < NumShieldLinks; i++) {
		if (ShieldLinks[i].m_key == p_model) {
			ShieldLinks[i].m_value = p_value;
		}
	}
}

// PLUS: outside the function, for netplay: each cycle draws random numbers, so all must start at the same place.
static float s_shaftsAngle = 0.0f;

void ResetShafts()
{
	s_shaftsAngle = 0.0f;
}

// SHAFTS: a flickering emissive colour (a new random amplitude each cycle).
// FUNCTION: LEGORACERS2 0x45e9e0
int ShaftsMaterialAnimator(cMaterial* p_material, int p_mode)
{
	float& Angle = s_shaftsAngle;
	static float AngleDelta = (g_pi * 0.5f) / ((float) (int) cAtomPhysics::PhysicsFPS + (float) (int) cAtomPhysics::PhysicsFPS);
	static float Scale = 0.25f; // flicker amplitude, new each cycle
	static sColour Emissive;

	if (p_mode == tMaterialCallbackDraw) {
		p_material->m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		p_material->m_Ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		p_material->m_Emissive = Emissive;
		return 1;
	}
	if (p_mode == tMaterialCallbackUpdate) {
		SubFrame::Track(&Emissive.Red, 4); // PLUS
		float phase = Angle;
		Angle = phase + AngleDelta;
		if (Angle > g_pi + g_pi) {
			Angle = Angle - (g_pi + g_pi);
			cRandom* rnd = cRandom::GetRandomWrapper();
			if (rnd->m_Float1.Next01() > 0.8f) {
				Scale = 0.4f;
			}
			else {
				rnd = cRandom::GetRandomWrapper();
				Scale = rnd->m_Float1.GetScaledRand(0.25f);
			}
		}
		float level = sinf(Angle) * Scale + 0.5f;
		Emissive = sColour(level, level, 0.0f, 0.0f);
	}
	return 1;
}

// 0x45ec10 / 0x45ec20 construct TankTrackLinks.
// GLOBAL: LEGORACERS2 0x570b18
sFxTrack TankTrackLinks[0x10];

// GLOBAL: LEGORACERS2 0x570c2c
int NumTankTrackLinks = 0;

// Dot product of a direction with a frame axis. As a helper, the pieces of p_a and p_b are first
// referenced inside the expansion (after the caller's own symbols), in the order written here: that
// numbering decides the x87 operand order at both the dot and the caller's scale.
static inline float TrackDot(const Vector& p_a, const Vector& p_b)
{
	return p_a.x * p_b.x + (p_b.y * p_a.y + p_b.z * p_a.z);
}

// TRACKS: scrolls a texture along a body's velocity (the table filled by 0x45edf0).
// FUNCTION: LEGORACERS2 0x45ec40
int TankTrackMaterialAnimator(cMaterial* p_material, int p_mode)
{
	static int Update = 0;

	if (p_mode == tMaterialCallbackDraw) {
		cRenderObject* instance = gpRenderer->pLastRenderObject;
		if (Update == 1) {
			int i;
			for (i = 0; i < NumTankTrackLinks; i++) {
				cMobilePhysics* body = TankTrackLinks[i].m_body;
				Vector v = body->GetVel();
				float len2 = v.GetLengthSquared();
				float speed;
				if (len2 > 0.001f) {
					Matrix* matrix = body->GetRotationMat();
					Vector axis;
					axis.Set(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);
					float len = sqrtf(len2);
					v *= 1.0f / len;
					speed = TrackDot(v, axis) * len * 0.02f;
					if (speed > 0.6f) {
						speed = 0.6f;
					}
					else if (speed < -0.6f) {
						speed = -0.6f;
					}
				}
				else {
					speed = 0.0f;
				}
				TankTrackLinks[i].m_acc += FloatToInt(speed * 65536.0f);
			}
			Update = 0;
		}
		int i;
		sFxTrack* track = TankTrackLinks;
		for (i = 0; i < NumTankTrackLinks; i++, track++) {
			if (track->m_key == instance) {
				int param = track->m_param;
				cTextureBind* entry = gpRenderer->GetTextureBind(param, 1);
				if (entry != 0) {
					entry->m_pObject->SetAnimationFrame(track->m_acc);
					return 1;
				}
				return 1;
			}
		}
	}
	else if (p_mode == tMaterialCallbackUpdate) {
		Update = 1;
	}
	return 1;
}

// Adds a scrolling texture: model instance, body, texture id.
// FUNCTION: LEGORACERS2 0x45edf0
void cGameManager::AddToTankTrackAnimator(cRenderObject* p_model, cMobilePhysics* p_body, int p_param)
{
	int count = NumTankTrackLinks;
	if (count != 0x10) {
		sFxTrack* entry = &TankTrackLinks[count];
		NumTankTrackLinks = count + 1;
		entry->m_key = p_model;
		entry->m_body = p_body;
		entry->m_param = p_param;
		entry->m_acc = 0;
	}
}

// Removes the scrolling textures of a model instance.
// FUNCTION: LEGORACERS2 0x45ee30
void cGameManager::RemoveFromTankTrackAnimator(cRenderObject* p_model)
{
	int i;
	for (i = 0; i < NumTankTrackLinks; i++) {
		if (TankTrackLinks[i].m_key == p_model) {
			NumTankTrackLinks--;
			TankTrackLinks[i] = TankTrackLinks[NumTankTrackLinks];
			i--;
		}
	}
}

// PORTAL helper: a colour set from a temporary.

// PORTAL: on use, re-maps the texture coordinates of every mesh that uses a material called
// "PORTAL" in the instance being drawn (fitted to the mesh's extent, rotated and zoomed over
// time); mode 1 animates the angles; mode 2 sets the material defaults.
// FUNCTION: LEGORACERS2 0x45ee90
int PortalMaterialAnimator(cMaterial* p_material, int p_mode)
{
	static Matrix RotationMatrix;
	static Matrix RotationMatrix2;
	static Vector Translation(0.0f, 0.0f, 0.0f);
	static Vector Rotation(0.0f, 0.0f, 0.0f);
	static float Intensity = 0.0f;
	static Vector Up;
	static Vector Right;
	static float Scale = 1.0f; // texture coordinate scale
	static float XAngle = 0.0f;
	static float YAngle = 0.0f;
	static float XOffset = 0.0f;
	static float YOffset = 0.0f;

	if (p_mode == tMaterialCallbackDraw) {
		cModel* model = gpRenderer->pLastRenderObject->pModel;
		int groups = model->NumDetailLevels;
		char name[] = "PORTAL";
		for (int i = 0; i < groups; i++) {
			sModelGroup* level = &model->pDetailLevels[i];
			cRenderGroup* mesh = level->GetRenderGroups();
			int count = level->NumRenderGroups;
			for (; count > 0; count--, mesh++) {
				cTextureUV uv; // UNSURE-SCOPE: anywhere before the vertex buffer is read
				cMaterial* material = gpRenderer->GetMaterial(mesh->Material);
				if (material != 0 && strcmp(material->m_AnimName, name) == 0) {
					cVertexBuffer* vb = mesh->pVertexBuffer;
					mesh->Effects.m_Effects.NoCulling = 1;
					if (vb->Open(0, 0, 0, 0) == 1) {
						vb->SetVertex(0);
						Vector min;
						Vector max;
						min = Vector(2147483648.0f, 2147483648.0f, 2147483648.0f);
						max = Vector(-2147483648.0f, -2147483648.0f, -2147483648.0f);
						for (int n = vb->GetNumVertices(); n > 0; n--) {
							min.Min(*vb->GetVector());
							max.Max(*vb->GetVector());
							vb->SetNextVertex();
						}
						max -= min;
						max.x = 1.0f / max.x;
						max.y = 1.0f / max.y;
						vb->SetVertex(0);
						for (int m = vb->GetNumVertices(); m > 0; m--) {
							cTextureUV t;
							t.U = (((vb->GetVector()->x - min.x) * max.x - 0.5f) + XOffset) * Scale;
							t.V = (((vb->GetVector()->y - min.y) * max.y - 0.5f) + YOffset) * Scale;
							uv.U = Right.x * t.U + t.V * Right.y + 0.5f;
							uv.V = Up.x * t.U + t.V * Up.y + 0.5f;
							vb->SetTextureCoord(0, uv);
							vb->SetNextVertex();
						}
						vb->Close(1);
					}
				}
			}
		}
		gpRenderer->SetMapTypeTransform(1, &RotationMatrix, &Translation);
		gpRenderer->SetMapTypeTransform(9, &RotationMatrix, &Translation);
		return 1;
	}
	if (p_mode == tMaterialCallbackUpdate) {
		Rotation.z += c_materialSpinStep;
		SubFrame::Track(&RotationMatrix.m[0][0], 9); // PLUS
		RotationMatrix.RotAnglesToMatrix(Rotation);
		SubFrame::Track(&Scale, 1); // PLUS
		SubFrame::Track(&XOffset, 1); // PLUS
		SubFrame::Track(&YOffset, 1); // PLUS
		SubFrame::Track(&Up.x, 3); // PLUS
		SubFrame::Track(&Right.x, 3); // PLUS
		float spin = Rotation.z;
		spin *= -3.0f;
		RotationMatrix2.RotAnglesToMatrix(Vector(0.0f, 0.0f, spin));
		Right.Set(RotationMatrix2.m[0][0], RotationMatrix2.m[1][0], RotationMatrix2.m[2][0]);
		Up.Set(RotationMatrix2.m[0][1], RotationMatrix2.m[1][1], RotationMatrix2.m[2][1]);
		float twoPi = g_pi + g_pi;
		Intensity = twoPi / (float) (int) (cAtomPhysics::PhysicsFPS * 8) + Intensity;
		XAngle = twoPi / (float) (int) (cAtomPhysics::PhysicsFPS * 10) + XAngle;
		YAngle = twoPi / (float) (int) (cAtomPhysics::PhysicsFPS * 14) + YAngle;
		Scale = (((0.5f * sinf(Intensity * 0.5f)) + 0.5f) * 0.8f) + 0.1f;
		XOffset = (0.5f * sinf(XAngle)) * (1.0f - Scale);
		YOffset = (0.5f * sinf(YAngle)) * (1.0f - Scale);
		p_material->m_Transparency = (sinf(Intensity) * 0.2f) + 0.4f;
		return 1;
	}
	if (p_mode == tMaterialCallbackCreate) {
		p_material->m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		p_material->m_Ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		p_material->m_Specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		p_material->m_Emissive = sColour(0.7f, 0.7f, 0.7f, 0.7f);
		p_material->m_Transparency = 0.4f;
		p_material->m_TransparencyType = tAdditiveAlpha;
	}
	return 1;
}

// Registers the callbacks.
// FUNCTION: LEGORACERS2 0x45f610
void cGameManager::RegisterMaterialAnimators()
{
	gpRenderer->RegisterMaterialAnimator((unsigned char*) "CRYSTL", CrystalMaterialAnimator);
	gpRenderer->RegisterMaterialAnimator((unsigned char*) "CRYSTL1", CrystalMaterialAnimator1);
	gpRenderer->RegisterMaterialAnimator((unsigned char*) "CRYSTL2", CrystalMaterialAnimator2);
	gpRenderer->RegisterMaterialAnimator((unsigned char*) "SHIELD", ShieldMaterialAnimator);
	gpRenderer->RegisterMaterialAnimator((unsigned char*) "MSHIELD", MechShieldMaterialAnimator);
	gpRenderer->RegisterMaterialAnimator((unsigned char*) "SHAFTS", ShaftsMaterialAnimator);
	gpRenderer->RegisterMaterialAnimator((unsigned char*) "TRACKS", TankTrackMaterialAnimator);
	gpRenderer->RegisterMaterialAnimator((unsigned char*) "PORTAL", PortalMaterialAnimator);
}

// Unregisters them.
// FUNCTION: LEGORACERS2 0x45f6c0
void cGameManager::UnregisterMaterialAnimators()
{
	gpRenderer->UnregisterMaterialAnimator(PortalMaterialAnimator);
	gpRenderer->UnregisterMaterialAnimator(TankTrackMaterialAnimator);
	gpRenderer->UnregisterMaterialAnimator(ShaftsMaterialAnimator);
	gpRenderer->UnregisterMaterialAnimator(MechShieldMaterialAnimator);
	gpRenderer->UnregisterMaterialAnimator(ShieldMaterialAnimator);
	gpRenderer->UnregisterMaterialAnimator(CrystalMaterialAnimator2);
	gpRenderer->UnregisterMaterialAnimator(CrystalMaterialAnimator1);
	gpRenderer->UnregisterMaterialAnimator(CrystalMaterialAnimator);
}
