#include "FluidForces.h"

#include "Material.h"
#include "PhysicsUnits.h"

#include <box2d/box2d.h>

#include <algorithm>
#include <optional>

static constexpr int kSurfaceSearchRange = 64;
static constexpr int kSurfaceSamples = 8;
static constexpr float kViscousSpeed = 10.0f;
static constexpr int kFrictionIterations = 4;

static std::optional<float> WeightAbove(Simulation& sim, int x, int y) {
	float weight = 0.0f;

	for (int above = y - 1; sim.InBounds(x, above); above--) {
		const Cell& cell = sim.CellAt(sim.GetIndex(x, above));
		if (cell.body != 0) return std::nullopt;

		const Material& material = g_materials[cell.material];
		if (!IsFluid(material)) break;

		weight += material.density * kDensityScale;
	}

	return weight;
}

static std::optional<float> AverageWeightAbove(Simulation& sim, const FluidRegions& regions, int x, int y) {
	uint32_t region = regions.At(sim.GetIndex(x, y));
	float sum = 0.0f;
	int samples = 0;

	if (auto weight = WeightAbove(sim, x, y)) {
		sum += *weight;
		samples++;
	}

	for (int dir : { -1, 1 }) {
		int found = 0;
		for (int step = 1; step <= kSurfaceSearchRange && found < kSurfaceSamples; step++) {
			int nx = x + dir * step;
			if (!sim.InBounds(nx, y)) break;

			size_t index = sim.GetIndex(nx, y);
			const Cell& cell = sim.CellAt(index);
			if (cell.body != 0) continue;
			if (!IsFluid(g_materials[cell.material])) break;
			if (regions.At(index) != region) continue;

			if (auto weight = WeightAbove(sim, nx, y)) {
				sum += *weight;
				samples++;
				found++;
			}
		}
	}

	if (samples == 0) return std::nullopt;
	return sum / (float)samples;
}

void ApplyFluidPressure(RigidBody& rb, Simulation& sim, const FluidRegions& regions) {
	rb.fluidFaces.clear();
	if (rb.placedCells.empty()) return;

	static const int dirs[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
	const float faceLength = 1.0f / kPixelsPerMeter;

	int width = sim.GetWidth();
	b2Vec2 center = b2Body_GetWorldCenterOfMass(rb.body);

	b2Vec2 force = { 0.0f, 0.0f };
	float torque = 0.0f;

	for (const PlacedCell& placed : rb.placedCells) {
		if (sim.CellAt(placed.index).body != rb.id) continue;

		int gx = (int)(placed.index % width);
		int gy = (int)(placed.index / width);

		for (const auto& dir : dirs) {
			int nx = gx + dir[0];
			int ny = gy + dir[1];
			if (!sim.InBounds(nx, ny)) continue;

			const Cell& neighbor = sim.CellAt(sim.GetIndex(nx, ny));
			if (neighbor.body != 0) continue;

			const Material& fluid = g_materials[neighbor.material];
			if (!IsFluid(fluid)) continue;

			std::optional<float> above = AverageWeightAbove(sim, regions, nx, ny);
			if (!above) continue;

			b2Vec2 normal = { (float)dir[0], (float)dir[1] };
			float faceX = placed.x + 0.5f * normal.x;
			float faceY = placed.y + 0.5f * normal.y;
			b2Vec2 r = { faceX / kPixelsPerMeter - center.x, faceY / kPixelsPerMeter - center.y };

			float density = fluid.density * kDensityScale;
			float head = std::max(0.0f, *above + density * (faceY - (float)ny));
			float push = kGravity * head / kPixelsPerMeter * faceLength;

			b2Vec2 f = b2MulSV(-push, normal);
			force = b2Add(force, f);
			torque += b2Cross(r, f);

			rb.fluidFaces.push_back({ normal, r, push, density, fluid.drag, fluid.friction });
		}
	}

	b2Body_ApplyForceToCenter(rb.body, force, true);
	b2Body_ApplyTorque(rb.body, torque, true);
}

void ApplyFluidResistance(RigidBody& rb, float dt) {
	if (rb.fluidFaces.empty()) return;

	const float faceLength = 1.0f / kPixelsPerMeter;

	float invMass = 1.0f / b2Body_GetMass(rb.body);
	float invInertia = 1.0f / b2Body_GetRotationalInertia(rb.body);

	b2Vec2 startVelocity = b2Body_GetLinearVelocity(rb.body);
	float startSpin = b2Body_GetAngularVelocity(rb.body);
	b2Vec2 velocity = startVelocity;
	float spin = startSpin;

	auto pointVelocity = [&](const FluidFace& face) {
		return b2Add(velocity, b2CrossSV(spin, face.r));
	};

	auto effectiveMass = [&](const FluidFace& face, b2Vec2 dir) {
		float arm = b2Cross(face.r, dir);
		return 1.0f / (invMass + invInertia * arm * arm);
	};

	auto applyImpulse = [&](const FluidFace& face, b2Vec2 impulse) {
		velocity = b2MulAdd(velocity, invMass, impulse);
		spin += invInertia * b2Cross(face.r, impulse);
	};

	for (const FluidFace& face : rb.fluidFaces) {
		float intoFluid = b2Dot(pointVelocity(face), face.normal);
		if (intoFluid <= 0.0f) continue;

		float drag = face.drag * face.density * faceLength * intoFluid * (kViscousSpeed + intoFluid) * dt;
		float stop = intoFluid * effectiveMass(face, face.normal);
		applyImpulse(face, b2MulSV(-std::min(drag, stop), face.normal));
	}

	for (int i = 0; i < kFrictionIterations; i++) {
		for (FluidFace& face : rb.fluidFaces) {
			b2Vec2 tangent = b2LeftPerp(face.normal);
			float slide = b2Dot(pointVelocity(face), tangent);
			float limit = face.friction * face.push * dt;

			float previous = face.frictionImpulse;
			face.frictionImpulse = std::clamp(previous - slide * effectiveMass(face, tangent), -limit, limit);
			applyImpulse(face, b2MulSV(face.frictionImpulse - previous, tangent));
		}
	}

	if (velocity.x == startVelocity.x && velocity.y == startVelocity.y && spin == startSpin) return;

	float travel = dt * (kSubSteps + 1) / (2.0f * kSubSteps);
	b2Vec2 center = b2MulAdd(b2Body_GetWorldCenterOfMass(rb.body), travel, b2Sub(velocity, startVelocity));
	b2Rot rotation = b2NormalizeRot(b2MulRot(b2Body_GetRotation(rb.body), b2MakeRot((spin - startSpin) * travel)));
	b2Vec2 origin = b2Sub(center, b2RotateVector(rotation, b2Body_GetLocalCenterOfMass(rb.body)));

	b2Body_SetTransform(rb.body, origin, rotation);
	b2Body_SetLinearVelocity(rb.body, velocity);
	b2Body_SetAngularVelocity(rb.body, spin);
}
