#ifndef PLATFORM_MOVIE_H
#define PLATFORM_MOVIE_H

// Movies: the decoder's side. The game's movies are MPEG-1 program streams (MPEG-1 video, MP2 sound); Movie.cpp decodes
// them with pl_mpeg and plays their sound through the mixer (Sound.h). The pictures are the caller's to draw
// (Game Code/Movies/Movie Renderer.cpp), and so is the clock: it says how many seconds have passed since MoviePlay.
// No SDL and no Windows types here.

namespace Platform
{

struct sMovie;

sMovie* MovieOpen(const char* p_path); // the whole file is read; 0 if it cannot be read or is not such a movie
void MovieClose(sMovie* p_movie);      // stops the sound; null does nothing
void MovieSize(const sMovie* p_movie, int* p_width, int* p_height);
void MoviePlay(sMovie* p_movie); // starts the sound: time 0

// p_seconds (never less than the last time) after MoviePlay: 1 a new picture is due, 0 the last one stays, -1 the movie
// is over. Pictures that are already too late are skipped.
int MovieUpdate(sMovie* p_movie, double p_seconds);
// The picture of the last MovieUpdate that returned 1: 4 bytes a pixel, blue green red (the fourth is left alone),
// top row first, rows p_pitch bytes apart.
void MoviePicture(const sMovie* p_movie, unsigned char* p_out, int p_pitch);

} // namespace Platform

#endif // PLATFORM_MOVIE_H
