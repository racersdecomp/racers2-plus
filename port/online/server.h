// PLUS: where the room service is (rooms/README.md): "wss://host". "/roomserver URL", the environment's LR2_ROOMS and the
// address set in the launcher (plus.cfg) come before it. The browser's build knows none: the site tells it
// (wrangler.toml of the goldenbrick.racing repository).
#ifndef NETPLAY_ROOMS
#ifdef __EMSCRIPTEN__
#define NETPLAY_ROOMS ""
#else
#define NETPLAY_ROOMS "wss://rooms.goldenbrick.racing"
#endif
#endif

// The page that opens a room of that service: a code goes behind it. LR2_INVITE for another service; the site sets it to itself.
#ifndef NETPLAY_INVITE
#define NETPLAY_INVITE "https://goldenbrick.racing/?room="
#endif
