/*
 * Copyright 2025, Sestriere Authors
 * All rights reserved. Distributed under the terms of the MIT license.
 *
 * Smaz.h — reads messages compressed with SMAZ (header-only)
 *
 * Based on the SMAZ algorithm by Salvatore Sanfilippo (antirez),
 * originally licensed under BSD. Adapted for C++ / Haiku.
 * See: https://github.com/antirez/smaz
 */

#ifndef _SMAZ_H
#define _SMAZ_H

#include <string.h>

#include "MessageFormat.h"


static const char* kSmazRcb[254] = {
" ", "the", "e", "t", "a", "of", "o", "and", "i", "n", "s", "e ", "r", " th",
" t", "in", "he", "th", "h", "he ", "to", "\r\n", "l", "s ", "d", " a", "an",
"er", "c", " o", "d ", "on", " of", "re", "of ", "t ", ", ", "is", "u", "at",
"   ", "n ", "or", "which", "f", "m", "as", "it", "that", "\n", "was", "en",
"  ", " w", "es", " an", " i", "\r", "f ", "g", "p", "nd", " s", "nd ", "ed ",
"w", "ed", "http://", "for", "te", "ing", "y ", "The", " c", "ti", "r ", "his",
"st", " in", "ar", "nt", ",", " to", "y", "ng", " h", "with", "le", "al", "to ",
"b", "ou", "be", "were", " b", "se", "o ", "ent", "ha", "ng ", "their", "\"",
"hi", "from", " f", "in ", "de", "ion", "me", "v", ".", "ve", "all", "re ",
"ri", "ro", "is ", "co", "f t", "are", "ea", ". ", "her", " m", "er ", " p",
"es ", "by", "they", "di", "ra", "ic", "not", "s, ", "d t", "at ", "ce", "la",
"h ", "ne", "as ", "tio", "on ", "n t", "io", "we", " a ", "om", ", a", "s o",
"ur", "li", "ll", "ch", "had", "this", "e t", "g ", "e\r\n", " wh", "ere",
" co", "e o", "a ", "us", " d", "ss", "\n\r\n", "\r\n\r", "=\"", " be", " e",
"s a", "ma", "one", "t t", "or ", "but", "el", "so", "l ", "e s", "s,", "no",
"ter", " wa", "iv", "ho", "e a", " r", "hat", "s t", "ns", "ch ", "wh", "tr",
"ut", "/", "have", "ly ", "ta", " ha", " on", "tha", "-", " l", "ati", "en ",
"pe", " re", "there", "ass", "si", " fo", "wa", "ec", "our", "who", "its", "z",
"fo", "rs", ">", "ot", "un", "<", "im", "th ", "nc", "ate", "><", "ver", "ad",
" we", "ly", "ee", " n", "id", " cl", "ac", "il", "</", "rt", " wi", "div",
"e, ", " it", "whi", " ma", "ge", "x", "e c", "men", ".com"
};


// Prefix of the compressed messages.  Sestriere does not send them any more:
// other programs show the compressed bytes, and the firmware ends a message at
// its first zero byte and drops what is not UTF-8.
static const char kSmazPrefix[] = "s:";
static const size_t kSmazPrefixLen = 2;


inline bool
SmazIsCompressed(const char* text)
{
	return text != NULL && text[0] == 's' && text[1] == ':';
}


inline int
SmazDecompress(const char* in, int inlen, char* out, int outlen)
{
	const unsigned char* c = (const unsigned char*)in;
	char* _out = out;
	int _outlen = outlen;

	while (inlen > 0) {
		if (*c == 254) {
			if (inlen < 2)
				return _outlen + 1;
			if (outlen < 1)
				return _outlen + 1;
			*out = (char)*(c + 1);
			out++;
			outlen--;
			c += 2;
			inlen -= 2;
		} else if (*c == 255) {
			if (inlen < 2)
				return _outlen + 1;
			int len = (int)*(c + 1) + 1;
			if (inlen < 2 + len)
				return _outlen + 1;
			if (outlen < len)
				return _outlen + 1;
			memcpy(out, c + 2, len);
			out += len;
			outlen -= len;
			c += 2 + len;
			inlen -= 2 + len;
		} else {
			const char* s = kSmazRcb[*c];
			int len = (int)strlen(s);
			if (outlen < len)
				return _outlen + 1;
			memcpy(out, s, len);
			out += len;
			outlen -= len;
			c++;
			inlen--;
		}
	}
	return (int)(out - _out);
}


// Decodes a message that starts with "s:" into out, which is terminated.
// Returns the length, or 0 if the message is not compressed.  Compressed bytes
// are hardly ever plain text, while somebody can well write "s:ok".
inline int
SmazDecodeMessage(const char* text, size_t length, char* out, size_t outSize)
{
	if (length <= kSmazPrefixLen || !SmazIsCompressed(text)
		|| IsPlainText(text, length))
		return 0;

	int decoded = SmazDecompress(text + kSmazPrefixLen,
		(int)(length - kSmazPrefixLen), out, (int)outSize - 1);
	if (decoded <= 0 || decoded >= (int)outSize || !IsPlainText(out, decoded))
		return 0;
	out[decoded] = '\0';
	return decoded;
}


#endif // _SMAZ_H
