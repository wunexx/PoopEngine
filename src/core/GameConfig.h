#pragma once

#include <string>

struct GameConfig {
	std::string title;
	int width = 1280;
	int height = 720;
	int scale = 4;
	float tickRate = 100.0f;
	bool realtime = true;
	bool physics = true;
	float gravity = 200.0f;
	float edgeFriction = 0.6f;
};
