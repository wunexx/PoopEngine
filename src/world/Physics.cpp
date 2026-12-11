#include "Physics.h"

#include "Material.h"
#include "RectMesh.h"

#include <algorithm>
#include <cstdint>
#include <iterator>

Physics::~Physics() {
	if (b2World_IsValid(m_world)) {
		b2DestroyWorld(m_world);
	}
}

void Physics::Init(float gravity, float edgeFriction) {
	m_gravity = gravity / kPixelsPerMeter;
	m_edgeFriction = edgeFriction;

	b2WorldDef worldDef = b2DefaultWorldDef();
	worldDef.gravity = { 0.0f, m_gravity };
	m_world = b2CreateWorld(&worldDef);
}

void Physics::Update(float dt, Simulation& sim) {
	m_fluidRegions.Begin(sim);

	for (RigidBody& rb : m_bodies) {
		m_fluidForces.ApplyPressure(rb, sim, m_fluidRegions, m_gravity);
	}

	m_rasterizer.RemoveBodies(m_bodies, sim);

	if (sim.IsTerrainDirty()) {
		RebuildTerrain(sim);
		sim.ClearTerrainDirty();
	}

	b2World_Step(m_world, dt, kSubSteps);

	m_fluidForces.ApplyResistance(m_bodies, m_bodyIndex, dt);

	UpdateCollisions();

	m_rasterizer.WriteBodies(m_bodies, sim);
}

static void DrawPolygonLines(b2Transform xf, const b2Vec2* vertices, int count, b2HexColor color, void* context) {
	auto* lines = static_cast<std::vector<DebugLine>*>(context);

	for (int i = 0; i < count; i++) {
		b2Vec2 a = b2TransformPoint(xf, vertices[i]);
		b2Vec2 b = b2TransformPoint(xf, vertices[(i + 1) % count]);
		lines->push_back({
			a.x * kPixelsPerMeter, a.y * kPixelsPerMeter,
			b.x * kPixelsPerMeter, b.y * kPixelsPerMeter,
			(uint32_t)color });
	}
}

static void DrawSolidPolygon(b2Transform xf, const b2Vec2* vertices, int count, float radius, b2HexColor color, void* context) {
	(void)radius;
	DrawPolygonLines(xf, vertices, count, color, context);
}

static void DrawPolygon(const b2Vec2* vertices, int count, b2HexColor color, void* context) {
	b2Transform identity = { { 0.0f, 0.0f }, b2Rot_identity };
	DrawPolygonLines(identity, vertices, count, color, context);
}

void Physics::CollectColliderLines(std::vector<DebugLine>& lines) {
	lines.clear();
	if (!b2World_IsValid(m_world)) return;

	b2DebugDraw draw = b2DefaultDebugDraw();
	draw.DrawSolidPolygonFcn = DrawSolidPolygon;
	draw.DrawPolygonFcn = DrawPolygon;
	draw.drawShapes = true;
	draw.context = &lines;

	b2World_Draw(m_world, &draw);
}

uint32_t Physics::NextRandom() {
	uint32_t x = m_rngState;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	m_rngState = x;
	return x;
}

static constexpr float kShadeMin = 0.85f;
static constexpr float kShadeMax = 1.05f;

uint32_t Physics::VaryColor(uint32_t color) {
	float shade = kShadeMin + (float)(NextRandom() % 100) / 100.0f * (kShadeMax - kShadeMin);

	auto channel = [&](int shift) {
		float v = (float)((color >> shift) & 0xFF) * shade;
		if (v > 255.0f) v = 255.0f;
		return (uint32_t)v << shift;
	};

	return (color & 0xFF000000u) | channel(16) | channel(8) | channel(0);
}

static void AddBox(b2BodyId body, const b2ShapeDef& shapeDef, float centerX, float centerY, float halfW, float halfH) {
	b2Polygon box = b2MakeOffsetBox(
		halfW / kPixelsPerMeter,
		halfH / kPixelsPerMeter,
		{ centerX / kPixelsPerMeter, centerY / kPixelsPerMeter },
		b2Rot_identity);
	b2CreatePolygonShape(body, &shapeDef, &box);
}

void Physics::RebuildTerrain(Simulation& sim) {
	if (b2Body_IsValid(m_terrain)) {
		b2DestroyBody(m_terrain);
	}

	b2BodyDef bodyDef = b2DefaultBodyDef();
	bodyDef.type = b2_staticBody;
	m_terrain = b2CreateBody(m_world, &bodyDef);

	int width = sim.GetWidth();
	int height = sim.GetHeight();

	auto rects = MeshRects(width, height, [&](int x, int y) {
		const Cell& cell = sim.CellAt(sim.GetIndex(x, y));
		if (cell.body != 0) return 0;
		return g_materials[cell.material].state == MaterialState::Solid ? (int)cell.material : 0;
	});

	for (const GridRect& r : rects) {
		b2ShapeDef shapeDef = b2DefaultShapeDef();
		shapeDef.material.friction = g_materials[r.key].friction;
		AddBox(m_terrain, shapeDef, r.x + r.w * 0.5f, r.y + r.h * 0.5f, r.w * 0.5f, r.h * 0.5f);
	}

	b2ShapeDef shapeDef = b2DefaultShapeDef();
	shapeDef.material.friction = m_edgeFriction;

	const float wall = 10.0f;
	float w = (float)width;
	float h = (float)height;
	AddBox(m_terrain, shapeDef, w * 0.5f, h + wall * 0.5f, w * 0.5f + wall, wall * 0.5f);
	AddBox(m_terrain, shapeDef, w * 0.5f, -wall * 0.5f, w * 0.5f + wall, wall * 0.5f);
	AddBox(m_terrain, shapeDef, -wall * 0.5f, h * 0.5f, wall * 0.5f, h * 0.5f + wall);
	AddBox(m_terrain, shapeDef, w + wall * 0.5f, h * 0.5f, wall * 0.5f, h * 0.5f + wall);
}

uint16_t Physics::CreateBody(float x, float y, float angle, int width, int height, const std::vector<uint16_t>& materials, bool varyColor) {
	if (width <= 0 || height <= 0 || materials.size() != (size_t)width * height) return 0;
	if (m_bodies.size() >= kMaxBodyId) return 0;

	bool hasPixels = false;
	for (uint16_t material : materials) {
		if (material == 0) continue;
		if (material >= g_materials.Size() || g_materials[material].state != MaterialState::Solid) return 0;
		hasPixels = true;
	}
	if (!hasPixels) return 0;

	uint16_t id = AllocateId();
	if (id == 0) return 0;

	RigidBody rb;
	rb.id = id;
	rb.width = width;
	rb.height = height;
	rb.materials = materials;
	rb.colors.resize(materials.size());

	for (size_t i = 0; i < materials.size(); i++) {
		if (materials[i] == 0) continue;
		uint32_t color = g_materials[materials[i]].color;
		rb.colors[i] = varyColor ? VaryColor(color) : color;
	}

	b2BodyDef bodyDef = b2DefaultBodyDef();
	bodyDef.type = b2_dynamicBody;
	bodyDef.position = { x / kPixelsPerMeter, y / kPixelsPerMeter };
	bodyDef.rotation = b2MakeRot(angle);
	bodyDef.userData = (void*)(uintptr_t)id;
	rb.body = b2CreateBody(m_world, &bodyDef);

	auto rects = MeshRects(width, height, [&](int px, int py) {
		return (int)materials[(size_t)py * width + px];
	});

	float halfW = width * 0.5f;
	float halfH = height * 0.5f;

	for (const GridRect& r : rects) {
		b2ShapeDef shapeDef = b2DefaultShapeDef();
		shapeDef.density = g_materials[r.key].density * kDensityScale;
		shapeDef.material.friction = g_materials[r.key].friction;
		AddBox(rb.body, shapeDef, r.x + r.w * 0.5f - halfW, r.y + r.h * 0.5f - halfH, r.w * 0.5f, r.h * 0.5f);
	}

	m_bodyIndex[id] = (uint32_t)m_bodies.size();
	m_bodies.push_back(std::move(rb));
	return id;
}

uint16_t Physics::CreateBoxBody(float x, float y, float angle, int width, int height, uint16_t material, bool varyColor) {
	std::vector<uint16_t> materials((size_t)width * height, material);
	return CreateBody(x, y, angle, width, height, materials, varyColor);
}

bool Physics::DestroyBody(uint16_t id, Simulation& sim) {
	if (!FindBody(id)) return false;

	uint32_t index = m_bodyIndex[id];
	m_rasterizer.RemoveBody(m_bodies[index], sim);
	b2DestroyBody(m_bodies[index].body);
	m_bodyIndex[id] = kNoBody;

	if (index + 1 != m_bodies.size()) {
		m_bodies[index] = std::move(m_bodies.back());
		m_bodyIndex[m_bodies[index].id] = index;
	}
	m_bodies.pop_back();
	return true;
}

bool Physics::BodyExists(uint16_t id) const {
	return FindBody(id) != nullptr;
}

void Physics::SetTag(uint16_t id, const std::string& tag) {
	if (RigidBody* rb = FindBody(id)) {
		rb->tag = tag;
	}
}

const std::string* Physics::GetTag(uint16_t id) const {
	const RigidBody* rb = FindBody(id);
	return rb ? &rb->tag : nullptr;
}

std::vector<uint16_t> Physics::FindByTag(const std::string& tag) const {
	std::vector<uint16_t> ids;
	for (const RigidBody& rb : m_bodies) {
		if (rb.tag == tag) ids.push_back(rb.id);
	}
	std::sort(ids.begin(), ids.end());
	return ids;
}

static uint16_t BodyIdOf(b2ShapeId shape) {
	return BodyIdOf(b2Shape_GetBody(shape));
}

void Physics::UpdateCollisions() {
	m_touchingNext.clear();

	for (const RigidBody& rb : m_bodies) {
		int capacity = b2Body_GetContactCapacity(rb.body);
		if (capacity == 0) continue;

		m_contactBuffer.resize((size_t)capacity);
		int count = b2Body_GetContactData(rb.body, m_contactBuffer.data(), capacity);

		for (int i = 0; i < count; i++) {
			const b2ContactData& contact = m_contactBuffer[(size_t)i];
			if (contact.manifold.pointCount == 0) continue;

			uint16_t a = BodyIdOf(contact.shapeIdA);
			uint16_t b = BodyIdOf(contact.shapeIdB);
			if (a == b) continue;
			m_touchingNext.push_back(a < b ? std::make_pair(a, b) : std::make_pair(b, a));
		}
	}

	std::sort(m_touchingNext.begin(), m_touchingNext.end());
	m_touchingNext.erase(std::unique(m_touchingNext.begin(), m_touchingNext.end()), m_touchingNext.end());

	m_collisionEvents.clear();

	auto emit = [&](std::pair<uint16_t, uint16_t> pair, bool began) {
		if (FindBody(pair.first)) m_collisionEvents.push_back({ pair.first, pair.second, began });
		if (FindBody(pair.second)) m_collisionEvents.push_back({ pair.second, pair.first, began });
	};

	std::vector<std::pair<uint16_t, uint16_t>> changed;
	std::set_difference(m_touchingNext.begin(), m_touchingNext.end(), m_touching.begin(), m_touching.end(), std::back_inserter(changed));
	for (const auto& pair : changed) emit(pair, true);

	changed.clear();
	std::set_difference(m_touching.begin(), m_touching.end(), m_touchingNext.begin(), m_touchingNext.end(), std::back_inserter(changed));
	for (const auto& pair : changed) emit(pair, false);

	std::swap(m_touching, m_touchingNext);
}

RigidBody* Physics::FindBody(uint16_t id) {
	return const_cast<RigidBody*>(std::as_const(*this).FindBody(id));
}

const RigidBody* Physics::FindBody(uint16_t id) const {
	if (id == 0) return nullptr;
	uint32_t index = m_bodyIndex[id];
	return index == kNoBody ? nullptr : &m_bodies[index];
}

uint16_t Physics::AllocateId() {
	for (uint32_t attempt = 0; attempt < kMaxBodyId; attempt++) {
		uint16_t id = m_nextId;
		m_nextId = m_nextId == kMaxBodyId ? 1 : (uint16_t)(m_nextId + 1);
		if (m_bodyIndex[id] == kNoBody) return id;
	}
	return 0;
}

void Physics::ApplyForce(uint16_t id, float fx, float fy) {
	if (const RigidBody* rb = FindBody(id)) {
		b2Body_ApplyForceToCenter(rb->body, { fx / kPixelsPerMeter, fy / kPixelsPerMeter }, true);
	}
}

void Physics::ApplyImpulse(uint16_t id, float ix, float iy) {
	if (const RigidBody* rb = FindBody(id)) {
		b2Body_ApplyLinearImpulseToCenter(rb->body, { ix / kPixelsPerMeter, iy / kPixelsPerMeter }, true);
	}
}

void Physics::ApplyTorque(uint16_t id, float torque) {
	if (const RigidBody* rb = FindBody(id)) {
		b2Body_ApplyTorque(rb->body, torque / (kPixelsPerMeter * kPixelsPerMeter), true);
	}
}

void Physics::SetGravity(float gravity) {
	m_gravity = gravity / kPixelsPerMeter;
	if (b2World_IsValid(m_world)) b2World_SetGravity(m_world, { 0.0f, m_gravity });
}

float Physics::GetGravity() const {
	return m_gravity * kPixelsPerMeter;
}

void Physics::SetVelocity(uint16_t id, float vx, float vy) {
	if (const RigidBody* rb = FindBody(id)) {
		b2Body_SetLinearVelocity(rb->body, { vx / kPixelsPerMeter, vy / kPixelsPerMeter });
	}
}

b2Vec2 Physics::GetPosition(uint16_t id) const {
	const RigidBody* rb = FindBody(id);
	if (!rb) return { 0.0f, 0.0f };
	return b2MulSV(kPixelsPerMeter, b2Body_GetPosition(rb->body));
}

b2Vec2 Physics::GetVelocity(uint16_t id) const {
	const RigidBody* rb = FindBody(id);
	if (!rb) return { 0.0f, 0.0f };
	return b2MulSV(kPixelsPerMeter, b2Body_GetLinearVelocity(rb->body));
}

float Physics::GetAngle(uint16_t id) const {
	const RigidBody* rb = FindBody(id);
	if (!rb) return 0.0f;
	return b2Rot_GetAngle(b2Body_GetRotation(rb->body));
}

float Physics::GetMass(uint16_t id) const {
	const RigidBody* rb = FindBody(id);
	if (!rb) return 0.0f;
	return b2Body_GetMass(rb->body);
}
