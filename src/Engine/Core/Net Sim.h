#ifndef NETSIM_H
#define NETSIM_H

// PLUS: rollback netplay (ROLLBACK.md). The original's simulation reads a few things that only drawing sets, so what a tick
// does depends on what this machine's camera drew. A rolled back tick is run again without drawing, and two machines have
// two cameras, so netplay needs a simulation that does not look. "/netsim" switches that on; without it nothing changes.

int HasCommandLineSwitch(const char* p_switch); // Window Setup.h, which brings windows.h

inline int NetSim()
{
	static int s_on = -1;
	if (s_on < 0) {
		s_on = HasCommandLineSwitch("/netsim") != 0 || HasCommandLineSwitch("/host") != 0 // netplay (Net Play.h)
			|| HasCommandLineSwitch("/join") != 0;
	}
	return s_on;
}

// After a tick and after drawing: what drawing writes into the objects (Object Control.cpp).
void NetSimSettle();

#endif // NETSIM_H
