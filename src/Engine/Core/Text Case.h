#ifndef TEXTCASE_H
#define TEXTCASE_H

// PORT: the case-blind comparisons and case changes of Microsoft's C runtime (stricmp, strnicmp, strupr, strlwr), which
// other systems do not have. As there in the "C" locale, which the game never leaves: only A to Z have a case.

inline char CharToLower(char p_c)
{
	return p_c >= 'A' && p_c <= 'Z' ? p_c + ('a' - 'A') : p_c;
}

inline char CharToUpper(char p_c)
{
	return p_c >= 'a' && p_c <= 'z' ? p_c - ('a' - 'A') : p_c;
}

// Negative, 0 or positive, comparing in lower case.
inline int StrNCompareNoCase(const char* p_a, const char* p_b, unsigned int p_count)
{
	for (; p_count; p_count--, p_a++, p_b++) {
		unsigned char a = (unsigned char) CharToLower(*p_a);
		unsigned char b = (unsigned char) CharToLower(*p_b);
		if (a != b) {
			return a - b;
		}
		if (!a) {
			break;
		}
	}
	return 0;
}

inline int StrCompareNoCase(const char* p_a, const char* p_b)
{
	return StrNCompareNoCase(p_a, p_b, ~0u);
}

inline char* StrToUpper(char* p_text)
{
	for (char* c = p_text; *c; c++) {
		*c = CharToUpper(*c);
	}
	return p_text;
}

inline char* StrToLower(char* p_text)
{
	for (char* c = p_text; *c; c++) {
		*c = CharToLower(*c);
	}
	return p_text;
}

#endif // TEXTCASE_H
