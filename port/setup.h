#ifndef PORT_SETUP_H
#define PORT_SETUP_H

// PLUS: before the game starts: where its files are. At the first start, and with "/setup", the launcher comes first: the disc, an
// image of it or an installed folder; the settings; the room service; PLAY. By pad, keyboard or mouse (LINUX.md "The launcher").
namespace Setup
{
#ifdef __EMSCRIPTEN__ // the page asks (WEB.md)
enum { eRun_Here = -2, eRun_Failed = -1 };
inline int Run(const char*) { return eRun_Here; }
inline int Chosen() { return 0; }
#else
// The game's static objects read its files before main() has begun, so with a folder that is not the working directory yet the
// program starts itself again there. eRun_Here: the working directory is the game's folder, go on; eRun_Failed: no window, or
// that new start failed; else the program's exit code (0 if the player left; Windows: the new one's, when it has ended).
enum { eRun_Here = -2, eRun_Failed = -1 };
int Run(const char* p_cmdLine);
// The folder was found by Run and is not the one the game was started in: what the original's installer wrote down about
// the disc is not about it.
int Chosen();
#endif
} // namespace Setup

#endif // PORT_SETUP_H
