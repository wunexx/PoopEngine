#pragma once

#include "FluidRegions.h"
#include "RigidBody.h"
#include "Simulation.h"

#include <box2d/box2d.h>

#include <cstdint>
#include <vector>

class FluidForces {
public:
	void ApplyPressure(RigidBody& rb, Simulation& sim, FluidRegions& regions, float gravity);
	void ApplyResistance(std::vector<RigidBody>& bodies, const std::vector<uint32_t>& bodyIndex, float dt);

private:
	struct Motion {
		RigidBody* rb = nullptr;
		float invMass = 0.0f;
		float invInertia = 0.0f;
		b2Vec2 velocity = { 0.0f, 0.0f };
		b2Vec2 startVelocity = { 0.0f, 0.0f };
		float spin = 0.0f;
		float startSpin = 0.0f;

		b2Vec2 PointVelocity(b2Vec2 r) const;
		float EffectiveMass(b2Vec2 r, b2Vec2 dir) const;
		void Apply(b2Vec2 r, b2Vec2 impulse);
	};

	struct BodyContact {
		int a = -1;
		int b = -1;
		b2Vec2 normal = { 0.0f, 0.0f };
		b2Vec2 ra = { 0.0f, 0.0f };
		b2Vec2 rb = { 0.0f, 0.0f };
		float closing = 0.0f;
		float impulse = 0.0f;
	};

	std::vector<Motion> m_motions;
	std::vector<BodyContact> m_contacts;
	std::vector<b2ContactData> m_contactData;

	static void ApplyDrag(Motion& motion, float dt);
	static void SolveFaces(Motion& motion, float dt);
	void GatherContacts(const std::vector<uint32_t>& bodyIndex, float dt);
	void SolveContact(BodyContact& contact);
	float ApproachSpeed(const BodyContact& contact) const;
	static void Commit(Motion& motion, float dt);
};
