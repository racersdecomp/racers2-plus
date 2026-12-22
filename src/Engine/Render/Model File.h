#ifndef MODELFILE_H
#define MODELFILE_H

// PORT: the structs of a model file that hold pointers, as they are in the file (32-bit slots on every system), and
// readers that fill the game's structs from them. The original reads the game's structs as raw bytes.

#include "Engine/Render/Models.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Direct3D/D3D Buffers.h" // cSourceVertexBuffer
#include "Engine/Core/File Support.h"
#include <string.h>

// A detail level of the GEO1 chunk (sModelGroup).
struct sModelGroupFile {
	int m_Type;
	float m_MaxEdgeLength;
	int m_NumRenderGroups;
	unsigned int m_HasPositions; // nonzero: the positions follow
	unsigned int m_RenderGroups; // unused
};

// cRenderGroup.
struct sRenderGroupFile {
	unsigned short m_NumFaces;
	unsigned short m_NumVertices;
	short m_Material;
	short m_Effects;
	unsigned int m_Unused[3]; // bump data, vertex buffer, primitive buffer
	int m_TextureBlends[10];  // cTextureBlends, which has no pointers
};

// cSourceVertexBuffer.
struct sSourceVertexBufferFile {
	int m_PositionOffset;
	int m_NormalOffset;
	int m_DiffuseOffset;
	int m_TexCoordOffset;
	int m_Stride;
	int m_TexCount;
	unsigned short m_Format;
	unsigned short m_numVertices;
	unsigned short m_Owned;
	unsigned short m_unk0x1e;
	unsigned int m_Unused[2]; // data, cursor
};

// cMaterialProps (MDL2 and later).
struct sMaterialPropsFile {
	float m_Colours[16]; // diffuse, ambient, specular, emissive
	float m_Power;
	float m_Transparency;
	int m_TransparencyType;
	char m_AnimName[8];
	unsigned int m_Unused; // callback
};

typedef char sModelGroupFileSize[sizeof(sModelGroupFile) == 0x14 ? 1 : -1];
typedef char sRenderGroupFileSize[sizeof(sRenderGroupFile) == 0x3c ? 1 : -1];
typedef char sSourceVertexBufferFileSize[sizeof(sSourceVertexBufferFile) == 0x28 ? 1 : -1];
typedef char sMaterialPropsFileSize[sizeof(sMaterialPropsFile) == 0x58 ? 1 : -1];
typedef char cTextureBlendsFileSize[sizeof(cTextureBlends) == sizeof(((sRenderGroupFile*) 0)->m_TextureBlends) ? 1 : -1];

// pPositions comes out nonzero (not a usable pointer) if the positions follow.
inline void ReadModelGroup(cFile* p_file, sModelGroup& p_group)
{
	sModelGroupFile data = {}; // PORT: zeros after a short read, not stack junk
	p_file->Read(&data, sizeof(data), 1);
	p_group.Type = (eGeometryDetail) data.m_Type;
	p_group.MaxEdgeLength = data.m_MaxEdgeLength;
	p_group.NumRenderGroups = data.m_NumRenderGroups;
	p_group.pPositions = data.m_HasPositions ? (Vector*) 1 : 0;
	p_group.pRenderGroups = 0;
}

inline void ReadRenderGroup(cFile* p_file, cRenderGroup& p_group)
{
	sRenderGroupFile data = {}; // PORT: zeros after a short read, not stack junk
	p_file->Read(&data, sizeof(data), 1);
	p_group.NumFaces = data.m_NumFaces;
	p_group.NumVertices = data.m_NumVertices;
	p_group.Material = data.m_Material;
	p_group.Effects.m_Word = data.m_Effects;
	p_group.pBumpData = 0;
	p_group.pVertexBuffer = 0;
	p_group.pPrimitiveBuffer = 0;
	memcpy(&p_group.TextureBlends, data.m_TextureBlends, sizeof(p_group.TextureBlends));
}

inline void ReadSourceVertexBuffer(cFile* p_file, cSourceVertexBuffer& p_buffer)
{
	sSourceVertexBufferFile data = {}; // PORT: zeros after a short read, not stack junk
	p_file->Read(&data, sizeof(data), 1);
	p_buffer.m_PositionOffset = data.m_PositionOffset;
	p_buffer.m_NormalOffset = data.m_NormalOffset;
	p_buffer.m_DiffuseOffset = data.m_DiffuseOffset;
	p_buffer.m_TexCoordOffset = data.m_TexCoordOffset;
	p_buffer.m_Stride = data.m_Stride;
	p_buffer.m_TexCount = data.m_TexCount;
	p_buffer.m_Format = data.m_Format;
	p_buffer.m_numVertices = data.m_numVertices;
	p_buffer.m_Owned = data.m_Owned;
	p_buffer.m_unk0x1e = data.m_unk0x1e;
	p_buffer.m_pData = 0;
	p_buffer.m_pCursor = 0;
}

inline void ReadMaterialProps(cFile* p_file, cMaterialProps& p_material)
{
	sMaterialPropsFile data = {}; // PORT: zeros after a short read, not stack junk
	p_file->Read(&data, sizeof(data), 1);
	memcpy(&p_material.m_Diffuse, data.m_Colours, sizeof(data.m_Colours));
	p_material.m_Power = data.m_Power;
	p_material.m_Transparency = data.m_Transparency;
	p_material.m_TransparencyType = (eTransparencyType) data.m_TransparencyType;
	memcpy(p_material.m_AnimName, data.m_AnimName, sizeof(data.m_AnimName));
	p_material.m_pCallback = 0;
}

#endif // MODELFILE_H
