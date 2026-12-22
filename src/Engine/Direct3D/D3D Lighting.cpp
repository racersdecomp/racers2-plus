#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"
#include "Engine/Render/Lighting.h"
#include "Engine/Core/maths.h"
#include "Engine/Direct3D/D3D Render States.h"

// The light handle code of the display / light objects (0x4becc0 - 0x4bf900): the second base
// class cLight of the light objects (Lighting.h), the 32-slot Direct3D light table of
// cDisplay (0xc6290) and the helpers that fill a D3DLIGHT8 from a light object.

// Hand-written fill (see D3D Renderer Setup.cpp): size immediate, destination in a spilled local.
#ifdef __i386__
#define ZERO_MEMORY(p_dst, p_size, p_label)                                                       \
	{                                                                                              \
		void* zeroDst = (p_dst);                                                                   \
		__asm mov edx, p_size __asm mov eax, 0 __asm mov ecx, edx __asm mov edi, zeroDst          \
		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep stosd __asm p_label##_bytes:        \
		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep stosb                \
		__asm p_label##_done:                                                                      \
	}
#else // PORT: x86_64
#define ZERO_MEMORY(p_dst, p_size, p_label) { memset((p_dst), 0, (p_size)); }
#endif


inline void sLightSlot::SwitchOn()
{
	gfx::GetDevice()->LightEnable(m_Id, 1);
	m_Flags |= 8;
}

// FUNCTION: LEGORACERS2 0x4bece0
void cLight::CreateLight()
{
	InternalID = GetDisplay()->AllocateLight();
}

// FUNCTION: LEGORACERS2 0x4bed00
void cLight::DeleteLight()
{
	if (InternalID != -1 && g_display.m_pDevice) {
		GetDisplay()->FreeLight(InternalID);
		InternalID = -1;
	}
}

// FUNCTION: LEGORACERS2 0x4bed30
void cLight::SwitchLight(int p_enable)
{
	if (p_enable == 1) {
		sLightSlot* slot = GetDisplay()->GetLightSlot(InternalID);
		if (!(slot->m_Flags & 8)) {
			gfx::GetDevice()->LightEnable(slot->m_Id, 1);
			slot->m_Flags |= 8;
		}
		slot->m_Flags |= 2;
	}
	else {
		sLightSlot* slot = GetDisplay()->GetLightSlot(InternalID);
		if (slot->m_Flags & 8) {
			gfx::GetDevice()->LightEnable(slot->m_Id, 0);
			slot->m_Flags &= 0xfff7;
		}
		slot->m_Flags &= 0xfffd;
	}
	SwitchedOn = p_enable;
}


// FUNCTION: LEGORACERS2 0x4bedb0
void cAmbientLight::SetLightInfo()
{
	float colour[4];
	colour[0] = Desc.Colour.Red * (1.0f / 255.0f); // PORT: times the reciprocal, as VC6 compiled the division
	colour[1] = Desc.Colour.Green * (1.0f / 255.0f); // PORT: times the reciprocal, as VC6 compiled the division
	colour[2] = Desc.Colour.Blue * (1.0f / 255.0f); // PORT: times the reciprocal, as VC6 compiled the division
	colour[3] = Desc.Colour.Alpha * (1.0f / 255.0f); // PORT: times the reciprocal, as VC6 compiled the division
	GetDisplay()->SetAmbientColour(colour);
}

// Light colours of a light object (its cLight at 0x58) into a D3DLIGHT8.
// FUNCTION: LEGORACERS2 0x4bee30
void cPointLight::SetLightInfo()
{
	D3DLIGHT8* light;

	GetDisplay()->GetLightData(InternalID, &light);
	FillD3DLight(light, this);
	light->Type = D3DLIGHT_POINT;
	light->Range = m_RangeAttenuation.Red;
	light->Attenuation0 = 0.0f;
	light->Attenuation1 = m_RangeAttenuation.Blue;
	light->Attenuation2 = 0.0f;
	light->Falloff = 1.0f;
	GetDisplay()->SetLightTransform(InternalID, &m_Position, &Vector(0.0f, 0.0f, 0.0f), m_RangeAttenuation.Red);
}

// FUNCTION: LEGORACERS2 0x4beef0
void FillD3DLight(D3DLIGHT8* p_light, cLight* p_data)
{
#ifdef __i386__
	__asm mov edx, 0x68 __asm mov eax, 0 __asm mov ecx, edx __asm mov edi, p_light
	__asm shr ecx, 2 __asm jecxz fill_bytes __asm rep stosd __asm fill_bytes:
	__asm mov ecx, edx __asm and ecx, 3 __asm je fill_done __asm rep stosb
	__asm fill_done:
#else // PORT: x86_64, the same operations in the same order
	memset(p_light, 0, 0x68);
#endif
	p_light->Ambient.r = p_data->AmbientColour.Red;
	p_light->Ambient.g = p_data->AmbientColour.Green;
	p_light->Ambient.b = p_data->AmbientColour.Blue;
	p_light->Diffuse.r = p_data->DiffuseColour.Red;
	p_light->Diffuse.g = p_data->DiffuseColour.Green;
	p_light->Diffuse.b = p_data->DiffuseColour.Blue;
	p_light->Specular.r = p_data->SpecularColour.Red;
	p_light->Specular.g = p_data->SpecularColour.Green;
	p_light->Specular.b = p_data->SpecularColour.Blue;
}

// FUNCTION: LEGORACERS2 0x4bef60
void cDirectionalLight::SetLightInfo()
{
	D3DLIGHT8* light;
	Vector zero;

	GetDisplay()->GetLightData(InternalID, &light);
	FillD3DLight(light, this);
	light->Type = D3DLIGHT_DIRECTIONAL;
	zero.x = 0.0f;
	zero.y = 0.0f;
	zero.z = 0.0f;
	GetDisplay()->SetLightTransform(InternalID, &zero, &Direction, 2147483648.0f);
}

// FUNCTION: LEGORACERS2 0x4befe0
void cSpotLight::SetLightInfo()
{
	D3DLIGHT8* light;

	GetDisplay()->GetLightData(InternalID, &light);
	FillD3DLight(light, this);
	light->Type = D3DLIGHT_SPOT;
	light->Range = m_RangeAttenuation.Red;
	light->Attenuation0 = 0.0f;
	light->Attenuation1 = m_RangeAttenuation.Blue;
	light->Attenuation2 = 0.0f;
	light->Theta = m_Cone.x;
	light->Phi = m_Cone.y;
	light->Falloff = m_Cone.z;
	GetDisplay()->SetLightTransform(InternalID, &m_Position, &m_Direction, m_RangeAttenuation.Red);
}

// FUNCTION: LEGORACERS2 0x4bf0a0
int cDisplay::AllocateLight()
{
	int i = 0;
	sLightSlot* slot = m_Lights;
	for (; i < 32; i++, slot++) {
		if (!(slot->m_Flags & 1)) {
			m_numLights = i + 1;
			slot->SetFlags(1);
			slot->SwitchOn();
			slot->m_Flags |= 2;
			return slot->m_Id;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4bf0f0
void cDisplay::FreeLight(int p_id)
{
	sLightSlot* slot = &m_Lights[p_id];
	if (slot->m_Flags & 8) {
		gfx::GetDevice()->LightEnable(slot->m_Id, 0);
		slot->m_Flags &= 0xfff7;
	}
	slot->m_Flags = 0;
	// The original compares unsigned (the id or the count is probably unsigned in its source).
	if ((unsigned int) p_id == (unsigned int) m_numLights - 1) {
		--m_numLights;
	}
}

// Chooses which lights are on for an object at p_pos with a radius p_range, and the direction the
// lighting comes from. p_lights is a cached result (mask of lights on, direction): when its
// mask is not -1 it is simply applied again; otherwise the mask is rebuilt from the lights that
// are requested (flag 2) and reach the object (a range of 2^31 means "always"), keeping at most 5
// and dropping the farthest ones. With p_computeDir == 1 the direction is the normalised sum of
// the lights' directions, weighted by their falloff, and is stored in p_lights and m_lightDir.
// FUNCTION: LEGORACERS2 0x4bf150
void cDisplay::SetupLights(const Vector* p_pos, float p_range, int p_computeDir, cActiveLights& p_lights)
{
	int i;
	sLightSlot* slot;

	if (p_lights.LightMask != 0xffffffff) {
		slot = m_Lights;
		for (i = 0; i < m_numLights; i++, slot++) {
			if ((p_lights.LightMask >> i) & 1) {
				slot->m_Flags |= 4;
				slot->SetEnabled(1);
			}
			else {
				slot->m_Flags &= 0xfffb;
				slot->SetEnabled(0);
			}
		}

		m_LightDir = p_lights.GlobalDirection;
		return;
	}

	Vector sum(0.0f, 0.0f, 0.0f);
	Vector d;
	Vector dir;
	Vector fallback;
	int selected[32];
	int count;
	int numOn;

	p_lights.LightMask = 0;
	count = 0;
	numOn = 0;
	slot = m_Lights;
	for (i = 0; i < m_numLights; i++, slot++) {
		if ((slot->m_Flags & 2) == 2) {
			// A range of 2^31 means "always on". Read into a float local so that the
			// compare is a float compare, not an integer one.
			float range = slot->m_Range;
			if (range == 2147483648.0f) {
				if (p_computeDir == 1) {
					// vector += (not three statements): keeps x, y, z evaluation order
					sum += *(Vector*) &slot->m_Light.Direction;
				}

				p_lights.LightMask |= 1 << i;
				slot->m_Flags |= 4;
				slot->SetEnabled(1);
				numOn++;
			}
			else {
				d = *p_pos;
				d -= *(Vector*) &slot->m_Light.Position;
				float distSq = d.GetLengthSquared();
				float range = slot->m_Range;
				float reach = range + p_range;
				float reachSq = reach * reach;
				if (reachSq > distSq) {
					// The length is evaluated again here, and distSq is reused for the weight.
					if (p_computeDir == 1 && d.GetLengthSquared() > 0.001f) {
						distSq = 1.0f - distSq / reachSq;
						if (slot->m_Light.Type == D3DLIGHT_SPOT) {
							distSq = distSq * 0.25f;
						}

						dir = d;
						dir.Normalise();
						dir *= distSq;
						sum += dir;
					}

					if (count < 0x20) {
						selected[count++] = i;
						p_lights.LightMask |= 1 << i;
						slot->m_Flags |= 4;
						slot->SetEnabled(1);
						numOn++;
					}
					else {
						slot->m_Flags &= 0xfffb;
						slot->SetEnabled(0);
					}
				}
				else {
					slot->m_Flags &= 0xfffb;
					slot->SetEnabled(0);
				}
			}
		}
	}

	if (p_computeDir == 1) {
		if (sum == Vector(0.0f, 0.0f, 0.0f)) {
			fallback.x = 0.35f;
			fallback.y = -1.0f;
			fallback.z = 0.35f;
			sum = fallback;
		}

		sum.Normalise();
		p_lights.GlobalDirection = sum;
		m_LightDir = sum;
	}

	while (numOn > 4) {
		int farthest = -1;
		float best = 0.0f;
		for (int k = 0; k < count; k++) {
			d = *p_pos;
			d -= *(Vector*) &m_Lights[selected[k]].m_Light.Position;
			float distSq;
			if ((distSq = d.GetLengthSquared()) > best) {
				best = distSq;
				farthest = k;
			}
		}

		if (farthest == -1) {
			return;
		}

		int light = selected[farthest];
		p_lights.LightMask &= ~(1 << light);
		slot = &m_Lights[light];
		slot->m_Flags &= 0xfffb;
		if (slot->m_Flags & 8) {
			gfx::GetDevice()->LightEnable(slot->m_Id, 0);
			slot->m_Flags &= 0xfff7;
		}

		count--;
		numOn--;
		for (int j = farthest; j < count; j++) {
			selected[j] = selected[j + 1];
		}
	}
}

// FUNCTION: LEGORACERS2 0x4bf680
void sLightSlot::SetEnabled(int p_enable)
{
	if (p_enable == 0) {
		if (m_Flags & 8) {
			gfx::GetDevice()->LightEnable(m_Id, 0);
			m_Flags &= 0xfff7;
		}
	}
	else if (!(m_Flags & 8)) {
		gfx::GetDevice()->LightEnable(m_Id, 1);
		m_Flags |= 8;
	}
}

// FUNCTION: LEGORACERS2 0x4bf6e0
void cDisplay::UploadLights()
{
	gfx::GetDevice()->LightEnable(0x1f, 1);
	gfx::GetDevice()->LightEnable(0x1f, 0);
	sLightSlot* slot = m_Lights;
	for (int i = 0; i < m_numLights; i++, slot++) {
		if ((slot->m_Flags & 1) == 1) {
			gfx::GetDevice()->SetLight(slot->m_Id, &slot->m_Light);
			if (slot->m_Flags & 2) {
				slot->m_Flags |= 4;
				if (!(slot->m_Flags & 8)) {
					gfx::GetDevice()->LightEnable(slot->m_Id, 1);
					slot->m_Flags |= 8;
				}
			}
			gfx::GetDevice()->LightEnable(slot->m_Id, (slot->m_Flags >> 1) & 1);
		}
		else {
			gfx::GetDevice()->LightEnable(slot->m_Id, 0);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4bf7a0
void cDisplay::GetLightData(int p_id, D3DLIGHT8** p_out)
{
	*p_out = &m_Lights[p_id].m_Light;
}

// FUNCTION: LEGORACERS2 0x4bf7c0
void cDisplay::SetLightTransform(int p_id, const Vector* p_position, const Vector* p_direction, float p_range)
{
	m_Lights[p_id].m_Range = p_range;
	*(Vector*) &m_Lights[p_id].m_Light.Position = *p_position;
	*(Vector*) &m_Lights[p_id].m_Light.Direction = *p_direction;
	gfx::GetDevice()->SetLight(p_id, &m_Lights[p_id].m_Light);
}

// FUNCTION: LEGORACERS2 0x4bf840
sLightSlot* cDisplay::GetLightSlot(int p_id)
{
	return &m_Lights[p_id];
}

// FUNCTION: LEGORACERS2 0x4bf860
float cDisplay::GetDirectionalLightIntensity()
{
	D3DCOLORVALUE c;
	c.b = 0.0f;
	c.g = 0.0f;
	c.r = 0.0f;
	sLightSlot* slot = m_Lights;
	int n = m_numLights;
	if (n > 0) {
		do {
			if ((slot->m_Flags & 4) == 4 && slot->m_Light.Type == D3DLIGHT_DIRECTIONAL) {
				c.r += slot->m_Light.Diffuse.r;
				c.g += slot->m_Light.Diffuse.g;
				c.b += slot->m_Light.Diffuse.b;
			}
			slot++;
			n--;
		} while (n != 0);
	}
	return ((c.r > c.g) ? c.r : c.g) > c.b ? ((c.r > c.g) ? c.r : c.g) : c.b;
}
