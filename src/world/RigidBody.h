#pragma once

#include <box2d/box2d.h>

#include <cstdint>
#include <vector>

struct PlacedCell {
	size_t index = 0;
	float x = 0.0f;
	float y = 0.0f;
};

struct FluidFace {
	b2Vec2 normal = { 0.0f, 0.0f };
	b2Vec2 r = { 0.0f, 0.0f };
	float push = 0.0f;
	float density = 0.0f;
	float drag = 0.0f;
	float friction = 0.0f;
	float frictionImpulse = 0.0f;
};

struct RigidBody {
	uint16_t id = 0;
	b2BodyId body = b2_nullBodyId;

	int width = 0;
	int height = 0;
	std::vector<uint16_t> materials;
	std::vector<uint32_t> colors;

	std::vector<PlacedCell> placedCells;
	std::vector<FluidFace> fluidFaces;

	bool drawn = false;
	b2Transform drawTransform = { { 0.0f, 0.0f }, { 1.0f, 0.0f } };
};
