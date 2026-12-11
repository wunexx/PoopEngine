#pragma once

#include "render/DebugLine.h"
#include "BodyRasterizer.h"
#include "FluidForces.h"
#include "FluidRegions.h"
#include "PhysicsUnits.h"
#include "RigidBody.h"
#include "Simulation.h"

#include <box2d/box2d.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class Physics {
public:
	static constexpr uint16_t kTerrainId = 0;

	Physics() = default;
	~Physics();
	Physics(const Physics&) = delete;
	Physics& operator=(const Physics&) = delete;

	void Init(float gravity, float edgeFriction);
	void Update(float dt, Simulation& sim);
	void CollectColliderLines(std::vector<DebugLine>& lines);

	uint16_t CreateBody(float x, float y, float angle, int width, int height, const std::vector<uint16_t>& materials, bool varyColor = false);
	uint16_t CreateBoxBody(float x, float y, float angle, int width, int height, uint16_t material, bool varyColor = false);
	bool DestroyBody(uint16_t id, Simulation& sim);
	bool BodyExists(uint16_t id) const;

	void SetTag(uint16_t id, const std::string& tag);
	const std::string* GetTag(uint16_t id) const;
	std::vector<uint16_t> FindByTag(const std::string& tag) const;

	const std::vector<CollisionEvent>& GetCollisionEvents() const { return m_collisionEvents; }

	void ApplyForce(uint16_t id, float fx, float fy);
	void ApplyImpulse(uint16_t id, float ix, float iy);
	void ApplyTorque(uint16_t id, float torque);
	void SetVelocity(uint16_t id, float vx, float vy);

	b2Vec2 GetPosition(uint16_t id) const;
	b2Vec2 GetVelocity(uint16_t id) const;
	float GetAngle(uint16_t id) const;
	float GetMass(uint16_t id) const;

	void SetGravity(float gravity);
	float GetGravity() const;

private:
	b2WorldId m_world = b2_nullWorldId;
	b2BodyId m_terrain = b2_nullBodyId;
	float m_gravity = 0.0f;
	float m_edgeFriction = 0.0f;
	static constexpr uint32_t kNoBody = 0xFFFFFFFFu;

	std::vector<RigidBody> m_bodies;
	std::vector<uint32_t> m_bodyIndex = std::vector<uint32_t>((size_t)kMaxBodyId + 1, kNoBody);
	uint16_t m_nextId = 1;

	std::vector<std::pair<uint16_t, uint16_t>> m_touching;
	std::vector<std::pair<uint16_t, uint16_t>> m_touchingNext;
	std::vector<b2ContactData> m_contactBuffer;
	std::vector<CollisionEvent> m_collisionEvents;
	BodyRasterizer m_rasterizer;
	FluidRegions m_fluidRegions;
	FluidForces m_fluidForces;

	uint32_t m_rngState = 0x2545F491u;
	uint32_t NextRandom();
	uint32_t VaryColor(uint32_t color);

	void RebuildTerrain(Simulation& sim);
	const RigidBody* FindBody(uint16_t id) const;
	RigidBody* FindBody(uint16_t id);
	void UpdateCollisions();
	uint16_t AllocateId();
};
