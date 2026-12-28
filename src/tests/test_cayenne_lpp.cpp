/*
 * test_cayenne_lpp.cpp — sensor values of a telemetry response
 */

#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../CayenneLpp.h"


static bool
Is(const LppValue& value, uint8_t channel, const char* name, float expected)
{
	return value.channel == channel && strcmp(value.type->name, name) == 0
		&& fabsf(value.value - expected) < 0.001f;
}


int
main()
{
	static const uint8_t data[] = {
		1, 116, 0x01, 0x9b,				// 4.11 V
		1, 136, 1, 2, 3, 4, 5, 6, 7, 8, 9,	// position, skipped
		2, 103, 0xff, 0xd3,				// -4.5 degrees
		2, 104, 0x7d,					// 62.5 %
		2, 115, 0x27, 0x94,				// 1013.2 hPa
		3, 121, 0xff, 0xfe,				// -2 m
		3, 250, 1, 2					// unknown
	};
	size_t offset = 0;
	LppValue value;
	assert(NextLppValue(data, sizeof(data), offset, value));
	assert(Is(value, 1, "Voltage", 4.11f));
	assert(NextLppValue(data, sizeof(data), offset, value));
	assert(Is(value, 2, "Temperature", -4.5f));
	assert(NextLppValue(data, sizeof(data), offset, value));
	assert(Is(value, 2, "Humidity", 62.5f));
	assert(NextLppValue(data, sizeof(data), offset, value));
	assert(Is(value, 2, "Pressure", 1013.2f));
	assert(NextLppValue(data, sizeof(data), offset, value));
	assert(Is(value, 3, "Altitude", -2));
	assert(!NextLppValue(data, sizeof(data), offset, value));

	// Filled with zeros
	static const uint8_t padded[] = {1, 116, 0x01, 0x9b, 0, 0, 0, 0, 0, 0, 0, 0};
	offset = 0;
	assert(NextLppValue(padded, sizeof(padded), offset, value));
	assert(!NextLppValue(padded, sizeof(padded), offset, value));

	// Cut off, empty
	offset = 0;
	assert(!NextLppValue(data, 3, offset, value));
	offset = 0;
	assert(!NextLppValue(data, 0, offset, value));

	printf("test_cayenne_lpp: all tests passed\n");
	return 0;
}
