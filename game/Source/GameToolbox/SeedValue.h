#pragma once

// GD's three-int seed value (random = value + seed, seed, value): the value is read back as random - seed
struct SeedValueRSV
{
	int random = 0, seed = 0, val = 0;

	SeedValueRSV() = default;
	SeedValueRSV(int value, int seed) : random(value + seed), seed(seed), val(value) {}

	SeedValueRSV& operator=(int value)
	{
		val = value;
		random = value + seed;
		return *this;
	}
	int value() const { return random - seed; }
	operator int() const { return value(); }
};
