#pragma once

#include "Simulation.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class FluidRegions {
public:
	void Build(Simulation& sim);
	uint32_t At(size_t index) const { return m_labels[index]; }

private:
	std::vector<uint32_t> m_labels;
	std::vector<size_t> m_stack;
};
