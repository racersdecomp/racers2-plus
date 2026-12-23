// The browser build's stand-in for <dplay8.h>: only the names Engine/Networking/Network.h declares members with. There is
// no network play (PORTING.md "Scope"): the two DirectPlay units are left out and port/web/web_network.cpp answers instead.
#ifndef WEB_DPLAY8_H
#define WEB_DPLAY8_H

#include <windows.h>

typedef DWORD DPNHANDLE, DPNID;
struct IDirectPlay8Peer;
struct IDirectPlay8Address;
struct IDirectPlay8LobbiedApplication;
struct DPN_APPLICATION_DESC {
	BYTE m_opaque[72]; // the size on 32-bit Windows
};
typedef HRESULT(WINAPI* PFNDPNMESSAGEHANDLER)(PVOID, DWORD, PVOID);

#endif
