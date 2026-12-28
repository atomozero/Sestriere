/*
 * Copyright 2026, Sestriere Authors
 * All rights reserved. Distributed under the terms of the MIT license.
 *
 * MessageFormat.h — small helpers for the text and the path length of
 * received messages (header-only)
 */

#ifndef MESSAGEFORMAT_H
#define MESSAGEFORMAT_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>


// Whether the bytes are text: UTF-8 without control characters other than
// tabs and line breaks.
inline bool
IsPlainText(const char* text, size_t length)
{
	const uint8_t* bytes = (const uint8_t*)text;
	size_t i = 0;
	while (i < length) {
		uint8_t c = bytes[i++];
		if (c < 0x80) {
			if ((c < 0x20 && c != '\t' && c != '\n' && c != '\r') || c == 0x7f)
				return false;
			continue;
		}

		int more;
		uint32_t code;
		uint32_t smallest;
		if ((c & 0xe0) == 0xc0) {
			more = 1;
			code = c & 0x1f;
			smallest = 0x80;
		} else if ((c & 0xf0) == 0xe0) {
			more = 2;
			code = c & 0x0f;
			smallest = 0x800;
		} else if ((c & 0xf8) == 0xf0) {
			more = 3;
			code = c & 0x07;
			smallest = 0x10000;
		} else
			return false;

		for (; more > 0; more--) {
			if (i >= length || (bytes[i] & 0xc0) != 0x80)
				return false;
			code = (code << 6) | (bytes[i++] & 0x3f);
		}
		if (code < smallest || code > 0x10ffff
			|| (code >= 0xd800 && code <= 0xdfff))
			return false;
	}
	return true;
}



// Splits the content of a room post: the room server puts the first bytes of
// the author's key before the text.  Returns the length of the text and moves
// it to the start of the buffer, or -1 if the content is too short.
inline ssize_t
SplitRoomPost(char* content, size_t length, uint8_t* author, size_t authorSize)
{
	if (length < authorSize)
		return -1;
	memcpy(author, content, authorSize);
	memmove(content, content + authorSize, length - authorSize);
	content[length - authorSize] = '\0';
	return length - authorSize;
}



// The length of a path is sent as the number of hops in the lower six bits and
// the size of the hash of each hop, less one, in the upper two.  0xff stands
// for a direct message, or for a contact without a known path.
const uint8_t kNoPath = 0xff;


inline uint8_t
PathHops(uint8_t pathLength)
{
	return pathLength == kNoPath ? kNoPath : pathLength & 0x3f;
}


inline uint8_t
PathHashSize(uint8_t pathLength)
{
	return (pathLength >> 6) + 1;
}



// Bytes for each hop in trace data: the lower two bits of its flags
inline uint8_t
TraceHopSize(uint8_t flags)
{
	return 1 << (flags & 3);
}


#endif // MESSAGEFORMAT_H
