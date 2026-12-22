#ifndef MATERIALDESC_H
#define MATERIALDESC_H

#include "Engine/Render/Renderer.h"

#include <stddef.h>
#include <string.h>

// PORT: an object description in a world file is the 32-bit struct: the callback slot of its cMaterialProps is 4 bytes
// (and holds nothing usable). These convert it to and from a 64-bit build's struct, whose one difference is that
// member. p_material: the member's offset in the file, p_size: the record's size, p_tail: the native offset of the
// member after it.
#if __SIZEOF_POINTER__ == 8
enum { eMaterialFileSize = 0x58, eMaterialValueSize = 0x54 };

inline void WidenMaterialDesc(char* p_native, const char* p_file, size_t p_material, size_t p_nativeMaterial, size_t p_tail, size_t p_size)
{
	memcpy(p_native, p_file, p_material);
	memcpy(p_native + p_nativeMaterial, p_file + p_material, eMaterialValueSize);
	((cMaterialProps*) (p_native + p_nativeMaterial))->m_pCallback = 0;
	memcpy(p_native + p_tail, p_file + p_material + eMaterialFileSize, p_size - p_material - eMaterialFileSize);
}

inline void NarrowMaterialDesc(char* p_file, const char* p_native, size_t p_material, size_t p_nativeMaterial, size_t p_tail, size_t p_size)
{
	memcpy(p_file, p_native, p_material);
	memcpy(p_file + p_material, p_native + p_nativeMaterial, eMaterialValueSize);
	memset(p_file + p_material + eMaterialValueSize, 0, eMaterialFileSize - eMaterialValueSize);
	memcpy(p_file + p_material + eMaterialFileSize, p_native + p_tail, p_size - p_material - eMaterialFileSize);
}
#endif

#endif // MATERIALDESC_H
