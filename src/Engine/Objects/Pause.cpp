#include "Engine/Core/Speed Conversion.h"
#include "Engine/Objects/Pause.h"
#include "Engine/Core/Timing.h"
#include "Engine/Input/Control Generic.h"
#include "Engine/Input/Input Device.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Render/Overlay.h"
// gPauseMode (0x4bb670) and registers its destructor (0x4bb6d0 / 0x4bb6e0, which only calls
// cObject::~cObject).

// GLOBAL: LEGORACERS2 0x679f88
cPauseMode gPauseMode = cPauseMode(sInitCObject(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Global Pause Mode"), &String24("")));

// FUNCTION: LEGORACERS2 0x4bb6f0
cPauseMode::cPauseMode(const sInitCObject& p_desc)
	: cObject(tGeneral, (sInitCObject*) &p_desc, 0), m_Paused(0), m_PauseRequested(0), m_UnpauseRequested(0), m_pPauseArg(0),
	  m_UnpauseArg(0), m_Time(0), m_TimerEnd(-1.0f), m_pListener(0)
{
}

// FUNCTION: LEGORACERS2 0x4bb740
void cPauseMode::RegisterPMController(cPauseModeController* p_listener)
{
	m_pListener = p_listener;
}

// FUNCTION: LEGORACERS2 0x4bb750
void cPauseMode::UnregisterPMController(cPauseModeController* p_listener)
{
	m_pListener = 0;
}

// FUNCTION: LEGORACERS2 0x4bb760
void cPauseMode::PauseGame(cObject* p_a)
{
	m_PauseRequested = 1;
	m_pPauseArg = p_a;
}

// FUNCTION: LEGORACERS2 0x4bb780
void cPauseMode::UnpauseGame(int p_a)
{
	m_UnpauseRequested = 1;
	m_UnpauseArg = p_a;
}

// FUNCTION: LEGORACERS2 0x4bb7a0
void cPauseMode::ProcessPause()
{
	m_Time = GetCurrentTimeInSeconds();

	if (m_pListener) {
		m_pListener->BeginPauseMode(m_pPauseArg);
	}

	gpControlInterface->SetPaused(1);
	cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(1);
	gpInputSystem->SwitchAllForceFeedback(0);
	m_Paused = 1;
}

// FUNCTION: LEGORACERS2 0x4bb7f0
void cPauseMode::ProcessUnpause()
{
	m_Time = GetCurrentTimeInSeconds();

	if (m_pListener) {
		m_pListener->EndPauseMode();
	}

	gpControlInterface->SetPaused(0);

	if (m_UnpauseArg) {
		cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
		gpInputSystem->SwitchAllForceFeedback(1);
	}

	m_Paused = 0;
}

// FUNCTION: LEGORACERS2 0x4bb850
void cPauseMode::UpdatePauseMode()
{
	if (m_PauseRequested == 1) {
		m_PauseRequested = 0;
		ProcessPause();
	}

	if (m_UnpauseRequested == 1) {
		m_UnpauseRequested = 0;
		ProcessUnpause();
	}

	if (m_Paused) {
		float now = GetCurrentTimeInSeconds();
		float dt = now - m_Time;
		m_Time = now;

		if (m_pListener) {
			m_pListener->UpdatePauseMode(dt);
		}

		cSoundInterface::GetSoundSystem(1)->UpdateSoundSystem(GetLoopTimeController()->m_Ticks);
	}
}

// The linker folds it with cLoadingScreensManager's.
// FUNCTION: LEGORACERS2 0x434150 FOLDED
float cPauseMode::GetCurrentTimeInSeconds()
{
	unsigned int sec;
	unsigned int usec;
	gpTimer()->GetTimeInMicroSeconds(&sec, &usec);
	return (float) ((double) (int) (sec * 1000000 + usec) * (1.0f / 1000000.0f)); // PORT: rounded once, after the multiply (x87 loads the int exactly)
}

// FUNCTION: LEGORACERS2 0x4bb8f0
void cPauseMode::SetTimeBlock(float p_delay)
{
	m_TimerEnd = GetCurrentTimeInSeconds() + p_delay;
}

// FUNCTION: LEGORACERS2 0x4bb910
int cPauseMode::IsPauseTimeBlockOn()
{
	if (m_TimerEnd < 0.0f) {
		return 0;
	}

	float now = GetCurrentTimeInSeconds();

	if (now < m_Time) {
		m_TimerEnd = -1.0f;
		return 0;
	}

	if (now > m_TimerEnd) {
		m_TimerEnd = -1.0f;
		return 0;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4bb970
void cPauseMode::CleanupPossiblePauseLock()
{
	m_PauseRequested = 0;
}

// FUNCTION: LEGORACERS2 0x4bb980
void cPauseModeController::Initialise()
{
	gPauseMode.RegisterPMController(this);
}

// FUNCTION: LEGORACERS2 0x4bb990
void cPauseModeController::ShutDown()
{
	gPauseMode.UnregisterPMController(this);
}

// FUNCTION: LEGORACERS2 0x4bb9a0
void cPauseModeController::BeginPauseMode(cObject* p_a)
{
	m_pObject = p_a;
}

// PS2 Pause.cpp defines it (8 bytes). The original linker folded it with the identical scListPtr::Init
// (0x5075d0, scPartitionerList.cpp), so it is not annotated here.
// FUNCTION: LEGORACERS2 0x5075d0 FOLDED
void cPauseModeController::EndPauseMode()
{
	m_pObject = 0;
}

// FUNCTION: LEGORACERS2 0x4bb9b0
void cPauseModeController::UpdatePauseMode(float p_dt)
{
	gOverlayManager.UpdateObject(p_dt);
}
