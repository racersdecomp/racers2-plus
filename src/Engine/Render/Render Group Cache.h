#ifndef RENDERGROUPCACHE_H
#define RENDERGROUPCACHE_H
#include <string.h>

// Render group caches (named after the allocation tags "Render group cache order table" /
// "Render group cache lookup table"): fixed-size pools of 16-byte entries that collect draw
// requests and hand them to the renderer (gpRenderer, 0x4bda20) when flushed. The unit starts
// at 0x4bd5d0 and runs past 0x4bd900 (cShadowRenderCache::VTable0x04 at 0x4bd900 and the renderer
// method 0x4bda20 are in it); this file holds the whole unit (0x4bd5d0 - 0x4becc0): the caches, the renderer's
// per-entry draw (0x4bda20) and the renderer's init / shutdown / shadow quad methods.

// PS2 eRenderType (cRenderLink::Type).
enum eRenderType {
	tRenderTypeUnknown = -1,
	tRenderGroup = 0,
	tRenderObject = 1,
	tParticle = 2,
	tPolygon = 3,
	tEffectRenderer = 4,
	tGenericObject = 5
};

// SIZE 0x10
struct cRenderLink {
	eRenderType m_Type;        // 0x00 render type (PS2 cRenderLink::Type)
	cRenderLink* m_pNext; // 0x04
	void* m_pData;              // 0x08 PS2 pRenderData
	void* m_pTransform;         // 0x0c PS2 pTransformData
};

// Zero p_size bytes at p_dst: dwords with rep stosd, then the tail bytes (PS2 fmemclear, inline; hand-written).
inline void fmemclear(void* p_dst, int p_size)
{
	memset(p_dst, 0, p_size); // PORT: was rep stos
}

// Base class; each derived class has its own vtable {add, flush} (0x5358c4, 0x5358cc, 0x5358d4,
// emitted by an earlier unit).
// SIZE 0x28
// VTABLE: LEGORACERS2 0x5358dc
class cRenderCache {
public:
	// Inline: called for the first two caches of the display and expanded for the third (nested inline share).
	// Init list: the original stores the members before the vptr (K1); its vtable 0x5358dc is two _purecall slots.
	// FUNCTION: LEGORACERS2 0x4abdb0
	cRenderCache() : m_ppLookup(0), m_ppOrder(0), m_pEntries(0), m_Capacity(0), m_TableSize(0) {}

	virtual void Add(eRenderType p_type, void* p_transform, void* p_data, int p_key) = 0; // add
	virtual void Render() = 0;                                         // flush

	void Initialise(int p_tableSize, int p_capacity, int p_shift, int p_selfFlushing);
	void Shutdown();
	void Clear();

	cRenderLink** m_ppLookup;  // 0x04 "lookup table", m_tableSize + 1 entries
	cRenderLink** m_ppOrder;   // 0x08 "order table", m_tableSize + 1 entries
	cRenderLink* m_pEntries;  // 0x0c m_capacity entries
	int m_SelfFlushing;            // 0x10 PS2 cRenderCache::SelfFlushing
	int m_Shift;                   // 0x14
	int m_Capacity;                // 0x18
	int m_TableSize;               // 0x1c
	int m_Count;                   // 0x20 entries used
	int m_OrderCount;              // 0x24 order table entries used
};

// Hashes the key (key >> m_shift) into the lookup table; flushes buckets from the last down.
// VTABLE: LEGORACERS2 0x5358d4
class cSortedRenderCache : public cRenderCache {
public:
	void Add(eRenderType p_type, void* p_transform, void* p_data, int p_key); // 0x4bd770
	void Render();                                           // 0x4bd870
};

// Groups by key in first-use order (the order table holds the list heads, the lookup table
// points at them).
// VTABLE: LEGORACERS2 0x5358cc
class cGroupedRenderCache : public cRenderCache {
public:
	void Add(eRenderType p_type, void* p_transform, void* p_data, int p_key); // 0x4bd7c0
	void Render();                                           // 0x4bd8c0
};

// A single list (m_order[0]); the key is ignored.
// VTABLE: LEGORACERS2 0x5358c4
class cShadowRenderCache : public cRenderCache {
public:
	void Add(eRenderType p_type, void* p_transform, void* p_data, int p_key); // 0x4bd830
	void Render();                                           // 0x4bd900, not decompiled yet
};

// cTerrainList (the renderer's pShadowTerrains) is declared in Terrain List.h.

// MakeSphere (0x4be8d0) is a member of cRenderer (Models.h).

#endif // RENDERGROUPCACHE_H
