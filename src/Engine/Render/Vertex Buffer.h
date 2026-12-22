#ifndef VERTEXBUFFER_H
#define VERTEXBUFFER_H

#include "Engine/Render/Texture UV.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Vec2.h"

struct Vector;
class cBGRA;
// Vertex data in memory (PS2 cSourceVertexBuffer), read by cD3DVertexBuffer::AddVertices and Copy.
class cSourceVertexBuffer {
public:
	cSourceVertexBuffer() {}
	// Lays out the vertex and allocates owned data for p_count vertices (inline, D3D Buffers.h).
	cSourceVertexBuffer(unsigned short p_flags, short p_count, int p_texCount, int p_align);
	// Frees owned data (inline, D3D Buffers.h).
	~cSourceVertexBuffer();

	// FUNCTION: LEGORACERS2 0x4b5f10
	void Setup(unsigned int p_flags, int p_count, int p_texCount, int p_align) // lay out the vertex
	{
		m_Stride = 0;
		m_numVertices = p_count;
		m_TexCount = p_texCount;
		m_Format = p_flags;
		if (p_flags & 1) {
			m_PositionOffset = 0;
			m_Stride = 12;
		}

		unsigned int mask = ~(p_align - 1);
		m_Stride = (p_align - 1 + m_Stride) & mask;
		if (p_flags & 2) {
			m_NormalOffset = m_Stride;
			m_Stride = m_Stride + 12;
		}

		m_Stride = (p_align - 1 + m_Stride) & mask;
		if (p_align == 16) {
			if (p_flags & 0x14) {
				m_DiffuseOffset = m_Stride - 4;
			}
		}
		else {
			if (p_flags & 0x14) {
				m_DiffuseOffset = m_Stride;
				m_Stride = m_Stride + 4;
			}

			m_Stride = (p_align - 1 + m_Stride) & mask;
		}

		if ((p_flags & 8) && p_texCount > 0) {
			m_TexCoordOffset = m_Stride;
			m_Stride = m_Stride + p_texCount * 8;
		}

		m_Stride = (p_align - 1 + m_Stride) & mask;
	}

	char* GetTextureCoords() { return m_pCursor + m_TexCoordOffset; }
	char* GetTextureCoords(int p_index) { return m_pData + m_Stride * p_index + m_TexCoordOffset; }
	// Per-vertex accessors, named after the cPS2VertexBuffer interface. UNSURE-NAME
	Vector* GetVector() { return (Vector*) (m_pCursor + m_PositionOffset); }
	Vector* GetVector(int p_index) { return (Vector*) (m_pData + m_Stride * p_index + m_PositionOffset); }
	void SetNextVertex() { m_pCursor += m_Stride; }
	int GetNumTextureCoords() const { return m_TexCount; }
	void SetVector(int p_index, const Vector& p_v) { *(Vector*) (m_pData + m_Stride * p_index + m_PositionOffset) = p_v; }
	void SetNormal(int p_index, const Vector& p_v) { *(Vector*) (m_pData + m_Stride * p_index + m_NormalOffset) = p_v; }
	void SetTextureCoord(int p_index, const sPoint& p_uv) { *(sPoint*) (m_pData + m_Stride * p_index + m_TexCoordOffset) = p_uv; }

	int m_PositionOffset;       // 0x00
	int m_NormalOffset;         // 0x04
	int m_DiffuseOffset;        // 0x08
	int m_TexCoordOffset;       // 0x0c
	int m_Stride;               // 0x10
	int m_TexCount;             // 0x14
	unsigned short m_Format;    // 0x18 flags passed to the layout
	unsigned short m_numVertices; // 0x1a
	unsigned short m_Owned;     // 0x1c m_data was allocated by the buffer
	unsigned short m_Padding;   // 0x1e UNSURE-NAME
	char* m_pData;               // 0x20
	char* m_pCursor;             // 0x24
};


// The renderer's vertex buffer: an abstract interface (PS2 DWARF: cVertexBuffer, size 8 = vptr +
// Modifiable; all 37 slots pure, slot names and order from the PS2 vtable). The renderer creates the
// platform buffer (cRenderer::CreateVertexBuffer); the PC one is D3D Buffers.h cD3DVertexBuffer (PS2
// cPS2VertexBuffer). No vtable of this class survives in the PC exe: the platform constructor
// 0x4abde0 stores only its own vptr.
// Overloads are declared in the PS2 order; MSVC groups an overload set in reverse declaration order,
// which gives the PC slot order (AddVertices(cVertexBuffer&) at 0x0c before the source form at 0x10,
// GetVector(int) at 0x54 before GetVector() at 0x58, ...).
class cVertexBuffer {
public:
	virtual void Delete() = 0;                                                   // 0x00
	virtual int Open(int p_first, int p_count, int p_mode, int p_discard) = 0;   // 0x04 lock, 1 = ok
	virtual void Close(int p_written) = 0;                                       // 0x08 unlock
	virtual void AddVertices(cSourceVertexBuffer& p_source, int p_first) = 0;          // 0x10
	virtual void AddVertices(cVertexBuffer& p_other, int p_first) = 0;           // 0x0c
	virtual void Copy(cSourceVertexBuffer& p_source) = 0;                              // 0x14
	virtual void SetModifiable(int p_modifiable) = 0;                            // 0x18
	virtual void SetDirectAccess(int p_direct) = 0;                              // 0x1c
	virtual void Optimise() = 0;                                                 // 0x20
	virtual void* GetHardwareBuffer() = 0;                                       // 0x24 gfx::VertexBuffer* on PC
	virtual int GetFlags() = 0;                                                  // 0x28 vertex format bits
	virtual int GetVertexSize() = 0;                                             // 0x2c stride
	virtual int GetNumVertices() = 0;                                            // 0x30
	virtual int GetNumTextureCoords() = 0;                                       // 0x34
	virtual char* GetVertexOffset(int p_index) = 0;                              // 0x38 address of vertex p_index
	virtual int GetVectorOffset() = 0;                                           // 0x3c
	virtual int GetNormalOffset() = 0;                                           // 0x40
	virtual int GetColourOffset() = 0;                                           // 0x44
	virtual int GetTextureCoordsOffset() = 0;                                    // 0x48
	virtual void SetVertex(int p_index) = 0;                                     // 0x4c select the current vertex
	virtual void SetNextVertex() = 0;                                            // 0x50
	virtual Vector* GetVector() = 0;                                             // 0x58 current vertex
	virtual Vector* GetVector(int p_index) = 0;                                  // 0x54
	virtual Vector* GetNormal() = 0;                                             // 0x60
	virtual Vector* GetNormal(int p_index) = 0;                                  // 0x5c
	virtual cBGRA* GetColour() = 0;                                              // 0x68
	virtual cBGRA* GetColour(int p_index) = 0;                                   // 0x64
	virtual cTextureUV* GetTextureCoord(int p_set) = 0;                          // 0x70 (PS2 return type not recorded)
	virtual cTextureUV* GetTextureCoord(int p_index, int p_set) = 0;             // 0x6c
	virtual void SetVector(const Vector& p_pos) = 0;                             // 0x78
	virtual void SetVector(int p_index, const Vector& p_pos) = 0;                // 0x74
	virtual void SetNormal(const Vector& p_normal) = 0;                          // 0x80
	virtual void SetNormal(int p_index, const Vector& p_normal) = 0;             // 0x7c
	virtual void SetColour(const cBGRA& p_colour) = 0;                           // 0x88
	virtual void SetColour(int p_index, const cBGRA& p_colour) = 0;              // 0x84
	virtual void SetTextureCoord(int p_set, const cTextureUV& p_uv) = 0;              // 0x90 PS2 (int, const cTextureUV&)
	virtual void SetTextureCoord(int p_index, int p_set, const cTextureUV& p_uv) = 0; // 0x8c PS2 (int, int, const cTextureUV&)

	int Modifiable; // 0x04 PS2 Modifiable (SetModifiable)
};

#endif // VERTEXBUFFER_H
