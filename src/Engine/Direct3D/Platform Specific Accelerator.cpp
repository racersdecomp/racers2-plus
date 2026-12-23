#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Direct3D/Platform Specific Accelerator.h"
#include "Engine/Render/Models.h"
#include "Engine/Animation/skeleton.h"
#include "Game Code/Game Objects/Plus Vehicle.h" // PLUS

// Compilation unit 0x4f5d40 - 0x4f60d0. 0x4f5d40 (jmp thunk) / 0x4f5d50: compiler-generated
// dynamic initialiser of this unit's copy of TWOPI, from maths.h. Not annotated.
// 0x4f5da0 is the scalar deleting destructor of both classes (folded), 0x4f5dc0 the atexit
// function of the static in GetPlatformSpecificAccelerator (not annotated).

// FUNCTION: LEGORACERS2 0x4f5d60
cPlatformSpecificAccelerator* GetPlatformSpecificAccelerator()
{
	// The guard of Accelerator.
	// static local at 0x6e4e80
	// ?$S4@?1??GetPlatformSpecificAccelerator@@YAPAVcPlatformSpecificAccelerator@@XZ@4EA

	// static local at 0x6e4e88
	// ?Accelerator@?1??GetPlatformSpecificAccelerator@@YAPAVcPlatformSpecificAccelerator@@XZ@4VcPCPlatformSpecificAccelerator@@A
	static cPCPlatformSpecificAccelerator Accelerator;
	return &Accelerator;
}

// FUNCTION: LEGORACERS2 0x4f5dd0
int cPCPlatformSpecificAccelerator::SkeletalPreRender(cRenderSkin* p_skin)
{
	Matrix rots[64];
	Vector trans[64];
	float scale = 0.00390625f;
	float dummy;

	if (p_skin->m_BlendDirty == 0) {
		return 1;
	}
	Matrix* rotp = rots;
	p_skin->m_BlendDirty = 0;
	Vector* transp = trans;

	cBone* bone = p_skin->m_pSkeleton->m_pBones;
	int numBones = p_skin->m_pSkeleton->m_numBones;
	Matrix* rw = rots;
	Vector* tw = trans;
	for (int b = numBones; b > 0; b--, bone++, rw++, tw++) {
		*rw = bone->m_WorldRot;
		*tw = bone->m_WorldPos;
	}

	sSkinVertex* vertex = ((sSkinVertex*) p_skin->m_pBlend);
	for (int i = p_skin->m_numBlendVertices; i > 0; i--, vertex++) {
		sSkinInfluence* inf = &vertex->m_Inf[0];
		Matrix* r = &rots[inf->m_Bone];
		Vector* t = &trans[inf->m_Bone];
		// skins one vertex: position = sum over its influences of (rot * local + trans) * weight / 256;
		// a single influence is stored unweighted (original hand-written asm)
#ifdef __i386__
		__asm {
			mov edx, inf
			mov eax, vertex
			sub ebx, ebx
			mov ecx, r
			fild word ptr [edx + 0xc]
			mov word ptr [eax + 0x2e], bx
			fmul scale
			fld dword ptr [edx]
			fmul dword ptr [ecx]
			fld dword ptr [edx]
			fmul dword ptr [ecx + 0xc]
			fld dword ptr [edx]
			fmul dword ptr [ecx + 0x18]
			fld dword ptr [edx + 4]
			fmul dword ptr [ecx + 4]
			fld dword ptr [edx + 4]
			fmul dword ptr [ecx + 0x10]
			fld dword ptr [edx + 4]
			fmul dword ptr [ecx + 0x1c]
			fxch st(2)
			faddp st(5), st
			faddp st(3), st
			faddp st(1), st
			fld dword ptr [edx + 8]
			fmul dword ptr [ecx + 8]
			fld dword ptr [edx + 8]
			fmul dword ptr [ecx + 0x14]
			fld dword ptr [edx + 8]
			fmul dword ptr [ecx + 0x20]
			fxch st(2)
			faddp st(5), st
			mov ecx, t
			faddp st(3), st
			faddp st(1), st
			fxch st(2)
			fadd dword ptr [ecx]
			fxch st(1)
			fadd dword ptr [ecx + 4]
			fxch st(2)
			fadd dword ptr [ecx + 8]
			fxch st(1)
			cmp word ptr [eax + 0x2c], 1
			jg weighted
			fstp dword ptr [eax + 0x20]
			fstp dword ptr [eax + 0x28]
			fstp dword ptr [eax + 0x24]
			fstp dummy
			jmp skinned
		weighted:
			fmul st, st(3)
			fxch st(1)
			fmul st, st(3)
			fxch st(2)
			fmul st, st(3)
			fxch st(1)
			fstp dword ptr [eax + 0x20]
			mov bx, word ptr [eax + 0x2c]
			fstp dword ptr [eax + 0x24]
			add edx, 0x10
			fstp dword ptr [eax + 0x28]
			dec ebx
			fstp dummy
		influence:
			movsx eax, word ptr [edx + 0xe]
			mov ecx, eax
			imul eax, eax, 0xc
			imul ecx, ecx, 0x24
			add eax, transp
			fild word ptr [edx + 0xc]
			add ecx, rotp
			fmul scale
			fld dword ptr [edx]
			fmul dword ptr [ecx]
			fld dword ptr [edx]
			fmul dword ptr [ecx + 0xc]
			fld dword ptr [edx]
			fmul dword ptr [ecx + 0x18]
			fld dword ptr [edx + 4]
			fmul dword ptr [ecx + 4]
			fld dword ptr [edx + 4]
			fmul dword ptr [ecx + 0x10]
			fld dword ptr [edx + 4]
			fmul dword ptr [ecx + 0x1c]
			fxch st(2)
			faddp st(5), st
			faddp st(3), st
			faddp st(1), st
			fld dword ptr [edx + 8]
			fmul dword ptr [ecx + 8]
			fld dword ptr [edx + 8]
			fmul dword ptr [ecx + 0x14]
			fld dword ptr [edx + 8]
			fmul dword ptr [ecx + 0x20]
			fxch st(2)
			faddp st(5), st
			faddp st(3), st
			mov ecx, vertex
			faddp st(1), st
			fxch st(2)
			fadd dword ptr [eax]
			fxch st(1)
			fadd dword ptr [eax + 4]
			fxch st(2)
			fadd dword ptr [eax + 8]
			fxch st(1)
			fmul st, st(3)
			fxch st(1)
			fmul st, st(3)
			fxch st(2)
			fmul st, st(3)
			fxch st(1)
			fadd dword ptr [ecx + 0x20]
			fxch st(1)
			fadd dword ptr [ecx + 0x24]
			fxch st(2)
			fadd dword ptr [ecx + 0x28]
			fxch st(1)
			fstp dword ptr [ecx + 0x20]
			add edx, 0x10
			fstp dword ptr [ecx + 0x28]
			dec ebx
			fstp dword ptr [ecx + 0x24]
			fstp dummy
			jne influence
		skinned:
		}
#else // PORT: x86_64, the same operations in the same order
		{
			const float* m = (const float*) r;
			const float* at = (const float*) t;
			float* out = (float*) &vertex->m_Out;
			vertex->m_Padding = 0;
			float weight = (float) inf->m_Weight * scale;
			float x = ((inf->m_X * m[0] + inf->m_Y * m[1]) + inf->m_Z * m[2]) + at[0];
			float y = ((inf->m_X * m[3] + inf->m_Y * m[4]) + inf->m_Z * m[5]) + at[1];
			float z = ((inf->m_X * m[6] + inf->m_Y * m[7]) + inf->m_Z * m[8]) + at[2];
			if (vertex->m_Count <= 1) {
				out[0] = x;
				out[1] = y;
				out[2] = z;
			}
			else {
				out[0] = x * weight;
				out[1] = y * weight;
				out[2] = z * weight;
				int left = vertex->m_Count - 1;
				const sSkinInfluence* more = inf + 1;
				do {
					m = (const float*) &rotp[more->m_Bone];
					at = (const float*) &transp[more->m_Bone];
					weight = (float) more->m_Weight * scale;
					x = ((more->m_X * m[0] + more->m_Y * m[1]) + more->m_Z * m[2]) + at[0];
					y = ((more->m_X * m[3] + more->m_Y * m[4]) + more->m_Z * m[5]) + at[1];
					z = ((more->m_X * m[6] + more->m_Y * m[7]) + more->m_Z * m[8]) + at[2];
					out[0] = x * weight + out[0];
					out[1] = y * weight + out[1];
					out[2] = z * weight + out[2];
					more++;
				} while (--left);
			}
		}
#endif
	}

	float size = PlusVehicle::Figures ? PlusVehicle::SkinSize(p_skin->m_pSkeleton) : 1.0f; // PLUS: Berg and the dinosaurs shrink
	if (size != 1.0f) {
		vertex = (sSkinVertex*) p_skin->m_pBlend;
		for (int v = p_skin->m_numBlendVertices; v > 0; v--, vertex++) {
			vertex->m_Out *= size;
		}
	}

	sBlendVertex* list = p_skin->m_pVertices;
	cRenderGroup* mesh = p_skin->m_pModel->pDetailLevels[0].pRenderGroups;
	for (int m = p_skin->m_numVertices; m > 0; m--, mesh++, list++) {
		cVertexBuffer* buffer = mesh->pVertexBuffer;
		int count = list->m_Count;
		buffer->SetDirectAccess(1);
		if (buffer->Open(0, count, 1, 0) == 1) {
			short* index = list->m_pLookup;
			sSkinVertex* vertices = (sSkinVertex*) p_skin->m_pBlend;
			char* dst = (char*) buffer->GetVector(0);
			int stride = buffer->GetVertexSize();
			// copies the skinned position (3 floats at +0x20 of a 0x30-byte vertex) of every index
			// into the vertex buffer (original hand-written asm)
#ifdef __i386__
			__asm {
				mov edi, dst
				mov esi, index
				mov edx, count
				sub edi, stride
			copyPos:
				movsx eax, word ptr [esi]
				add esi, 2
				imul eax, eax, 0x30
				add edi, stride
				add eax, vertices
				mov ecx, [eax + 0x20]
				dec edx
				mov [edi], ecx
				mov ebx, [eax + 0x24]
				mov ecx, [eax + 0x28]
				mov [edi + 4], ebx
				mov [edi + 8], ecx
				jne copyPos
			}
#else // PORT: x86_64, the same operations in the same order
			{
				char* out = dst;
				const short* in = index;
				int n = count;
				do {
					memcpy(out, &vertices[*in++].m_Out, 3 * 4);
					out += stride;
				} while (--n);
			}
#endif
			buffer->Close(1);
		}
		buffer->SetDirectAccess(0);
	}
	return 1;
}

// SYNTHETIC: LEGORACERS2 0x4f5da0
// cPlatformSpecificAccelerator::`scalar deleting destructor'
