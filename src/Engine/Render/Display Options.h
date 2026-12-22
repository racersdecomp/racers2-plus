#ifndef DISPLAYOPTIONS_H
#define DISPLAYOPTIONS_H

// The display settings, used by the menus and the application as well as by the Direct3D display (D3D Renderer Setup.h).
// A header of its own because the units that use only these do not have D3D Renderer Setup.h's header variable.

// Display options (allocated with new, 0x3c bytes, by cDisplay::Init). The names of 0x18 - 0x34
// follow the registry values read by 0x49a820 from "Software\Attention To Detail\Rendering
// Options" ("Dithering", "AntiAliasing", "WriteOnlyVBs", "LargeVBs", "HardwareTransformAndLighting",
// "NVidia", "VSync", "TripleBuffer"), which are stored in the reverse order of their strings, and
// the way Init uses each field (D3DRS_DITHERENABLE, multisample, D3DUSAGE_WRITEONLY, ...).
// SIZE 0x3c
struct sDisplayOptions {
	sDisplayOptions()
		: m_RefreshRate(0), m_Dithering(1), m_AntiAliasing(0), m_WriteOnlyVBs(1), m_LargeVBs(1), m_HardwareTnL(1),
		  m_Nvidia(0), m_Vsync(1), m_TripleBuffer(0), m_Device(0)
	{
	}

	// Stores a display mode (aspect = height / width). UNSURE-NAME
	void SetMode(int p_width, int p_height, int p_bpp, int p_fullscreen)
	{
		m_Width = p_width;
		m_Height = p_height;
		m_Bpp = p_bpp;
		m_Fullscreen = p_fullscreen;
		m_Aspect = (float) p_height / m_Width;
	}

	int m_Width;        // 0x00
	int m_Height;       // 0x04
	int m_Bpp;          // 0x08
	int m_Fullscreen;   // 0x0c
	int m_RefreshRate;      // 0x10 UNSURE-NAME
	float m_Aspect;     // 0x14 height / width
	int m_Dithering;    // 0x18
	int m_AntiAliasing; // 0x1c
	int m_WriteOnlyVBs; // 0x20
	int m_LargeVBs;     // 0x24
	int m_HardwareTnL;  // 0x28
	int m_Nvidia;       // 0x2c
	int m_Vsync;        // 0x30
	int m_TripleBuffer; // 0x34
	int m_Device;       // 0x38 adapter index from "/device"
};

extern sDisplayOptions* gpDisplayChars;

#endif // DISPLAYOPTIONS_H
