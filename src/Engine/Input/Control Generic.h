#ifndef CONTROLLER_H
#define CONTROLLER_H

#include <windows.h>
#include <mmsystem.h>
#include "Game Code/Front End/Secondary Controls.h"

// Controller input recording / playback (0x4b7b60 - 0x4b93b0). One cController per input
// owner (a racer, the camera, ...) samples its bindings once per game frame into a 0x4000-frame
// history ("Controller Data"); the manager (gpControlInterface) owns up to 12 records and the game
// clock. The manager's vtable (0x535f84) and its virtual functions are in Control Interface.cpp.

// cControlInterface::m_axisReturnMode: how a released key axis goes back to 0, by m_keyReturnStep per step or by halving.
// UNSURE-NAME
enum eAxisReturnMode {
	tAxisReturnStep = 1,
	tAxisReturnHalve = 2
};

// PS2 enums of a mapping (cControllerMapper::DestControlType / SourceControlType).
enum eDestControlType {
	tDestControlAxis = 0,
	tDestControlAxisNegative = 1,
	tDestControlAxisPositive = 2,
	tDestControlDigitalButton = 3,
	tDestControlAnalogButton = 4
};

enum eSourceControlType {
	tSourceControlDigitalAxis = 0,
	tSourceControlDigitalAxisNegative = 1,
	tSourceControlDigitalAxisPositive = 2,
	tSourceControlAnalogAxis = 3,
	tSourceControlAnalogAxisNegative = 4,
	tSourceControlAnalogAxisPositive = 5,
	tSourceControlDigitalButton = 6,
	tSourceControlAnalogButton = 7
};

// Maps one device input onto one controller axis or button.
// SIZE 0x18
class cControllerMapper {
public:
	cControllerMapper()
	{
		m_DestControlType = tDestControlDigitalButton;
		m_TargetIndex = 0;
		m_DeviceType = tKeyboard;
		m_DeviceId = 0;
		m_SourceControlType = tSourceControlDigitalButton;
		m_InputIndex = 0;
	}

	// UNSURE-NAME: the device a binding reads; only a joystick has an index.
	void SetDevice(eDeviceType p_deviceType, int p_deviceId)
	{
		m_DeviceId = 0;
		m_DeviceType = p_deviceType;
		if (p_deviceType == tKeyboard) {
			m_DeviceId = 0;
		}
		else if (p_deviceType == tJoystick) {
			m_DeviceId = p_deviceId;
		}
	}

	eDestControlType m_DestControlType;     // 0x00 PS2 DestControlType
	int m_TargetIndex; // 0x04 axis or button number
	eDeviceType m_DeviceType; // 0x08 keyboard: manager m_keyboard, mouse: m_mouse, joystick: input manager device
	int m_DeviceId;    // 0x0c
	eSourceControlType m_SourceControlType; // 0x10 analogue: device vtable +0x0c; digital: vtable +0x08
	int m_InputIndex;  // 0x14
};

class cController;
class cObject;           // Object Control.h

// SIZE 0x17c
class cController {
public:
	cController(int p_record);
	~cController();

	void AssignObject(void* p_owner, int p_device, int p_unused);    // set owner
	void AddNewMapping(const cControllerMapper& p_binding);           // add binding
	cInputDevice* GetRealDevice();                           // device of the first binding
	cControllerMapper* GetMapping(unsigned int p_index);                     // binding
	const cControlData* GetData(unsigned int p_frame);              // recorded state
	const cControlData* GetLastUsedData();                                  // latest state
	void AddNewData(const cControlData* p_state, unsigned int p_from, unsigned int p_to); // record

	volatile int ValidForSaving;                        // 0x00 cleared by AddNewData on the polling thread when the history wraps, read by SaveController on the main thread (volatile like m_Frame)
	void* pUser;                       // 0x04
	int UserID;                        // 0x08
	cControlData* pData;         // 0x0c 0x4000 frames, "Controller Data"
	cControlData CurrentData;            // 0x10 state sampled this frame
	int NumMappings;                   // 0x14
	cControllerMapper ControlMappings[64];   // 0x18 PLUS: were 14; keyboard and pad together, twice each
	cInputDevice* pInputDevice;  // 0x168 overrides the bindings' devices
	unsigned int m_HighInputFrame;            // 0x16c last recorded frame, -1 for none
	int RecordData;                        // 0x170
	int DoesNotReplay;                      // 0x174 = !m_record
	int IsRemote;                      // 0x178
	int m_PlusUser;                    // PLUS: whose mappings these are (port/input.h), -1: nobody's
	unsigned int m_PlusGeneration;     // PLUS: made from these bindings
	void ChangeMapping(int p_index, const cControllerMapper& p_mapper); // PS2, dead-stripped; STAND-IN body
	void WrapBuffer(); // PS2, dead-stripped; STAND-IN body
	void ResetBuffer(); // empty on PC (folded); PS2 name (dead there: inlined into Restart)
};

// SIZE 0x08
struct sControllerTimeVal {
	// Microsecond-normalised subtract / add. UNSURE-NAME
	void Subtract(const sControllerTimeVal& p_other)
	{
		m_Usec -= p_other.m_Usec;
		while (m_Usec & 0x80000000) {
			m_Usec += 1000000;
			m_Sec--;
		}

		m_Sec -= p_other.m_Sec;
	}
	void Add(const sControllerTimeVal& p_other)
	{
		m_Usec += p_other.m_Usec;
		while (m_Usec >= 1000000) {
			m_Usec -= 1000000;
			m_Sec++;
		}

		m_Sec += p_other.m_Sec;
	}

	unsigned int m_Sec;  // 0x00
	unsigned int m_Usec; // 0x04
};

// Times in seconds + microseconds and in game ticks.
// SIZE 0x18
struct cPhysicsTimeInfo {
	sControllerTimeVal m_Real; // 0x00 timer time
	sControllerTimeVal m_Game; // 0x08 timer time minus time spent paused
	unsigned int m_Ticks;     // 0x10 timer time in ticks (m_rate per second)
	unsigned int m_GameTicks; // 0x14
};

// The data of the controller manager cControlInterface (its only use; name ours, UNSURE-NAME): a base without
// virtuals, so the manager's vtable pointer comes first (offset 0) and these members follow at 0x04; the original's
// initialiser 0x4b93e0 stores the vtable pointer after this constructor's stores.
struct sControlInterfaceData {
	// Inline; run by the static initialiser 0x4b93e0 on g_controlInterface before the vtable store.
	sControlInterfaceData()
	{
		m_Frame = (unsigned int) -1;
		m_Rate = 0;
		m_TicksPerFrame = 0;
		m_numRecords = 0;
		m_ReplayMode = 0;
		m_PhysicsTick = 0;
		m_KeyRampStep = 0.1f;
		m_KeyReturnStep = 0.1f;
		m_AxisReturnMode = tAxisReturnHalve;
		m_Paused = 0;
		m_MirrorSteering = 0;
		m_PauseTime.m_Real.m_Sec = 0;
		m_PauseTime.m_Real.m_Usec = 0;
		m_PauseTime.m_Game.m_Sec = 0;
		m_PauseTime.m_Game.m_Usec = 0;
		m_PauseTime.m_Ticks = 0;
		m_PauseTime.m_GameTicks = 0;
		m_PausedTime.m_Sec = 0;
		m_PausedTime.m_Usec = 0;
		m_PausedGameSec = 0;
		m_PausedGameUsec = 0;
		m_PausedTicks = 0;
		m_PausedGameTicks = 0;
		m_RetryStart.m_Real.m_Sec = 0;
		m_RetryStart.m_Real.m_Usec = 0;
		m_RetryStart.m_Game.m_Sec = 0;
		m_RetryStart.m_Game.m_Usec = 0;
		m_RetryStart.m_Ticks = 0;
		m_RetryStart.m_GameTicks = 0;
		m_RetryElapsed.m_Sec = 0;
		m_RetryElapsed.m_Usec = 0;
		m_RetryElapsedTicks = 0;
		m_RetryGameSec = 0;
		m_RetryGameUsec = 0;
		m_RetryGameTicks = 0;
		for (int i = 0; i < 12; i++) {
			m_Records[i] = 0;
		}
	}

	volatile unsigned int m_Frame;          // 0x04 last sampled frame, -1 for none
	unsigned int GetFrame() { return m_Frame; } // UNSURE-NAME
	unsigned int m_Rate;                    // 0x08 ticks per second
	unsigned int m_TicksPerFrame;           // 0x0c
	int m_numRecords;                       // 0x10
	int m_ReplayMode;                          // 0x14 UNSURE-NAME
	volatile unsigned int m_PhysicsTick;    // 0x18 physics tick being simulated; selects the input frame to read. UNSURE-NAME
	unsigned int m_FrameOffset;             // 0x1c
	float m_KeyRampStep;                    // 0x20 0.1: key axis ramp per input frame. UNSURE-NAME
	float m_KeyReturnStep;                  // 0x24 0.1: released key axis return per input frame. UNSURE-NAME
	int m_AxisReturnMode;                   // 0x28 eAxisReturnMode, starts as halve. UNSURE-NAME
	cController* m_Records[12];             // 0x2c
	cInputDevice* m_pKeyboard;               // 0x5c device of the keyboard bindings. UNSURE-NAME
	cInputDevice* m_pMouse;                  // 0x60 device of the mouse bindings. UNSURE-NAME
	volatile int m_Paused;                  // 0x64
	int m_MirrorSteering;                   // 0x68 negate axis 0 (mirror mode cheat). UNSURE-NAME
	cPhysicsTimeInfo m_PauseTime;            // 0x6c
	sControllerTimeVal m_PausedTime;        // 0x84 time spent paused
	int m_PausedGameSec;                          // 0x8c UNSURE-NAME
	int m_PausedGameUsec;                          // 0x90 UNSURE-NAME
	unsigned int m_PausedTicks;             // 0x94
	int m_PausedGameTicks;                          // 0x98 UNSURE-NAME
	cPhysicsTimeInfo m_RetryStart;           // 0x9c time the retry interval started. UNSURE-NAME
	sControllerTimeVal m_RetryElapsed;      // 0xb4 real time since m_retryStart. UNSURE-NAME
	int m_RetryElapsedTicks;                // 0xbc UNSURE-NAME
	int m_RetryGameSec;                     // 0xc0 UNSURE-NAME
	int m_RetryGameUsec;                    // 0xc4 UNSURE-NAME
	int m_RetryGameTicks;                   // 0xc8 UNSURE-NAME
	int m_Timer;                            // 0xcc polling timer event (Control Interface.cpp)
	int m_PollCount;                        // 0xd0 UNSURE-NAME
	int m_PollErrors;                       // 0xd4 UNSURE-NAME
	Platform::sLock* m_Mutex;               // 0xd8 "ATDControlInterfacePollMutex"
	int m_PollThreadId;                     // 0xdc UNSURE-NAME
};

// The controller manager gpControlInterface points at (0x679d48).
// VTABLE: LEGORACERS2 0x535f84
class cControlInterface : public sControlInterfaceData {
public:
	int ReplayAllowed(); // no record has wrapped its history
	virtual int InitialiseThread();              // 0x4b9500 start
	virtual void ShutdownThread();             // 0x4b9560 stop
	virtual Platform::sLock* LockControlInterface();           // 0x4b94c0 lock, returns the poll mutex or 0
	virtual void UnlockControlInterface(Platform::sLock* p_mutex); // 0x4b94e0 unlock

	void Initialise(unsigned int p_rate, unsigned int p_ticksPerFrame);
	int Restart(int p_keep);
	void Shutdown(); // PS2 name: stop polling and delete every record
	cController* GetController(cObject* p_owner, int p_device, int p_create, int p_record);
	void ReassignController(cObject* p_owner, cObject* p_newOwner, int p_device, int p_newDevice);
	void AssignControls(cObject* p_owner, int p_device, int p_record, int p_defaults);
	void AddNewMapping(cObject* p_owner, int p_device, const cControllerMapper& p_binding);
	void ReadController(cObject* p_owner, cControlData& p_state, int p_device, int p_live);
	void GetTime(cPhysicsTimeInfo& p_time);
	void GetRealTimePhysicsFrame(unsigned int& p_sec, unsigned int& p_usec, unsigned int& p_ticks); // the game time: real minus paused
	unsigned int GetRealTimeInputFrame();
	int PollInputDevices(int p_force);
	void SetPaused(int p_paused); // PS2 name: pause / resume the game clock
	void SetDigitalCharacteristics(eAxisReturnMode p_mode, float p_ramp, float p_return); // PS2-DECL: no PC code; sets the 0x20-0x28 trio. UNSURE-SIG
	void StartRetry();                                  // restart the interval timer
	void GetRetryTime(unsigned int* p_sec, unsigned int* p_usec); // interval timer elapsed
	int PollInputDevice(cController* p_record, unsigned int p_frames);
	void LoadController(int p_a, const char* p_name); // load the control data file (Race Control.cpp)
	void SaveController(int p_a, const char* p_name); // save it
	void ChangeMapping(cObject* p_object, int p_a, int p_b, const cControllerMapper& p_mapper); // PS2, dead-stripped; STAND-IN body
	void GetCompletelyRealTimePhysicsFrame(unsigned int& p_sec, unsigned int& p_usec, unsigned int& p_ticks); // PS2, dead-stripped; no PC body
};

extern cControlInterface* gpControlInterface;

#endif // CONTROLLER_H
