#include "Engine/Core/Speed Conversion.h"
#include "port/cockpit.h" // PLUS
#include "port/orbit.h" // PLUS
#include "Engine/Render/Render Object.h"
#include "Engine/Objects/Object Control.h"

#include "Game Code/Load World.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Renderer.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Engine/Render/Models.h"
#include "Engine/Terrain/Terrain Oclusion.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Core/Timer bars.h"
#include "Engine/Terrain/Skybox.h"
#include "Engine/Render/Visualization Objects.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Render/BGRA.h"

// Object drawing: cObject's model instance and the per-frame draw of the object list.
// The unit's maths.h 2 pi initialiser is at 0x4aa3f0 / 0x4aa400 (compiler-generated); it ends
// before the debug output unit at 0x4ab280.

// Defined in Object Control.cpp.

// cOcclusionDeterminer, cOcclusionDeterminer::pOcclusionDeter: Camera.h.

// FUNCTION: LEGORACERS2 0x4aa410
void cObject::CreateRenderObject(const sFileName& p_a, const Vector* p_b, const Quaternion* p_c, int p_d)
{
	pRenderObject = new cRenderObject(this, p_a, p_b, p_c, p_d);
}

// FUNCTION: LEGORACERS2 0x4aa530
void cObject::DeleteRenderObject()
{
	if (pRenderObject) {
		delete pRenderObject;
	}
}


// FUNCTION: LEGORACERS2 0x4aa540
int cObject::IsVisible()
{
	float dist = gpCurrentCamera->GetZOrder(&pRenderObject->Pos);
	pRenderObject->Dist = dist;

	if (GetRadius() + dist <= 0.1f) {
		return 0;
	}

	float d = dist - GetRadius();
	if (!(d < pRenderObject->GetFadeBack())) {
		return 0;
	}

	if (!gpCurrentCamera->IsSphereVisible(&pRenderObject->Pos, GetRadius())) {
		return 0;
	}

	cOcclusionDeterminer* map = cOcclusionDeterminer::pOcclusionDeter;
	if (map) {
		RelinkToOcclusion((cOcclusionDeterminer*) map);
		int row = Occlusion.Layer;
		if (row >= 0 && ((map->m_pViewerRows[row].m_pCells[Occlusion.Index] >> Occlusion.BitShift) & 3) == 2) {
			return 0;
		}
	}

	cBoundingBox* bounds = pRenderObject->pBounds;
	if (bounds) {
		if (!gpCurrentCamera->IsSphereVisible(&bounds->Centre, bounds->Radius)) {
			return 0;
		}

		if (!bounds->IsCircular()) {
			int outside = -1;
			for (Vector* corner = bounds->Corners; corner != bounds->Corners + 8; corner++) {
				int outcode;
				gpCurrentCamera->TransCullingPlanes.IsPointInside(corner, outcode);
				outside &= outcode;
			}

			if (outside) {
				return 0;
			}
		}
	}

	if (pRenderObject->GetFadeFront() >= d) {
		pRenderObject->SetFade(0);
	}
	else {
		pRenderObject->SetFade((d - pRenderObject->Near) * pRenderObject->GetFadeScalar());
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4aa790
void cObject::Render()
{
	if (pRenderObject && IsVisible()) {
		pRenderObject->Render();
	}
}

// FUNCTION: LEGORACERS2 0x4aa7b0
void cObjectList::MoveRenderObjectsToSubFrame(float p_dt)
{
	Vector pos;
	Vector lerpPos;
	Quaternion rot;
	Quaternion lerpRot;
	int still = 0;

	if (p_dt == 0.0f) {
		still = 1;
	}

	cObject** list = ppMainpPhysicalList;
	unsigned int count = NumPhysicalObjects;

	for (unsigned int i = 0; i < count; i++, list++) {
		cObject* object = *list;
		cAtomPhysics* phys = object->pPhysicsObject;

		if (phys && !(object->GetControl().EditorSleepAll | object->GetControl().GetRenderSleep())) {
			phys->GetOldPQ(&pos, &rot);

			if (object->GetControl().GetNoRenderInterp()) {
				object->GetControl().SetNoRenderInterp(0);

				object->StoreSubFrameState(*phys->GetPosition(), *phys->GetQuaternion());
				phys->StoreOldPQ();
			}
			else if (still) {
				object->StoreSubFrameState(*phys->GetPosition(), *phys->GetQuaternion());
			}
			else {
				lerpPos.LinearInterpolation(pos, *phys->GetPosition(), p_dt);
				lerpRot.LinearInterpolatation(rot, *phys->GetQuaternion(), p_dt);
				object->StoreSubFrameState(lerpPos, lerpRot);
			}
		}
	}

	Orbit::Apply(); // PLUS: after all have their places
	Cockpit::Poll(); // PLUS
}


// Resets the draw state, flushes one of the render group caches and restores the state.
static inline void FlushCache(int p_index)
{
	cRenderer* display = gpRenderer;
	display->SetRenderPipeline(tGenericRendering);
	display->LastRenderPipeState = tGenericRendering;
	display->pLastRenderObject = 0;
	display->Caches[p_index]->Render();
	if (display->LastRenderPipeState != tGenericRendering) {
		display->SetRenderPipeline(tUndoLastPipelineState);
	}
}

// Sets the same sampler mode on texture stages 2, 1 and 0.
static inline void SetSamplers(int p_mode, int p_value)
{
	gpRenderer->SetStencilWriteOp(2, p_mode, p_value);
	gpRenderer->SetStencilWriteOp(1, p_mode, p_value);
	gpRenderer->SetStencilWriteOp(0, p_mode, p_value);
}

// Draws all objects ("Begin Rendering", "Rendering Time"). The scene is drawn once per camera
// (category 3 objects): the three render group caches are cleared, the sky box (category 2 objects)
// is placed at the camera, the first drawable object is drawn alone (when the display asks for it),
// then all of them, and the caches are flushed in three passes before the camera's overlay layers
// are drawn. With the debug flag of the application on, a strip of 32 and a ring of colour bars is
// drawn over the view. The bars are written in this body, as the PS2 build shows (no helper).
// FUNCTION: LEGORACERS2 0x4aa8e0
void cObjectList::RenderAllObjects(float p_dt)
{
	unsigned int i;
	unsigned int idx;
	unsigned int first;
	int canRender;
	sTimeBarHandle* begin;
	sTimeBarHandle* timer;
	sTimeBarHandle* finish;

	if (cObject::ObjectsNeedOccluding != 0) {
		cOcclusionDeterminer* map = cOcclusionDeterminer::pOcclusionDeter;
		if (map != 0) {
			for (i = 0; i < NumOfWorldObjects; i++) {
				ppMainpObjectList[i]->LinkToOcclusion((cOcclusionDeterminer*) map);
			}
		}

		cObject::ObjectsNeedOccluding = 0;
	}

	begin = TimeBar_Start(String24("Begin Rendering"));
	canRender = gpRenderer->BeginRendering();
	TimeBar_Stop(begin);
	timer = TimeBar_Start(String24("Rendering Time"));
	MoveRenderObjectsToSubFrame(p_dt);

	if (canRender == 1) {
		first = -1;
		for (idx = 0; idx < NumOfWorldObjects; idx++) {
			if (ppMainpObjectList[idx]->Type.m_mainType < tCamera) {
				continue;
			}

			cObject* object = ppMainpObjectList[idx];
			if (object->Type.m_mainType != tCamera) {
				break;
			}

			cCamera* camera = (cCamera*) object;
			if (camera->CameraIsActive == 0 || camera->GetControl().NeedsIniting) {
				continue;
			}

			if (first == -1) {
				first = idx;
			}

			camera->Use();
			if (camera->bViewObjects != 0) {
				int j;
				int drawn;
				cObject** list;
				cObject** end;

				cRenderer* display = gpRenderer;
				for (j = 0; j < 3; j++) {
					display->Caches[j]->Clear();
				}

				for (j = 0; j < NumOfWorldObjects; j++) {
					int category = ppMainpObjectList[j]->Type.m_mainType;
					if (category > tSkyBox) {
						break;
					}

					if (category == tSkyBox) {
						((cSkyBox*) ppMainpObjectList[j])->SetPosition(camera->RenderPos);
					}
				}

				drawn = 0;
				int count = NumOfWorldObjects;
				if (gpRenderer->SkyBoxClearsZBuffer()) {
					cObject* firstObject;
					for (; drawn < count; drawn++) {
						firstObject = ppMainpObjectList[drawn];
						if (!(firstObject->GetControl().EditorSleepAll | firstObject->GetControl().GetRenderSleep()) && firstObject->pRenderObject != 0) {
							break;
						}
					}

					gpRenderer->SetZBufferWriteOnly();
					gpRenderer->SetStencilBuffer(1);
					gpRenderer->SetStencilTestOp(7);
					gpRenderer->SetStencilWriteOp(2, 1, 0);
					firstObject->Render();
					FlushCache(1);
					gpRenderer->SetStencilBuffer(0);
					gpRenderer->SetZBuffer(1);
					drawn++;
				}

				if (cApplication::GetApp()->DrawOverdrawMap()) {
					gpRenderer->SetStencilBuffer(1);
					gpRenderer->SetStencilTestOp(7);
					gpRenderer->SetStencilWriteOp(2, 6, 0);
					gpRenderer->SetStencilWriteOp(1, 6, 0);
				}

				list = &ppMainpObjectList[drawn];
				end = &ppMainpObjectList[count];
				do {
					cObject* drawable = *list;
					if (!(drawable->GetControl().EditorSleepAll | drawable->GetControl().GetRenderSleep())) {
						drawable->Render();
					}

					list++;
				} while (list != end);

				FlushCache(1);
				gpRenderer->SyncDraw();
				FlushCache(2);
				gpRenderer->SyncDraw();
				FlushCache(0);
			}
			else {
				if (cApplication::GetApp()->DrawOverdrawMap()) {
					gpRenderer->SetStencilBuffer(1);
					gpRenderer->SetStencilTestOp(7);
					gpRenderer->SetStencilWriteOp(2, 6, 0);
					gpRenderer->SetStencilWriteOp(1, 6, 0);
				}
			}

			gpRenderer->FilterScreen();
			if (camera->ViewOverlaysType != -1) {
				gOverlayManager.RenderOverlay(0);
			}

			if (cApplication::GetApp()->DrawOverdrawMap()) {
				int i;
				int j;
				sOverlayProps quad;
				cTextureBlends state;

				state.Reset(1);
				state.AddLayer(0, -1, 0, 0);
				quad.Texture = cTextureRect(-1, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
				quad.Transparency = tNotTransparent;
				quad.Colour = 0xffffffff;

				gpRenderer->SetZBuffer(0);
				for (i = 0; i < 32; i++) {
					quad.Positions[0] = sPoint(0.0f, (float) i * 0.03125f);
					quad.Positions[1] = sPoint(0.02349624f, (float) (i + 1) * 0.03125f);
					SetSamplers(2, i);
					gpRenderer->RenderOverlay(&quad, state);
				}

				SetSamplers(0, i);

				quad.Positions[0] = sPoint(0.0f, 0.0f);
				quad.Positions[1] = sPoint(1.0f, 1.0f);
				gpRenderer->SetRenderPipeline(tContourRendering);
				for (j = 0; j < 32; j++) {
					quad.Colour = gpRenderer->ConvertHSVToBGR((j + 18) * 8 % 360, 0x3ff, 0x3ff);
					gpRenderer->RenderOverlay(&quad, state);
					gpRenderer->SetRenderPipeline(tNextContourRendering);
				}

				gpRenderer->SetRenderPipeline(tUndoContourRendering);
				gpRenderer->SetZBuffer(1);
			}
		}

		for (idx = first; idx < NumOfWorldObjects; idx++) {
			cObject* object = ppMainpObjectList[idx];
			if (object->Type.m_mainType != tCamera) {
				break;
			}

			cCamera* camera = (cCamera*) object;
			if (camera->CameraIsActive != 0 && !camera->GetControl().NeedsIniting) {
				camera->Use();
				if (camera->ViewOverlaysType != -1) {
					gOverlayManager.RenderOverlay(1);
				}
			}
		}
	}

	TimeBar_Stop(timer);
	finish = TimeBar_Start(String24("Finish Rendering"));
	if (canRender == 1) {
		gpRenderer->FinishRendering();
	}

	gpRenderer->DisplayBackSurface();
	if (!gpRenderer->SkyBoxClearsZBuffer()) {
		gpRenderer->EraseBackSurface(7);
	}

	TimeBar_Stop(finish);
	vizReset();
}

// FUNCTION: LEGORACERS2 0x4ab1c0
int cObjectList::GetNumWorldCameras()
{
	int n = 0;

	for (unsigned int i = 0; i < NumOfWorldObjects; i++) {
		if (ppMainpObjectList[i]->Type.m_mainType < tCamera) {
			continue;
		}

		cObject* object = ppMainpObjectList[i];
		if (object->Type.m_mainType != tCamera) {
			break;
		}

		if (!(object->GetControl().GetNeedsIniting()) && ((cCamera*) object)->bViewObjects) {
			n++;
		}
	}

	return n;
}

// FUNCTION: LEGORACERS2 0x4ab220
cCamera* cObjectList::GetWorldCamera(int p_index)
{
	int n = 0;

	for (unsigned int i = 0; i < NumOfWorldObjects; i++) {
		if (ppMainpObjectList[i]->Type.m_mainType < tCamera) {
			continue;
		}

		cObject* object = ppMainpObjectList[i];
		if (object->Type.m_mainType != tCamera) {
			break;
		}

		if (!(object->GetControl().GetNeedsIniting()) && ((cCamera*) object)->bViewObjects) {
			if (n == p_index) {
				return (cCamera*) object;
			}

			n++;
		}
	}

	return 0;
}
