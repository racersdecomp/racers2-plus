#ifndef NAME_H
#define NAME_H

// Fixed-size name strings. String24's out-of-line members are in Misc.cpp; sFileName's are in
// filewrap.cpp (they sit in the same compilation unit as the cFile wrappers and cFileCat).

// 0x18-byte name.
// SIZE 0x18
struct String24 {
	String24();                   // 0x4a2170: clear
	String24(const char* p_name); // 0x4a2130: clear and copy

	char* GetString() { return Name; } // was Explosion Manager.cpp's file-local accessor. UNSURE-NAME
	// Case-sensitive compare up to the terminator; 1 when equal (PS2 String24::operator==, Object Control.cpp).
	int operator==(const String24& p_other) const
	{
		for (int i = 0; i < 0x18; i++) {
			if (p_other.Name[i] != Name[i]) {
				return 0;
			}

			if (!Name[i]) {
				break;
			}
		}

		return 1;
	}

	char Name[0x18]; // 0x00
};

// 0x80-byte file name, compared as 32 dwords.
// SIZE 0x80
struct sFileName {
	sFileName();                   // 0x4a2360: clear
	sFileName(const char* p_name); // 0x4a2320: clear and copy

	void MakeNameTemporary();                                        // append "~"
	char* GetFileExtension() const;                                       // extension (after the first '.'), or NULL
	void SetName(char* p_name);                      // clear and copy (assign)
	void GetSmallerName(String24& p_out);                          // base name: no directory, no extension, max 17 chars
	void ConvertToUpperCase();                                        // PS2 name: upper-case in place

	int operator==(const sFileName& p_other) const
	{
		const int* a = (const int*) Name;
		const int* b = (const int*) p_other.Name;
		for (; a < (const int*) (Name + sizeof(Name)); a++, b++) {
			if (*a != *b) {
				return 0;
			}
		}
		return 1;
	}

	// UNSURE-NAME: invented helper name.
	int EqualsNoCase(const sFileName& p_other) const
	{
		for (int i = 0;;) {
			char a = Name[i];
			char b = p_other.Name[i];
			if (a >= 'a' && a <= 'z') {
				a &= 0xdf;
			}
			if (b >= 'a' && b <= 'z') {
				b &= 0xdf;
			}
			if (a != b) {
				return 0;
			}
			if (!Name[i]) {
				return 1;
			}
			if (++i >= 0x80) {
				return 1;
			}
		}
	}

	char Name[0x80]; // 0x00
	int IsTemporary() const; // PS2, dead-stripped; STAND-IN body
	void MakeNamePermanent(); // PS2, dead-stripped; STAND-IN body
};

// A directory: a file name that files are looked up in (PS2 class; that it derives from sFileName is a guess).
// SIZE 0x80
struct sDirectoryName : public sFileName {
	void GetFileName(sFileName& p_out, const char* p_name); // p_out = this + "\\" + p_name
	void GetSmallerName(String24& p_out); // PS2, dead-stripped; STAND-IN body
	void SetName(const char* p_name);     // PS2, dead-stripped; STAND-IN body
};

// A file name kept in raw char[0x80] storage, read or assigned as an sFileName. Description records that are built
// on the stack keep their names this way (sInitGeneralStatic::m_model, sInitLegoUniqueBlocks): the original runs no
// sFileName constructor for them (0x404260 copies the model with rep movsd; sFileName() is out of line, 0x4a2360).
// Measured PC form,  UNSURE-NAME
inline sFileName& AsFileName(char* p_storage)
{
	return *(sFileName*) p_storage;
}


#endif // NAME_H
