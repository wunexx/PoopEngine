#pragma once

#include <cstdint>

enum CellFlag : uint8_t {
	CellFlag_None = 0,
	CellFlag_Burning = 1 << 0,
};

struct Cell {
	uint16_t material = 0;
	uint16_t body = 0;
	uint8_t flags = 0;
	uint8_t life = 0;
};
