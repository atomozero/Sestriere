/*
 * test_smaz.cpp — reading the compressed messages of older versions
 */

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../Smaz.h"


static bool
Decodes(const char* message, size_t length, const char* expected)
{
	char out[256];
	int size = SmazDecodeMessage(message, length, out, sizeof(out));
	if (expected == NULL)
		return size == 0;
	return size == (int)strlen(expected) && strcmp(out, expected) == 0;
}


int
main()
{
	// "This is a test of the radio", as sent by Sestriere 2.1
	static const char kCompressed[] = "s:\376\124\114\070\254\016\066\043\042\001\275\350\220";
	assert(Decodes(kCompressed, sizeof(kCompressed) - 1,
		"This is a test of the radio"));

	// Written by hand in another program
	assert(Decodes("s:ok", 4, NULL));
	assert(Decodes("s: see you at five", 18, NULL));
	assert(Decodes("s:perch\xc3\xa9", 9, NULL));
	assert(Decodes("s:", 2, NULL));
	assert(Decodes("hello", 5, NULL));

	// Cut in the middle of a run of literal bytes
	assert(Decodes("s:\xff\x09" "ab", 6, NULL));

	assert(IsPlainText("citt\xc3\xa0 \xf0\x9f\x98\x80\n", 12));
	assert(!IsPlainText("\xc3", 1));
	assert(!IsPlainText("\xc0\xaf", 2));
	assert(!IsPlainText("\xed\xa0\x80", 3));
	assert(!IsPlainText("a\0b", 3));

	printf("test_smaz: all tests passed\n");
	return 0;
}
