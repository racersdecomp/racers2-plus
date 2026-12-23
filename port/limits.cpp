// How full the tables of fixed size get: see src/Engine/Render/Limits.h.

#include "Engine/Render/Limits.h"

#include <stdio.h>
#include <stdlib.h>

namespace Limits
{
namespace
{
const char* const c_names[eTable_Count] = {"objects", "sorted", "grouped", "shadows", "shadowgrounds", "vertexbuffers", "indexbuffers", "vertexpools",
	"textures", "materials", "animatedmaterials", "animatedtextures", "particleclients"};
int s_most[eTable_Count];
int s_refused[eTable_Count];

FILE* Log()
{
	static const char* s_name = getenv("LR2_LIMITS_LOG");
	static FILE* s_file = s_name ? fopen(s_name, "w") : 0;
	return s_file;
}
} // namespace

void Used(eTable p_table, int p_used, int p_of)
{
	if (p_used > s_most[p_table] && Log()) {
		s_most[p_table] = p_used;
		fprintf(Log(), "%s %d of %d\n", c_names[p_table], p_used, p_of);
		fflush(Log());
	}
}

void Refused(eTable p_table)
{
	if (!s_refused[p_table]++ && Log()) {
		fprintf(Log(), "%s REFUSED\n", c_names[p_table]);
		fflush(Log());
	}
}

int Room(eTable p_table, int p_used, int p_of)
{
	if (p_used >= p_of) {
		Refused(p_table);
		return 0;
	}
	Used(p_table, p_used + 1, p_of);
	return 1;
}

int HeapFill()
{
	static const char* s_text = getenv("LR2_HEAP_FILL");
	static int s_fill = s_text ? atoi(s_text) & 0xff : -1;
	return s_fill;
}
} // namespace Limits
