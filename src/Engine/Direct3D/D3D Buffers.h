#ifndef D3DBUFFER_H
#define D3DBUFFER_H

// PORT: our own definitions instead of d3d8.h
#include "gfx/D3D8Names.h"

#include "gfx/Device.h"
#include "Engine/Render/Vertex Buffer.h"
#include "Engine/Render/Primitive Buffer.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/maths.h" // Vector (the per-vertex writers)
#include "Engine/Core/Vec2.h"

struct sSurfaceInfo; // D3D Renderer Setup.h


// Direct3D 8 vertex and index buffer management. Class names are ours. UNSURE-NAME

// cSourceVertexBuffer (Vertex Buffer.h): the members that use the memory system.
inline cSourceVertexBuffer::cSourceVertexBuffer(unsigned short p_flags, short p_count, int p_texCount, int p_align)
{
	Setup(p_flags, p_count, p_texCount, p_align);
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_pData = (char*) mm->GetMemory(m_numVertices * m_Stride, "cSourceVertexBuffer");
	m_Owned = 1;
}

inline cSourceVertexBuffer::~cSourceVertexBuffer()
{
	if (m_Owned && m_pData) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pData);
	}
}

// A block of system memory that index data is carved out of, 0x14 bytes; freed with its last user.
struct sD3DAlloc {
	sD3DAlloc() : m_pBase(0) {}

	int Allocate(int p_size);
	void Suballocate(int p_size, void** p_out);
	void Release();

	int m_Total;     // 0x00
	int m_Remaining; // 0x04
	int m_Count;     // 0x08
	void* m_pBase;    // 0x0c
	void* m_pCursor;  // 0x10
};

// Flag bits of a vertex buffer (at 0x04).
struct sD3DVertexBufferFlags {
	unsigned int m_Used : 1;
	unsigned int m_Dynamic : 1;
	unsigned int m_Locked : 2; // 1 read, 2 write
};

// One Direct3D vertex buffer, shared by several vertex buffer objects, with its system memory copy; 0x24 bytes.
struct sD3DVertexBuffer {
	sD3DVertexBuffer() : m_pBuffer(0), m_pLocal(0) { m_FlagsRaw &= 0xfffffff2; }
	~sD3DVertexBuffer(); // inline in D3D Renderer Setup.cpp

	int Initialise(int p_flags, int p_count, int p_texCount, int p_dynamic);
	int CreateDeviceBuffer();
	void Upload();
	void ReserveVertices(int p_count, int* p_outFirst, void** p_outData);
	void* Lock(int p_first, int p_count, int p_write, int p_discard);
	void Unlock();
	void Release();
	void ReleaseDeviceBuffer();

	gfx::VertexBuffer* m_pBuffer; // 0x00
	union {
		sD3DVertexBufferFlags m_Flags; // 0x04
		unsigned int m_FlagsRaw;
	};
	unsigned int m_Fvf;               // 0x08
	int m_Used;                       // 0x0c: vertices handed out
	int m_Size;                       // 0x10: bytes
	int m_Remaining;                  // 0x14: bytes still free
	int m_Stride;                     // 0x18
	void* m_pLocal;                    // 0x1c: local copy
	int m_Refs;                       // 0x20
};

// Flag bits of an index buffer (at 0x2c).
struct sD3DIndexBufferFlags {
	unsigned int m_Used : 1;                  // slot taken
	unsigned int m_DirectAccessRequested : 1; // SetDirectAccess argument
	unsigned int m_DirectAccess : 1;          // Open locks the Direct3D buffer itself
	unsigned int m_Bit3 : 1;
	unsigned int m_Modifiable : 1;            // SetModifiable; restored first after a device loss
};

// One Direct3D index buffer, 0x30 bytes: the PC platform index buffer (PS2 analogue cPS2PrimitiveBuffer).
// UNSURE-NAME
// VTABLE: LEGORACERS2 0x535538
class cD3DPrimitiveBuffer : public cPrimitiveBuffer {
public:
	cD3DPrimitiveBuffer(); // 0x4abe30, called from the display's constructor
	~cD3DPrimitiveBuffer(); // inline in D3D Renderer Setup.cpp

	virtual void Delete();                                   // 0x4ab860: release the D3D buffer and the allocation
	virtual int Open(int p_first, int p_count, int p_mode);  // 0x4ab890: lock
	virtual void Close(int p_written, int p_unused);         // 0x4ab900: unlock (1: written)
	virtual void SetModifiable(int p_modifiable);            // 0x4ab9c0: sets bit 4
	virtual void SetDirectAccess(int p_direct);              // 0x4e9fa0
	virtual void Optimise() {} // PORT: was = 0 (arrays of this class exist); pure in the original (_purecall in the vtable)
	virtual void* GetHardwareBuffer(); // 0x4ab850 (shared with cD3DVertexBuffer::GetVertexSize)

	int CreateDeviceBuffer();
	void ReleaseDeviceBuffer();
	void Upload();

	gfx::IndexBuffer* m_pBuffer;    // 0x18
	unsigned short* m_pSaved;           // 0x1c m_vertexIndices while the buffer is locked
	sD3DAlloc* m_pAlloc;                // 0x20
	int m_LockStart;                   // 0x24
	int m_LockCount;                   // 0x28
	union {
		sD3DIndexBufferFlags m_Flags;  // 0x2c
		unsigned int m_FlagsRaw;
	};
};


// Flag bits of a vertex buffer object (at 0x4c).
struct sVertexBufferObjectFlags {
	unsigned int m_DirectAccessRequested : 1; // SetDirectAccess argument
	unsigned int m_DirectAccess : 1;          // Open locks the Direct3D buffer itself
	unsigned int m_UnusedBits : 2; // UNSURE-NAME
	unsigned int m_Locked : 2;
};

// The vertex data of a vertex buffer object (cD3DVertexBuffer's base at +0x08). It starts with format 0xb:
// position, normal and one texture coordinate set, stride 0x20.
struct sVertexBufferData : public cSourceVertexBuffer {
	sVertexBufferData()
	{
		m_Owned = 0;
		m_numVertices = 0;
		m_TexCount = 1;
		m_Format = 0xb;
		m_PositionOffset = 0;
		m_NormalOffset = 0xc;
		m_TexCoordOffset = 0x18;
		m_Stride = 0x20;
		m_pData = 0;
	}
};

// The PC vertex buffer, 0x50 bytes: implements cVertexBuffer (PS2 analogue cPS2VertexBuffer). Optimise is pure
// in the original vtable. UNSURE-NAME
// VTABLE: LEGORACERS2 0x535488
class cD3DVertexBuffer : public cVertexBuffer, public sVertexBufferData {
public:
	cD3DVertexBuffer(); // 0x4abde0
	~cD3DVertexBuffer(); // inline in D3D Renderer Setup.cpp

	virtual void Delete();                                                 // 0x00 0x4e9540
	virtual int Open(int p_first, int p_count, int p_mode, int p_discard); // 0x04 0x4e9770
	virtual void Close(int p_written);                                     // 0x08 0x4e9810
	virtual void AddVertices(cSourceVertexBuffer& p_source, int p_first);        // 0x10 0x4e9960
	virtual void AddVertices(cVertexBuffer& p_other, int p_first);         // 0x0c 0x4e9b20
	virtual void Copy(cSourceVertexBuffer& p_source);                            // 0x14 0x4e9d00
	virtual void SetModifiable(int p_modifiable);                          // 0x18 0x4e9df0
	virtual void SetDirectAccess(int p_direct);                            // 0x1c 0x4e9d80
	virtual void Optimise() {} // 0x20 PORT: was = 0 (arrays of this class exist)
	virtual void* GetHardwareBuffer();                                     // 0x24 0x4ab590: the Direct3D buffer
	virtual int GetFlags();                                                // 0x28 0x4ab5a0
	virtual int GetVertexSize();                                           // 0x2c 0x4ab850
	virtual int GetNumVertices();                                          // 0x30 0x4ab5b0
	virtual int GetNumTextureCoords();                                     // 0x34 0x4ab5c0
	virtual char* GetVertexOffset(int p_index);                            // 0x38 0x4ab5d0
	virtual int GetVectorOffset();                                         // 0x3c 0x4ab5e0
	virtual int GetNormalOffset();                                         // 0x40 0x4ab5f0
	// FUNCTION: LEGORACERS2 0x49a6a0 FOLDED
	virtual int GetColourOffset() { return m_DiffuseOffset; }              // 0x44 (body folded with cLegoRacer2Application::DrawOverdrawMap)
	virtual int GetTextureCoordsOffset();                                  // 0x48 0x4ab600
	virtual void SetVertex(int p_index);                                   // 0x4c 0x4ab610
	virtual void SetNextVertex();                                          // 0x50 0x4ab630
	virtual Vector* GetVector();                                           // 0x58 0x4ab640
	virtual Vector* GetVector(int p_index);                                // 0x54 0x4ab650
	virtual Vector* GetNormal();                                           // 0x60 0x4ab670
	virtual Vector* GetNormal(int p_index);                                // 0x5c 0x4ab680
	virtual cBGRA* GetColour();                                            // 0x68 0x4ab6a0
	virtual cBGRA* GetColour(int p_index);                                 // 0x64 0x4ab6b0
	virtual cTextureUV* GetTextureCoord(int p_set);                        // 0x70 0x4ab6d0
	virtual cTextureUV* GetTextureCoord(int p_index, int p_set);           // 0x6c 0x4ab6f0
	virtual void SetVector(const Vector& p_pos);                           // 0x78 0x4ab710
	virtual void SetVector(int p_index, const Vector& p_pos);              // 0x74 0x4ab730
	virtual void SetNormal(const Vector& p_normal);                        // 0x80 0x4ab760
	virtual void SetNormal(int p_index, const Vector& p_normal);           // 0x7c 0x4ab780
	virtual void SetColour(const cBGRA& p_colour);                         // 0x88 0x4ab7b0
	virtual void SetColour(int p_index, const cBGRA& p_colour);            // 0x84 0x4ab7d0
	virtual void SetTextureCoord(int p_set, const cTextureUV& p_uv);            // 0x90 0x4ab7f0
	virtual void SetTextureCoord(int p_index, int p_set, const cTextureUV& p_uv); // 0x8c 0x4ab820

	int Create(int p_flags, int p_count, int p_texCount, int p_dynamic);
	int CreateInBuffer(sD3DVertexBuffer* p_entry, int p_flags, int p_count, int p_texCount, int p_dynamic);
	void GetStreamInfo(sSurfaceInfo* p_out); // inline in D3D Rendering.cpp: what the display needs to bind the stream

	// 0x04: cVertexBuffer::m_modifiable; 0x08-0x2f: sVertexBufferData (m_cursor = current vertex)
	sD3DVertexBuffer* m_pEntry;          // 0x30
	char* m_pSavedData;                  // 0x34
	int m_SavedStride;                  // 0x38
	int m_UploadCount;                  // 0x3c: written closes uploaded to the device. UNSURE-NAME (never read)
	int m_First;                        // 0x40
	int m_Count;                        // 0x44
	int m_EntryFirst;                   // 0x48
	union {
		sVertexBufferObjectFlags m_Flags; // 0x4c
		unsigned int m_FlagsRaw;
	};
};

// cDisplay (D3D Renderer Setup.h) owns the arrays of these buffers and allocation blocks and hands them out.


#endif // D3DBUFFER_H
