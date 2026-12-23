// PLUS: lists an InstallShield archive and unpacks it with platform/Cabinet.cpp, for tools/setup_test.py:
//   lr2cabinet FOLDER [OUT]    FOLDER has data1.hdr, data1.cab ...; with OUT every file is written there, by its number
// A line for each: number, size, "ok" (length and checksum are right) or "BAD", folder, name.
#include "platform/Cabinet.h"

#include <SDL3/SDL.h>
#include <stdio.h>

static const char* s_folder;

static SDL_IOStream* Volume(int p_volume)
{
	char path[1024];
	SDL_snprintf(path, sizeof(path), "%s/data%d.%s", s_folder, SDL_max(p_volume, 1), p_volume ? "cab" : "hdr");
	return SDL_IOFromFile(path, "rb");
}

static long long Size(void*, int p_volume)
{
	SDL_IOStream* stream = Volume(p_volume);
	long long size = stream ? SDL_GetIOSize(stream) : -1;
	SDL_CloseIO(stream);
	return size;
}

static int Read(void*, int p_volume, long long p_at, void* p_out, unsigned int p_size)
{
	SDL_IOStream* stream = Volume(p_volume);
	int ok = stream && SDL_SeekIO(stream, p_at, SDL_IO_SEEK_SET) == p_at && SDL_ReadIO(stream, p_out, p_size) == p_size;
	SDL_CloseIO(stream);
	return ok;
}

int main(int p_argc, char** p_argv)
{
	Cabinet::sSource source = {0, Size, Read};
	Cabinet::sCabinet* cabinet;
	if (p_argc < 2) {
		return 2;
	}
	s_folder = p_argv[1];
	int result = Cabinet::Open(&source, &cabinet);
	if (result != Cabinet::eOpen_Ok) {
		printf("%s\n", result == Cabinet::eOpen_Version ? "unknown version" : "not an archive");
		return 1;
	}
	printf("version %d\n", Cabinet::Version(cabinet));
	int bad = 0;
	for (int i = 0; i < Cabinet::Count(cabinet); i++) {
		Cabinet::sFile file;
		if (!Cabinet::Get(cabinet, i, &file)) {
			continue;
		}
		SDL_IOStream* out = 0;
		if (p_argc > 2) {
			char path[1024];
			SDL_snprintf(path, sizeof(path), "%s/%d", p_argv[2], i);
			out = SDL_IOFromFile(path, "wb");
		}
		Cabinet::sUnpack* unpack = Cabinet::Complete(cabinet, i) ? Cabinet::Begin(cabinet, i) : 0;
		const unsigned char* data;
		unsigned int size;
		int more = -1;
		while (unpack && (more = Cabinet::Next(unpack, &data, &size)) > 0) {
			if (out) {
				SDL_WriteIO(out, data, size);
			}
		}
		Cabinet::End(unpack);
		if (out) {
			SDL_CloseIO(out);
		}
		bad += more != 0;
		printf("%d\t%lld\t%s\t%s\t%s\n", i, file.m_Size, more ? "BAD" : "ok", file.m_Folder, file.m_Name);
	}
	Cabinet::Close(cabinet);
	return bad != 0;
}
