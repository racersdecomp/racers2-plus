// PLUS: finds online.h's library beside the program, the first time somebody wants to play by room code. A program without it
// runs all the same.
#include "online.h"
#include "../netplay_transport.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

const Online::sApi* Online::Get()
{
	typedef const sApi* (*fGet)();
	static const sApi* s_api;
	static int s_tried;
	if (s_tried++) {
		return s_api;
	}
	char path[1024];
#ifdef _WIN32
	NetSystem::BesideProgram(path, sizeof(path), "lr2online.dll");
	HMODULE library = LoadLibraryA(path);
	fGet get = library ? (fGet) GetProcAddress(library, "lr2_online") : 0;
#else
	NetSystem::BesideProgram(path, sizeof(path), "liblr2online.so");
	void* library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	fGet get = library ? (fGet) dlsym(library, "lr2_online") : 0;
#endif
	s_api = get ? get() : 0;
	if (s_api && s_api->version != c_version) {
		s_api = 0;
	}
	return s_api;
}
