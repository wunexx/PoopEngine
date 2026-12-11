#pragma once

#include "Simulation.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

class FluidRegions {
public:
	void Begin(Simulation& sim);

	uint32_t RegionOf(size_t index);
	float LevelPressure(uint32_t region, int y) const;
	float PoreDensity(size_t index, int y);
	bool IsSupported(size_t index);
	bool IsSoaked(size_t index);
	std::optional<float> GrainLoad(size_t index);
	int GrainDepth(size_t index);

	bool IsOpenAir(size_t index);
	uint32_t EnclosedAir(size_t index);

	size_t EnclosedSize(uint32_t region) const { return m_enclosed[region].last - m_enclosed[region].first; }
	size_t EnclosedCell(uint32_t region, size_t i) const { return m_enclosedCells[m_enclosed[region].first + i]; }

	std::optional<float> CachedPressure(uint32_t region) const;
	void CachePressure(uint32_t region, float pressure);

private:
	struct Region {
		int top = 0;
		int bottom = 0;
		size_t offset = 0;
		float anchor = 0.0f;
	};

	struct EnclosedRegion {
		size_t first = 0;
		size_t last = 0;
		bool pressureKnown = false;
		float pressure = 0.0f;
	};

	static constexpr uint8_t kSupported = 1;
	static constexpr uint8_t kSoaked = 2;
	static constexpr uint8_t kCovered = 4;

	Simulation* m_sim = nullptr;
	uint32_t m_stamp = 0;

	std::vector<uint32_t> m_labels;
	std::vector<uint32_t> m_labelStamp;
	std::vector<Region> m_regions;
	std::vector<size_t> m_regionCells;
	std::vector<float> m_rowDensity;
	std::vector<int> m_rowCells;
	std::vector<float> m_level;
	std::vector<float> m_levelDensity;

	std::vector<uint8_t> m_grains;
	std::vector<float> m_grainLoad;
	std::vector<int> m_grainDepth;
	std::vector<uint32_t> m_grainStamp;

	std::vector<int> m_skyTop;
	std::vector<uint32_t> m_skyStamp;

	std::vector<uint32_t> m_airStamp;
	std::vector<uint32_t> m_airRegion;
	std::vector<uint32_t> m_visited;
	uint32_t m_visitStamp = 0;
	std::vector<size_t> m_queue;
	std::vector<EnclosedRegion> m_enclosed;
	std::vector<size_t> m_enclosedCells;

	uint32_t Flood(size_t start);
	void BuildLevels(Region& region);
	void BuildColumn(int x);
	int SkyTop(int x);
	void Resolve(size_t start);
	bool IsFreeAir(size_t index) const;
	bool IsOpenFluid(size_t index) const;
};
