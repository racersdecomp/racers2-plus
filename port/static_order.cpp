// PORT: the static constructors run in the original's order, the units' link order (tools/link_order.txt).
// MinGW's __main walks .ctors from the end to the start, so this turns the list around before it does. The order decides
// where objects of equal type stand in the object list (Game Manager before Global Overlay Manager), which decides which
// objects are updated twice in the step that loads a level (cObjectList::UpdateAllObjects keeps the old count).
#include <windows.h>

typedef void (*tCtor)();

extern "C" tCtor __CTOR_LIST__[]; // [0] is -1, the constructors, 0

// The last .ctors entry of the units: this file is the last object of the executable (port/CMakeLists.txt). What comes
// after it (libraries, then the constructors with a priority, which must run first) stays where it is.
static volatile int s_ctorsRan; // (an empty constructor would be optimised out of the list)

__attribute__((constructor, used)) static void CtorsEnd()
{
	s_ctorsRan = 1;
}

static void ReverseCtors()
{
	int end = 1;
	while (__CTOR_LIST__[end] && __CTOR_LIST__[end] != CtorsEnd) {
		end++;
	}

	DWORD protect;
	if (!__CTOR_LIST__[end] || !VirtualProtect(__CTOR_LIST__, (end + 1) * sizeof(tCtor), PAGE_READWRITE, &protect)) {
		ExitProcess(3);
	}

	for (int i = 1, j = end - 1; i < j; i++, j--) {
		tCtor t = __CTOR_LIST__[i];
		__CTOR_LIST__[i] = __CTOR_LIST__[j];
		__CTOR_LIST__[j] = t;
	}

	VirtualProtect(__CTOR_LIST__, (end + 1) * sizeof(tCtor), protect, &protect);
}

// The C initialisers run before __main.
__attribute__((section(".CRT$XCU"), used)) static const tCtor s_reverseCtors = ReverseCtors;
