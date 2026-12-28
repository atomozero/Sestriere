/*
 * test_message_format.cpp — room posts and path lengths
 */

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../MessageFormat.h"


int
main()
{
	uint8_t author[4];
	char post[32] = "\xf6\x00\x9c\x07" "ciao";
	assert(SplitRoomPost(post, 8, author, 4) == 4);
	assert(memcmp(author, "\xf6\x00\x9c\x07", 4) == 0);
	assert(strcmp(post, "ciao") == 0);

	char empty[8] = "abcd";
	assert(SplitRoomPost(empty, 4, author, 4) == 0 && empty[0] == '\0');
	assert(SplitRoomPost(empty, 3, author, 4) == -1);

	printf("test_message_format: all tests passed\n");
	return 0;
}
