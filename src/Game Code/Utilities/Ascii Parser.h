#ifndef TEXTPARSE_H
#define TEXTPARSE_H

// Text configuration file helpers (0x45dcb0 - 0x45dfd0), see Ascii Parser.cpp.

// What cAsciiParser::LineChecker found on the line it skipped (UNSURE-NAME: no PS2 enum).
enum eLineKind {
	tLineKindWord = 0,
	tLineKindBlank = 1,
	tLineKindComment = 2,
	tLineKindEnd = 3
};

// PS2 cAsciiParser: a class of static helpers on PS2.
class cAsciiParser {
public:
	static int IsValidAscii(char p_c); // 0x45dda0
	static int IsWhiteSpace(char p_c); // 0x45de00
	static void GetNextString(char*& p_pos, char* p_end, char* p_out, int p_keepBlanks, int p_trim, int p_comments); // 0x45de20 (PS2 cAsciiParser::GetNextString)
	static unsigned int LineChecker(char*& p_pos, char* p_end); // 0x45dcb0 (PS2 cAsciiParser::LineChecker)
	static void PreCatString(char* p_dst, char* p_src);  // 0x45df40: p_dst = p_src + p_dst
	static void PostCatString(char* p_dst, char* p_src); // 0x45dfd0: p_dst = p_dst + p_src
};

// PS2 cObjectChecker (Ascii Parser.cpp): a debug helper that keeps backup copies of objects. Nothing calls it, so
// its functions are gone from both builds; its three static members stay in this unit's .bss (0x56fb3c - 0x570344
// in the original, around the unit's 2 pi copy). Element counts from that layout (2 x 0x400 + 4 bytes). UNSURE-SIZE
class cObjectChecker {
public:
	static void BackupObject(void* p_object, int p_size); // PS2 cObjectChecker::BackupObject(void*,int)
	static void* GetBackup(void* p_object);                // PS2 cObjectChecker::GetBackup(void*)

	static int m_NumStored;
	static char m_Store[0x400];
	static void* m_Orig[256];
};


#endif // TEXTPARSE_H
