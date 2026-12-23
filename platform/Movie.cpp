// Movie.h with pl_mpeg. Two decoders run over one copy of the file, one for the pictures (the caller's thread) and one for
// the sound (the mixer's thread), so neither waits for or buffers for the other.
#include "platform/Movie.h"

#include "platform/Platform.h"
#include "platform/Sound.h"
#include <stdio.h> // pl_mpeg.h names FILE in declarations even without stdio
#include "third_party/pl_mpeg/pl_mpeg.h"

#include <SDL3/SDL.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

// A page may give a movie's file as an empty one and bring the contents only now, when it is wanted (WEB.md "Movies on demand").
EM_ASYNC_JS(void, BringMovie, (const char* p_path), {
	if (Module["bringMovie"]) {
		await Module["bringMovie"](UTF8ToString(p_path));
	}
});
#endif

namespace Platform
{

struct sMovie {
	unsigned char* m_Bytes;
	plm_t* m_Video;
	plm_t* m_Audio;
	plm_frame_t* m_Next;  // decoded, not due yet
	plm_frame_t* m_Shown; // due last
	double m_Period;      // seconds a picture
	double m_End;         // when the last picture shown has had its time
	int m_VideoDone;
	SDL_AtomicInt m_AudioDone;
	const float* m_Samples; // the decoded block the mixer is taking from
	int m_Count, m_At;
};

static int ReadAudio(void* p_movie, float* p_out, int p_frames)
{
	sMovie* movie = (sMovie*) p_movie;
	int done = 0;
	while (done < p_frames) {
		if (movie->m_At == movie->m_Count) {
			plm_samples_t* samples = plm_decode_audio(movie->m_Audio);
			if (!samples) {
				SDL_SetAtomicInt(&movie->m_AudioDone, 1);
				break;
			}
			movie->m_Samples = samples->interleaved;
			movie->m_Count = (int) samples->count;
			movie->m_At = 0;
		}
		int frames = SDL_min(p_frames - done, movie->m_Count - movie->m_At);
		memcpy(p_out + done * 2, movie->m_Samples + movie->m_At * 2, frames * 2 * sizeof(float));
		movie->m_At += frames;
		done += frames;
	}
	return done;
}

sMovie* MovieOpen(const char* p_path)
{
#ifdef __EMSCRIPTEN__
	char path[1024];
	ResolvePath(p_path, path, sizeof(path));
	BringMovie(path);
#endif
	sFile* file = FileOpen(p_path, eOpen_Read);
	if (!file) {
		return NULL;
	}
	long long size = FileSize(file);
	unsigned char* bytes = size > 0 && size < 0x10000000 ? (unsigned char*) SDL_malloc((size_t) size) : NULL;
	int read = bytes ? FileRead(file, bytes, (unsigned int) size) : -1;
	FileClose(file);
	if (read != size) {
		SDL_free(bytes);
		return NULL;
	}

	sMovie* movie = (sMovie*) SDL_calloc(1, sizeof(sMovie));
	if (!movie) {
		SDL_free(bytes);
		return NULL;
	}
	movie->m_Bytes = bytes;
	movie->m_Video = plm_create_with_memory(bytes, (size_t) size, 0);
	movie->m_Audio = plm_create_with_memory(bytes, (size_t) size, 0);
	plm_set_audio_enabled(movie->m_Video, 0);
	plm_set_video_enabled(movie->m_Audio, 0);
	if (!plm_has_headers(movie->m_Video) || plm_get_width(movie->m_Video) <= 0 || plm_get_framerate(movie->m_Video) <= 0) {
		MovieClose(movie);
		return NULL;
	}
	movie->m_Period = 1 / plm_get_framerate(movie->m_Video);
	return movie;
}

void MovieClose(sMovie* p_movie)
{
	if (!p_movie) {
		return;
	}
	StreamStop(p_movie); // the mixer is out of ReadAudio when this returns
	plm_destroy(p_movie->m_Video);
	plm_destroy(p_movie->m_Audio);
	SDL_free(p_movie->m_Bytes);
	SDL_free(p_movie);
}

void MovieSize(const sMovie* p_movie, int* p_width, int* p_height)
{
	*p_width = plm_get_width(p_movie->m_Video);
	*p_height = plm_get_height(p_movie->m_Video);
}

void MoviePlay(sMovie* p_movie)
{
	int rate = plm_get_samplerate(p_movie->m_Audio);
	if (rate <= 0 || !StreamStart(rate, ReadAudio, p_movie)) {
		SDL_SetAtomicInt(&p_movie->m_AudioDone, 1);
	}
}

int MovieUpdate(sMovie* p_movie, double p_seconds)
{
	int fresh = 0;
	for (;;) {
		if (!p_movie->m_Next && !p_movie->m_VideoDone) {
			p_movie->m_Next = plm_decode_video(p_movie->m_Video);
			p_movie->m_VideoDone = !p_movie->m_Next;
		}
		if (!p_movie->m_Next || p_movie->m_Next->time > p_seconds) {
			break;
		}
		p_movie->m_Shown = p_movie->m_Next;
		p_movie->m_Next = NULL;
		p_movie->m_End = p_movie->m_Shown->time + p_movie->m_Period;
		fresh = 1;
		if (p_movie->m_End > p_seconds) {
			break; // still its time; else decoding is behind: take the next one
		}
	}

	if (fresh) {
		return 1;
	}
	// Over with the pictures and the sound; a second is all the sound gets to finish.
	int over = p_movie->m_VideoDone && p_seconds >= p_movie->m_End &&
			   (SDL_GetAtomicInt(&p_movie->m_AudioDone) || p_seconds >= p_movie->m_End + 1);
	return over ? -1 : 0;
}

void MoviePicture(const sMovie* p_movie, unsigned char* p_out, int p_pitch)
{
	if (p_movie->m_Shown) {
		plm_frame_to_bgra(p_movie->m_Shown, p_out, p_pitch);
	}
}

} // namespace Platform
