#include "FluidForces.h"

#include "Material.h"
#include "PhysicsUnits.h"

#include <algorithm>
#include <cmath>
#include <optional>

static constexpr int kSolverIterations = 8;

static const int kDirs[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };

static float Density(const Material& material) {
	return material.density * kDensityScale;
}

static float LiquidPressure(Simulation& sim, FluidRegions& regions, int x, int y) {
	return regions.LevelPressure(regions.RegionOf(sim.GetIndex(x, y)), y);
}

struct Film {
	float pressure = 0.0f;
	float density = 0.0f;
};

static std::optional<Film> FilmPressure(Simulation& sim, FluidRegions& regions, int x, int y) {
	Film film;
	int samples = 0;

	for (int dir : { -1, 1 }) {
		for (int nx = x + dir; sim.InBounds(nx, y); nx += dir) {
			const Cell& cell = sim.CellAt(sim.GetIndex(nx, y));
			if (cell.body != 0) continue;

			const Material& material = g_materials[cell.material];
			if (material.state != MaterialState::Liquid) break;

			film.pressure += LiquidPressure(sim, regions, nx, y);
			film.density += Density(material);
			samples++;
			break;
		}
	}

	if (samples == 0) return std::nullopt;
	film.pressure /= (float)samples;
	film.density /= (float)samples;
	return film;
}

static float BuoyantDensity(Simulation& sim, FluidRegions& regions, size_t index, int y) {
	return std::max(0.0f, Density(g_materials[sim.CellAt(index).material]) - regions.PoreDensity(index, y));
}

static float GrainStress(Simulation& sim, FluidRegions& regions, int x, int y) {
	auto inBed = [&](int sx) {
		const Cell& cell = sim.CellAt(sim.GetIndex(sx, y));
		return cell.body != 0 || g_materials[cell.material].state == MaterialState::Powder;
	};

	auto columnLoad = [&](int sx) -> std::optional<float> {
		size_t index = sim.GetIndex(sx, y);
		const Cell& cell = sim.CellAt(index);
		if (cell.body != 0 || g_materials[cell.material].state != MaterialState::Powder) return std::nullopt;
		return regions.GrainLoad(index);
	};

	int spread = -1;
	auto measure = [&](int sx) {
		if (!columnLoad(sx)) return false;
		spread = std::max(spread, regions.GrainDepth(sim.GetIndex(sx, y)));
		return true;
	};

	if (!measure(x)) {
		for (int dir : { -1, 1 }) {
			for (int nx = x + dir; sim.InBounds(nx, y) && inBed(nx); nx += dir) {
				if (measure(nx)) break;
			}
		}
	}
	if (spread < 0) return 0.0f;

	float sum = 0.0f;
	int samples = 0;

	if (auto load = columnLoad(x)) {
		sum += *load;
		samples++;
	}

	for (int dir : { -1, 1 }) {
		bool found = false;
		for (int nx = x + dir; sim.InBounds(nx, y) && inBed(nx); nx += dir) {
			if (found && std::abs(nx - x) > spread) break;

			auto load = columnLoad(nx);
			if (!load) continue;
			sum += *load;
			samples++;
			found = true;
		}
	}

	return sum / (float)samples;
}

static float PorePressure(FluidRegions& regions, size_t index, int y, float faceY) {
	if (!regions.IsSoaked(index)) return 0.0f;
	return regions.LevelPressure(regions.RegionOf(index), y) + regions.PoreDensity(index, y) * (faceY - (float)y);
}

static float EnclosedAirPressure(Simulation& sim, FluidRegions& regions, uint32_t region) {
	if (auto cached = regions.CachedPressure(region)) return *cached;

	int width = sim.GetWidth();
	std::optional<float> lowest;

	size_t count = regions.EnclosedSize(region);
	for (size_t i = 0; i < count; i++) {
		size_t index = regions.EnclosedCell(region, i);
		int x = (int)(index % width);
		int y = (int)(index / width);

		for (const auto& dir : kDirs) {
			int nx = x + dir[0];
			int ny = y + dir[1];
			if (!sim.InBounds(nx, ny)) continue;

			const Cell& cell = sim.CellAt(sim.GetIndex(nx, ny));
			if (cell.body != 0 || g_materials[cell.material].state != MaterialState::Liquid) continue;

			float pressure = LiquidPressure(sim, regions, nx, ny);
			if (!lowest || pressure < *lowest) lowest = pressure;
		}
	}

	float pressure = lowest.value_or(0.0f);
	regions.CachePressure(region, pressure);
	return pressure;
}

void FluidForces::ApplyPressure(RigidBody& rb, Simulation& sim, FluidRegions& regions, float gravity) {
	rb.fluidFaces.clear();
	if (rb.placedCells.empty()) return;

	const float faceLength = 1.0f / kPixelsPerMeter;

	int width = sim.GetWidth();
	b2Vec2 center = b2Body_GetWorldCenterOfMass(rb.body);
	b2Vec2 rasterOffset = b2MulSV(kPixelsPerMeter, b2Sub(b2Body_GetPosition(rb.body), rb.drawTransform.p));

	b2Vec2 force = { 0.0f, 0.0f };
	float torque = 0.0f;

	for (size_t placed : rb.placedCells) {
		if (sim.CellAt(placed).body != rb.id) continue;

		int gx = (int)(placed % width);
		int gy = (int)(placed / width);

		for (const auto& dir : kDirs) {
			int nx = gx + dir[0];
			int ny = gy + dir[1];
			bool inside = sim.InBounds(nx, ny);
			if (inside && sim.CellAt(sim.GetIndex(nx, ny)).body == rb.id) continue;

			b2Vec2 normal = { (float)dir[0], (float)dir[1] };
			float faceX = (float)gx + 0.5f + 0.5f * normal.x + rasterOffset.x;
			float faceY = (float)gy + 0.5f + 0.5f * normal.y + rasterOffset.y;
			b2Vec2 r = { faceX / kPixelsPerMeter - center.x, faceY / kPixelsPerMeter - center.y };

			auto toForce = [&](float head) {
				return gravity * std::max(0.0f, head) / kPixelsPerMeter * faceLength;
			};

			auto push = [&](float head) {
				float magnitude = toForce(head);
				b2Vec2 f = b2MulSV(-magnitude, normal);
				force = b2Add(force, f);
				torque += b2Cross(r, f);
				return magnitude;
			};

			auto pushFilm = [&](int x, int y) {
				if (auto film = FilmPressure(sim, regions, x, y)) push(film->pressure + film->density * (faceY - (float)y));
			};

			if (!inside) {
				pushFilm(gx, gy);
				continue;
			}

			size_t neighborIndex = sim.GetIndex(nx, ny);
			const Cell& neighbor = sim.CellAt(neighborIndex);

			if (neighbor.body != 0) {
				pushFilm(nx, ny);
				continue;
			}

			const Material& material = g_materials[neighbor.material];

			if (material.state == MaterialState::Solid) {
				pushFilm(gx, gy);
				continue;
			}

			if (material.state == MaterialState::Air) {
				uint32_t region = regions.EnclosedAir(neighborIndex);
				if (region != 0) push(EnclosedAirPressure(sim, regions, region));
				continue;
			}

			float density = Density(material);

			if (material.state != MaterialState::Powder) {
				float magnitude = push(LiquidPressure(sim, regions, nx, ny) + density * (faceY - (float)ny));
				rb.fluidFaces.push_back({
					.normal = normal,
					.r = r,
					.push = magnitude,
					.density = density,
					.drag = material.drag,
					.viscosity = material.viscosity,
					.friction = material.friction,
				});
				continue;
			}

			push(PorePressure(regions, neighborIndex, ny, faceY));

			float stress = GrainStress(sim, regions, nx, ny) + BuoyantDensity(sim, regions, neighborIndex, ny) * (faceY - (float)ny);
			bool resting = normal.y < 0.0f;
			if (resting) push(stress);

			rb.fluidFaces.push_back({
				.normal = normal,
				.r = r,
				.push = resting ? toForce(stress) : 0.0f,
				.density = density,
				.drag = material.drag,
				.viscosity = material.viscosity,
				.friction = material.friction,
				.granular = true,
				.capacity = !resting && regions.IsSupported(neighborIndex) ? toForce(stress) : 0.0f,
			});
		}
	}

	b2Body_ApplyForceToCenter(rb.body, force, true);
	b2Body_ApplyTorque(rb.body, torque, true);
}

b2Vec2 FluidForces::Motion::PointVelocity(b2Vec2 r) const {
	return b2Add(velocity, b2CrossSV(spin, r));
}

float FluidForces::Motion::EffectiveMass(b2Vec2 r, b2Vec2 dir) const {
	float arm = b2Cross(r, dir);
	return 1.0f / (invMass + invInertia * arm * arm);
}

void FluidForces::Motion::Apply(b2Vec2 r, b2Vec2 impulse) {
	velocity = b2MulAdd(velocity, invMass, impulse);
	spin += invInertia * b2Cross(r, impulse);
}

static bool SolveSymmetric3(const float m[3][3], const float b[3], float out[3]) {
	float c00 = m[1][1] * m[2][2] - m[1][2] * m[2][1];
	float c01 = m[1][2] * m[2][0] - m[1][0] * m[2][2];
	float c02 = m[1][0] * m[2][1] - m[1][1] * m[2][0];
	float det = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02;
	if (!(std::fabs(det) > 0.0f)) return false;

	float inv = 1.0f / det;
	float i[3][3] = {
		{ c00 * inv, (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * inv, (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * inv },
		{ c01 * inv, (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * inv, (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * inv },
		{ c02 * inv, (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * inv, (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * inv },
	};

	for (int row = 0; row < 3; row++) {
		out[row] = i[row][0] * b[0] + i[row][1] * b[1] + i[row][2] * b[2];
	}
	return true;
}

void FluidForces::ApplyDrag(Motion& motion, float dt) {
	const float faceLength = 1.0f / kPixelsPerMeter;
	float mass = 1.0f / motion.invMass;
	float inertia = 1.0f / motion.invInertia;
	float system[3][3] = { { mass, 0.0f, 0.0f }, { 0.0f, mass, 0.0f }, { 0.0f, 0.0f, inertia } };
	float momentum[3] = { mass * motion.velocity.x, mass * motion.velocity.y, inertia * motion.spin };
	bool dragged = false;

	for (const FluidFace& face : motion.rb->fluidFaces) {
		float intoFluid = b2Dot(motion.PointVelocity(face.r), face.normal);
		if (intoFluid <= 0.0f) continue;

		float damping = face.density * faceLength * (face.viscosity + face.drag * intoFluid) * dt;
		float axis[3] = { face.normal.x, face.normal.y, b2Cross(face.r, face.normal) };
		for (int row = 0; row < 3; row++) {
			for (int col = 0; col < 3; col++) {
				system[row][col] += damping * axis[row] * axis[col];
			}
		}
		dragged = true;
	}

	float solved[3];
	if (dragged && SolveSymmetric3(system, momentum, solved)) {
		motion.velocity = { solved[0], solved[1] };
		motion.spin = solved[2];
	}
}

void FluidForces::SolveFaces(Motion& motion, float dt) {
	for (FluidFace& face : motion.rb->fluidFaces) {
		if (!face.granular) continue;

		float intoFluid = b2Dot(motion.PointVelocity(face.r), face.normal);
		float previous = face.supportImpulse;
		face.supportImpulse = std::clamp(previous + intoFluid * motion.EffectiveMass(face.r, face.normal), 0.0f, face.capacity * dt);
		motion.Apply(face.r, b2MulSV(previous - face.supportImpulse, face.normal));
	}

	for (FluidFace& face : motion.rb->fluidFaces) {
		b2Vec2 tangent = b2LeftPerp(face.normal);
		float slide = b2Dot(motion.PointVelocity(face.r), tangent);
		float limit = face.friction * (face.push * dt + face.supportImpulse);

		float previous = face.frictionImpulse;
		face.frictionImpulse = std::clamp(previous - slide * motion.EffectiveMass(face.r, tangent), -limit, limit);
		motion.Apply(face.r, b2MulSV(face.frictionImpulse - previous, tangent));
	}
}

void FluidForces::ApplyResistance(std::vector<RigidBody>& bodies, const std::vector<uint32_t>& bodyIndex, float dt) {
	m_motions.clear();
	bool resisting = false;

	for (RigidBody& rb : bodies) {
		Motion motion;
		motion.rb = &rb;
		motion.invMass = 1.0f / b2Body_GetMass(rb.body);
		motion.invInertia = 1.0f / b2Body_GetRotationalInertia(rb.body);
		motion.startVelocity = motion.velocity = b2Body_GetLinearVelocity(rb.body);
		motion.startSpin = motion.spin = b2Body_GetAngularVelocity(rb.body);
		if (!rb.fluidFaces.empty()) {
			ApplyDrag(motion, dt);
			resisting = true;
		}
		m_motions.push_back(motion);
	}

	if (!resisting) return;

	GatherContacts(bodyIndex, dt);

	for (int i = 0; i < kSolverIterations; i++) {
		for (Motion& motion : m_motions) {
			if (!motion.rb->fluidFaces.empty()) SolveFaces(motion, dt);
		}
		for (BodyContact& contact : m_contacts) {
			SolveContact(contact);
		}
	}

	for (Motion& motion : m_motions) {
		Commit(motion, dt);
	}
}

void FluidForces::GatherContacts(const std::vector<uint32_t>& bodyIndex, float dt) {
	m_contacts.clear();

	auto motionOf = [&](b2ShapeId shape) {
		b2BodyId body = b2Shape_GetBody(shape);
		if (b2Body_GetType(body) != b2_dynamicBody) return -1;
		uint32_t index = bodyIndex[BodyIdOf(body)];
		return index < m_motions.size() ? (int)index : -1;
	};

	for (int i = 0; i < (int)m_motions.size(); i++) {
		b2BodyId body = m_motions[i].rb->body;
		int capacity = b2Body_GetContactCapacity(body);
		if (capacity == 0) continue;

		m_contactData.resize((size_t)capacity);
		int count = b2Body_GetContactData(body, m_contactData.data(), capacity);

		for (int c = 0; c < count; c++) {
			const b2ContactData& data = m_contactData[(size_t)c];
			int a = motionOf(data.shapeIdA);
			int b = motionOf(data.shapeIdB);
			int owner = a < 0 ? b : (b < 0 ? a : std::min(a, b));
			if (owner != i) continue;

			b2Vec2 centerA = a >= 0 ? b2Body_GetWorldCenterOfMass(m_motions[a].rb->body) : b2Vec2{ 0.0f, 0.0f };
			b2Vec2 centerB = b >= 0 ? b2Body_GetWorldCenterOfMass(m_motions[b].rb->body) : b2Vec2{ 0.0f, 0.0f };

			for (int p = 0; p < data.manifold.pointCount; p++) {
				const b2ManifoldPoint& point = data.manifold.points[p];
				BodyContact contact;
				contact.a = a;
				contact.b = b;
				contact.normal = data.manifold.normal;
				contact.ra = b2Sub(point.point, centerA);
				contact.rb = b2Sub(point.point, centerB);
				contact.closing = std::max(0.0f, point.separation) / dt;
				m_contacts.push_back(contact);
			}
		}
	}
}

float FluidForces::ApproachSpeed(const BodyContact& contact) const {
	b2Vec2 relative = { 0.0f, 0.0f };
	if (contact.b >= 0) relative = m_motions[contact.b].PointVelocity(contact.rb);
	if (contact.a >= 0) relative = b2Sub(relative, m_motions[contact.a].PointVelocity(contact.ra));
	return b2Dot(relative, contact.normal);
}

void FluidForces::SolveContact(BodyContact& contact) {
	float invMass = 0.0f;
	if (contact.a >= 0) invMass += 1.0f / m_motions[contact.a].EffectiveMass(contact.ra, contact.normal);
	if (contact.b >= 0) invMass += 1.0f / m_motions[contact.b].EffectiveMass(contact.rb, contact.normal);
	if (invMass <= 0.0f) return;

	float previous = contact.impulse;
	contact.impulse = std::max(0.0f, previous - (ApproachSpeed(contact) + contact.closing) / invMass);
	b2Vec2 impulse = b2MulSV(contact.impulse - previous, contact.normal);

	if (contact.a >= 0) m_motions[contact.a].Apply(contact.ra, b2Neg(impulse));
	if (contact.b >= 0) m_motions[contact.b].Apply(contact.rb, impulse);
}

void FluidForces::Commit(Motion& motion, float dt) {
	if (motion.velocity.x == motion.startVelocity.x && motion.velocity.y == motion.startVelocity.y && motion.spin == motion.startSpin) return;

	float travel = dt * (kSubSteps + 1) / (2.0f * kSubSteps);
	b2BodyId body = motion.rb->body;
	b2Vec2 center = b2MulAdd(b2Body_GetWorldCenterOfMass(body), travel, b2Sub(motion.velocity, motion.startVelocity));
	b2Rot rotation = b2NormalizeRot(b2MulRot(b2Body_GetRotation(body), b2MakeRot((motion.spin - motion.startSpin) * travel)));
	b2Vec2 origin = b2Sub(center, b2RotateVector(rotation, b2Body_GetLocalCenterOfMass(body)));

	b2Body_SetTransform(body, origin, rotation);
	b2Body_SetLinearVelocity(body, motion.velocity);
	b2Body_SetAngularVelocity(body, motion.spin);
}
