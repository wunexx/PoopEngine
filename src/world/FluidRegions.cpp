#include "FluidRegions.h"

#include "Material.h"

static bool IsOpenFluid(Simulation& sim, size_t index) {
	const Cell& cell = sim.CellAt(index);
	return cell.body == 0 && IsFluid(g_materials[cell.material]);
}

void FluidRegions::Build(Simulation& sim) {
	int width = sim.GetWidth();
	int height = sim.GetHeight();
	m_labels.assign((size_t)width * height, 0);

	static const int dirs[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
	uint32_t next = 0;

	for (size_t start = 0; start < m_labels.size(); start++) {
		if (m_labels[start] != 0 || !IsOpenFluid(sim, start)) continue;

		next++;
		m_labels[start] = next;
		m_stack.clear();
		m_stack.push_back(start);

		while (!m_stack.empty()) {
			size_t index = m_stack.back();
			m_stack.pop_back();

			int x = (int)(index % width);
			int y = (int)(index / width);

			for (const auto& dir : dirs) {
				int nx = x + dir[0];
				int ny = y + dir[1];
				if (!sim.InBounds(nx, ny)) continue;

				size_t neighbor = sim.GetIndex(nx, ny);
				if (m_labels[neighbor] != 0 || !IsOpenFluid(sim, neighbor)) continue;

				m_labels[neighbor] = next;
				m_stack.push_back(neighbor);
			}
		}
	}
}
