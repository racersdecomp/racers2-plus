// PLUS: where the room service is (rooms/README.md): "wss://host". "/roomserver URL", the environment's LR2_ROOMS and the
// address set in the launcher (plus.cfg) come before it. The browser's build knows none: the site tells it (site/README.md).
#ifndef NETPLAY_ROOMS
#ifdef __EMSCRIPTEN__
#define NETPLAY_ROOMS ""
#else
#define NETPLAY_ROOMS "wss://rooms.goldenbrick.racing"
#endif
#endif
