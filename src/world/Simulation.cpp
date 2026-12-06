#include "Simulation.h"

#include <utility>

void Simulation::Init(int width, int height) {
	m_width = width;
	m_height = height;

	m_cells.assign((size_t)width * height, Cell{});
	m_colorGrid.assign((size_t)width * height, g_materials[0].color);
	m_updatedGrid.assign((size_t)width * height, 0);
	m_frame = 0;
	m_terrainDirty = true;

	const int SAND = 1, WATER = 2, STONE = 3, SMOKE = 4, OIL = 7;

	auto fillRect = [&](int x0, int y0, int x1, int y1, int material) {
		for (int y = y0; y < y1; y++) {
			for (int x = x0; x < x1; x++) {
				if (InBounds(x, y)) SetMaterial(x, y, material);
			}
		}
	};

	auto fillCircle = [&](int cx, int cy, int r, int material) {
		for (int y = -r; y <= r; y++) {
			for (int x = -r; x <= r; x++) {
				if (x * x + y * y <= r * r && InBounds(cx + x, cy + y)) SetMaterial(cx + x, cy + y, material);
			}
		}
	};

	int w = m_width;
	int h = m_height;

	fillRect(0, h - 8, w, h, STONE);

	fillRect(0, h * 3 / 4, w * 3 / 8, h - 8, SAND);

	int shelfY = h / 3;
	int shelfLeft = w / 16;
	int shelfRight = w / 4;
	int gap = (shelfLeft + shelfRight) / 2;
	fillRect(shelfLeft, shelfY, gap - 3, shelfY + 3, STONE);
	fillRect(gap + 3, shelfY, shelfRight, shelfY + 3, STONE);
	fillRect(shelfLeft, shelfY - 24, shelfLeft + 3, shelfY, STONE);
	fillRect(shelfRight - 3, shelfY - 24, shelfRight, shelfY, STONE);
	fillRect(shelfLeft + 3, shelfY - 20, shelfRight - 3, shelfY, SAND);

	int rampLeft = w * 3 / 8;
	int rampRight = w * 5 / 8;
	int rampTop = h * 3 / 10;
	int rampBottom = h * 3 / 4;
	for (int x = rampLeft; x < rampRight; x++) {
		int y = rampTop + (rampBottom - rampTop) * (x - rampLeft) / (rampRight - rampLeft);
		fillRect(x, y, x + 1, h - 8, STONE);
	}

	fillRect(rampRight, h * 4 / 5, w, h - 8, WATER);

	int tankLeft = w * 3 / 4;
	int tankRight = w - 4;
	int tankFloor = h / 4;
	fillRect(tankLeft, tankFloor, tankRight - 12, tankFloor + 3, STONE);
	fillRect(tankRight - 6, tankFloor, tankRight, tankFloor + 3, STONE);
	fillRect(tankLeft, tankFloor - 20, tankLeft + 3, tankFloor, STONE);
	fillRect(tankRight, tankFloor - 20, tankRight + 3, tankFloor + 3, STONE);
	fillRect(tankLeft + 3, tankFloor - 16, tankRight, tankFloor - 8, WATER);
	fillRect(tankLeft + 3, tankFloor - 8, tankRight, tankFloor, OIL);

	fillCircle(w / 2, h / 4, h / 12, STONE);

	fillCircle(w * 3 / 8, h / 8, 8, SMOKE);
}

size_t Simulation::GetIndex(int x, int y) const {
	return (size_t)y * m_width + x;
}

bool Simulation::InBounds(int x, int y) const {
	return x >= 0 && x < m_width && y >= 0 && y < m_height;
}

int Simulation::GetMaterial(int x, int y) const {
	if (!InBounds(x, y)) return -1;
	return m_cells[GetIndex(x, y)].material;
}

void Simulation::SetMaterial(int x, int y, int materialId) {
	if (!InBounds(x, y)) return;
	size_t idx = GetIndex(x, y);
	
	bool wasSolid = g_materials[m_cells[idx].material].state == MaterialState::Solid;
	bool isSolid = g_materials[materialId].state == MaterialState::Solid;

	if (wasSolid || isSolid) m_terrainDirty = true;
	m_cells[idx] = Cell{ (uint16_t)materialId };
	m_colorGrid[idx] = g_materials[materialId].color;
}

void Simulation::SwapCells(int x1, int y1, int x2, int y2) {
	size_t i1 = GetIndex(x1, y1);
	size_t i2 = GetIndex(x2, y2);
	std::swap(m_cells[i1], m_cells[i2]);
	std::swap(m_colorGrid[i1], m_colorGrid[i2]);
	m_updatedGrid[i1] = m_frame;
	m_updatedGrid[i2] = m_frame;
}

uint32_t Simulation::NextRandom() {
	uint32_t x = m_rngState;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	m_rngState = x;
	return x;
}

bool Simulation::CanDisplace(int fromX, int fromY, int toX, int toY) const {
	if (!InBounds(toX, toY)) return false;

	const Cell& from = m_cells[GetIndex(fromX, fromY)];
	const Cell& to = m_cells[GetIndex(toX, toY)];

	if (to.body != 0) return false;

	MaterialState toState = g_materials[to.material].state;

	if (toState == MaterialState::Air) return true;
	if (toState == MaterialState::Solid) return false;

	float fromDensity = g_materials[from.material].density;
	float toDensity = g_materials[to.material].density;
	return toY < fromY ? fromDensity < toDensity : fromDensity > toDensity;
}

bool Simulation::IsBodyCell(int x, int y) const {
	return InBounds(x, y) && m_cells[GetIndex(x, y)].body != 0;
}

bool Simulation::TryMoveVertical(int x, int y, int dir) {
	if (CanDisplace(x, y, x, y + dir)) {
		SwapCells(x, y, x, y + dir);
		return true;
	}

	return false;
}

bool Simulation::TryMoveDiagonal(int x, int y, int dir) {
	bool leftFirst = RandomBool();
	int dxs[2] = { leftFirst ? -1 : 1, leftFirst ? 1 : -1 };

	for (int dx : dxs) {
		if (IsBodyCell(x + dx, y) && IsBodyCell(x, y + dir)) continue;
		if (CanDisplace(x, y, x + dx, y + dir)) {
			SwapCells(x, y, x + dx, y + dir);
			return true;
		}
	}

	return false;
}

bool Simulation::TryMoveSideways(int x, int y) {
	bool leftFirst = RandomBool();
	int dxs[2] = { leftFirst ? -1 : 1, leftFirst ? 1 : -1 };

	for (int dx : dxs) {
		if (CanDisplace(x, y, x + dx, y)) {
			SwapCells(x, y, x + dx, y);
			return true;
		}
	}

	return false;
}

void Simulation::UpdateCell(int x, int y) {
	const Material& mat = g_materials[(size_t)GetMaterial(x, y)];

	switch (mat.state) {
		case MaterialState::Powder:
			if (TryMoveVertical(x, y, 1)) return;
			TryMoveDiagonal(x, y, 1);
			break;

		case MaterialState::Liquid:
			if(TryMoveVertical(x, y, 1)) return;
			if(TryMoveDiagonal(x, y, 1)) return;
			TryMoveSideways(x, y);
			break;

		case MaterialState::Gas:
			if (TryMoveVertical(x, y, -1)) return;
			if (TryMoveDiagonal(x, y, -1)) return;
			TryMoveSideways(x, y);
			break;

		default:
			break;
	}
}

void Simulation::Update(float dt) {
	(void)dt;
	m_frame++;

	int xStart = m_sweepRightToLeft ? m_width - 1 : 0;
	int xEnd = m_sweepRightToLeft ? -1 : m_width;
	int xStep = m_sweepRightToLeft ? -1 : 1;

	for (int y = m_height - 1; y >= 0; y--) {
		for (int x = xStart; x != xEnd; x += xStep) {
			size_t idx = GetIndex(x, y);
			const Cell& cell = m_cells[idx];
			if (cell.material == 0 || cell.body != 0 || m_updatedGrid[idx] == m_frame) continue;
			int id = cell.material;
			MaterialState state = g_materials[id].state;
			if (state == MaterialState::Powder || state == MaterialState::Liquid) {
				UpdateCell(x, y);
			}
		}
	}

	for (int y = 0; y < m_height; y++) {
		for (int x = xStart; x != xEnd; x += xStep) {
			size_t idx = GetIndex(x, y);
			const Cell& cell = m_cells[idx];
			if (cell.material == 0 || cell.body != 0 || m_updatedGrid[idx] == m_frame) continue;
			int id = cell.material;
			if (g_materials[id].state == MaterialState::Gas) UpdateCell(x, y);
		}
	}

	m_sweepRightToLeft = !m_sweepRightToLeft;
}

