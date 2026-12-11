#pragma once

#include <box2d/box2d.h>

#include <cstdint>
#include <string>
#include <vector>

inline constexpr uint16_t kMaxBodyId = 0xFFFF;

inline uint16_t BodyIdOf(b2BodyId body) {
	return (uint16_t)(uintptr_t)b2Body_GetUserData(body);
}

struct FluidFace {
	b2Vec2 normal = { 0.0f, 0.0f };
	b2Vec2 r = { 0.0f, 0.0f };
	float push = 0.0f;
	float density = 0.0f;
	float drag = 0.0f;
	float viscosity = 0.0f;
	float friction = 0.0f;
	bool granular = false;
	float capacity = 0.0f;
	float supportImpulse = 0.0f;
	float frictionImpulse = 0.0f;
};

struct CollisionEvent {
	uint16_t body = 0;
	uint16_t other = 0;
	bool began = false;
};

struct RigidBody {
	uint16_t id = 0;
	b2BodyId body = b2_nullBodyId;
	std::string tag;

	int width = 0;
	int height = 0;
	std::vector<uint16_t> materials;
	std::vector<uint32_t> colors;

	std::vector<size_t> placedCells;
	std::vector<FluidFace> fluidFaces;

	bool drawn = false;
	b2Transform drawTransform = { { 0.0f, 0.0f }, { 1.0f, 0.0f } };
};
