#ifndef PRIMITIVEBUFFER_H
#define PRIMITIVEBUFFER_H

class cFile;

// Primitive type of an index buffer (PS2 DWARF ePrimitiveType).
enum ePrimitiveType {
	tTriangleListPrimitive = 0,
	tTriangleStripPrimitive = 1,
	tTriangleFanPrimitive = 2,
	tLineListPrimitive = 3,
	tLineStripPrimitive = 4,
	tPointListPrimitive = 5,
	tPlatformSpecificPrimitive = 6
};

// The renderer's index buffer (PS2 DWARF: cPrimitiveBuffer, size 0x18 = vptr + five members; slot names and
// order from the PS2 vtable: Delete is the only slot with a body, the other six are pure). The renderer creates
// the platform buffer (cRenderer::CreatePrimitiveBuffer, PS2 CreatePrimitiveBuffer); the PC one is D3D Buffers.h
// cD3DPrimitiveBuffer (PS2 cPS2PrimitiveBuffer), whose destructor and Delete run this class's release of owned
// index memory (0x4ab560); its constructor 0x4abe30 clears m_managedIndices first.
// VTABLE: LEGORACERS2 0x53551c
class cPrimitiveBuffer {
public:
	cPrimitiveBuffer() : m_ManagedIndices(0) {}
	~cPrimitiveBuffer(); // inline in D3D Renderer Setup.cpp

	virtual void Delete();                                              // 0x00 0x4ab560: free owned indices
	virtual int Open(int p_first, int p_count, int p_mode) = 0;         // 0x04 lock, 1 = ok
	virtual void Close(int p_written, int p_unused) = 0;                // 0x08 unlock
	virtual void SetModifiable(int p_modifiable) = 0;                   // 0x0c
	virtual void SetDirectAccess(int p_direct) = 0;                     // 0x10
	virtual void Optimise() = 0;                                        // 0x14
	virtual void* GetHardwareBuffer() = 0;                              // 0x18 gfx::IndexBuffer* on PC

	// Triangle strip over a p_width x p_height grid of vertices (Renderer.cpp, PS2 Renderer.cpp).
	void SetRectangleStripIndices(int p_width, int p_height);
	// Reads p_count indices from the file at the write cursor (Renderer.cpp, PS2 Renderer.cpp).
	void AddIndicesFromFile(cFile& p_file, int p_count);
	// Appends p_count triangles read with a stride, offset by p_base (Visualization Objects Internal.cpp, PS2 Visualization Objects
	// Internal.cpp).
	void StackTriangles(unsigned short* p_indices, int p_count, int p_base, int p_stride, int p_flip);
	// Appends p_count indices at the write cursor (inline; the copying sibling of AddIndicesFromFile).
	// UNSURE-NAME: invented helper name.
	void AddIndices(const unsigned short* p_src, int p_count);
	// Points the buffer at caller memory (D3D Buffers.cpp's file-local copy; no PS2 symbol). UNSURE-NAME
	void SetIndexData(ePrimitiveType p_type, int p_count, unsigned short* p_data)
	{
		m_PrimitiveType = p_type;
		m_maxIndices = p_count;
		m_pCurrentIndices = p_data;
		m_pVertexIndices = p_data;
	}

	int m_maxIndices;                  // 0x04 PS2 MaxIndices
	int m_ManagedIndices;              // 0x08 PS2 ManagedIndices: 1 = m_vertexIndices is heap memory owned here
	ePrimitiveType m_PrimitiveType;    // 0x0c PS2 PrimitiveType
	unsigned short* m_pVertexIndices;   // 0x10 PS2 pVertexIndices: first index
	unsigned short* m_pCurrentIndices;  // 0x14 PS2 pCurrentIndices: end of the indices written / write cursor
	void SetSquareStripIndices(int p_count); // PS2, unreferenced (no PC code)
};

#endif // PRIMITIVEBUFFER_H
