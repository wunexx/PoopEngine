#include "BodyRasterizer.h"

#include "Material.h"
#include "PhysicsUnits.h"

#include <box2d/box2d.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

static constexpr float kRedrawThreshold = 0.5f;
static const int kSearchDirs[4][2] = { { 0, -1 }, { -1, 0 }, { 1, 0 }, { 0, 1 } };

void BodyRasterizer::RemoveBodies(std::vector<RigidBody>& bodies, Simulation& sim) {
	for (RigidBody& rb : bodies) {
		RemoveBody(rb, sim);
	}
}

static int Span(const RigidBody& rb) {
	return rb.width + rb.height;
}

static size_t CellsWithin(int distance) {
	size_t r = (size_t)distance;
	return 2 * r * (r + 1) + 1;
}

void BodyRasterizer::RemoveBody(RigidBody& rb, Simulation& sim) {
	uint32_t airColor = g_materials[0].color;
	int span = Span(rb);

	for (size_t placed : rb.placedCells) {
		Cell& cell = sim.CellAt(placed);
		if (cell.body != rb.id) continue;
		cell = Cell{};
		sim.ColorAt(placed) = airColor;
		m_vacated.push_back({ placed, span });
	}
	rb.placedCells.clear();
}

void BodyRasterizer::WriteBodies(std::vector<RigidBody>& bodies, Simulation& sim) {
	for (RigidBody& rb : bodies) {
		m_displaced.clear();
		WriteBody(rb, sim);

		for (const Displaced& displaced : m_displaced) {
			if (!Displace(sim, rb, displaced)) {
				Restore(rb, sim, displaced);
			}
		}
	}

	for (const Vacated& hole : m_vacated) {
		const Cell& cell = sim.CellAt(hole.index);
		if (cell.body == 0 && g_materials[cell.material].state == MaterialState::Air) {
			Fill(sim, hole);
		}
	}
	m_vacated.clear();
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

			rb.placedCells.push_back(idx);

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
		m_parent.assign(cellCount, 0);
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
			m_parent[next] = m_queue[head];

			Visit result = visit(next, nx, ny);
			if (result == Visit::Stop) return;
			if (result == Visit::Expand) m_queue.push_back(next);
		}
	}
}

bool BodyRasterizer::Displace(Simulation& sim, const RigidBody& rb, const Displaced& displaced) {
	size_t reach = CellsWithin(Span(rb));

	if (g_materials[displaced.cell.material].state != MaterialState::Powder) {
		size_t target = FindAir(sim, displaced.index, rb.id, true, reach);
		if (target == SIZE_MAX) return RiseToSurface(sim, displaced, rb.id);

		m_path.assign(1, target);
		Carry(sim, displaced);
		return true;
	}

	int width = sim.GetWidth();
	float x = (float)(displaced.index % width) + 0.5f;
	float y = (float)(displaced.index / width) + 0.5f;
	b2Vec2 velocity = b2Body_GetWorldPointVelocity(rb.body, { x / kPixelsPerMeter, y / kPixelsPerMeter });

	if (velocity.x != 0.0f || velocity.y != 0.0f) {
		bool horizontal = std::fabs(velocity.x) > std::fabs(velocity.y);
		int dx = horizontal ? (velocity.x > 0.0f ? 1 : -1) : 0;
		int dy = horizontal ? 0 : (velocity.y > 0.0f ? 1 : -1);
		if (PushLine(sim, displaced, rb.id, dx, dy, reach)) return true;
	}

	if (PushPath(sim, displaced, rb.id, false, reach)) return true;
	if (PushPath(sim, displaced, rb.id, true, reach)) return true;
	return RiseToSurface(sim, displaced, rb.id);
}

bool BodyRasterizer::RiseToSurface(Simulation& sim, const Displaced& displaced, uint16_t pusher) {
	int width = sim.GetWidth();
	int x = (int)(displaced.index % width);
	m_path.clear();

	for (int y = (int)(displaced.index / width) - 1; y >= 0; y--) {
		size_t index = sim.GetIndex(x, y);
		const Cell& cell = sim.CellAt(index);
		if (cell.body == pusher) continue;
		if (cell.body != 0) return false;

		MaterialState state = g_materials[cell.material].state;
		if (state == MaterialState::Solid) return false;

		m_path.push_back(index);
		if (state == MaterialState::Air) {
			Carry(sim, displaced);
			return true;
		}
	}

	return false;
}

bool BodyRasterizer::PushLine(Simulation& sim, const Displaced& displaced, uint16_t pusher, int dx, int dy, size_t reach) {
	int width = sim.GetWidth();
	int x = (int)(displaced.index % width) + dx;
	int y = (int)(displaced.index / width) + dy;
	m_path.clear();

	while (sim.InBounds(x, y)) {
		size_t index = sim.GetIndex(x, y);
		const Cell& cell = sim.CellAt(index);
		if (cell.body == pusher) {
			x += dx;
			y += dy;
			continue;
		}
		if (cell.body != 0) return false;

		MaterialState state = g_materials[cell.material].state;
		if (state == MaterialState::Solid) return false;

		m_path.push_back(index);

		if (state == MaterialState::Liquid || state == MaterialState::Gas) {
			size_t target = FindAir(sim, index, pusher, true, reach);
			if (target == SIZE_MAX) return false;
			m_path.push_back(target);
		}

		if (state != MaterialState::Powder) {
			Carry(sim, displaced);
			return true;
		}

		x += dx;
		y += dy;
	}

	return false;
}

size_t BodyRasterizer::FindAir(Simulation& sim, size_t start, uint16_t pusher, bool throughPusher, size_t limit) {
	size_t target = SIZE_MAX;

	Search(sim, start, limit, [&](size_t next, int, int) {
		const Cell& cell = sim.CellAt(next);
		if (cell.body == pusher) return throughPusher ? Visit::Expand : Visit::Skip;
		if (cell.body != 0) return Visit::Skip;

		const Material& material = g_materials[cell.material];
		if (material.state == MaterialState::Air) {
			target = next;
			return Visit::Stop;
		}

		return IsFluid(material) ? Visit::Expand : Visit::Skip;
	});

	return target;
}

bool BodyRasterizer::PushPath(Simulation& sim, const Displaced& displaced, uint16_t pusher, bool throughPusher, size_t limit) {
	size_t target = FindAir(sim, displaced.index, pusher, throughPusher, limit);
	if (target == SIZE_MAX) return false;

	TracePath(target, displaced.index);
	std::reverse(m_path.begin(), m_path.end());
	m_path.erase(std::remove_if(m_path.begin(), m_path.end(), [&](size_t index) {
		return sim.CellAt(index).body != 0;
	}), m_path.end());

	Carry(sim, displaced);
	return true;
}

void BodyRasterizer::TracePath(size_t from, size_t to) {
	m_path.clear();
	for (size_t index = from; index != to; index = m_parent[index]) {
		m_path.push_back(index);
	}
}

void BodyRasterizer::Carry(Simulation& sim, const Displaced& displaced) {
	Cell cell = displaced.cell;
	uint32_t color = displaced.color;

	for (size_t index : m_path) {
		std::swap(cell, sim.CellAt(index));
		std::swap(color, sim.ColorAt(index));
	}
}

void BodyRasterizer::Restore(RigidBody& rb, Simulation& sim, const Displaced& displaced) {
	sim.CellAt(displaced.index) = displaced.cell;
	sim.ColorAt(displaced.index) = displaced.color;

	auto placed = std::find(rb.placedCells.begin(), rb.placedCells.end(), displaced.index);

	if (placed != rb.placedCells.end()) {
		*placed = rb.placedCells.back();
		rb.placedCells.pop_back();
	}
}

int BodyRasterizer::DepthBelowAir(Simulation& sim, size_t hole) {
	int width = sim.GetWidth();
	int x = (int)(hole % width);
	int holeY = (int)(hole / width);

	for (int y = holeY - 1; y >= 0; y--) {
		const Cell& cell = sim.CellAt(sim.GetIndex(x, y));
		if (cell.body != 0) continue;

		MaterialState state = g_materials[cell.material].state;
		if (state == MaterialState::Air || state == MaterialState::Solid) return holeY - y;
	}

	return holeY + 1;
}

void BodyRasterizer::Fill(Simulation& sim, const Vacated& vacated) {
	size_t hole = vacated.index;
	int holeY = (int)(hole / sim.GetWidth());
	size_t reach = CellsWithin(DepthBelowAir(sim, hole) + vacated.span);

	auto isOpenAir = [&](int x, int y) {
		if (!sim.InBounds(x, y)) return true;
		const Cell& cell = sim.CellAt(sim.GetIndex(x, y));
		return cell.body == 0 && g_materials[cell.material].state == MaterialState::Air;
	};

	size_t source = SIZE_MAX;

	Search(sim, hole, reach, [&](size_t next, int nx, int ny) {
		const Cell& cell = sim.CellAt(next);
		if (cell.body != 0 || g_materials[cell.material].state != MaterialState::Liquid) return Visit::Skip;

		if (ny < holeY && isOpenAir(nx, ny - 1)) {
			source = next;
			return Visit::Stop;
		}

		return Visit::Expand;
	});

	if (source == SIZE_MAX) {
		SinkFromSurface(sim, hole);
		return;
	}

	TracePath(source, hole);
	m_path.push_back(hole);

	for (size_t i = m_path.size() - 1; i > 0; i--) {
		sim.CellAt(m_path[i]) = sim.CellAt(m_path[i - 1]);
		sim.ColorAt(m_path[i]) = sim.ColorAt(m_path[i - 1]);
	}
	sim.CellAt(source) = Cell{};
	sim.ColorAt(source) = g_materials[0].color;
}

bool BodyRasterizer::SinkFromSurface(Simulation& sim, size_t hole) {
	int width = sim.GetWidth();
	int x = (int)(hole % width);
	m_path.assign(1, hole);

	for (int y = (int)(hole / width) - 1; y >= 0; y--) {
		size_t index = sim.GetIndex(x, y);
		const Cell& cell = sim.CellAt(index);
		if (cell.body != 0 || g_materials[cell.material].state != MaterialState::Liquid) return false;

		m_path.push_back(index);
		if (y == 0) break;

		const Cell& above = sim.CellAt(sim.GetIndex(x, y - 1));
		if (above.body == 0 && g_materials[above.material].state == MaterialState::Air) break;
	}

	if (m_path.size() < 2) return false;

	for (size_t i = 0; i + 1 < m_path.size(); i++) {
		sim.CellAt(m_path[i]) = sim.CellAt(m_path[i + 1]);
		sim.ColorAt(m_path[i]) = sim.ColorAt(m_path[i + 1]);
	}
	sim.CellAt(m_path.back()) = Cell{};
	sim.ColorAt(m_path.back()) = g_materials[0].color;
	return true;
}
