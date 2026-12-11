#pragma once

#include <vector>
#include <cstdint>

#include "Cell.h"
#include "Material.h"

class Simulation {
public:
	void Init(int width, int height);
	void Update(float dt);

	const std::vector<uint32_t>& GetColorGrid() const { return m_colorGrid; };

	int GetWidth() const { return m_width; }
	int GetHeight() const { return m_height; }

	size_t GetIndex(int x, int y) const;
	bool InBounds(int x, int y) const;

	int GetMaterial(int x, int y) const;
	bool SetMaterial(int x, int y, int materialId);
	void FillRect(int x0, int y0, int x1, int y1, int materialId);
	void FillCircle(int cx, int cy, int radius, int materialId);

	Cell& CellAt(size_t index) { return m_cells[index]; }
	uint32_t& ColorAt(size_t index) { return m_colorGrid[index]; }

	bool IsTerrainDirty() const { return m_terrainDirty; }
	void ClearTerrainDirty() { m_terrainDirty = false; }

private:
	int m_width = 0;
	int m_height = 0;

	std::vector<Cell> m_cells;
	std::vector<uint32_t> m_colorGrid;
	std::vector<uint32_t> m_updatedGrid;

	uint32_t m_frame = 0;
	bool m_sweepRightToLeft = false;
	bool m_terrainDirty = true;
	uint32_t m_rngState = 0x9E3779B9u;
	std::vector<float> m_flowProgress;
	std::vector<uint8_t> m_flowReady;

	uint32_t NextRandom();
	bool RandomBool() { return (NextRandom() & 1u) != 0; }
	void AdvanceFlow(float dt);

	void UpdateCell(int x, int y);

	void SwapCells(int x1, int y1, int x2, int y2);

	bool CanDisplace(int fromX, int fromY, int toX, int toY) const;
	bool IsBodyCell(int x, int y) const;

	bool TryMoveVertical(int x, int y, int dir);
	bool TryMoveDiagonal(int x, int y, int dir);
	bool TryMoveSideways(int x, int y);
};
