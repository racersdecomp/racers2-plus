#include "Engine/Direct3D/D3D Buffers.h"

#include "Game Code/Load World.h"
#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"

#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Memory Operations.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Textures.h"
#include "Engine/Render/Limits.h" // PLUS
#include <string.h>

// The thunk at 0x4e9400 and the 2 pi initialiser at 0x4e9410 are compiler-generated.

// A table of 18 small values (0..2) that nothing reads: this unit's only initialised variable, ahead of its
// strings. Element type and grouping unknown. UNSURE-NAME UNSURE-TYPE
// GLOBAL: LEGORACERS2 0x54b000
int g_unusedBufferTable[18] = { 0, 1, 1, 2, 2, 0, 0, 0, 2, 0, 0, 1, 2, 0, 1, 2, 1, 0 };

// FUNCTION: LEGORACERS2 0x4e9420
int cDisplay::ReuseVertexBuffer(int p_flags, int p_count, int p_texCount, int p_dynamic, cD3DVertexBuffer* p_vertexBuffer)
{
	int i;
	unsigned int fvf = g_display.GetFVF(p_flags, p_texCount);
	int size = g_display.GetFVFVertexSize(fvf) * p_count;
	sD3DVertexBuffer* entry;

	for (i = 0, entry = m_VertexBuffers; i < c_pools; i++, entry++) { // PLUS: was 0x80
		if (entry->m_Flags.m_Used && entry->m_Remaining >= size && p_dynamic == entry->m_Flags.m_Dynamic && fvf == entry->m_Fvf) {
			p_vertexBuffer->CreateInBuffer(entry, p_flags, p_count, p_texCount, p_dynamic);
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4e94b0
cVertexBuffer* cDisplay::CreateVertexBuffer(int p_flags, int p_count, int p_texCount, int p_dynamic)
{
	if (cApplication::GetApp()->IsEditor()) {
		p_dynamic = 1;
	}

	for (int i = 0; i < cDisplay::c_buffers; i++) {
		if (!m_VertexBufferObjects[i].m_pEntry) {
			cD3DVertexBuffer* vertexBuffer = &m_VertexBufferObjects[i];
			Limits::Used(Limits::eTable_VertexBuffers, i + 1, cDisplay::c_buffers); // PLUS

			if (!ReuseVertexBuffer(p_flags, p_count, p_texCount, p_dynamic, vertexBuffer)) {
				if (!vertexBuffer->Create(p_flags, p_count, p_texCount, p_dynamic)) { // PLUS: the original does not check
					return 0;
				}
			}

			return vertexBuffer;
		}
	}

	return 0;
}


// FUNCTION: LEGORACERS2 0x4e9540
void cD3DVertexBuffer::Delete()
{
	if (m_pEntry) {
		m_pEntry->Release();
		m_pEntry = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4e9560
int cD3DVertexBuffer::Create(int p_flags, int p_count, int p_texCount, int p_dynamic)
{
	m_Stride = 0;
	m_numVertices = p_count;
	m_TexCount = p_texCount;
	m_Format = p_flags;

	if (p_flags & 1) {
		m_PositionOffset = 0;
		m_Stride = 0xc;
	}

	m_Stride = (m_Stride + 3) & ~3;

	if (p_flags & 2) {
		m_NormalOffset = m_Stride;
		m_Stride += 0xc;
	}

	m_Stride = (m_Stride + 3) & ~3;

	if (p_flags & 0x14) {
		m_DiffuseOffset = m_Stride;
		m_Stride += 4;
	}

	m_Stride = (m_Stride + 3) & ~3;

	if (p_flags & 8) {
		if (p_texCount > 0) {
			m_TexCoordOffset = m_Stride;
			m_Stride += p_texCount * 8;
		}
	}

	m_Stride = (m_Stride + 3) & ~3;
	Modifiable = p_dynamic;
	m_pEntry = g_display.AllocateVertexBuffer(p_flags, p_count, p_texCount, p_dynamic);
	if (!m_pEntry) { // PLUS
		return 0;
	}

	m_pEntry->ReserveVertices(p_count, &m_EntryFirst, (void**) &m_pData);
	m_UploadCount = 0;
	SetDirectAccess(0);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4e9640
sD3DVertexBuffer* cDisplay::AllocateVertexBuffer(int p_flags, int p_count, int p_texCount, int p_dynamic)
{
	sD3DVertexBuffer* entry = m_VertexBuffers;

	int i;
	for (i = 0; i < c_pools; i++, entry++) { // PLUS: was 0x80
		if ((~entry->m_FlagsRaw & 1) == 1) {
			break;
		}
	}

	if (!Limits::Room(Limits::eTable_VertexPools, i, c_pools)) { // PLUS: the original takes what lies after the table
		return 0;
	}

	entry->Initialise(p_flags, p_count, p_texCount, p_dynamic);

	if (m_CreateImmediately == 1) {
		entry->CreateDeviceBuffer();
	}

	return entry;
}

// FUNCTION: LEGORACERS2 0x4e96a0
int cD3DVertexBuffer::CreateInBuffer(sD3DVertexBuffer* p_entry, int p_flags, int p_count, int p_texCount, int p_dynamic)
{
	Setup(p_flags, p_count, p_texCount, 4);
	Modifiable = p_dynamic;
	m_pEntry = p_entry;
	m_pEntry->ReserveVertices(p_count, &m_EntryFirst, (void**) &m_pData);
	m_UploadCount = 0;
	SetDirectAccess(0);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4e9770
int cD3DVertexBuffer::Open(int p_first, int p_count, int p_mode, int p_discard)
{
	if (m_Flags.m_Locked) {
		return 0;
	}

	if (!p_count) {
		p_count = GetNumVertices() - p_first;
	}

	m_First = p_first;
	m_Count = p_count;
	m_Flags.m_Locked = (p_mode == 1) ? 2 : 1;

	if ((m_FlagsRaw & 2) == 2) {
		m_pSavedData = m_pData;
		m_SavedStride = GetVertexSize();
		char* data = (char*) m_pEntry->Lock(m_EntryFirst + p_first, p_count, p_mode, p_discard);
		m_pData = data;
		m_Stride = m_pEntry->m_Stride;
		m_pData = data - m_Stride * p_first;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4e9810
void cD3DVertexBuffer::Close(int p_flag)
{
	unsigned int& flags = m_FlagsRaw; // UNSURE-REF: reference local reproduces original order; author intent unverified

	if (flags & 0x30) {
		if ((flags & 2) == 2) {
			m_pEntry->Unlock();
			m_pData = m_pSavedData;
			m_Stride = m_SavedStride;
			m_Flags.m_Locked = 0;
			return;
		}

		if (p_flag == 1 && m_pEntry->m_pBuffer) {
			char* data = (char*) m_pEntry->Lock(m_EntryFirst + m_First, m_Count, 1, 0);

			if (data) {
				int stride = m_pEntry->m_Stride;

				if (GetVertexSize() == stride) {
					MemCopy(data, GetVertexOffset(m_First), GetVertexSize() * m_Count);
				}
				else {
					char* source = (char*) GetVertexOffset(m_First);
					char* destination = data;
					int row = GetVertexSize();
					int destinationStride = m_pEntry->m_Stride;

					for (int i = 0; i < m_Count; i++) {
						MemCopy(destination, source, row);
						source += row;
						destination += destinationStride;
					}
				}

				m_pEntry->Unlock();
			}

			m_UploadCount++;
		}

		m_Flags.m_Locked = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4e9960
void cD3DVertexBuffer::AddVertices(cSourceVertexBuffer& p_source, int p_first)
{
	if (Open(p_first, p_source.m_numVertices, 1, 0) == 1) {
		if (p_source.m_Format == GetFlags() && p_source.GetNumTextureCoords() == GetNumTextureCoords()) {
			int size = p_source.m_Stride * p_source.m_numVertices;
			char* source = p_source.m_pData;
			void* destination = GetVertexOffset(p_first);
			MemCopy(destination, source, size);
		}
		else {
			int texCount = p_source.m_TexCount;
			int flags = GetFlags() & p_source.m_Format;

			if (texCount > GetNumTextureCoords()) {
				texCount = GetNumTextureCoords();
			}

			SetVertex(p_first);
			p_source.m_pCursor = p_source.m_pData;

			for (int n = p_source.m_numVertices; n > 0; n--) {
				if (flags & 1) {
					SetVector(*(Vector*) (p_source.m_PositionOffset + p_source.m_pCursor));
				}

				if (flags & 2) {
					SetNormal(*(Vector*) (p_source.m_NormalOffset + p_source.m_pCursor));
				}

				if (flags & 0x14) {
					SetColour(*(cBGRA*) (p_source.m_DiffuseOffset + p_source.m_pCursor));
				}

				if (flags & 8) {
					for (int i = 0; i < texCount; i++) {
						SetTextureCoord(i, *(cTextureUV*) (p_source.m_pCursor + i * 8 + p_source.m_TexCoordOffset));
					}
				}

				SetNextVertex();
				p_source.m_pCursor += p_source.m_Stride;
			}
		}

		Close(1);
	}
}

// FUNCTION: LEGORACERS2 0x4e9b20
void cD3DVertexBuffer::AddVertices(cVertexBuffer& p_other, int p_first)
{
	if (Open(p_first, p_other.GetNumVertices(), 1, 0) == 1) {
		if (p_other.GetFlags() == GetFlags() && p_other.GetNumTextureCoords() == GetNumTextureCoords()) {
			int size = p_other.GetNumVertices() * p_other.GetVertexSize();
			void* source = p_other.GetVertexOffset(0);
			void* destination = GetVertexOffset(p_first);
			MemCopy(destination, source, size);
		}
		else {
			int texCount = p_other.GetNumTextureCoords();
			int flags = p_other.GetFlags() & GetFlags();

			if (texCount > GetNumTextureCoords()) {
				texCount = GetNumTextureCoords();
			}

			SetVertex(p_first);
			p_other.SetVertex(0);

			int count = p_other.GetNumVertices();
			if (count > 0) {
				int hasPosition = flags & 1;
				int hasNormal = flags & 2;
				int hasDiffuse = flags & 0x14;
				int hasTexCoords = flags & 8;

				for (int n = count; n > 0; n--) {
					if (hasPosition) {
						SetVector(*p_other.GetVector());
					}

					if (hasNormal) {
						SetNormal(*p_other.GetNormal());
					}

					if (hasDiffuse) {
						SetColour(*p_other.GetColour());
					}

					if (hasTexCoords) {
						for (int i = 0; i < texCount; i++) {
							SetTextureCoord(i, *p_other.GetTextureCoord(i));
						}
					}

					SetNextVertex();
					p_other.SetNextVertex();
				}
			}

		}
		Close(1);
	}
}

// FUNCTION: LEGORACERS2 0x4e9d00
void cD3DVertexBuffer::Copy(cSourceVertexBuffer& p_source)
{
	if (Open(0, GetNumVertices(), 0, 0) == 1) {
		char* data = p_source.m_pData;
		int size = GetNumVertices() * GetVertexSize();
		MemCopy(data, GetVertexOffset(0), size);
		Close(0);
	}
}

// FUNCTION: LEGORACERS2 0x4e9d80
void cD3DVertexBuffer::SetDirectAccess(int p_a)
{
	m_Flags.m_DirectAccessRequested = p_a & 1;
	m_Flags.m_DirectAccess = p_a & 1;

	if (!g_display.m_ResourcesLoaded) {
		m_Flags.m_DirectAccess = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4e9db0
void cDisplay::FinaliseRenderGroup(cRenderGroup& p_group)
{
	if (p_group.TextureBlends.Effects & 8) {
		CreateBumpMapDirections(p_group);
	}

	if (p_group.pVertexBuffer->GetFlags() & 4) {
		p_group.Effects.m_Effects.VertexColour = 1;
	}

	CreateRenderSetup(p_group);
}

// FUNCTION: LEGORACERS2 0x4e9df0
void cD3DVertexBuffer::SetModifiable(int p_a)
{
	if (Modifiable != 1 || p_a) {
		Modifiable = p_a;
	}
}

// FUNCTION: LEGORACERS2 0x4e9e10
cPrimitiveBuffer* cDisplay::CreatePrimitiveBuffer(ePrimitiveType p_type, int p_count)
{
	int bytes = p_count * 2;
	void* allocation;
	sD3DAlloc* alloc;
	int i = 0;

	alloc = m_Allocs;
	for (; i < 0x40; i++, alloc++) {
		if (alloc->m_pBase && alloc->m_Remaining >= bytes) {
			break;
		}
	}

	if (i == 0x40) {
		int j = 0;
		alloc = m_Allocs;

		for (; j < 0x40; j++, alloc++) {
			if (!alloc->m_pBase) {
				alloc->Allocate(0x80000);
				break;
			}
		}

		if (j == 0x40) {
			return 0;
		}
	}

	alloc->Suballocate(bytes, &allocation);

	cD3DPrimitiveBuffer* slot;
	i = 0;
	slot = m_IndexBuffers;
	for (; i < cDisplay::c_buffers; i++, slot++) {
		if ((~slot->m_FlagsRaw & 1) == 1) {
			cD3DPrimitiveBuffer* buffer = slot;
			Limits::Used(Limits::eTable_IndexBuffers, i + 1, cDisplay::c_buffers); // PLUS
			slot->SetIndexData(p_type, p_count, (unsigned short*) allocation);
			buffer->m_pBuffer = 0;
			buffer->m_pAlloc = alloc;
			buffer->m_Flags.m_DirectAccessRequested = 0;
			buffer->m_Flags.m_DirectAccess = 0;
			buffer->m_Flags.m_Used = 1;

			if (m_CreateImmediately == 1) {
				buffer->CreateDeviceBuffer();
			}

			return buffer;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4e9ef0
int cD3DPrimitiveBuffer::CreateDeviceBuffer()
{
	if (m_pBuffer) {
		return 1;
	}

	gfx::GetDevice()->CreateIndexBuffer(m_maxIndices * 2, D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &m_pBuffer);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4e9f20
void cD3DPrimitiveBuffer::ReleaseDeviceBuffer()
{
	if (m_pBuffer) {
		gfx::GetDevice()->ReleaseIndexBuffer(m_pBuffer);
		m_pBuffer = 0;
	}
}

// Locks the first p_count 16-bit indices of a Direct3D index buffer.
static inline int LockIndexBuffer(gfx::IndexBuffer* p_buffer, int p_count, unsigned char** p_data)
{
	return gfx::GetDevice()->LockIndexBuffer(p_buffer, 0, p_count * 2, p_data, 0);
}

// FUNCTION: LEGORACERS2 0x4e9f40
void cD3DPrimitiveBuffer::Upload()
{
	unsigned char* data;

	if (!LockIndexBuffer(m_pBuffer, m_maxIndices, &data)) {
		const void* src = m_pVertexIndices;
		MemCopy(data, src, m_maxIndices * 2);
		gfx::GetDevice()->UnlockIndexBuffer(m_pBuffer);
	}
}

// FUNCTION: LEGORACERS2 0x4e9fa0
void cD3DPrimitiveBuffer::SetDirectAccess(int p_direct)
{
	m_Flags.m_DirectAccessRequested = p_direct & 1;
	m_Flags.m_DirectAccess = p_direct & 1;

	if (!g_display.m_ResourcesLoaded) {
		m_Flags.m_DirectAccess = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4e9fd0
unsigned int cDisplay::GetFVF(unsigned int p_flags, int p_texCount)
{
	unsigned int fvf = p_texCount << 8;

	if (p_flags & 1) {
		fvf |= D3DFVF_XYZ;
	}

	if (p_flags & 2) {
		fvf |= D3DFVF_NORMAL;
	}

	if (p_flags & 0x14) {
		fvf |= D3DFVF_DIFFUSE;
	}

	return fvf;
}

// FUNCTION: LEGORACERS2 0x4ea000
int cDisplay::GetFVFVertexSize(unsigned int p_fvf)
{
	int size = 0;

	if (p_fvf & D3DFVF_XYZ) {
		size = 0xc;
	}

	if (p_fvf & D3DFVF_NORMAL) {
		size += 0xc;
	}

	if (p_fvf & D3DFVF_DIFFUSE) {
		size += 4;
	}

	if (p_fvf & 0x100) {
		return size + 8;
	}

	if (p_fvf & 0x200) {
		return size + 0x10;
	}

	if (p_fvf & 0x300) {
		return size + 0x18;
	}

	if (p_fvf & 0x400) {
		return size + 0x20;
	}

	if (p_fvf & 0x500) {
		return size + 0x28;
	}

	if (p_fvf & 0x600) {
		return size + 0x30;
	}

	if (p_fvf & 0x700) {
		return size + 0x38;
	}

	if (p_fvf & 0x800) {
		size += 0x40;
	}

	return size;
}

// FUNCTION: LEGORACERS2 0x4ea080
int sD3DVertexBuffer::Initialise(int p_flags, int p_count, int p_texCount, int p_dynamic)
{
	m_Flags.m_Used = 1;
	m_Refs = 0;
	m_Fvf = g_display.GetFVF(p_flags, p_texCount);
	int stride = g_display.GetFVFVertexSize(m_Fvf);
	m_Flags.m_Dynamic = p_dynamic & 1;
	m_Stride = stride;

	int minimum = (gpDisplayChars->m_LargeVBs == 1) ? 0x40000 : 0x10000;
	int size = stride * p_count;
	if (size <= minimum) {
		size = minimum;
	}

	m_Size = size;
	m_Remaining = size;
	m_Used = 0;
	cApplication::GetApp()->eMemUsedWillChange();
	cMemorySystem* memManager = cMemorySystem::GetMemorySys();
	m_pLocal = memManager->GetMemory(m_Size, "Local copy of vertex buffer");
	return 1;
}

// FUNCTION: LEGORACERS2 0x4ea130
int sD3DVertexBuffer::CreateDeviceBuffer()
{
	unsigned int usage;

	if (m_Flags.m_Dynamic == 1) {
		usage = g_display.m_VbUsage | D3DUSAGE_DYNAMIC;
	}
	else {
		usage = D3DUSAGE_WRITEONLY;
	}

	if (m_pBuffer) {
		return 1;
	}

	return gfx::GetDevice()->CreateVertexBuffer(m_Size, usage, m_Fvf, D3DPOOL_DEFAULT, &m_pBuffer) == 0;
}

// FUNCTION: LEGORACERS2 0x4ea180
void sD3DVertexBuffer::Upload()
{
	void* data = Lock(0, m_Used, 1, 0);

	if (data) {
		MemCopy(data, m_pLocal, m_Stride * m_Used);
		Unlock();
	}
}

// FUNCTION: LEGORACERS2 0x4ea1e0
void sD3DVertexBuffer::ReserveVertices(int p_count, int* p_outFirst, void** p_outData)
{
	int first = m_Used;
	*p_outFirst = first;
	*p_outData = (char*) m_pLocal + first * m_Stride;
	m_Used += p_count;
	m_Remaining -= p_count * m_Stride;
	m_Refs++;
}

// FUNCTION: LEGORACERS2 0x4ea220
void* sD3DVertexBuffer::Lock(int p_first, int p_count, int p_write, int p_discard)
{
	unsigned char* data;
	unsigned int lockFlags = 0;

	if (m_Flags.m_Locked) {
		return 0;
	}

	m_Flags.m_Locked = (p_write == 1) ? 2 : 1;

	if (p_discard == 1 && p_write == 1) {
		lockFlags = D3DLOCK_DISCARD;
	}

	if (!gfx::GetDevice()->LockVertexBuffer(m_pBuffer, m_Stride * p_first, m_Stride * p_count, &data, lockFlags)) {
		return data;
	}

	lockFlags &= ~D3DLOCK_DISCARD;
	return (gfx::GetDevice()->LockVertexBuffer(m_pBuffer, m_Stride * p_first, m_Stride * p_count, &data, lockFlags) == 0) ? data : 0;
}

// FUNCTION: LEGORACERS2 0x4ea2d0
void sD3DVertexBuffer::Unlock()
{
	if (m_Flags.m_Locked) {
		gfx::GetDevice()->UnlockVertexBuffer(m_pBuffer);
		m_Flags.m_Locked = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4ea2f0
void sD3DVertexBuffer::Release()
{
	if (m_pBuffer) {
		if (--m_Refs < 1) {
			ReleaseDeviceBuffer();
			cApplication::GetApp()->eMemUsedWillChange();
			cMemorySystem* memManager = cMemorySystem::GetMemorySys();
			memManager->FreeMemory(m_pLocal);
			m_pLocal = 0;
			m_Flags.m_Used = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4ea340
void sD3DVertexBuffer::ReleaseDeviceBuffer()
{
	if (m_pBuffer) {
		gfx::GetDevice()->ReleaseVertexBuffer(m_pBuffer);
		m_pBuffer = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4ea360
int sD3DAlloc::Allocate(int p_size)
{
	m_Count = 0;
	m_Remaining = p_size;
	m_Total = p_size;
	cApplication::GetApp()->eMemUsedWillChange();
	m_pBase = cMemorySystem::GetMemorySys()->GetMemory(p_size, "D3D buffer allocation");
	m_pCursor = m_pBase;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4ea3b0
void sD3DAlloc::Suballocate(int p_size, void** p_out)
{
	*p_out = m_pCursor;
	m_pCursor = (char*) m_pCursor + p_size;
	m_Remaining -= p_size;
	m_Count++;
}

// FUNCTION: LEGORACERS2 0x4ea3e0
void sD3DAlloc::Release()
{
	if (m_pBase) {
		if (--m_Count < 1) {
			cApplication::GetApp()->eMemUsedWillChange();
			cMemorySystem* memManager = cMemorySystem::GetMemorySys();
			memManager->FreeMemory(m_pBase);
			m_pBase = 0;
		}
	}
}

// UNVERIFIED owner: an unreferenced 0x60000-byte object after this unit's constants; name, element type and owning
// unit are not known, only the size and position are reproduced.
// UNSURE-NAME (NAME-FIT)
char g_dynamicData[0x60000];
