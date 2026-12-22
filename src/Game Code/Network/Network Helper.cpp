#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Network/Network Helper.h"
#include "Game Code/Network/Network Control.h"

#include "Engine/Core/maths.h"

// Unit 0x494ea0-0x4953e0. The 0x494ea0 jmp thunk and 0x494eb0 initialiser come from maths.h;
// 0x494ec0/0x494ed0 and 0x494ef0/0x494f00 are two further dynamic initialisers of float
// globals (not annotated).

// FUNCTION: LEGORACERS2 0x494f20
cKeyboardBuffer::cKeyboardBuffer()
{
	m_Head = 0;
	m_Tail = 0;
	m_Busy = 0;
	ClearBuffer();
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
cKeyboardBuffer::~cKeyboardBuffer()
{
}

// FUNCTION: LEGORACERS2 0x494f40
void cKeyboardBuffer::WriteChar(unsigned short p_key)
{
	if (!m_Busy) {
		int next = m_Head + 1;
		if (next == 0x40) {
			next = 0;
		}

		if (next != m_Tail) {
			m_Busy = 1;
			m_Keys[m_Head] = p_key;
			m_Head++;
			if (m_Head == 0x40) {
				m_Head = 0;
			}
			m_Busy = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x494fb0
unsigned short cKeyboardBuffer::ReadChar()
{
	int tail = m_Tail;

	if (m_Head == tail) {
		return 0;
	}

	if (m_Busy) {
		return 0;
	}

	m_Busy = 1;
	unsigned short key = m_Keys[tail];
	m_Tail = tail + 1;
	if (tail + 1 == 0x40) {
		m_Tail = 0;
	}
	m_Busy = 0;
	return key;
}

// FUNCTION: LEGORACERS2 0x495010
void cKeyboardBuffer::ClearBuffer()
{
	for (int i = 0; i < 0x40; i++) {
		m_Keys[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x495020
cChatHandler::cChatHandler()
	: m_Current(0), m_Dirty(1)
{
	ClearEditLine();
	ClearLines();
}

// FUNCTION: LEGORACERS2 0x495060
void cChatHandler::ClearEditLine()
{
	for (int i = 0; i < 0x18; i++) {
		m_Lines[0].m_Text[i] = 0;
	}
	m_Lines[0].m_Length = 0;
	m_Dirty = 1;
}

// FUNCTION: LEGORACERS2 0x495080
void cChatHandler::ClearLines()
{
	for (int i = 1; i <= 10; i++) {
		for (int j = 0; j < 0x18; j++) {
			m_Lines[i].m_Text[j] = 0;
		}
	}
	m_Current = 9;
	m_Dirty = 1;
}

// FUNCTION: LEGORACERS2 0x4950c0
void cChatHandler::ScrollEmUp()
{
	m_Current++;
	if (m_Current == 10) {
		m_Current = 0;
	}

	for (int i = 0; i < 0x18; i++) {
		m_Lines[m_Current + 1].m_Text[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x495100
sChatLine* cChatHandler::GetChatLine(int p_offset)
{
	int index = m_Current + 1 + p_offset;
	if (index >= 10) {
		index -= 10;
	}
	return &m_Lines[index + 1];
}

// STAND-IN, size fitted: PS2 cChatHandler::AddNewLine is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (128 bytes, 8 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cChatHandler::AddNewLine(sPacket_ChatMessage* p_msg, int p_arg)
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x495130
sChatLine* cChatHandler::GetEditLine(int& p_canAdd)
{
	p_canAdd = m_Lines[0].m_Length < 0x12;
	return &m_Lines[0];
}

// FUNCTION: LEGORACERS2 0x495150
void cChatHandler::AddMyLine()
{
	sPacket_ChatMessage msg;
	int handle;

	gTheGameManager.pNetControl->m_IsChatEntryOpen = 0;

	if (m_Lines[0].m_Text[0] != 0) {
		msg.m_Type = 1;

		cNetworkControl* state = gTheGameManager.pNetControl;
		int found = state->FUN_inline_FindPlayer(m_PlayerId);
		wchar_t* name = state->FUN_inline_GetPlayerName(found)->Chars;
		int i;

		ScrollEmUp();
		m_Lines[m_Current + 1].m_Text[0] = msg.m_Text[0] = name[0];
		m_Lines[m_Current + 1].m_Text[1] = msg.m_Text[1] = name[1];
		m_Lines[m_Current + 1].m_Text[2] = msg.m_Text[2] = name[2];
		m_Lines[m_Current + 1].m_Text[3] = msg.m_Text[3] = 0x3a;
		m_Lines[m_Current + 1].m_Text[4] = msg.m_Text[4] = 0x20;

		for (i = 0; i < 0x13; i++) {
			m_Lines[m_Current + 1].m_Text[i + 5] = m_Lines[0].m_Text[i];
			msg.m_Text[i + 5] = m_Lines[0].m_Text[i];
		}

		gpNetworkManager->TransmitMessage(&msg, 0x34, 0x4a, m_PlayerId, &handle);
		ClearEditLine();
		m_Dirty = 1;
	}
}

// STAND-IN, size fitted: PS2 cPacketTracker::Initialise is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cPacketTracker::Initialise()
{
	rand(); rand();
}

// FUNCTION: LEGORACERS2 0x4952b0
void cChatHandler::Update()
{
	cKeyboardBuffer* keys = &m_Keys;

	while (keys->m_Head != keys->m_Tail) {
		unsigned short key = keys->ReadChar();

		switch (key) {
		case 0:
			break;
		case '\n':
		case '\r':
			AddMyLine();
			break;
		case '\b':
			if (m_Lines[0].m_Length > 0) {
				m_Lines[0].m_Length--;
				m_Lines[0].m_Text[m_Lines[0].m_Length] = 0;
				m_Dirty = 1;
			}
			break;
		default:
			if (m_Lines[0].m_Length < 0x12) {
				m_Lines[0].m_Text[m_Lines[0].m_Length] = key;
				m_Lines[0].m_Length++;
				m_Dirty = 1;
			}
			break;
		}
	}
}

// FUNCTION: LEGORACERS2 0x495360
int* cPacketTracker::GetTracker()
{
	for (int i = 0; i < 0x80; i++) {
		if (!m_Used[i]) {
			m_Used[i] = 1;
			return &m_Slots[i];
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x495390
void cPacketTracker::UpdateTrackers()
{
	for (int i = 0; i < 0x80; i++) {
		if (m_Used[i]) {
			if (gpNetworkManager->GetMessageStatus(m_Slots[i]) > 1) {
				gpNetworkManager->FreeMessage(m_Slots[i]);
				m_Used[i] = 0;
			}
		}
	}
}

// STAND-IN, size fitted: PS2 cPacketTracker::Shutdown is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction.
void cPacketTracker::Shutdown()
{
	for (int i = 0; i < 0x80; i++) {
		m_Used[i] = 0;
	}
}
