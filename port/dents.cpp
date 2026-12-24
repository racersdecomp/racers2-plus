// PLUS: dents.h.
#include "port/dents.h"

#include "Engine/Animation/skeleton.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Vertex Buffer.h"

namespace
{
const int c_shards = 18;
const int c_skins = 16;       // the vehicles' own and the computer's
const int c_vertices = 4096;  // more than any of these figures has
// Of a vertex's way from its bone, by turns, so that a crater is jagged.
const float c_deep = 0.35f, c_shallow = 0.8f;
const float c_shade = 0.3f; // a damaged vertex's normal is this long: it is lit that much less

// Which shard each vertex of a skin goes with: the nearest of as many points spread evenly over it.
struct sMap {
	const cRenderSkin* m_Skin;
	const void* m_Vertices; // a skin loaded anew at the same place has these elsewhere
	unsigned char m_Shard[c_vertices];
	Vector m_Normal[c_vertices]; // of the meshes' vertices, one mesh after another, as they were
};
sMap s_maps[c_skins];
int s_next;

const sMap* Find(const cRenderSkin* p_skin)
{
	for (int i = 0; i < c_skins; i++) {
		if (s_maps[i].m_Skin == p_skin && s_maps[i].m_Vertices == p_skin->m_pBlend) {
			return &s_maps[i];
		}
	}
	return 0;
}

// Calls p_do for each vertex of the skin's meshes: its place in the buffer, which posed vertex it is, and its number.
template <class T> void ForEachVertex(cRenderSkin* p_skin, T p_do)
{
	cRenderGroup* mesh = p_skin->m_pModel->pDetailLevels->pRenderGroups;
	sBlendVertex* vertex = p_skin->m_pVertices;
	int number = 0;
	for (int i = p_skin->m_numVertices; i > 0; i--, mesh++, vertex++) {
		cVertexBuffer* vb = mesh->pVertexBuffer;
		vb->SetDirectAccess(1);
		if (vb->Open(0, vertex->m_Count, 1, 0) == 1) {
			for (int j = 0; j < vertex->m_Count && number < c_vertices; j++, number++) {
				p_do(vb, j, vertex->m_pLookup[j], number);
			}
			vb->Close(1);
		}
		vb->SetDirectAccess(0);
	}
}

// p_skin must be whole, as it was loaded.
const sMap& Make(cRenderSkin* p_skin, const sSkinVertex* p_vertices, int p_count)
{
	sMap& map = s_maps[s_next];
	s_next = (s_next + 1) % c_skins;
	map.m_Skin = p_skin;
	map.m_Vertices = p_vertices;
	static float s_far[c_vertices];
	int v, next = 0;
	for (v = 0; v < p_count; v++) {
		map.m_Shard[v] = 0;
		s_far[v] = 1e30f;
	}
	// Each new point is the vertex farthest from those there are.
	for (int shard = 0; shard < c_shards; shard++) {
		const Vector centre = p_vertices[next].m_Out;
		float farthest = -1.0f;
		for (v = 0; v < p_count; v++) {
			Vector way = p_vertices[v].m_Out;
			way -= centre;
			const float distance = way.Dot(way);
			if (distance < s_far[v]) {
				s_far[v] = distance;
				map.m_Shard[v] = (unsigned char) shard;
			}
			if (s_far[v] > farthest) {
				farthest = s_far[v];
				next = v;
			}
		}
	}
	ForEachVertex(p_skin, [&map](cVertexBuffer* p_vb, int p_index, int, int p_number) { map.m_Normal[p_number] = *p_vb->GetNormal(p_index); });
	return map;
}
} // namespace

void Dents::Forget()
{
	for (int i = 0; i < c_skins; i++) {
		s_maps[i].m_Skin = 0;
	}
}

int Dents::Skin(cRenderSkin* p_skin, unsigned int p_lost)
{
	const sMap* map = Find(p_skin);
	if (!map && !p_lost) {
		return 0;
	}
	p_skin->ProcessBlendVertices();
	sSkinVertex* vertices = (sSkinVertex*) p_skin->m_pBlend;
	const int count = p_skin->m_numBlendVertices < c_vertices ? p_skin->m_numBlendVertices : c_vertices;
	if (!map) {
		map = &Make(p_skin, vertices, count);
	}
	const cBone* bones = p_skin->m_pSkeleton->m_pBones;
	for (int v = 0; v < count; v++) {
		if (p_lost >> map->m_Shard[v] & 1) {
			const Vector& joint = bones[vertices[v].m_Inf[0].m_Bone].m_WorldPos;
			Vector way = vertices[v].m_Out;
			way -= joint;
			way *= v & 1 ? c_deep : c_shallow;
			way += joint;
			vertices[v].m_Out = way;
		}
	}
	p_skin->UpdateModel();
	ForEachVertex(p_skin, [map, p_lost](cVertexBuffer* p_vb, int p_index, int p_posed, int p_number) {
		Vector normal = map->m_Normal[p_number];
		if (p_posed < c_vertices && p_lost >> map->m_Shard[p_posed] & 1) {
			normal *= c_shade;
		}
		*p_vb->GetNormal(p_index) = normal;
	});
	return 1;
}
