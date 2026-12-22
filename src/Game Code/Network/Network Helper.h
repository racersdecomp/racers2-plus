#ifndef CHATBOX_H
#define CHATBOX_H





// Ring buffer of 0x40 UTF-16 key codes, 0x8c bytes (PS2 cKeyboardBuffer).
class cKeyboardBuffer {
public:
	cKeyboardBuffer();                         // 0x494f20
	~cKeyboardBuffer();                        // empty, out of line (ICF 0x479030)
	void WriteChar(unsigned short p_key); // push
	unsigned short ReadChar();           // pop, 0 when empty
	void ClearBuffer();                   // UNSURE-NAME: PS2 dead-stripped name, paired by behaviour

	unsigned short m_Keys[0x40]; // 0x00
	int m_Head;                  // 0x80
	int m_Tail;                  // 0x84
	int m_Busy;                  // 0x88
};

// One line of text: 0x18 UTF-16 characters and a length, 0x34 bytes.
struct sChatLine {
	unsigned short m_Text[0x18]; // 0x00
	int m_Length;                // 0x30
};

// The chat network message, 0x34 bytes.
struct sPacket_ChatMessage {
	int m_Type;                  // 0x00 UNSURE-NAME, 1 = chat
	unsigned short m_Text[0x18]; // 0x04
};

// Chat entry box: line 0 is the line being typed, lines 1..10 are a ring of history lines.
class cChatHandler {
public:
	cChatHandler();                          // 0x495020
	void ClearEditLine();                 // clear the input line
	void ClearLines();                 // clear the history
	void ScrollEmUp();               // UNSURE-NAME: advance the history ring and clear its new line
	sChatLine* GetChatLine(int p_offset);
	sChatLine* GetEditLine(int& p_canAdd);
	void AddMyLine();                 // enter pressed: add to history, send
	void Update();                 // process queued keys

	sChatLine m_Lines[11]; // 0x000
	int m_Current;         // 0x23c
	int m_PlayerId;        // 0x240
	int m_Dirty;           // 0x244
	int m_IsEditing;        // 0x248 UNSURE-NAME
	cKeyboardBuffer m_Keys; // 0x24c
	void AddNewLine(sPacket_ChatMessage* p_msg, int p_arg); // PS2, dead-stripped; STAND-IN body
};

// Pool of 0x80 slots with in-use flags, 0x280 bytes.
class cPacketTracker {
public:
	int* GetTracker();
	void UpdateTrackers();

	int m_Slots[0x80];       // 0x000
	char m_Used[0x80];       // 0x200
	void Initialise(); // PS2, dead-stripped; STAND-IN body
	void Shutdown(); // PS2, dead-stripped; STAND-IN body
};

#endif // CHATBOX_H
