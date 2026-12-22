#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Models.h"
#include "Engine/Animation/skeleton.h"

#include "Engine/Core/File Support.h"
#include "Engine/Core/Memory.h"

// FUNCTION: LEGORACERS2 0x4e7f10
cRenderSkin::cRenderSkin(cModel* p_model, cFile& p_file)
{
	m_pSkeleton = 0;
	m_pModel = p_model;
	m_Enabled = 1;
	p_file.Read(&m_numBlendVertices, 4, 1);

	int size;
	p_file.Read(&size, 4, 1);
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_pBlend = mm->GetMemory(size, "blend vertices");
	p_file.Read(m_pBlend, size, 1);

	int* count = &m_numVertices;
	p_file.Read(count, 4, 1);
	sBlendVertex* vertex = m_pVertices = (sBlendVertex*) operator new(*count * sizeof(sBlendVertex));

	for (int i = 0; i < *count; vertex++, i++) {
		p_file.Read(vertex, 4, 1);
		p_file.Read(&size, 4, 1);
		mm = cMemorySystem::GetMemorySys();
		vertex->m_pLookup = (short*) mm->GetMemory(size, "BlendVertex lookup array");
		p_file.Read(vertex->m_pLookup, size, 1);
		mm = cMemorySystem::GetMemorySys();
		vertex->m_pPositions = (Vector*) mm->GetMemory(vertex->m_Count * sizeof(Vector), "Vector positions");
	}
}

// FUNCTION: LEGORACERS2 0x4e8030
cRenderSkin::~cRenderSkin()
{
	sBlendVertex* vertex = &m_pVertices[m_numVertices - 1];

	for (int i = m_numVertices; i > 0; i--, vertex--) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(vertex->m_pPositions);
		mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(vertex->m_pLookup);
	}

	delete m_pVertices;
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_pBlend);
}

// Skinning update: when m_blendDirty is set, clears it, builds a 3x3 matrix (from the quaternion at
// +0x2c) and a translation (+0x3c) for each bone of the skeleton, then for each skin vertex writes
// the weighted sum of matrix[bone] * pos + translation[bone] to its output.
// FUNCTION: LEGORACERS2 0x4e8090
void cRenderSkin::ProcessBlendVertices()
{
	Matrix rots[64];
	Vector trans[64];
	Vector out;

	if (m_BlendDirty == 0) {
		return;
	}
	m_BlendDirty = 0;

	cBone* bone = m_pSkeleton->m_pBones;
	int numBones = m_pSkeleton->m_numBones;
	Matrix* rot = rots;
	Vector* tr = trans;
	for (int b = 0; b < numBones; b++, bone++, rot++, tr++) {
		*rot = bone->m_WorldRot;
		*tr = bone->m_WorldPos;
	}

	sSkinVertex* vertex = (sSkinVertex*) m_pBlend;
	for (int i = m_numBlendVertices; i > 0; i--, vertex++) {
		sSkinInfluence* inf = &vertex->m_Inf[0];
		Matrix& r = rots[inf->m_Bone];
		Vector& t = trans[inf->m_Bone];
		out.x = (r.Get(0) * inf->m_X) + (r.Get(1) * inf->m_Y) + (r.Get(2) * inf->m_Z) + t.x;
		out.y = (r.Get(3) * inf->m_X) + (r.Get(4) * inf->m_Y) + (r.Get(5) * inf->m_Z) + t.y;
		out.z = (r.Get(6) * inf->m_X) + (r.Get(7) * inf->m_Y) + (r.Get(8) * inf->m_Z) + t.z;
		if (vertex->m_Count > 1) {
			float w = (float) inf->m_Weight * 0.00390625f;
			out *= w;
			for (int k = vertex->m_Count - 1; k > 0; k--) {
				inf++;
				int index = inf->m_Bone;
				Matrix& cr = rots[index];
				Vector& ct = trans[index];
				Vector v;
				v.x = (cr.Get(0) * inf->m_X) + (cr.Get(1) * inf->m_Y) + (cr.Get(2) * inf->m_Z) + ct.x;
				v.y = (cr.Get(3) * inf->m_X) + (cr.Get(4) * inf->m_Y) + (cr.Get(5) * inf->m_Z) + ct.y;
				v.z = (cr.Get(6) * inf->m_X) + (cr.Get(7) * inf->m_Y) + (cr.Get(8) * inf->m_Z) + ct.z;
				w = (float) inf->m_Weight * 0.00390625f;
				out.AddScaled(v, w);
			}
		}
		vertex->m_Out = out;
	}
}

// FUNCTION: LEGORACERS2 0x4e82b0
void cRenderSkin::UpdateModel()
{
	cRenderGroup* mesh = m_pModel->pDetailLevels->pRenderGroups;
	sBlendVertex* vertex = m_pVertices;

	for (int i = m_numVertices; i > 0; i--, mesh++, vertex++) {
		cVertexBuffer* vb = mesh->pVertexBuffer;
		int count = vertex->m_Count;
		vb->SetDirectAccess(1);

		if (vb->Open(0, count, 1, 0) == 1) {
			short* lookup = vertex->m_pLookup;
			sSkinVertex* blend = (sSkinVertex*) m_pBlend;
			vb->SetVertex(0);
			char* dst = (char*) vb->GetVector();
			int stride = vb->GetVertexSize();

			for (int j = count; j > 0; j--) {
				*(Vector*) dst = blend[*lookup].m_Out;
				dst += stride;
				lookup++;
			}

			vb->Close(1);
		}

		vb->SetDirectAccess(0);
	}
}
