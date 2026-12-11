#include "Simulation.h"

#include <algorithm>
#include <cstdint>
#include <utility>

void Simulation::Init(int width, int height) {
	m_width = width;
	m_height = height;

	m_cells.assign((size_t)width * height, Cell{});
	m_colorGrid.assign((size_t)width * height, g_materials[0].color);
	m_updatedGrid.assign((size_t)width * height, 0);
	m_frame = 0;
	m_terrainDirty = true;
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

bool Simulation::SetMaterial(int x, int y, int materialId) {
	if (!InBounds(x, y) || materialId < 0 || (size_t)materialId >= g_materials.Size()) return false;
	size_t idx = GetIndex(x, y);
	if (m_cells[idx].body != 0) return false;

	bool wasSolid = g_materials[m_cells[idx].material].state == MaterialState::Solid;
	bool isSolid = g_materials[materialId].state == MaterialState::Solid;

	if (wasSolid || isSolid) m_terrainDirty = true;
	m_cells[idx] = Cell{ (uint16_t)materialId };
	m_colorGrid[idx] = g_materials[materialId].color;
	return true;
}

void Simulation::FillRect(int x0, int y0, int x1, int y1, int materialId) {
	int left = std::max(x0, 0);
	int top = std::max(y0, 0);
	int right = std::min(x1, m_width);
	int bottom = std::min(y1, m_height);

	for (int y = top; y < bottom; y++) {
		for (int x = left; x < right; x++) {
			SetMaterial(x, y, materialId);
		}
	}
}

void Simulation::FillCircle(int cx, int cy, int radius, int materialId) {
	if (radius < 0) return;

	int64_t r = radius;
	int left = (int)std::max<int64_t>((int64_t)cx - r, 0);
	int top = (int)std::max<int64_t>((int64_t)cy - r, 0);
	int right = (int)std::min<int64_t>((int64_t)cx + r, m_width - 1);
	int bottom = (int)std::min<int64_t>((int64_t)cy + r, m_height - 1);

	for (int y = top; y <= bottom; y++) {
		for (int x = left; x <= right; x++) {
			int64_t dx = (int64_t)x - cx;
			int64_t dy = (int64_t)y - cy;
			if (dx * dx + dy * dy <= r * r) SetMaterial(x, y, materialId);
		}
	}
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
	if (toState == MaterialState::Powder && g_materials[from.material].state == MaterialState::Liquid) return false;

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

void Simulation::AdvanceFlow(float dt) {
	m_flowProgress.resize(g_materials.Size(), 0.0f);
	m_flowReady.resize(g_materials.Size(), 1);

	for (size_t id = 0; id < g_materials.Size(); id++) {
		float speed = g_materials[id].fallSpeed;
		if (speed <= 0.0f) {
			m_flowReady[id] = 1;
			continue;
		}

		m_flowProgress[id] += speed * dt;
		m_flowReady[id] = m_flowProgress[id] >= 1.0f;
		if (m_flowReady[id]) m_flowProgress[id] = std::min(m_flowProgress[id] - 1.0f, 1.0f);
	}
}

void Simulation::UpdateCell(int x, int y) {
	size_t id = (size_t)GetMaterial(x, y);
	if (!m_flowReady[id]) return;
	const Material& mat = g_materials[id];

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
	m_frame++;
	AdvanceFlow(dt);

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

