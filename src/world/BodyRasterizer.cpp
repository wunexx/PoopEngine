#include "BodyRasterizer.h"

#include "Material.h"
#include "PhysicsUnits.h"

#include <box2d/box2d.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

static constexpr float kRedrawThreshold = 0.5f;
static constexpr size_t kFillSearchLimit = 4096;
static const int kSearchDirs[4][2] = { { 0, -1 }, { -1, 0 }, { 1, 0 }, { 0, 1 } };

void BodyRasterizer::RemoveBodies(std::vector<RigidBody>& bodies, Simulation& sim) {
	uint32_t airColor = g_materials[0].color;
	m_vacated.clear();

	for (RigidBody& rb : bodies) {
		for (const PlacedCell& placed : rb.placedCells) {
			Cell& cell = sim.CellAt(placed.index);
			if (cell.body != rb.id) continue;
			cell = Cell{};
			sim.ColorAt(placed.index) = airColor;
			m_vacated.push_back(placed.index);
		}
		rb.placedCells.clear();
	}
}

void BodyRasterizer::WriteBodies(std::vector<RigidBody>& bodies, Simulation& sim) {
	for (RigidBody& rb : bodies) {
		m_displaced.clear();
		WriteBody(rb, sim);

		for (const Displaced& displaced : m_displaced) {
			if (!Displace(sim, displaced, rb.id)) {
				Restore(rb, sim, displaced);
			}
		}
	}

	for (size_t hole : m_vacated) {
		const Cell& cell = sim.CellAt(hole);
		if (cell.body == 0 && g_materials[cell.material].state == MaterialState::Air) {
			Fill(sim, hole);
		}
	}
}

static b2Transform DrawTransform(RigidBody& rb, b2Transform actual) {
	float halfW = rb.width * 0.5f;
	float halfH = rb.height * 0.5f;
	float radius = std::sqrt(halfW * halfW + halfH * halfH);

	b2Vec2 moved = b2Sub(actual.p, rb.drawTransform.p);
	float shift = std::sqrt(moved.x * moved.x + moved.y * moved.y) * kPixelsPerMeter;
	float turn = std::fabs(b2RelativeAngle(actual.q, rb.drawTransform.q)) * radius;

	if (!rb.drawn || shift + turn > kRedrawThreshold) {
		rb.drawTransform = actual;
		rb.drawn = true;
	}

	return rb.drawTransform;
}

void BodyRasterizer::WriteBody(RigidBody& rb, Simulation& sim) {
	b2Transform actual = b2Body_GetTransform(rb.body);
	b2Transform xf = DrawTransform(rb, actual);
	float px = xf.p.x * kPixelsPerMeter;
	float py = xf.p.y * kPixelsPerMeter;
	float c = xf.q.c;
	float s = xf.q.s;

	float ax = actual.p.x * kPixelsPerMeter;
	float ay = actual.p.y * kPixelsPerMeter;
	float ac = actual.q.c;
	float as = actual.q.s;

	float halfW = rb.width * 0.5f;
	float halfH = rb.height * 0.5f;
	float extentX = std::fabs(c) * halfW + std::fabs(s) * halfH;
	float extentY = std::fabs(s) * halfW + std::fabs(c) * halfH;

	int minX = (int)std::floor(px - extentX);
	int maxX = (int)std::ceil(px + extentX);
	int minY = (int)std::floor(py - extentY);
	int maxY = (int)std::ceil(py + extentY);

	for (int gy = minY; gy <= maxY; gy++) {
		for (int gx = minX; gx <= maxX; gx++) {
			if (!sim.InBounds(gx, gy)) continue;

			float dx = gx + 0.5f - px;
			float dy = gy + 0.5f - py;
			float lx = c * dx + s * dy + halfW;
			float ly = -s * dx + c * dy + halfH;

			int ix = (int)std::floor(lx);
			int iy = (int)std::floor(ly);
			if (ix < 0 || iy < 0 || ix >= rb.width || iy >= rb.height) continue;

			size_t local = (size_t)iy * rb.width + ix;
			uint16_t material = rb.materials[local];
			if (material == 0) continue;

			size_t idx = sim.GetIndex(gx, gy);
			Cell& target = sim.CellAt(idx);
			if (target.body != 0) continue;

			const Material& existing = g_materials[target.material];
			if (existing.state == MaterialState::Solid) continue;
			if (IsFluid(existing)) {
				m_displaced.push_back({ idx, target, sim.ColorAt(idx) });
			}

			float cx = ix + 0.5f - halfW;
			float cy = iy + 0.5f - halfH;
			rb.placedCells.push_back({ idx, ax + ac * cx - as * cy, ay + as * cx + ac * cy });

			target = Cell{ material, rb.id };
			sim.ColorAt(idx) = rb.colors[local];
		}
	}
}

template <typename Visitor>
void BodyRasterizer::Search(Simulation& sim, size_t start, size_t limit, Visitor visit) {
	size_t cellCount = (size_t)sim.GetWidth() * sim.GetHeight();
	if (m_visited.size() != cellCount) {
		m_visited.assign(cellCount, 0);
		m_visitStamp = 0;
	}
	m_visitStamp++;

	m_queue.clear();
	m_queue.push_back(start);
	m_visited[start] = m_visitStamp;

	int width = sim.GetWidth();

	for (size_t head = 0; head < m_queue.size() && head < limit; head++) {
		int x = (int)(m_queue[head] % width);
		int y = (int)(m_queue[head] / width);

		for (const auto& dir : kSearchDirs) {
			int nx = x + dir[0];
			int ny = y + dir[1];
			if (!sim.InBounds(nx, ny)) continue;

			size_t next = sim.GetIndex(nx, ny);
			if (m_visited[next] == m_visitStamp) continue;
			m_visited[next] = m_visitStamp;

			Visit result = visit(next, nx, ny);
			if (result == Visit::Stop) return;
			if (result == Visit::Expand) m_queue.push_back(next);
		}
	}
}

bool BodyRasterizer::Displace(Simulation& sim, const Displaced& displaced, uint16_t pusher) {
	bool placed = false;

	Search(sim, displaced.index, SIZE_MAX, [&](size_t next, int, int) {
		Cell& cell = sim.CellAt(next);
		if (cell.body == pusher) return Visit::Expand;
		if (cell.body != 0) return Visit::Skip;

		const Material& material = g_materials[cell.material];
		if (material.state == MaterialState::Air) {
			cell = displaced.cell;
			sim.ColorAt(next) = displaced.color;
			placed = true;
			return Visit::Stop;
		}

		return IsFluid(material) ? Visit::Expand : Visit::Skip;
	});

	return placed;
}

void BodyRasterizer::Restore(RigidBody& rb, Simulation& sim, const Displaced& displaced) {
	sim.CellAt(displaced.index) = displaced.cell;
	sim.ColorAt(displaced.index) = displaced.color;

	auto placed = std::find_if(rb.placedCells.begin(), rb.placedCells.end(), [&](const PlacedCell& cell) {
		return cell.index == displaced.index;
	});

	if (placed != rb.placedCells.end()) {
		*placed = rb.placedCells.back();
		rb.placedCells.pop_back();
	}
}

void BodyRasterizer::Fill(Simulation& sim, size_t hole) {
	int holeY = (int)(hole / sim.GetWidth());

	auto isOpenAir = [&](int x, int y) {
		if (!sim.InBounds(x, y)) return true;
		const Cell& cell = sim.CellAt(sim.GetIndex(x, y));
		return cell.body == 0 && g_materials[cell.material].state == MaterialState::Air;
	};

	Search(sim, hole, kFillSearchLimit, [&](size_t next, int nx, int ny) {
		Cell& cell = sim.CellAt(next);
		if (cell.body != 0 || !IsFluid(g_materials[cell.material])) return Visit::Skip;

		if (ny < holeY && isOpenAir(nx, ny - 1)) {
			sim.CellAt(hole) = cell;
			sim.ColorAt(hole) = sim.ColorAt(next);
			cell = Cell{};
			sim.ColorAt(next) = g_materials[0].color;
			return Visit::Stop;
		}

		return Visit::Expand;
	});
}
