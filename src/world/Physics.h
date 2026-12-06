#pragma once

#include "render/DebugLine.h"
#include "BodyRasterizer.h"
#include "FluidRegions.h"
#include "PhysicsUnits.h"
#include "RigidBody.h"
#include "Simulation.h"

#include <box2d/box2d.h>

#include <cstdint>
#include <vector>

class Physics {
public:
	Physics() = default;
	~Physics();
	Physics(const Physics&) = delete;
	Physics& operator=(const Physics&) = delete;

	void Init();
	void Update(float dt, Simulation& sim);
	void CollectColliderLines(std::vector<DebugLine>& lines);

	uint16_t CreateBody(float x, float y, float angle, int width, int height, const std::vector<uint16_t>& materials);
	uint16_t CreateBoxBody(float x, float y, float angle, int width, int height, uint16_t material);

	void ApplyForce(uint16_t id, float fx, float fy);
	void ApplyImpulse(uint16_t id, float ix, float iy);
	void ApplyTorque(uint16_t id, float torque);
	void SetVelocity(uint16_t id, float vx, float vy);

	b2Vec2 GetPosition(uint16_t id) const;
	b2Vec2 GetVelocity(uint16_t id) const;
	float GetAngle(uint16_t id) const;
	float GetMass(uint16_t id) const;

private:
	b2WorldId m_world = b2_nullWorldId;
	b2BodyId m_terrain = b2_nullBodyId;
	std::vector<RigidBody> m_bodies;
	BodyRasterizer m_rasterizer;
	FluidRegions m_fluidRegions;

	uint32_t m_rngState = 0x2545F491u;
	uint32_t NextRandom();
	uint32_t VaryColor(uint32_t color);

	void RebuildTerrain(Simulation& sim);
	const RigidBody* FindBody(uint16_t id) const;
};
