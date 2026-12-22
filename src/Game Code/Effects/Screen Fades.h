#ifndef FADE_H
#define FADE_H

struct cOverlay;

// UNSURE-NAME: cEffectScreenFades::ScreenFade's p_mode, also kept in m_mode.
enum eScreenFadeMode {
	tScreenFadeOff = 0,
	tScreenFadeBlack = 1,
	tScreenFadeIn = 2,
	tScreenFadeOut = 3
};

// Full-screen fade (0x478bc0 - 0x478f10, follows cLaserEffect): one black overlay sprite whose alpha is
// ramped over a duration. The class name is a guess; there is no constructor in this unit.
// SIZE 0x18 or more
class cEffectScreenFades {
public:
	// Constructed inline by cSecondaryEffectsManager (its m_pScreenFades).
	cEffectScreenFades() : m_State(0), m_pOverlay(0), m_Speed(1.0f) {}
	~cEffectScreenFades() {}

	void Initialise();                        // m_mode = 0 (PS2 name; FOLDED 0x40b340)
	void Shutdown();                           // PS2 name: a tail call to ReturnOverlay
	void GetOverlay();                           // create the sprite if there is none
	void ReturnOverlay();                           // free the sprite
	void Update(float p_dt);                 // advance the fade
	void ScreenFade(int p_mode, float p_time);   // 0 off, 1 black, 2 fade in, 3 fade out

	int m_State;            // 0x00 0 idle, 2 fading in, 3 fading out
	cOverlay* m_pOverlay; // 0x04
	float m_Timer;       // 0x08
	float m_MaxTime;      // 0x0c
	float m_invMaxTime;          // 0x10 1 / m_duration
	float m_Speed;         // 0x14 time scale
public: // PS2 method names
};

#endif // FADE_H
