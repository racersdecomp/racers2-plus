#include "Engine/Terrain/Skybox.h"
#include "Game Code/Game Control/Tour Control.h" // PLUS

#include "Engine/Render/Render Object.h"

// A quaternion built from a vector part and w (the original builds the identity placement from
// zero-vector temporaries).

// FUNCTION: LEGORACERS2 0x4e8ea0
cSkyBox::cSkyBox(sInitSkyBox* p_desc) : cObject(tSkyBox, p_desc, 0), m_EnvTextureId(-1)
{
	if (!GetControl().GetEditorSleepAll()) {
		gpRenderer->SetSkyBoxClearsZBuffer(1);
	}

	Quaternion rot(Vector(0, 0, 0), 1.0f);
	CreateRenderObject(sFileName(Tour::SkyModel(p_desc->m_Model.Name)), &Vector(0, 0, 0), &rot, 1); // PLUS: a race may have the other sky
}

// SYNTHETIC: LEGORACERS2 0x4e8f60
// cSkyBox::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4e8f80
cSkyBox::~cSkyBox()
{
	if (!GetControl().GetEditorSleepAll()) {
		gpRenderer->SetSkyBoxClearsZBuffer(0);
	}

	DeleteRenderObject();
}

// Load the model, normalise its first mesh group so the largest coordinate is 3932.16, and load the
// face texture ("<name>.TGA") found by the suffix of the model's textures.
// FUNCTION: LEGORACERS2 0x4e8fc0
void cSkyBox::InitialiseObject()
{
	// The six sky box face names (the first six pointers sit just before the factory pointer 0x54aff4).
	static char* pSuffixes[6] = {"_RT.TGA", "_LF.TGA", "_DN.TGA", "_UP.TGA", "_BK.TGA", "_FR.TGA"};

	float x = 0;
	float y = 0;
	float z = 0;
	pRenderObject->Initialise();
	cObject::InitialiseObject();

	cModel* model = pRenderObject->pModel;
	sModelGroup* group = model->FindGroup(1);
	cRenderGroup* meshes = group ? group->pRenderGroups : 0;
	cVertexBuffer* buffer = meshes->pVertexBuffer;
	group = model->FindGroup(1);
	int numMeshes = group ? group->NumRenderGroups : 0;

	if (buffer->Open(0, 0, 0, 0) == 1) {
		buffer->SetVertex(0);
		for (int i = 0; i < buffer->GetNumVertices(); i++) {
			Vector* v = buffer->GetVector();
			if (x < v->x) {
				x = v->x;
			}
			if (y < v->y) {
				y = v->y;
			}
			if (z < v->z) {
				z = v->z;
			}
			buffer->SetNextVertex();
		}
		buffer->Close(0);
	}

	// A max macro: the inner max is evaluated again when it wins.
	float largest = ((x > y) ? x : y) > z ? ((x > y) ? x : y) : z;
	float scale = 3932.16f / largest;

	for (int m = 0; m < numMeshes; m++) {
		group = model->FindGroup(1);
		meshes = group ? group->pRenderGroups : 0;
		buffer = meshes[m].pVertexBuffer;
		if (buffer->Open(0, 0, 0, 0) == 1) {
			buffer->SetVertex(0);
			for (int i = 0; i < buffer->GetNumVertices(); i++) {
				Vector* v = buffer->GetVector();
				v->x = scale * v->x;
				v->y = scale * v->y;
				v->z = scale * v->z;
				buffer->SetNextVertex();
			}
			buffer->Close(1);
		}
	}

	for (int t = 0; t < model->Resources.NumTextureIndices; t++) {
		cBaseTexture* texture = (cBaseTexture*) gpRenderer->GetTexture(model->Resources.GetTexture(t));
		if (texture != 0) {
			char* name = texture->m_Name;
			int len = strlen(name);
			name += len; // the name pointer moves to its end
			if (len > 7) {
				int face;
				for (face = 0; face < 6; face++) {
					if (strcmp(name - 7, pSuffixes[face]) == 0) {
						char path[0x80];
						strcpy(path, name - len);
						strcpy(path + len - 7, ".TGA");
						m_EnvTextureId = gpRenderer->LoadTexture(path, tMapTypeBase, -1, 1, 1);
						break;
					}
				}

				if (face < 6) {
					break;
				}
			}
		}
	}

	gpRenderer->SetDefaultEnvironmentMap(model->Resources, m_EnvTextureId);
}

// FUNCTION: LEGORACERS2 0x4e9360
void cSkyBox::ShutDownObject()
{
	gpRenderer->UnloadTexture(m_EnvTextureId, 1);
	cObject::ShutDownObject();
	pRenderObject->ShutDown();
}

// FUNCTION: LEGORACERS2 0x4e9390
void cSkyBox::SetPosition(const Vector& p_pos)
{
	pRenderObject->SetPosition(p_pos);
}

// GLOBAL: LEGORACERS2 0x6844e0
cRegisterSkyBox gRegisterSkyBox = cRegisterSkyBox("cSkyBox");

// GLOBAL: LEGORACERS2 0x54aff4
cObjectFactory* pRegisterSkyBox = &gRegisterSkyBox;

