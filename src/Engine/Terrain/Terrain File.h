#ifndef TERRAINFILE_H
#define TERRAINFILE_H

// PORT: the tile table of TerrData.tdf as it is in the file (32-bit slots on every system) and its reader. The original
// reads sTerrainTile as raw bytes. In the file a mip level's data and edge pointers are byte offsets into that level's
// block, and the texture order is byte offsets into the tile table. WriteTerrainData writes the same layout from here
// (the original writes its structs raw, with the pointers turned into offsets for the time of the write).

#include "Engine/Terrain/Terrain Generic.h"
#include "Engine/Core/File Support.h"
#include <stddef.h>
#include <string.h>

struct sMapGridFile {
	unsigned int m_Data;
	short m_Width;
	short m_Height;
	unsigned int m_Edges;
	char m_Rest[0x14]; // m_minXEdge to m_Flags: no pointers
};

struct sTerrainTileFile {
	float m_Centre[3];
	short m_OriginX;
	short m_OriginY;
	char m_Corner[0x80]; // sTerrainCorner[8]
	sMapGridFile m_Mip[4];
	char m_MipPadding[8];
	int m_LayerWord;
	signed char m_Lod;
	char m_LodPadding;
	unsigned char m_Flags;
	unsigned char m_LayerCount;
};

typedef char sTerrainTileFileSize[sizeof(sTerrainTileFile) == 0x120 ? 1 : -1];
typedef char sTerrainCornerFileSize[sizeof(((sTerrainTile*) 0)->m_Corner) == 0x80 ? 1 : -1];
typedef char sMapGridRestSize[offsetof(sMapGrid, m_Flags) + sizeof(sTerrainEdgeFlags) - offsetof(sMapGrid, m_minXEdge) == 0x14 ? 1 : -1];

// p_levels and p_edges: the blocks each of the first p_numLevels mip levels' offsets are relative to (0: none). The
// pointers of the other levels come out as the file has them; nothing may use them.
inline void ReadTerrainTiles(cFile* p_file, sTerrainTile* p_tiles, int p_count, char* const* p_levels, char* const* p_edges, int p_numLevels)
{
	for (int t = 0; t < p_count; t++) {
		sTerrainTileFile data = {}; // PORT: zeros after a short read, not stack junk
		p_file->Read(&data, sizeof(data), 1);
		sTerrainTile& tile = p_tiles[t];
		memcpy(&tile.m_Centre, data.m_Centre, sizeof(data.m_Centre));
		tile.m_OriginX = data.m_OriginX;
		tile.m_OriginY = data.m_OriginY;
		memcpy(tile.m_Corner, data.m_Corner, sizeof(data.m_Corner));
		for (int i = 0; i < 4; i++) {
			const sMapGridFile& from = data.m_Mip[i];
			sMapGrid& mip = tile.m_Mip[i];
			size_t levelBase = i < p_numLevels ? (size_t) p_levels[i] : 0;
			size_t edgeBase = i < p_numLevels ? (size_t) p_edges[i] : 0;
			mip.m_pData = (sHMapPoint*) (levelBase + from.m_Data);
			mip.m_Width = from.m_Width;
			mip.m_Height = from.m_Height;
			mip.m_pEdges = (unsigned short*) (edgeBase + from.m_Edges);
			memcpy(&mip.m_minXEdge, from.m_Rest, sizeof(from.m_Rest));
		}
		memcpy(tile.m_MipPadding, data.m_MipPadding, sizeof(data.m_MipPadding));
		tile.m_LayerWord = data.m_LayerWord;
		tile.m_Lod = data.m_Lod;
		tile.m_LodPadding = data.m_LodPadding;
		tile.m_Flags = data.m_Flags;
		tile.m_LayerCount = data.m_LayerCount;
	}
}

inline void ReadTerrainOrder(cFile* p_file, sTerrainTile** p_order, sTerrainTile* p_tiles, int p_count)
{
	for (int i = 0; i < p_count; i++) {
		unsigned int offset = 0;
		p_file->Read(&offset, 4, 1);
		unsigned int tile = offset / sizeof(sTerrainTileFile);
		p_order[i] = p_tiles + (tile < (unsigned int) p_count ? tile : 0); // PORT: a damaged file points outside
	}
}

// The other way, for WriteTerrainData: levels and edges as above.
inline void PackTerrainTile(const sTerrainTile& p_tile, sTerrainTileFile& p_data, char* const* p_levels, char* const* p_edges, int p_numLevels)
{
	memcpy(p_data.m_Centre, &p_tile.m_Centre, sizeof(p_data.m_Centre));
	p_data.m_OriginX = p_tile.m_OriginX;
	p_data.m_OriginY = p_tile.m_OriginY;
	memcpy(p_data.m_Corner, p_tile.m_Corner, sizeof(p_data.m_Corner));
	for (int i = 0; i < 4; i++) {
		sMapGridFile& to = p_data.m_Mip[i];
		const sMapGrid& mip = p_tile.m_Mip[i];
		size_t levelBase = i < p_numLevels ? (size_t) p_levels[i] : 0;
		size_t edgeBase = i < p_numLevels ? (size_t) p_edges[i] : 0;
		to.m_Data = (unsigned int) ((size_t) mip.m_pData - levelBase);
		to.m_Width = mip.m_Width;
		to.m_Height = mip.m_Height;
		to.m_Edges = (unsigned int) ((size_t) mip.m_pEdges - edgeBase);
		memcpy(to.m_Rest, &mip.m_minXEdge, sizeof(to.m_Rest));
	}
	memcpy(p_data.m_MipPadding, p_tile.m_MipPadding, sizeof(p_data.m_MipPadding));
	p_data.m_LayerWord = p_tile.m_LayerWord;
	p_data.m_Lod = p_tile.m_Lod;
	p_data.m_LodPadding = p_tile.m_LodPadding;
	p_data.m_Flags = p_tile.m_Flags;
	p_data.m_LayerCount = p_tile.m_LayerCount;
}

inline void WriteTerrainTiles(cFile* p_file, const sTerrainTile* p_tiles, int p_count, char* const* p_levels, char* const* p_edges, int p_numLevels)
{
	for (int t = 0; t < p_count; t++) {
		sTerrainTileFile data;
		PackTerrainTile(p_tiles[t], data, p_levels, p_edges, p_numLevels);
		p_file->Write(&data, sizeof(data));
	}
}

inline void WriteTerrainOrder(cFile* p_file, sTerrainTile* const* p_order, const sTerrainTile* p_tiles, int p_count)
{
	for (int i = 0; i < p_count; i++) {
		unsigned int offset = (unsigned int) ((p_order[i] - p_tiles) * sizeof(sTerrainTileFile));
		p_file->Write(&offset, 4);
	}
}

#endif // TERRAINFILE_H
