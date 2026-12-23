// UNIT-COUNT-PAD: 15 symbols; the file-context tie (G10) of ProduceShadowInfo 0x4c5bb0 (tools/header_pads.tsv).
extern int g_tempShadowsPad0, g_tempShadowsPad1, g_tempShadowsPad2, g_tempShadowsPad3, g_tempShadowsPad4, g_tempShadowsPad5, g_tempShadowsPad6, g_tempShadowsPad7, g_tempShadowsPad8, g_tempShadowsPad9, g_tempShadowsPad10, g_tempShadowsPad11, g_tempShadowsPad12, g_tempShadowsPad13, g_tempShadowsPad14;

#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Models.h"

#include "Engine/Core/maths.h"
#include "Engine/Core/File Support.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Render/Render Group Cache.h"
#include "Engine/Terrain/Terrain List.h"
#include "Engine/Collision/scPartitioner.h" // PLUS: this and the next two
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Render/Screen Shape.h"

// Shadow code of the models: the unit starts at 0x4c5b90 with the maths.h 2 pi initialiser (the
// TWOPI at 0x67b638), builds the shadow data of a model from its triangles (0x4c5bb0), draws the
// shadow volume of an instance as extruded silhouette quads (0x4c6980) and the projected shadow
// onto the objects around it (0x4c6fe0).

// A triangle of the shadow model; the normal is the cross product of two of its sides.
// SIZE 0x18
struct sShadowFace {
	int m_flag;       // 0x00 1 = used
	short m_idx[3];   // 0x04 vertex indices
	Vector m_normal;   // 0x0c (0x0a: alignment)
};

// An edge shared by up to 8 faces while the model is processed (the temp buffer).
// SIZE 0x3c
struct sShadowEdge {
	unsigned short m_v[2]; // 0x00 the two vertex indices
	short m_faces[16]; // 0x04 (8 used)
	short m_flips[8];  // 0x24 1 = the face uses the edge in the opposite direction
	int m_pad;         // 0x34
	int m_count;       // 0x38 number of faces
};

// The edge as the shadow data keeps it (sShadowInfo::pEdges).
// SIZE 0x24
struct sShadowOutEdge {
	Vector m_v[2];   // 0x00 the two end points
	short m_flip[2]; // 0x18 which end point comes first for each face
	short m_face[2]; // 0x1c the faces
	int m_count;     // 0x20 number of faces (1 or 2)
};

inline cRenderGroup* GetGroupMeshes(cModel* p_model, int p_type)
{
	sModelGroup* group = p_model->FindGroup(p_type);
	if (group != 0) {
		return group->pRenderGroups;
	}
	return 0;
}

inline int GetGroupCount(cModel* p_model, int p_type)
{
	sModelGroup* group = p_model->FindGroup(p_type);
	if (group != 0) {
		return group->NumRenderGroups;
	}
	return 0;
}

// Builds the shadow data of the model (the edge list with the face normals) from the triangles of
// its group 2 (or 1), or only counts a user when the model already has it. p_texture is the
// shadow texture name, 0 = the renderer's default shadow texture.
// FUNCTION: LEGORACERS2 0x4c5bb0
void cModel::ProduceShadowInfo(int p_enable, const char* p_texture)
{
	int retry = 0;
	int type = 2;
	int i;
	int j;
	int k;
	int numFaces;
	int numVerts;
	int numEdges;
	int vbase;
	int meshIndex;
	Vector* v0;
	Vector* v1;
	Vector* v2;
	int n;
	int t;

	gpRenderer->InitialiseProjectedShadows();
	if (pShadowFaceInfo == 0) {
		pShadowFaceInfo = new sShadowInfo;
	}

	int user = pShadowFaceInfo->Instance++;
	if (p_texture != 0) {
		pShadowFaceInfo->TextureIndex = gpRenderer->LoadTexture((const char*) p_texture, tMapTypeBase, -1, 1, 1);
		if (user < 0x20) {
			pShadowFaceInfo->Projected |= 1 << user;
		}
	}

	if (p_enable == 0) {
		return;
	}

	if (pShadowFaceInfo->pNormals == 0) {
		if (FindGroup(2) == 0) {
			type = 1;
		}

		for (i = 0, numFaces = 0; i < GetGroupCount(this, type); i++) {
			cRenderGroup* mesh = &GetGroupMeshes(this, type)[i];
			numFaces += (unsigned short) mesh->NumFaces;
		}

		if (numFaces > 1000) {
			return;
		}

		sShadowFace* faces = (sShadowFace*) cMemorySystem::GetMemorySys()->GetMemoryHigh(24000, "Temp shadow faces");
		sShadowEdge* edges = (sShadowEdge*) cMemorySystem::GetMemorySys()->GetMemoryHigh(180000, "Temp shadow edges");
		Vector* vectors = (Vector*) cMemorySystem::GetMemorySys()->GetMemoryHigh(36000, "Temp shadow vectors");

		for (;;) {
			numEdges = 0;
			numFaces = 0;
			numVerts = 0;
			vbase = 0;
			for (meshIndex = 0; meshIndex < GetGroupCount(this, type); meshIndex++) {
				cVertexBuffer* vb = GetGroupMeshes(this, type)[meshIndex].pVertexBuffer;
				cPrimitiveBuffer* ib = GetGroupMeshes(this, type)[meshIndex].pPrimitiveBuffer;
				int numTris = (unsigned short) GetGroupMeshes(this, type)[meshIndex].NumFaces;
				int vcount = vb->GetNumVertices();
				if (ib->m_PrimitiveType == tTriangleListPrimitive) {
					// UNSURE-FORM: mesh above, opened and locked are named here; the code needs the three symbols, not these names.
					int opened = vb->Open(0, vcount, 0, 0);
					if (opened == 1) {
						vb->SetVertex(0);
						for (n = 0; n < vcount; n++) {
							vectors[numVerts++] = *vb->GetVector();
							vb->SetNextVertex();
						}

						vb->Close(0);
					}

					int locked = ib->Open(0, ib->m_pCurrentIndices - ib->m_pVertexIndices, 0);
					if (locked == 1) {
						for (t = 0; t < numTris; t++) {
							faces[numFaces].m_idx[0] = ib->m_pVertexIndices[t * 3] + vbase;
							faces[numFaces].m_idx[1] = ib->m_pVertexIndices[t * 3 + 1] + vbase;
							faces[numFaces].m_idx[2] = ib->m_pVertexIndices[t * 3 + 2] + vbase;
							v0 = &vectors[faces[numFaces].m_idx[0]];
							v1 = &vectors[faces[numFaces].m_idx[1]];
							v2 = &vectors[faces[numFaces].m_idx[2]];
							Vector a = *v0;
							a -= *v1;
							Vector b = *v1;
							b -= *v2;
							faces[numFaces].m_normal.Cross(a, b);
							faces[numFaces].m_normal.Normalise();
							faces[numFaces].m_flag = 1;
							numFaces++;
						}

						ib->Close(0, 1);
					}

					vbase += vcount;
				}
			}

			// First pass only: weld the vertices that coincide.
			if (retry == 0) {
				for (i = 0; i < numVerts; i++) {
					for (j = i + 1; j < numVerts; j++) {
						if (vectors[i] == vectors[j]) {
							for (k = 0; k < numFaces; k++) {
								for (int c = 0; c < 3; c++) {
									if (faces[k].m_idx[c] == j) {
										faces[k].m_idx[c] = (short) i;
									}
								}
							}
						}
					}
				}
			}

			// Drop the faces that repeat another face.
			for (i = 0; i < numFaces; i++) {
				if (faces[i].m_flag != 0) {
					for (j = i + 1; j < numFaces; j++) {
						if (faces[j].m_flag != 0) {
							int a;
							int b = 0;
							for (a = 0; a < 3; a++) {
								for (b = 0; b < 3; b++) {
									if (faces[i].m_idx[a] == faces[j].m_idx[b]) {
										break;
									}
								}

								if (b == 3) {
									break;
								}
							}

							if (a == 3) {
								if (faces[i].m_normal.DotXZY(faces[j].m_normal) > 0.0f) { // PORT: grouped as the original
									faces[j].m_flag = 0;
								}
							}
						}
					}
				}
			}

			// Collect the edges: one entry per vertex pair with the faces that use it.
			for (i = 0; i < numFaces; i++) {
				if (faces[i].m_flag != 0) {
					for (int c = 0; c < 3; c++) {
						int next = (c + 1) % 3;
						for (j = 0; j < numEdges; j++) {
							if (((edges[j].m_v[0] == faces[i].m_idx[c] && edges[j].m_v[1] == faces[i].m_idx[next])
									|| (edges[j].m_v[0] == faces[i].m_idx[next] && edges[j].m_v[1] == faces[i].m_idx[c]))
								&& edges[j].m_count < 8) {
								edges[j].m_flips[edges[j].m_count] = edges[j].m_v[0] != faces[i].m_idx[c];
								edges[j].m_faces[edges[j].m_count] = (short) i;
								edges[j].m_count++;
								break;
							}
						}

						if (j == numEdges) {
							edges[numEdges].m_flips[0] = 0;
							edges[numEdges].m_v[0] = faces[i].m_idx[c];
							edges[numEdges].m_v[1] = faces[i].m_idx[next];
							edges[numEdges].m_faces[0] = (short) i;
							edges[numEdges].m_count = 1;
							numEdges++;
						}
					}
				}
			}

			// An edge with more than two faces (a mesh that is not closed the usual way): redo
			// the whole pass once without welding the vertices.
			if (retry == 0) {
				for (i = 0; i < numEdges; i++) {
					if (edges[i].m_count > 2) {
						retry++;
					}
				}

				if (retry != 0) {
					continue;
				}
			}

			break;
		}

		// Remove the edges whose faces all lie in one plane.
		for (i = 0; i < numEdges; i++) {
			for (k = 1; k < edges[i].m_count; k++) {
				if (faces[edges[i].m_faces[0]].m_normal != faces[edges[i].m_faces[k]].m_normal) {
					break;
				}
			}

			if (k == edges[i].m_count && edges[i].m_count > 1) {
				edges[i] = edges[numEdges - 1];
				numEdges--;
				i--;
			}
		}

		// Keep only the faces that an edge still refers to, one per distinct normal, and renumber.
		int kept = 0;
		for (i = 0; i < numFaces; i++) {
			if (faces[i].m_flag == 1) {
				int found = 0;
				for (j = 0; j < numEdges; j++) {
					for (k = 0; k < edges[j].m_count; k++) {
						if (edges[j].m_faces[k] == i) {
							found = 1;
						}
					}
				}

				if (found == 1) {
					int index;
					for (j = 0; j < kept; j++) {
						if (i != j && faces[i].m_normal == faces[j].m_normal) {
							break;
						}
					}

					if (j >= kept) {
						faces[kept] = faces[i];
						index = kept;
						kept++;
					}
					else {
						index = j;
					}

					if (i != index) {
						for (j = 0; j < numEdges; j++) {
							for (k = 0; k < edges[j].m_count; k++) {
								if (edges[j].m_faces[k] == i) {
									edges[j].m_faces[k] = (short) index;
								}
							}
						}
					}
				}
			}
		}

		// The edges with more than two faces are written out once per face.
		retry = 0;
		for (i = 0; i < numEdges; i++) {
			if (edges[i].m_count > 2) {
				retry += edges[i].m_count;
			}
			else {
				retry++;
			}
		}

		pShadowFaceInfo->pNormals = (char*) cMemorySystem::GetMemorySys()->GetMemory(kept * 12, "Shadow face info");
		Vector* outFace = (Vector*) pShadowFaceInfo->pNormals;
		pShadowFaceInfo->pEdges = (char*) cMemorySystem::GetMemorySys()->GetMemory(retry * 0x24, "Shadow edge info");
		sShadowOutEdge* out = (sShadowOutEdge*) pShadowFaceInfo->pEdges;
		pShadowFaceInfo->NumEdges = retry;
		pShadowFaceInfo->NumNormals = kept;
		for (i = 0; i < kept; i++) {
			*outFace = faces[i].m_normal;
			outFace++;
		}

		for (i = 0; i < numEdges; i++) {
			if (edges[i].m_count > 2) {
				for (k = 0; k < edges[i].m_count; k++) {
					for (j = 0; j < 2; j++) {
						out->m_v[j] = vectors[edges[i].m_v[j]];
					}

					out->m_face[0] = edges[i].m_faces[k];
					out->m_flip[0] = edges[i].m_flips[k];
					out->m_count = 1;
					out++;
				}
			}
			else {
				for (j = 0; j < 2; j++) {
					out->m_v[j] = vectors[edges[i].m_v[j]];
				}

				for (k = 0; k < edges[i].m_count; k++) {
					out->m_face[k] = edges[i].m_faces[k];
					out->m_flip[k] = edges[i].m_flips[k];
				}

				out->m_count = edges[i].m_count;
				out++;
			}
		}

		cMemorySystem::GetMemorySys()->FreeMemory(vectors);
		cMemorySystem::GetMemorySys()->FreeMemory(edges);
		cMemorySystem::GetMemorySys()->FreeMemory(faces);
	}

	if (user < 0x20) {
		pShadowFaceInfo->Volumes |= 1 << user;
	}
}


// PLUS: how far the shadow of p_inst goes: a little past the first road, ground or building below it. The original's 50 units
// go through a road into the open, and darken what is under it (the spiral in Dino Island's volcano). Nothing below: 50.
static float ShadowReach(const cRenderObject& p_inst, const Vector& p_light, float p_radius)
{
	const float all = 50.0f;
	const float above = 1.0f; // start a little over the brick: its middle may be in the ground
	if (pPartitioner == 0) {
		return all;
	}
	Vector from = p_inst.Pos;
	from.AddScaled(p_light, -above);
	Vector ray = p_light;
	ray *= all + above;
	cCollisionInfo hit;
	hit.m_Depth = 1.0f;
	if (!pPartitioner->m_pStatic->RayIntersect(0, &from, &ray, hit)) {
		return all;
	}
	float reach = hit.m_Depth * (all + above) - above + p_radius * 2.0f + 8.0f; // its edges on a slope
	return reach < all ? reach : all;
}

// Draws the shadow volume of an instance: for every edge on the silhouette (one face towards the
// light, the other away) a quad from the edge to the edge pushed 50 units along the light.
// FUNCTION: LEGORACERS2 0x4c6980
void cModel::BuildShadowVolume(cRenderObject& p_inst) const
{
	// The dot product of the light with each face normal while a shadow volume is drawn (1000 faces).
	static float Facing[1000];

	Matrix matrix;
	Quaternion* rot = &p_inst.Rot;
	matrix = *rot;
	Vector light = p_inst.Lights.GlobalDirection;
	if (gpRenderer->UsesShadowVolumes() != 0 && (pShadowFaceInfo != 0 ? pShadowFaceInfo->pNormals != 0 : 0) && pShadowFaceInfo->Visible != 0) {
		Matrix transposed;
		transposed.Transpose(matrix);
		// PLUS: ends at the ground, and is closed there: through an open end one saw a shadow in the air. Not under /stretch
		static int s_original = HasCommandLineSwitch("/stretch");
		int ends = !s_original && pShadowFaceInfo->NumEdges * 8 <= 12000;
		float reach = ends ? ShadowReach(p_inst, light, Radius) : 50.0f;
		light *= transposed;
		Vector ext = light;
		ext *= reach;

		float* dots = Facing;
		int n = pShadowFaceInfo->NumNormals;
		Vector* face = (Vector*) pShadowFaceInfo->pNormals;
		for (; n > 0; n--) {
			float z = light.z * face->z;
			*dots = light.y * face->y + z + light.x * face->x;
			face++;
			dots++;
		}

		sShadowOutEdge* end = (sShadowOutEdge*) pShadowFaceInfo->pEdges + pShadowFaceInfo->NumEdges;
		cVertexBuffer* vb = gpRenderer->GetShadowBuffer();
		int count = 0;
		if (vb != 0 && vb->Open(0, 0, 1, 1) == 1) {
			char* dst = vb->GetVertexOffset(0) + vb->GetVectorOffset();
			int stride = vb->GetVertexSize();
			vb->SetVertex(0);
			int selected;
			for (sShadowOutEdge* edge = (sShadowOutEdge*) pShadowFaceInfo->pEdges; edge < end; edge++) {
				int front = 0;
				if ((*(unsigned int*) &Facing[edge->m_face[0]] & 0x80000000) == 0) {
					front = 1;
					selected = edge->m_flip[0];
				}

				if (edge->m_count == 2 && (*(unsigned int*) &Facing[edge->m_face[1]] & 0x80000000) == 0) {
					if (front != 0) {
						continue;
					}

					selected = edge->m_flip[1];
				}
				else if (front != 1) {
					continue;
				}

				Vector* p0 = &edge->m_v[selected];
				Vector* p1 = &edge->m_v[1 - selected];
				Vector q0;
				Vector q1;
				float qx = ext.x + p0->x;
				float qy = ext.y + p0->y;
				float qz = ext.z + p0->z;
				float r1x = ext.x + p1->x;
				float r1y = ext.y + p1->y;
				float r1z = ext.z + p1->z;
				q0.x = qx;
				q0.y = qy;
				q0.z = qz;
				q1.x = r1x;
				q1.y = r1y;
				q1.z = r1z;
				*(Vector*) dst = *p0;
				dst += stride;
				*(Vector*) dst = *p1;
				dst += stride;
				*(Vector*) dst = q0;
				dst += stride;
				*(Vector*) dst = q1;
				dst += stride;
				count += 4;
				if (ends) { // PLUS: a triangle of the far end (the quad's other one is empty)
					*(Vector*) dst = q0;
					dst += stride;
					*(Vector*) dst = q1;
					dst += stride;
					*(Vector*) dst = ext;
					dst += stride;
					*(Vector*) dst = ext;
					dst += stride;
					count += 4;
				}
			}

			vb->Close(1);
			if (count > 0) {
				gpRenderer->SetWorldMatrix(rot, &p_inst.Pos);
				gpRenderer->RenderShadowVolume(count);
			}
		}
	}
}

// Releases one user of the shadow data; the last user frees it. The renderer's shadow quad
// loses a reference as well.
// FUNCTION: LEGORACERS2 0x4c6c90
void cModel::DeleteShadowInfo()
{
	if (pShadowFaceInfo != 0) {
		pShadowFaceInfo->Instance--;
		if (pShadowFaceInfo->Instance <= 0x1f) {
			unsigned int bit = 1 << pShadowFaceInfo->Instance;
			if ((bit & pShadowFaceInfo->Volumes) != 0) {
				pShadowFaceInfo->Volumes &= ~bit;
				if (pShadowFaceInfo->Volumes == 0) {
					if (pShadowFaceInfo->pEdges != 0) {
						cMemorySystem* mm = cMemorySystem::GetMemorySys();
						mm->FreeMemory(pShadowFaceInfo->pEdges);
					}

					if (pShadowFaceInfo->pNormals != 0) {
						cMemorySystem* mm = cMemorySystem::GetMemorySys();
						mm->FreeMemory(pShadowFaceInfo->pNormals);
					}
				}
			}

			if ((pShadowFaceInfo->Projected & (1 << pShadowFaceInfo->Instance)) != 0) {
				gpRenderer->UnloadTexture(pShadowFaceInfo->TextureIndex, 1);
			}

			if (pShadowFaceInfo->Instance == 0) {
				delete pShadowFaceInfo;
				pShadowFaceInfo = 0;
			}
		}

		gpRenderer->ShutdownProjectedShadows();
	}
}

// Makes this shadow data a user of the other model's: the counts and the texture are copied, the
// edge and face lists are duplicated.
// FUNCTION: LEGORACERS2 0x4c6d60
sShadowInfo* sShadowInfo::operator=(const sShadowInfo& p_other)
{
	NumEdges = p_other.NumEdges;
	NumNormals = p_other.NumNormals;
	Visible = p_other.Visible;
	TextureIndex = p_other.TextureIndex;
	Projected = 0;
	Volumes = 0;
	Instance = 0;
	if (p_other.TextureIndex != -1) {
		gpRenderer->LoadTexture(TextureIndex);
		Projected |= 1 << Instance;
	}

	if (p_other.pNormals != 0) {
		cMemorySystem* faces = cMemorySystem::GetMemorySys();
		pNormals = (char*) faces->GetMemory(NumNormals * 12, "Shadow face info");
		cMemorySystem* edges = cMemorySystem::GetMemorySys();
		pEdges = (char*) edges->GetMemory(NumEdges * 0x24, "Shadow edge info");
		fmemcpy(pEdges, p_other.pEdges, NumEdges * 0x24);
		fmemcpy(pNormals, p_other.pNormals, NumNormals * 12);
		Volumes |= 1 << Instance;
	}

	Instance++;
	return this;
}

// Reads the "SHA0" chunk of a model file: the face normals and the edges. Any other chunk is
// skipped.
// FUNCTION: LEGORACERS2 0x4c6e80
void cModel::ReadShadowInfo(cFile& p_file, unsigned int p_tag, int p_size)
{
	if (p_tag == 0x30414853) {
		if (gpRenderer->UsesShadowVolumes() == 1) {
			gpRenderer->InitialiseProjectedShadows();
			pShadowFaceInfo = new sShadowInfo;
			p_file.Read(&pShadowFaceInfo->NumNormals, 4, 1);
			cMemorySystem* mm = cMemorySystem::GetMemorySys();
			pShadowFaceInfo->pNormals = (char*) mm->GetMemory(pShadowFaceInfo->NumNormals * 12, "Shadow face info");
			p_file.Read(pShadowFaceInfo->pNormals, pShadowFaceInfo->NumNormals * 12, 1);
			p_file.Read(&pShadowFaceInfo->NumEdges, 4, 1);
			mm = cMemorySystem::GetMemorySys();
			pShadowFaceInfo->pEdges = (char*) mm->GetMemory(pShadowFaceInfo->NumEdges * 0x24, "Shadow edge info");
			p_file.Read(pShadowFaceInfo->pEdges, pShadowFaceInfo->NumEdges * 0x24, 1);
			pShadowFaceInfo->Volumes |= 1 << pShadowFaceInfo->Instance;
			pShadowFaceInfo->Instance++;
			GlobalLight = 1;
			return;
		}

		p_file.SeekCurrent(p_size);
	}
}

// Draws the shadow an instance throws on the objects around it (the renderer's list): the shadow
// quad is projected onto each object's mesh, darker the closer the object is below the instance.
// FUNCTION: LEGORACERS2 0x4c6fe0
void cRenderer::RenderShadowTexture(cRenderObject& p_inst)
{
	cBGRA colour = 0xa0a0a0a0;
	Vector ox;
	Vector flat;
	cBGRA colour2;
	Vector fwd;
	Vector q;
	Vector r;
	flat.x = 0;
	flat.y = 0;
	flat.z = 0;
	sShadowInfo* shadow = p_inst.pModel->pShadowFaceInfo;
	if (shadow->Visible != 0 && NumProjectedShadows >= 1) {
		int texture = shadow->TextureIndex;
		if (texture == -1) {
			texture = ShadowTextureIndex;
		}

		pShadowRenderGroup->GetTextureBlends()->Blends[0].TextureIndex = (short) texture;
		cVertexBuffer* vb = pShadowRenderGroup->pVertexBuffer;
		cPrimitiveBuffer* ib = pShadowRenderGroup->pPrimitiveBuffer;
		cTextureUV uv;
		Matrix matrix;
		Matrix objectMatrix;
		matrix = p_inst.Rot;
		Vector up = matrix.GetColumn(1);
		Vector pos = p_inst.Pos;
		float upY = up.Dot(Vector(0.0f, 1.0f, 0.0f));
		float strength;
		if ((strength = upY) >= 0.5f) {
			float fade = p_inst.Fade;
			strength = (1.0f - fade) * ((strength - 0.5f) * 2.0f);
			colour *= strength;
			fwd.Set(matrix.Get(2), matrix.Get(5), matrix.Get(8));
			fwd.y = 0;
			fwd.Normalise();
			Vector side;
			side.Cross(fwd, Vector(0.0f, 1.0f, 0.0f));
			Vector corners[4];
			shadow->GetCorners(corners);
			Vector scale(1.0f / (shadow->Width + shadow->Width), 0.0f, 1.0f / (shadow->Length + shadow->Length));
			for (int c = 0; c < 4; c++) {
				Vector* corner = &corners[c];
				flat.x = side.Dot(*corner);
				flat.z = fwd.Dot(*corner);
				*corner = flat;
				corner->x = pos.x + corner->x;
				corner->y = pos.y + corner->y;
				corner->z = pos.z + corner->z;
			}

			cModel* model = p_inst.pModel;
			float topY;
			float botY;
			if (model->HasBoundingBox() == 1) {
				float y0 = model->pBoundingBox->Corners[0].y;
				topY = y0 + pos.y;
				float y1 = model->pBoundingBox->Corners[1].y;
				botY = y1 + pos.y;
			}
			else {
				float radius = model->Radius;
				topY = radius + pos.y;
				radius = model->Radius;
				botY = pos.y - radius;
			}

			ox.Set(0, 0, 0);
			q = ox;
			vb->SetDirectAccess(1);
			ib->SetDirectAccess(1);
			cTerrainList* list = pShadowTerrains;
			int index = 0;
			if (list->m_count > 0) {
				do {
					cObject* object = *(cObject**) (list->m_elemSize * index + list->m_data);
					Vector* ilp = object->pPhysicsObject->GetPosition();
					ox = *ilp;
					objectMatrix = *object->pPhysicsObject->GetRotationMat();
					pShadowRenderGroup->NumFaces = 0;
					if (vb->Open(0, 0, 0, 0) == 1) {
						if (ib->Open(0, 0, 1) == 1) {
							GetTerrainGeometry((cTerrain2*) object, &q, corners, 4, *pShadowRenderGroup, 0);
							int n = (unsigned short) pShadowRenderGroup->NumVertices;
							q *= objectMatrix;
							q += ox;
							ox -= pos;
							if (n > 0 && topY > q.y) {
								float depth = botY - q.y;
								if (depth < 0.0f) {
									depth = 0.0f;
								}
								else if (depth > 10.0f) {
									depth = 10.0f;
								}

								colour2 = colour;
								colour2 *= (1.0f - (depth * 0.1f)) * strength;
								vb->SetVertex(0);
								do {
									r = *vb->GetVector();
									r *= objectMatrix;
									r += ox;
									uv.U = (r.Dot(side) * scale.x) + 0.5f;
									uv.V = (r.Dot(fwd) * scale.z) + 0.5f;
									vb->SetTextureCoord(0, uv);
									vb->SetColour(colour2);
									vb->SetNextVertex();
									n--;
								} while (n != 0);
							}
							else {
								pShadowRenderGroup->NumFaces = 0;
							}

							ib->Close(1, 0);
						}

						vb->Close(1);
					}

					if ((unsigned short) pShadowRenderGroup->NumFaces > 0) {
						Vector* objectPos = object->pPhysicsObject->GetPosition();
						Matrix* objectMat = object->pPhysicsObject->GetRotationMat();
						SetWorldMatrix(objectMat, objectPos);
						ProcessAndRenderGeometry(*pShadowRenderGroup);
					}

					list = pShadowTerrains;
					index++;
				} while (index < list->m_count);
			}

			ib->SetDirectAccess(0);
			vb->SetDirectAccess(0);
		}
	}
}

// Fits the projected shadow to the model's bounding box: the centre of the box in x and z, the
// half extents scaled by the two factors.
// FUNCTION: LEGORACERS2 0x4c75d0
void sShadowInfo::SetDimensions(cBoundingBox& p_bounds, float p_a, float p_b)
{
	Vector min;
	min.x = 2147483648.0f;
	min.y = 2147483648.0f;
	min.z = 2147483648.0f;
	Vector max;
	max.x = -2147483648.0f;
	max.y = -2147483648.0f;
	max.z = -2147483648.0f;
	Vector* corner = p_bounds.Corners;
	for (int i = 8; i != 0; i--) {
		if (min.x > corner->x) {
			min.x = corner->x;
		}

		if (min.y > corner->y) {
			min.y = corner->y;
		}

		if (min.z > corner->z) {
			min.z = corner->z;
		}

		if (max.x < corner->x) {
			max.x = corner->x;
		}

		if (max.y < corner->y) {
			max.y = corner->y;
		}

		if (max.z < corner->z) {
			max.z = corner->z;
		}

		corner++;
	}

	// Width and length hold the half extents until they are scaled (PS2 store order).
	Width = (max.x - min.x) * 0.5f;
	Length = (max.z - min.z) * 0.5f;
	Offset = Vector(Width + min.x, 0, Length + min.z);
	Width *= p_a;
	Length *= p_b;
}

// FUNCTION: LEGORACERS2 0x4c7700
void sShadowInfo::SetNoOffset()
{
	Vector zero;
	zero.x = 0;
	zero.y = 0;
	zero.z = 0;
	Offset = zero;
}

// The four corners of the projected shadow quad, in a strip order, around the centre (x and z) with
// the half extents Width / Length.
// FUNCTION: LEGORACERS2 0x4c7740
void sShadowInfo::GetCorners(Vector* p_out)
{
	Vector* p = p_out;
	p->x = Offset.x - Width;
	p->y = 0;
	p->z = Length + Offset.z;
	p++;
	p->x = Width + Offset.x;
	p->y = 0;
	p->z = Length + Offset.z;
	p++;
	p->x = Offset.x - Width;
	p->y = 0;
	p->z = Offset.z - Length;
	p++;
	p->x = Width + Offset.x;
	p->y = 0;
	p->z = Offset.z - Length;
}

// STAND-IN, size fitted: PS2 cModel::WriteShadowInfo is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (80 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cModel::WriteShadowInfo(cFile& p_file)
{
	volatile int fill;

	rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++;
}
