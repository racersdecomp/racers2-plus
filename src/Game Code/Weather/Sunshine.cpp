#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Weather/Sunshine.h"

#include "Engine/Render/Camera.h"
#include "Engine/Collision/scInterface Implementation.h"
#include "Engine/Collision/scPartitioner.h"
#include "Engine/Core/maths.h"
#include "Engine/Terrain/Terrain Oclusion.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Particles.h"
#include "Engine/Render/Overlay.h"


// The camera position object at gpCurrentCamera + 0x58 (slot 5 returns the position).
class cSunFlareCameraPos {
public:
	virtual void IsMobile() = 0;
	virtual void GetPhysicsGroup() = 0;
	virtual void CanBePutToSleep() = 0;
	virtual void GetSurfacePropsAtPos() = 0;
	virtual void CollisionEffectCallBack() = 0;
	virtual Vector* GetPosition() = 0;
};

// Static initialisers: 0x46ebb0 (2 pi, from maths.h), 0x46f6d0 (the factory).


// Time scale of the fade.


// FUNCTION: LEGORACERS2 0x46ebc0
cSunFlare::cSunFlare(sInitSunFlare* p_desc) : cObject(tGeneralP4, p_desc, 0)
{
	m_Rot = p_desc->m_Rot;
}

// FUNCTION: LEGORACERS2 0x46ec10
void cSunFlare::InitialiseObject()
{
	sOverlayProps desc;
	int i;

	cObjectList* list = cObjectList::GetpObjList();

	// Size of each flare (screen fraction), its colour and the texture it uses.
	static float FlareSizes[21] = {
		0.33333334f, 0.06666667f, 0.055555556f, 0.0f, 0.013333334f, 0.05f, 0.06666667f,
		0.06666667f, 0.05f, 0.013333334f, 0.0f, 0.055555556f, 0.06666667f, 0.04f,
		0.0f, 0.05f, 0.013333334f, 0.04f, 0.025f, 0.0f, 0.013333334f,
	};
	static cBGRA FlareColours[21] = {
		cBGRA(0xffffff80), cBGRA(0xffd08040), cBGRA(0xffa08040),
		cBGRA(0, 0, 0, 0), cBGRA(0xffffffb0), cBGRA(0xffc08040),
		cBGRA(0xff808020), cBGRA(0xff808020), cBGRA(0xffc08040),
		cBGRA(0xffffffb0), cBGRA(0, 0, 0, 0), cBGRA(0xffa08040),
		cBGRA(0xffd08040), cBGRA(0xff808040), cBGRA(0, 0, 0, 0),
		cBGRA(0xff808040), cBGRA(0xffffffb0), cBGRA(0xff808040),
		cBGRA(0xff808020), cBGRA(0, 0, 0, 0), cBGRA(0xff808040),
	};
	static int FlareTextures[21] = {0, 1, 2, 1, 3, 2, 1, 1, 2, 3, 1, 2, 1, 1, 1, 1, 3, 1, 1, 1, 1};

	cObject::InitialiseObject();

	m_Texture[0] = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\flares\\big_flare.tga", tMapTypeBase, -1, 1, 1);
	m_Texture[1] = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\flares\\sml_flare.tga", tMapTypeBase, -1, 1, 1);
	m_Texture[2] = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\flares\\sml_flare2.tga", tMapTypeBase, -1, 1, 1);
	m_Texture[3] = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\flares\\sml_flare3.tga", tMapTypeBase, -1, 1, 1);

	for (i = 0; i < 21; i++) {
		m_Size[i] = sPoint(FlareSizes[i], FlareSizes[i]);
		m_Color[i] = FlareColours[i];

		desc.Angle = 0.0f;
		desc.Positions[0] = sPoint(0.0f, 0.0f);
		desc.Positions[1] = sPoint(0.0f, 0.0f);
		desc.Colour = cBGRA(0, 0, 0, 0);
		desc.OverlayFlags = tOverlayFlagCentred | tOverlayFlagWholeScreen; // PLUS: the sun is placed from the 3D picture
		desc.Transparency = tSaturativeColour;
		desc.Texture.Page = m_Texture[FlareTextures[i]];
		desc.Texture.Uv[0] = cTextureUV(0.0f, 0.0f);
		desc.Texture.Uv[1] = cTextureUV(1.0f, 1.0f);
		m_Sprite[i] = gOverlayManager.GetOverlay(desc);
		m_Sprite[i]->SetVisibility(0);
	}

	desc.Positions[0] = sPoint(0.0f, 0.0f);
	desc.Positions[1] = sPoint(1.0f, 1.0f);
	desc.Colour = cBGRA(0, 0, 0, 0);
	desc.Angle = 0.0f;
	desc.OverlayFlags = tOverlayFlagWholeScreen; // PLUS: the glare
	desc.Transparency = tAdditiveColour;
	desc.Texture.Page = -1;
	desc.Texture.Uv[0] = cTextureUV(0.0f, 0.0f);
	desc.Texture.Uv[1] = cTextureUV(1.0f, 1.0f);
	m_Sprite[i] = gOverlayManager.GetOverlay(desc);
	m_Sprite[i]->SetVisibility(0);

	m_maxFade = 1.0f;
	m_Fade = 0.0f;
	m_Visible = 0;
	m_Time = list->GetNumWorldCameras();
}

// The factory itself is defined further down, where the original has its initialiser 0x46f6d0: its name string
// follows the strings of the functions before it.
// GLOBAL: LEGORACERS2 0x547248
cObjectFactory* pRegisterSunFlare = &gRegisterSunFlare;

// 0x46f090 (compiler-generated, so no annotation: a marker here has no function under it): the empty
// atexit destructor of the static colour table in InitialiseObject.

// FUNCTION: LEGORACERS2 0x46f0a0
int cSunFlare::UpdateObject(float p_time)
{
	float step = (1.0f / (150.0f / cAtomPhysics::PhysicsDeltaMS)) * m_maxFade;

	if (m_Visible == 0) {
		if (m_Fade > 0.0f) {
			m_Fade = m_Fade - step;
		}
		if (m_Fade < 0.0f) {
			m_Fade = 0.0f;
			return 0;
		}
	}
	else {
		if (m_Fade < m_maxFade) {
			m_Fade = step + m_Fade;
		}
		if (m_Fade > m_maxFade) {
			m_Fade = m_maxFade;
		}
	}
	return 0;
}

// The flare's colour with the two operations Render builds in place: a grey of one byte (the constructor stores
// alpha first), modulated by another colour, or set to another colour scaled by a byte. The products are unsigned (shr).
struct sSunFlareColor : public cBGRA {
	sSunFlareColor() {}
	sSunFlareColor(unsigned char p_v) { Alpha = p_v; Blue = p_v; Green = p_v; Red = p_v; }

	void FUN_inline_Modulate(cBGRA p_c)
	{
		Red = (Red * (unsigned int) p_c.Red) >> 8;
		Green = (Green * (unsigned int) p_c.Green) >> 8;
		Blue = (Blue * (unsigned int) p_c.Blue) >> 8;
		Alpha = (Alpha * (unsigned int) p_c.Alpha) >> 8;
	}
	void FUN_inline_SetScaled(cBGRA p_c, unsigned int p_s)
	{
		Red = (p_c.Red * p_s) >> 8;
		Green = (p_c.Green * p_s) >> 8;
		Blue = (p_c.Blue * p_s) >> 8;
		Alpha = (p_c.Alpha * p_s) >> 8;
	}
};

inline void MultiplyComponents(Vector& p_a, const Vector& p_b)
{
	p_a.x *= p_b.x;
	p_a.y *= p_b.y;
	p_a.z *= p_b.z;
}
// FUNCTION: LEGORACERS2 0x46f130
void cSunFlare::Render()
{
	if (gpRenderer->GetDetailLevel() >= 5 && gpRenderer->GetQualityLevel() >= 4 && m_Time == 1) {
		float aspect = (float) gpCurrentCamera->WindowCoords.Height / (float) gpCurrentCamera->WindowCoords.Width;
		Vector dir;
		dir.x = 0.0f;
		dir.y = 0.0f;
		dir.z = 8192.0f;
		cOcclusionDeterminer* occlusion = cOcclusionDeterminer::pOcclusionDeter;
		// x, y and a third float: the original's frame has it, and the original copies it onto itself after
		// the * 0.5f / * -0.5f below (not reproduced; the two instructions are the rest of the diff).
		Vector screen;
		int i;
		cCollisionInfo hit;
		sPoint pos[21];

		for (i = 0; i < 22; i++) {
			m_Sprite[i]->SetVisibility(0);
		}

		gpRenderer->SetNoWorldMatrix();
		gpRenderer->CalculateMatrices();
		{
			// The matrix lives in its own block: the original's frame has it below every other local.
			Matrix matrix;
			matrix = m_Rot;
			dir *= matrix;
		}
		m_Visible = 0;

		if (gpRenderer->TransformAndProject(&dir, &screen.x) > 0.0f) {
			// windows.h max(): the original evaluates each abs twice (compare, then the chosen side).
			float edge = 1.0f - max(AbsBits(screen.x), AbsBits(screen.y)) * 0.5f;
			if (edge > 0.0f) {
				if (gpRenderer->SunIsVisibleAt(screen.x, screen.y, &m_Visible) == 0) {
					Vector* camPos = gpCurrentCamera->GetPosition();
					m_Visible = pCollisionSystem->RayIntersect(*camPos, dir, hit) != 1;
				}
				if (occlusion && occlusion->m_Hidden == 1) {
					m_Visible = 0;
				}

				if (m_Fade > 0.0f) {
					edge = edge * m_Fade;
					float v = max((1.0f - max(AbsBits(screen.x), AbsBits(screen.y))) * m_Fade, 0.0f);

					sSunFlareColor scale;
					scale = sSunFlareColor((unsigned char) FloatToInt(edge * 255.0f));
					sSunFlareColor scale2((unsigned char) FloatToInt(v * 255.0f));

					MultiplyComponents(screen, Vector(0.5f, -0.5f, 1.0f));
					sPoint d((screen.x * 0.0625f) + (screen.x * 0.0625f), (screen.y * 0.0625f) + (screen.y * 0.0625f));
					screen.x = screen.x + 0.5f;
					screen.y = screen.y + 0.5f;
					pos[0] = sPoint(screen.x, screen.y);
					for (i = 1; i < 21; i++) {
						pos[i] = pos[i - 1];
						pos[i] -= d;
					}

					for (i = 0; i < 21; i++) {
						sPoint size((m_Size[i].m_X + m_Size[i].m_X) * aspect, m_Size[i].m_Y + m_Size[i].m_Y);
						sSunFlareColor c = scale;
						c.FUN_inline_Modulate(m_Color[i]);
						m_Sprite[i]->SetPosition(pos[i]);
						m_Sprite[i]->SetSize(size);
						m_Sprite[i]->SetColour(c);
						m_Sprite[i]->SetVisibility(1);
						scale = scale2;
					}

					if (edge > 0.75f) {
						unsigned int a = FloatToInt(((edge - 0.75f) * 4.0f) * 255.0f) & 0xff;
						sSunFlareColor c;
						c.FUN_inline_SetScaled(m_Color[0], a);
						m_Sprite[21]->SetColour(c);
						m_Sprite[21]->SetVisibility(1);
					}
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x46f670
void cSunFlare::ShutDownObject()
{
	int i;

	for (i = 0; i < 22; i++) {
		m_Sprite[i]->Free();
	}
	for (i = 3; i >= 0; i--) {
		gpRenderer->UnloadTexture(m_Texture[i], 1);
	}
	cObject::ShutDownObject();
}

// GLOBAL: LEGORACERS2 0x571c20
cRegisterSunFlare gRegisterSunFlare = cRegisterSunFlare("cSunFlare");

