#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Bricks/Lego Bricks.h"
#include "Engine/Objects/GenMobile.h"

#include "Engine/Core/maths.h"
#include "Engine/Objects/Object Flags.h"

#include <math.h>
#include "Engine/Render/Sub Frame.h" // PLUS

// 0x403870 / 0x403880: the maths.h 2 pi initialiser of this unit.
// 0x4038d0 - 0x403930 are trivial inline virtuals of cObject and cAtomPhysics (ret, ret 8,
// return 0 / ret 8, return 0 / ret 4, return 0, return 1, ret 4) that this unit emitted first; the
// original linker folded every identical copy, from every class, into them. Several source
// functions map to each address, and reccmp reports a collision when more than one is annotated
// FOLDED, so they are left unannotated (the slots are commented in stubs.h / Object Control.h).
// 0x403940 - 0x403960 (cAtomPhysics) and 0x403970 (VTable0x50) have one source function each and
// are annotated in the headers.

// Duration of one animation phase.
// GLOBAL: LEGORACERS2 0x52f314
const float g_brickMoveTime = 0.3f; // time a builder brick takes to slide to its goal. UNSURE-NAME

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cLegoBrickObject::TurnMD2IntoALegoBrickObject is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cLegoBrickObject::TurnMD2IntoALegoBrickObject(char*)
{
	volatile int fill;

	ForceGameObjectLinking();
	fill++;
}

// STAND-IN, size fitted: PS2 cLegoBrickObject::TagBrick is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction.
void cLegoBrickObject::TagBrick()
{
	m_State |= 0x20;
}

// STAND-IN, size fitted: PS2 cLegoBrickObject::UntagBrick is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction.
void cLegoBrickObject::UntagBrick()
{
	m_State &= ~0x20;
}

// FUNCTION: LEGORACERS2 0x403890
cLegoBrickObject::cLegoBrickObject(sInitLegoBrickObject& p_desc) : cGeneralStatic(9, &p_desc), m_pOrigModel(0)
{
}

// SYNTHETIC: LEGORACERS2 0x403980
// cLegoBrickObject::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4039a0
cLegoBrickObject::~cLegoBrickObject()
{
}

// FUNCTION: LEGORACERS2 0x4039c0
void cLegoBrickObject::InitialiseObject()
{
	cGeneralStatic::InitialiseObject();
	m_State = 1;
	m_WireframeActive = 0;
	m_CoverCount = 0;
	m_Offset = Vector(0.0f, 0.0f, 0.0f);
	m_pOrigModel = m_pModel = GetModelPointer();
	Deactivate();
}

// FUNCTION: LEGORACERS2 0x403a30
void cLegoBrickObject::ShutDownObject()
{
	if (m_pOrigModel) {
		pRenderObject->pModel = m_pOrigModel;
	}

	cGeneralStatic::ShutDownObject(); // folded with cGeneralMobile::ShutDownObject at 0x4bcef0
}

// FUNCTION: LEGORACERS2 0x403a50
int cLegoBrickObject::UpdateObject(float p_time)
{
	SubFrame::Track(&m_CurY, 1); // PLUS
	if (m_State & 0x80) {
		GetControl().SetRenderSleep(1);
	}
	else {
		GetControl().SetRenderSleep(0);
	}

	if (m_State & 0x100) {
		if (m_NewWireframeEffectPos && fabs(m_CurY - m_DestY) < 0.01f) {
			m_Phase = 1;
			m_Timer = g_brickMoveTime;
		}
		else {
			float step = p_time;
			if (p_time > m_Timer) {
				step = m_Timer;
			}

			m_Timer -= step;

			if (m_Phase) {
				float y = step * m_Speed + m_CurY;
				m_CurY = y;
				float goal = GetGoalY();
				if ((goal - y) * m_Speed < 0.0f) {
					m_CurY = goal;
				}
			}

			if (m_Timer < 0.01f) {
				m_Phase--;
				if (m_Phase < -1) {
					m_Phase = 1;
				}

				m_Timer = g_brickMoveTime;
				if (m_Phase && !m_NewWireframeEffectPos) {
					m_Speed = (GetGoalY() - m_CurY) * (1.0f / g_brickMoveTime);
				}
			}
		}
	}

	if (pRenderObject->pModel != m_pModel) {
		pRenderObject->pModel = m_pModel;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x403bf0
void cLegoBrickObject::Render()
{
	if (pRenderObject && IsVisible()) {
		cRenderObject* inst = pRenderObject;

		if (m_State & 0x100) {
			cModel* model = inst->pModel;
			int i, j;

			for (i = 0; i < model->NumDetailLevels; i++) {
				int count = model->pDetailLevels[i].NumRenderGroups;
				cRenderGroup* mesh = model->pDetailLevels[i].pRenderGroups;
				for (j = 0; j < count; j++) {
					mesh[j].Effects.m_Effects.Wireframe = 1;
					mesh[j].Effects.m_Effects.NoPolygons = 1;
				}
			}

			inst->SetFade(0.0f);
			inst->SetPosition(m_Target);
			model->RenderDirectly(*inst);

			Vector pos = m_Target;
			pos.y = m_CurY;

			for (i = 0; i < model->NumDetailLevels; i++) {
				int count = model->pDetailLevels[i].NumRenderGroups;
				cRenderGroup* mesh = model->pDetailLevels[i].pRenderGroups;
				for (j = 0; j < count; j++) {
					mesh[j].Effects.m_Effects.Wireframe = 0;
					mesh[j].Effects.m_Effects.NoPolygons = 0;
				}
			}

			inst->SetFade(0.5f);
			inst->SetPosition(pos);
			inst->Render();
		}
		else {
			inst->SetFade(0.0f);
			inst->Render();
		}
	}
}

// FUNCTION: LEGORACERS2 0x403d10
void cLegoBrickObject::Activate()
{
	m_CoverCount = 0;
	m_State |= 0x30;
	GetControl().SetRenderSleep(0);
	GetControl().SetUpdateSleep(0);
}

void ForceGameObjectLinking(); // for the stand-ins

// FUNCTION: LEGORACERS2 0x403d50
void cLegoBrickObject::Deactivate()
{
	m_State &= ~0x10;
	GetControl().SetRenderSleep(1);
	GetControl().SetUpdateSleep(1);
	DeselectBrick();
}

// FUNCTION: LEGORACERS2 0x403da0
void cLegoBrickObject::SelectBrick()
{
	m_State |= 0x20;
}

// FUNCTION: LEGORACERS2 0x403db0
void cLegoBrickObject::DeselectBrick()
{
	m_State &= ~0x20;
	if (m_State & 0x10) {
		GetControl().SetRenderSleep(0);
	}
	else {
		GetControl().SetRenderSleep(1);
	}
}

// FUNCTION: LEGORACERS2 0x403e00
void cLegoBrickObject::StartFadingWireframeEffect(const Vector& p_target, const Vector& p_from, int p_newWireframeEffectPos)
{
	m_State |= 0x100;
	m_Target = p_target;
	m_Target.y = m_Offset.y + m_Target.y;
	m_CurY = m_Target.y;
	m_DestY = p_from.y + m_Offset.y;
	m_NewWireframeEffectPos = p_newWireframeEffectPos;
	m_Phase = -1;
	m_Timer = g_brickMoveTime;
	m_Speed = (m_DestY - m_CurY) * (1.0f / g_brickMoveTime);
}

// FUNCTION: LEGORACERS2 0x403ea0
void cLegoBrickObject::SetNewWireframeEffectPos(const Vector& p_target, const Vector& p_from, int p_newWireframeEffectPos)
{
	m_Target = p_target;
	m_Target.y = m_Offset.y + m_Target.y;
	m_DestY = p_from.y + m_Offset.y;
	m_NewWireframeEffectPos = p_newWireframeEffectPos;

	float scale;
	if (m_Timer > g_brickMoveTime * 0.1f) {
		scale = 1.0f / m_Timer;
	}
	else {
		m_Timer = g_brickMoveTime;
		scale = 1.0f / g_brickMoveTime;
		m_Phase--;
		if (m_Phase < -1) {
			m_Phase = 1;
		}
	}

	m_Speed = (GetGoalY() - m_CurY) * scale;
}

// FUNCTION: LEGORACERS2 0x403f90
void cLegoBrickObject::EndFadingWireframeEffect()
{
	m_State &= ~0x100;
}

// SYNTHETIC: LEGORACERS2 0x403fa0 SYMBOL
// ??_EcCarBuilderBrick@@WFI@AEPAXI@Z

// Shared pool constants (not annotated, tools/shared_constants.txt): other units load them from memory.

// STAND-IN, size fitted: PS2 cLegoBrickObject::HideBrick is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (112 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cLegoBrickObject::HideBrick(int)
{
	volatile int fill;

	ForceGameObjectLinking();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++;
}
