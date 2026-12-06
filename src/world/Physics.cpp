#include "Physics.h"

#include "FluidForces.h"
#include "Material.h"
#include "RectMesh.h"

static constexpr float kBoundaryFriction = 0.6f;

Physics::~Physics() {
	if (b2World_IsValid(m_world)) {
		b2DestroyWorld(m_world);
	}
}

void Physics::Init() {
	b2WorldDef worldDef = b2DefaultWorldDef();
	worldDef.gravity = { 0.0f, kGravity };
	m_world = b2CreateWorld(&worldDef);
}

void Physics::Update(float dt, Simulation& sim) {
	m_fluidRegions.Build(sim);

	for (RigidBody& rb : m_bodies) {
		ApplyFluidPressure(rb, sim, m_fluidRegions);
	}

	m_rasterizer.RemoveBodies(m_bodies, sim);

	if (sim.IsTerrainDirty()) {
		RebuildTerrain(sim);
		sim.ClearTerrainDirty();
	}

	b2World_Step(m_world, dt, kSubSteps);

	for (RigidBody& rb : m_bodies) {
		ApplyFluidResistance(rb, dt);
	}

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

uint32_t Physics::VaryColor(uint32_t color) {
	float shade = 0.85f + (float)(NextRandom() % 100) / 100.0f * 0.2f;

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
	shapeDef.material.friction = kBoundaryFriction;

	const float wall = 10.0f;
	float w = (float)width;
	float h = (float)height;
	AddBox(m_terrain, shapeDef, w * 0.5f, h + wall * 0.5f, w * 0.5f + wall, wall * 0.5f);
	AddBox(m_terrain, shapeDef, w * 0.5f, -wall * 0.5f, w * 0.5f + wall, wall * 0.5f);
	AddBox(m_terrain, shapeDef, -wall * 0.5f, h * 0.5f, wall * 0.5f, h * 0.5f + wall);
	AddBox(m_terrain, shapeDef, w + wall * 0.5f, h * 0.5f, wall * 0.5f, h * 0.5f + wall);
}

uint16_t Physics::CreateBody(float x, float y, float angle, int width, int height, const std::vector<uint16_t>& materials) {
	if (width <= 0 || height <= 0 || materials.size() != (size_t)width * height) return 0;
	if (m_bodies.size() >= 0xFFFF) return 0;

	RigidBody rb;
	rb.id = (uint16_t)(m_bodies.size() + 1);
	rb.width = width;
	rb.height = height;
	rb.materials = materials;
	rb.colors.resize(materials.size());

	for (size_t i = 0; i < materials.size(); i++) {
		rb.colors[i] = materials[i] == 0 ? 0 : VaryColor(g_materials[materials[i]].color);
	}

	b2BodyDef bodyDef = b2DefaultBodyDef();
	bodyDef.type = b2_dynamicBody;
	bodyDef.position = { x / kPixelsPerMeter, y / kPixelsPerMeter };
	bodyDef.rotation = b2MakeRot(angle);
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

	m_bodies.push_back(std::move(rb));
	return m_bodies.back().id;
}

uint16_t Physics::CreateBoxBody(float x, float y, float angle, int width, int height, uint16_t material) {
	std::vector<uint16_t> materials((size_t)width * height, material);
	return CreateBody(x, y, angle, width, height, materials);
}

const RigidBody* Physics::FindBody(uint16_t id) const {
	if (id == 0 || id > m_bodies.size()) return nullptr;
	const RigidBody& rb = m_bodies[id - 1];
	return b2Body_IsValid(rb.body) ? &rb : nullptr;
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
