#include "FluidRegions.h"

#include "Material.h"
#include "PhysicsUnits.h"

#include <algorithm>

static const int kDirs[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };

void FluidRegions::Begin(Simulation& sim) {
	m_sim = &sim;

	size_t cellCount = (size_t)sim.GetWidth() * sim.GetHeight();
	if (m_labels.size() != cellCount) {
		m_labels.assign(cellCount, 0);
		m_labelStamp.assign(cellCount, 0);
		m_grains.assign(cellCount, 0);
		m_grainLoad.assign(cellCount, 0.0f);
		m_grainDepth.assign(cellCount, 0);
		m_airStamp.assign(cellCount, 0);
		m_airRegion.assign(cellCount, 0);
		m_visited.assign(cellCount, 0);
		m_grainStamp.assign((size_t)sim.GetWidth(), 0);
		m_skyStamp.assign((size_t)sim.GetWidth(), 0);
		m_skyTop.assign((size_t)sim.GetWidth(), 0);
		m_stamp = 0;
		m_visitStamp = 0;
	}

	m_stamp++;
	m_regions.assign(1, Region{});
	m_level.clear();
	m_levelDensity.clear();
	m_enclosed.assign(1, EnclosedRegion{});
	m_enclosedCells.clear();
}

bool FluidRegions::IsFreeAir(size_t index) const {
	const Cell& cell = m_sim->CellAt(index);
	return cell.body == 0 && g_materials[cell.material].state == MaterialState::Air;
}

bool FluidRegions::IsOpenFluid(size_t index) const {
	const Cell& cell = m_sim->CellAt(index);
	return cell.body == 0 && IsFluid(g_materials[cell.material]);
}

uint32_t FluidRegions::RegionOf(size_t index) {
	if (m_labelStamp[index] == m_stamp) return m_labels[index];
	if (!IsOpenFluid(index)) return 0;
	return Flood(index);
}

uint32_t FluidRegions::Flood(size_t start) {
	Simulation& sim = *m_sim;
	int width = sim.GetWidth();
	uint32_t label = (uint32_t)m_regions.size();

	Region region;
	region.top = region.bottom = (int)(start / width);

	m_regionCells.clear();
	m_regionCells.push_back(start);
	m_labels[start] = label;
	m_labelStamp[start] = m_stamp;

	for (size_t head = 0; head < m_regionCells.size(); head++) {
		size_t index = m_regionCells[head];
		int x = (int)(index % width);
		int y = (int)(index / width);
		region.top = std::min(region.top, y);
		region.bottom = std::max(region.bottom, y);

		for (const auto& dir : kDirs) {
			int nx = x + dir[0];
			int ny = y + dir[1];
			if (!sim.InBounds(nx, ny)) continue;

			size_t neighbor = sim.GetIndex(nx, ny);
			if (m_labelStamp[neighbor] == m_stamp || !IsOpenFluid(neighbor)) continue;

			m_labels[neighbor] = label;
			m_labelStamp[neighbor] = m_stamp;
			m_regionCells.push_back(neighbor);
		}
	}

	BuildLevels(region);
	m_regions.push_back(region);
	return label;
}

void FluidRegions::BuildLevels(Region& region) {
	Simulation& sim = *m_sim;
	int width = sim.GetWidth();
	size_t span = (size_t)(region.bottom - region.top + 1);
	region.offset = m_level.size();

	m_rowDensity.assign(span, 0.0f);
	m_rowCells.assign(span, 0);

	float surfaceLevel = 0.0f;
	int surfaces = 0;

	for (size_t index : m_regionCells) {
		const Material& material = g_materials[sim.CellAt(index).material];
		if (material.state == MaterialState::Powder) continue;

		int y = (int)(index / width);
		size_t row = (size_t)(y - region.top);
		m_rowDensity[row] += material.density * kDensityScale;
		m_rowCells[row]++;
	}

	float level = 0.0f;
	float density = 0.0f;
	for (size_t row = 0; row < span; row++) {
		m_level.push_back(level);
		if (m_rowCells[row] > 0) density = m_rowDensity[row] / (float)m_rowCells[row];
		m_levelDensity.push_back(density);
		level += density;
	}

	for (size_t index : m_regionCells) {
		const Material& material = g_materials[sim.CellAt(index).material];
		if (material.state == MaterialState::Powder) continue;

		int y = (int)(index / width);
		bool open = y == 0;
		if (!open) {
			size_t above = index - (size_t)width;
			open = IsFreeAir(above) && IsOpenAir(above);
		}
		if (!open) continue;

		surfaceLevel += m_level[region.offset + (size_t)(y - region.top)];
		surfaces++;
	}

	region.anchor = surfaces > 0 ? surfaceLevel / (float)surfaces : 0.0f;
}

float FluidRegions::LevelPressure(uint32_t label, int y) const {
	if (label == 0 || label >= m_regions.size()) return 0.0f;

	const Region& region = m_regions[label];
	int row = std::clamp(y, region.top, region.bottom) - region.top;
	return std::max(0.0f, m_level[region.offset + (size_t)row] - region.anchor);
}

float FluidRegions::PoreDensity(size_t index, int y) {
	if (!IsSoaked(index)) return 0.0f;

	uint32_t label = RegionOf(index);
	if (label == 0) return 0.0f;

	const Region& region = m_regions[label];
	int row = std::clamp(y, region.top, region.bottom) - region.top;
	return m_levelDensity[region.offset + (size_t)row];
}

void FluidRegions::BuildColumn(int x) {
	Simulation& sim = *m_sim;
	int height = sim.GetHeight();
	m_grainStamp[(size_t)x] = m_stamp;

	bool below = true;
	for (int y = height - 1; y >= 0; y--) {
		size_t index = sim.GetIndex(x, y);
		const Cell& cell = sim.CellAt(index);
		MaterialState state = g_materials[cell.material].state;
		m_grains[index] = 0;

		if (cell.body != 0 || state == MaterialState::Solid) {
			below = true;
			continue;
		}

		below = below && state == MaterialState::Powder;
		if (below) m_grains[index] |= kSupported;
	}

	bool soaked = false;
	for (int y = 0; y < height; y++) {
		size_t index = sim.GetIndex(x, y);
		const Cell& cell = sim.CellAt(index);
		if (cell.body != 0) continue;

		MaterialState state = g_materials[cell.material].state;
		if (state == MaterialState::Liquid) soaked = true;
		else if (state != MaterialState::Powder) soaked = false;
		else if (soaked) m_grains[index] |= kSoaked;
	}

	float load = 0.0f;
	int depth = 0;
	bool covered = false;
	for (int y = 0; y < height; y++) {
		size_t index = sim.GetIndex(x, y);
		m_grainLoad[index] = load;
		m_grainDepth[index] = depth;
		if (covered) m_grains[index] |= kCovered;

		const Cell& cell = sim.CellAt(index);
		const Material& material = g_materials[cell.material];

		if (cell.body == 0 && material.state == MaterialState::Powder) {
			load += std::max(0.0f, material.density * kDensityScale - PoreDensity(index, y));
			depth++;
			continue;
		}

		load = 0.0f;
		depth = 0;
		covered = cell.body != 0 || material.state == MaterialState::Solid;
	}
}

std::optional<float> FluidRegions::GrainLoad(size_t index) {
	int x = (int)(index % m_sim->GetWidth());
	if (m_grainStamp[(size_t)x] != m_stamp) BuildColumn(x);
	if ((m_grains[index] & kCovered) != 0) return std::nullopt;
	return m_grainLoad[index];
}

int FluidRegions::GrainDepth(size_t index) {
	int x = (int)(index % m_sim->GetWidth());
	if (m_grainStamp[(size_t)x] != m_stamp) BuildColumn(x);
	return m_grainDepth[index];
}

bool FluidRegions::IsSupported(size_t index) {
	int x = (int)(index % m_sim->GetWidth());
	if (m_grainStamp[(size_t)x] != m_stamp) BuildColumn(x);
	return (m_grains[index] & kSupported) != 0;
}

bool FluidRegions::IsSoaked(size_t index) {
	int x = (int)(index % m_sim->GetWidth());
	if (m_grainStamp[(size_t)x] != m_stamp) BuildColumn(x);
	return (m_grains[index] & kSoaked) != 0;
}

int FluidRegions::SkyTop(int x) {
	if (m_skyStamp[(size_t)x] == m_stamp) return m_skyTop[(size_t)x];

	int y = 0;
	while (y < m_sim->GetHeight() && IsFreeAir(m_sim->GetIndex(x, y))) y++;

	m_skyStamp[(size_t)x] = m_stamp;
	m_skyTop[(size_t)x] = y;
	return y;
}

void FluidRegions::Resolve(size_t start) {
	Simulation& sim = *m_sim;
	int width = sim.GetWidth();
	m_visitStamp++;
	m_queue.clear();
	m_queue.push_back(start);
	m_visited[start] = m_visitStamp;

	bool open = false;

	for (size_t head = 0; head < m_queue.size(); head++) {
		size_t index = m_queue[head];
		int x = (int)(index % width);
		int y = (int)(index / width);

		if (y < SkyTop(x) || (m_airStamp[index] == m_stamp && m_airRegion[index] == 0)) {
			open = true;
			break;
		}

		for (const auto& dir : kDirs) {
			int nx = x + dir[0];
			int ny = y + dir[1];
			if (!sim.InBounds(nx, ny)) continue;

			size_t neighbor = sim.GetIndex(nx, ny);
			if (m_visited[neighbor] == m_visitStamp || !IsFreeAir(neighbor)) continue;

			m_visited[neighbor] = m_visitStamp;
			m_queue.push_back(neighbor);
		}
	}

	uint32_t region = 0;
	if (!open) {
		region = (uint32_t)m_enclosed.size();
		EnclosedRegion enclosed;
		enclosed.first = m_enclosedCells.size();
		m_enclosedCells.insert(m_enclosedCells.end(), m_queue.begin(), m_queue.end());
		enclosed.last = m_enclosedCells.size();
		m_enclosed.push_back(enclosed);
	}

	for (size_t index : m_queue) {
		m_airStamp[index] = m_stamp;
		m_airRegion[index] = region;
	}
}

uint32_t FluidRegions::EnclosedAir(size_t index) {
	int width = m_sim->GetWidth();
	if ((int)(index / width) < SkyTop((int)(index % width))) return 0;
	if (m_airStamp[index] != m_stamp) Resolve(index);
	return m_airRegion[index];
}

bool FluidRegions::IsOpenAir(size_t index) {
	return EnclosedAir(index) == 0;
}

std::optional<float> FluidRegions::CachedPressure(uint32_t region) const {
	if (!m_enclosed[region].pressureKnown) return std::nullopt;
	return m_enclosed[region].pressure;
}

void FluidRegions::CachePressure(uint32_t region, float pressure) {
	m_enclosed[region].pressureKnown = true;
	m_enclosed[region].pressure = pressure;
}
