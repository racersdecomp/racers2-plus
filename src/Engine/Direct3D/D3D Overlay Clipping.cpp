#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Overlay Props.h"

// Compilation unit 0x4fb860 - 0x4fba10. 0x4fb860 (jmp thunk) / 0x4fb870: compiler-generated
// initialiser of this unit's TWOPI (0x6f9984), from maths.h. Not annotated.

// Clips a sprite quad to its clip window, moving the texture coordinates with it. Returns 0 when nothing is
// left or the quad is rotated. A thiscall member: the caller 0x4df260 sets ecx (the body never reads it).
// FUNCTION: LEGORACERS2 0x4fb880
int cDisplay::ClipOverlay(sOverlayProps& p_props)
{
	float width = p_props.Positions[1].m_X - p_props.Positions[0].m_X;
	float height = p_props.Positions[1].m_Y - p_props.Positions[0].m_Y;
	float invWidth;
	float t;

	if (p_props.Angle != 0.0f) {
		return 0;
	}

	invWidth = width <= 0.0f ? 0.0f : 1.0f / width;
	// height is reused for its reciprocal: the original keeps both in one slot and that slot, the most
	// referenced float, takes the dead p_props parameter slot.
	height = height <= 0.0f ? 0.0f : 1.0f / height;

	if (p_props.Positions[0].m_X < p_props.ClipWindow[0].m_X) {
		t = (p_props.ClipWindow[0].m_X - p_props.Positions[0].m_X) * invWidth;

		if (t <= 0.0f) {
			return 0;
		}

		p_props.Positions[0].m_X = p_props.ClipWindow[0].m_X;
		p_props.Texture.Uv[0].U = (p_props.Texture.Uv[1].U - p_props.Texture.Uv[0].U) * t + p_props.Texture.Uv[0].U;
	}

	if (p_props.Positions[1].m_X > p_props.ClipWindow[1].m_X) {
		t = (p_props.Positions[1].m_X - p_props.ClipWindow[1].m_X) * invWidth;

		if (t <= 0.0f) {
			return 0;
		}

		p_props.Texture.Uv[1].U = p_props.Texture.Uv[1].U - (p_props.Texture.Uv[1].U - p_props.Texture.Uv[0].U) * t;
		p_props.Positions[1].m_X = p_props.ClipWindow[1].m_X;
	}

	if (p_props.Positions[0].m_Y < p_props.ClipWindow[0].m_Y) {
		t = (p_props.ClipWindow[0].m_Y - p_props.Positions[0].m_Y) * height;

		if (t <= 0.0f) {
			return 0;
		}

		p_props.Positions[0].m_Y = p_props.ClipWindow[0].m_Y;
		p_props.Texture.Uv[0].V = (p_props.Texture.Uv[1].V - p_props.Texture.Uv[0].V) * t + p_props.Texture.Uv[0].V;
	}

	if (p_props.Positions[1].m_Y > p_props.ClipWindow[1].m_Y) {
		t = (p_props.Positions[1].m_Y - p_props.ClipWindow[1].m_Y) * height;

		if (t <= 0.0f) {
			return 0;
		}

		p_props.Positions[1].m_Y = p_props.ClipWindow[1].m_Y;
		p_props.Texture.Uv[1].V = p_props.Texture.Uv[1].V - (p_props.Texture.Uv[1].V - p_props.Texture.Uv[0].V) * t;
	}

	return 1;
}
