#ifndef MOVIERENDERER_H
#define MOVIERENDERER_H

// PORT: in place of the original's DirectShow renderer (its unit 0x4994e0 - 0x49a370): plays a movie file and returns
// when it ends; with p_skippable (or the cheat command-line switch) Escape ends it early. Returns 1.
// The original's address is 0x499500; the test harness replaces this function for fast start.
int PlayMovieFile(const char* p_file, int p_skippable); // UNSURE-NAME

#endif // MOVIERENDERER_H
