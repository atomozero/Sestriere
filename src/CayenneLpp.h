/*
 * Copyright 2026, Sestriere Authors
 * All rights reserved. Distributed under the terms of the MIT license.
 *
 * CayenneLpp.h — reads the sensor values of a telemetry response, which are in
 * the Cayenne Low Power Payload format (header-only)
 */

#ifndef CAYENNELPP_H
#define CAYENNELPP_H

#include <stddef.h>
#include <stdint.h>


enum {
	LPP_LUMINOSITY		= 101,
	LPP_TEMPERATURE		= 103,
	LPP_HUMIDITY		= 104,
	LPP_PRESSURE		= 115,
	LPP_VOLTAGE			= 116,
	LPP_ALTITUDE		= 121,
	LPP_CONCENTRATION	= 125
};


struct LppType {
	uint8_t		type;
	uint8_t		size;		// Bytes of data
	uint16_t	divisor;	// 0: more than one value, skipped
	bool		isSigned;
	const char*	name;
	const char*	unit;
};


struct LppValue {
	uint8_t			channel;
	const LppType*	type;
	float			value;
};


static const LppType kLppTypes[] = {
	{0, 1, 1, false, "Digital input", ""},
	{1, 1, 1, false, "Digital output", ""},
	{2, 2, 100, true, "Analog input", ""},
	{3, 2, 100, true, "Analog output", ""},
	{100, 4, 1, false, "Sensor", ""},
	{LPP_LUMINOSITY, 2, 1, false, "Light", "lux"},
	{102, 1, 1, false, "Presence", ""},
	{LPP_TEMPERATURE, 2, 10, true, "Temperature", "\xC2\xB0" "C"},
	{LPP_HUMIDITY, 1, 2, false, "Humidity", "%"},
	{113, 6, 0, true, "Acceleration", ""},
	{LPP_PRESSURE, 2, 10, false, "Pressure", "hPa"},
	{LPP_VOLTAGE, 2, 100, false, "Voltage", "V"},
	{117, 2, 1000, false, "Current", "A"},
	{118, 4, 1, false, "Frequency", "Hz"},
	{120, 1, 1, false, "Percentage", "%"},
	{LPP_ALTITUDE, 2, 1, true, "Altitude", "m"},
	{LPP_CONCENTRATION, 2, 1, false, "CO2", "ppm"},
	{128, 2, 1, false, "Power", "W"},
	{130, 4, 1000, false, "Distance", "m"},
	{131, 4, 1000, false, "Energy", "kWh"},
	{132, 2, 1, false, "Direction", "\xC2\xB0"},
	{133, 4, 0, false, "Time", ""},
	{134, 6, 0, true, "Rotation", ""},
	{135, 3, 0, false, "Colour", ""},
	{136, 9, 0, true, "Position", ""},
	{142, 1, 1, false, "Switch", ""},
};


// Reads the next single value from offset on.  Returns false at the end, or at
// a type of unknown size.  Channel 0 is not used: the zeros at the end fill the
// last encrypted block.
inline bool
NextLppValue(const uint8_t* data, size_t length, size_t& offset, LppValue& out)
{
	while (offset + 2 <= length && data[offset] != 0) {
		const LppType* type = NULL;
		for (size_t i = 0; i < sizeof(kLppTypes) / sizeof(kLppTypes[0]); i++) {
			if (kLppTypes[i].type == data[offset + 1])
				type = &kLppTypes[i];
		}
		if (type == NULL || offset + 2 + type->size > length)
			return false;

		const uint8_t* bytes = data + offset + 2;
		out.channel = data[offset];
		out.type = type;
		offset += 2 + type->size;
		if (type->divisor == 0)
			continue;

		uint32_t raw = 0;
		for (uint8_t i = 0; i < type->size; i++)
			raw = (raw << 8) | bytes[i];
		double value = raw;
		if (type->isSigned && (bytes[0] & 0x80) != 0)
			value -= (double)(1ULL << (type->size * 8));
		out.value = (float)(value / type->divisor);
		return true;
	}
	return false;
}


#endif // CAYENNELPP_H
