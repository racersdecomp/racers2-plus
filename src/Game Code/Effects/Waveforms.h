#ifndef WAVE_H
#define WAVE_H

#include "Engine/Core/maths.h"

// Unit 0x47ad60 - 0x47b210: periodic wave generators (no strings; names from behaviour). A wave
// maps a time to m_offset + m_amplitude * shape(frac(time * m_frequency + m_phase)). Created by
// CreateWave from a description; used by the unit at 0x478bc0 (secondary effects).

// SIZE 0x14
struct sWaveDesc {
	int m_Type;         // 0x00 1 triangle, 2 square, 3 rising saw, 4 falling saw, 5 noisy sine,
	                    //      anything else sine
	float m_Offset;     // 0x04
	float m_Amplitude;  // 0x08
	float m_Phase;      // 0x0c
	float m_Frequency;  // 0x10
};

// UNSURE-NAME (no PS2 enum): sWaveDesc::m_type, named after the class CreateWave makes for each value.
enum eWaveType {
	tWaveTypeSine = 0, // and any unknown value
	tWaveTypeTriangle = 1,
	tWaveTypeSquare = 2,
	tWaveTypeSawUp = 3,
	tWaveTypeSawDown = 4,
	tWaveTypeNoisySine = 5
};

// SIZE 0x18
// VTABLE: LEGORACERS2 0x533174
class cWave {
public:
	cWave(const sWaveDesc* p_desc)
		: m_Offset(p_desc->m_Offset), m_Amplitude(p_desc->m_Amplitude), m_Phase(p_desc->m_Phase),
		  m_Frequency(p_desc->m_Frequency)
	{
	}
	virtual ~cWave() {} // 0x47aed0, shared by all the subclasses

	virtual float Evaluate(float p_time) = 0;   // value at p_time (stores the phase)
	virtual float PhaseEvaluate(float p_offset) = 0; // value at the stored phase + p_offset

	// Stores and returns frac(p_time * m_frequency + m_phase).
	// UNSURE-NAME: invented helper name.
	float UpdatePhase(float p_time)
	{
		m_Current = p_time * m_Frequency + m_Phase;
		m_Current -= FloatToInt(m_Current - 0.5f);
		return m_Current;
	}

	float m_Offset;    // 0x04
	float m_Amplitude; // 0x08
	float m_Phase;     // 0x0c
	float m_Frequency; // 0x10
	float m_Current;   // 0x14
};

// VTABLE: LEGORACERS2 0x53312c
class cWaveSine : public cWave {
public:
	cWaveSine(const sWaveDesc* p_desc) : cWave(p_desc) {}
	float Evaluate(float p_time);
	float PhaseEvaluate(float p_offset);
};

// VTABLE: LEGORACERS2 0x533168
class cWaveTriangle : public cWave {
public:
	cWaveTriangle(const sWaveDesc* p_desc) : cWave(p_desc) {}
	float Evaluate(float p_time);
	float PhaseEvaluate(float p_offset);
};

// VTABLE: LEGORACERS2 0x53315c
class cWaveSquare : public cWave {
public:
	cWaveSquare(const sWaveDesc* p_desc) : cWave(p_desc) {}
	float Evaluate(float p_time);
	float PhaseEvaluate(float p_offset);
};

// VTABLE: LEGORACERS2 0x533150
class cWaveSawUp : public cWave {
public:
	cWaveSawUp(const sWaveDesc* p_desc) : cWave(p_desc) {}
	float Evaluate(float p_time);
	float PhaseEvaluate(float p_offset);
};

// VTABLE: LEGORACERS2 0x533144
class cWaveSawDown : public cWave {
public:
	cWaveSawDown(const sWaveDesc* p_desc) : cWave(p_desc) {}
	float Evaluate(float p_time);
	float PhaseEvaluate(float p_offset);
};

// Sine scaled by a random value in [0, 1).
// VTABLE: LEGORACERS2 0x533138
class cWaveNoisySine : public cWave {
public:
	cWaveNoisySine(const sWaveDesc* p_desc) : cWave(p_desc) {}
	float Evaluate(float p_time);
	float PhaseEvaluate(float p_offset);
};

cWave* CreateWave(const sWaveDesc* p_desc); // UNSURE-NAME

#endif // WAVE_H
