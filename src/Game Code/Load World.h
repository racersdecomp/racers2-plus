#ifndef APP_H
#define APP_H

// The application object: a generic engine base class (cApplication, default title "NextGen Game") and
// the LEGO Racers 2 subclass (cLegoRacer2Application, title "LEGO Racers 2"). The only instance is the function
// local static in GetApp. Both class names are guesses.
//
// cApplication is header-only: its virtual functions are inline, and the ones not shared with other
// classes were emitted in Load World.cpp's unit (0x49a640 - 0x49a740). The rest of its slots point at
// trivial functions the linker folded with identical ones elsewhere (0x4038d0 ret, 0x403910
// return 0, 0x403920 return 1, 0x403930 ret 4, 0x4038e0 ret 8, 0x40ec90 return this + 4); those
// are not annotated here.

#include <windows.h>

struct String24;
struct sFileName;

// The display mode kept by the application and written to LR2.cfg (PS2 name and constructor).
// SIZE 0x0c
struct sAppGraphicsSettings {
	sAppGraphicsSettings(int p_width = 640, int p_height = 480, int p_bpp = 32)
	{
		m_Width = p_width;
		m_Height = p_height;
		m_Bpp = p_bpp;
	}

	int m_Width;  // 0x00
	int m_Height; // 0x04
	int m_Bpp;    // 0x08
};

class cApplication;
class cModel;


// VTABLE: LEGORACERS2 0x534a2c
// SIZE 0x14
class cApplication {
public:
	static cApplication* GetApp(); // 0x49a760 (PS2 cApplication::GetApp)
	cApplication()
	{
		m_DrawOverdrawMap = 0;
	}

	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void LoadConfigFile() {}                       // 0x00: load settings (cLegoRacer2Application: LR2.cfg)
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void SaveConfigFile() {}                       // 0x04: save settings
	virtual ~cApplication() {}                                 // 0x08
	// FUNCTION: LEGORACERS2 0x4ba130 FOLDED
	virtual float GetVersionNumber() const { return 0.0f; } // 0x0c
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void DisplayStatus(const char* p_format, ...) const {} // 0x10 PS2 cApplication::DisplayStatus(char*,...) const
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int IsEditor() { return 0; }             // 0x14: nonzero = development build?
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int ForceMainLoop() { return 0; }             // VTable0x18: 0x18
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int DoNotProcessAppMainLoop() { return 0; }             // VTable0x1c: 0x1c
	virtual int WantsTextInput();                             // 0x20: PORT: nonzero = send typed characters to TextInput
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	virtual int DoNotWaitForWindowsMessages() { return 1; }             // VTable0x24: 0x24
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void EndAppMainLoop() {}                       // VTable0x28: 0x28
	virtual const char* GetAppName() const;                  // 0x2c
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int DrawLines() { return 0; }             // VTable0x30: 0x30
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int DrawOverdrawMap() const { return 0; }             // 0x34
	virtual void TextInput(unsigned int p_char);                  // 0x38: PORT: was the window message hook
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int GetMainIconHandle() const { return 0; }             // VTable0x3c: 0x3c
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int GetMainKeyboardAccelerators() { return 0; }             // VTable0x40: 0x40
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void PerformPreEngineInit() {}                       // VTable0x44: 0x44
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void PerformPostEngineInit() {}                       // VTable0x48: 0x48
	virtual int memGetHeapSize() const;                          // 0x4c: heap size for cMemorySystem
	virtual int memGetMaxMallocs() const;                          // 0x50
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	virtual int memFatalOnFragment() { return 1; }             // VTable0x54: 0x54
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void eMemUsedWillChange() {}                       // VTable0x58: 0x58
	virtual int GetvizMaxIndices() const;                          // 0x5c
	virtual int GetvizMaxVertices() const;                          // 0x60
	virtual int GetMaxcObjects() const;                          // 0x64: cObjectList capacity
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int AllowListRealloc() { return 0; }             // VTable0x68: 0x68
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int VisualiseCollisionShells() { return 0; }             // VTable0x6c: 0x6c
	virtual int GetPhysicsFPS() const;                        // 0x70
	virtual int GetInputPhysicsTicks() const;                 // 0x74
	virtual float GetSecondsPerFrame() const;                      // 0x78
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int IsNTSCBuild() { return 0; }             // VTable0x7c: 0x7c
	// FUNCTION: LEGORACERS2 0x40ec90 FOLDED
	virtual const sAppGraphicsSettings& GetGraphicsSettings() const { return m_Mode; } // 0x80 (PS2 slot 34, weak there)
	virtual void SetGraphicsSettings(const sAppGraphicsSettings& p_settings, int p_save); // 0x84
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void DisplayStringToWindow(const char* p_message) {}  // VTable0x88: 0x88: show a MyPrintf message
	// FUNCTION: LEGORACERS2 0x4038e0 FOLDED
	virtual void RegenerateCollisionData(const char*, cModel*) {}               // VTable0x8c: 0x8c
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void RenderingOptions() {}                 // 0x90: settings dialog (PS2 name) (cLegoRacer2Application)
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	virtual int RenderInBackground() { return 1; }             // VTable0x94: 0x94

	sAppGraphicsSettings m_Mode; // 0x04
	int m_DrawOverdrawMap;       // 0x10
};

// VTABLE: LEGORACERS2 0x534994
// SIZE 0x14
class cLegoRacer2Application : public cApplication {
public:
	static const char* m_pConfigFileDirName; // PS2 cLegoRacer2Application::m_pConfigFileDirName (0x549788)
	static const char* m_pConfigFileName; // PS2 cLegoRacer2Application::m_pConfigFileName (0x54978c)
	static const int m_ConfigMagicNumber; // PS2 cLegoRacer2Application::m_ConfigMagicNumber (0x534990, unreferenced: uses fold)
	cLegoRacer2Application();

	void LoadConfigFile();                                                           // 0x49b5d0, not in this unit
	void SaveConfigFile();                                                           // 0x49b780, not in this unit
	float GetVersionNumber() const;                                                          // 0x49adb0
	const char* GetAppName() const;                                                       // 0x49a7d0
	int DrawOverdrawMap() const;                                                            // 0x49a6a0
	int WantsTextInput();                                                                  // Network Control.cpp
	void TextInput(unsigned int p_char);                                                   // VTable0x38: 0x493550, Network Control.cpp
	int GetMainIconHandle() const;                                                      // VTable0x3c: 0x49a7f0
	void PerformPreEngineInit();                                                           // VTable0x44: 0x479030, not in this unit
	void PerformPostEngineInit();                                                           // VTable0x48: 0x479030, not in this unit
	int memGetHeapSize() const;                                                            // 0x49a7e0
	int memGetMaxMallocs() const;                                                            // 0x49a7b0
	int GetMaxcObjects() const;                                                            // 0x49a7c0
	int GetPhysicsFPS() const;                                                          // 0x49a690
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	int GetInputPhysicsTicks() const { return 1; }                                               // 0x403920
	int IsNTSCBuild();                                                            // VTable0x7c: 0x486a70, not in this unit
	void SetGraphicsSettings(const sAppGraphicsSettings& p_settings, int p_save);                 // 0x49b5a0, not in this unit
	void RenderingOptions();                                                     // 0x49a800
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int RenderInBackground() { return 0; }                                               // VTable0x94: 0x403910
};

// FUNCTION: LEGORACERS2 0x49a640 FOLDED
inline int cApplication::WantsTextInput()
{
	return 0;
}

// FUNCTION: LEGORACERS2 0x49a650
inline int cApplication::GetvizMaxIndices() const
{
	return 0xffff;
}

// FUNCTION: LEGORACERS2 0x49a660
inline int cApplication::GetvizMaxVertices() const
{
	return 0x8000;
}

// FUNCTION: LEGORACERS2 0x49a670
inline float cApplication::GetSecondsPerFrame() const
{
	return 1.0f / cApplication::GetApp()->GetPhysicsFPS();
}

// FUNCTION: LEGORACERS2 0x49a690
inline int cLegoRacer2Application::GetPhysicsFPS() const
{
	return 30;
}

// FUNCTION: LEGORACERS2 0x49a6a0 FOLDED
inline int cLegoRacer2Application::DrawOverdrawMap() const
{
	return m_DrawOverdrawMap;
}

// 0x49a6b0 is cApplication's scalar deleting destructor (cLR2App's folded into it).

// FUNCTION: LEGORACERS2 0x49a6d0
inline const char* cApplication::GetAppName() const
{
	return "NextGen Game";
}

// FUNCTION: LEGORACERS2 0x49a6e0
inline void cApplication::TextInput(unsigned int p_char)
{
}

// FUNCTION: LEGORACERS2 0x49a6f0
inline int cApplication::memGetHeapSize() const
{
	return 0x1c00000;
}

// FUNCTION: LEGORACERS2 0x49a700
inline int cApplication::memGetMaxMallocs() const
{
	return 0x2000;
}

// FUNCTION: LEGORACERS2 0x49a710
inline int cApplication::GetMaxcObjects() const
{
	return 0x400;
}

// FUNCTION: LEGORACERS2 0x49a720
inline int cApplication::GetPhysicsFPS() const
{
	return 60;
}

// Inline: the original folds it with the inline cRegisterSea / cRegisterWaterSheet VTable0x08 (PS2 multidef
// GetVersionNum) at 0x49a730, apart from the out-of-line cCar / cSkeleton return 2 at 0x4c8150.
// FUNCTION: LEGORACERS2 0x49a730 FOLDED
inline int cApplication::GetInputPhysicsTicks() const
{
	return 2;
}

// FUNCTION: LEGORACERS2 0x49a740
inline void cApplication::SetGraphicsSettings(const sAppGraphicsSettings& p_settings, int p_save)
{
	m_Mode = p_settings;
}


// Not in this unit (placeholders in stubs.cpp).

// Rendering options, read and written by the dialog at 0x49a820 under
// HKLM\Software\Attention To Detail\Rendering Options (sDisplayOptions, D3D Renderer Setup.h).
struct sDisplayOptions;
#endif // APP_H
