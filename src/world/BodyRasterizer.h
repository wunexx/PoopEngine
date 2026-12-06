#pragma once

#include "RigidBody.h"
#include "Simulation.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class BodyRasterizer {
public:
	void RemoveBodies(std::vector<RigidBody>& bodies, Simulation& sim);
	void WriteBodies(std::vector<RigidBody>& bodies, Simulation& sim);

private:
	struct Displaced {
		size_t index = 0;
		Cell cell;
		uint32_t color = 0;
	};

	enum class Visit {
		Skip,
		Expand,
		Stop
	};

	std::vector<Displaced> m_displaced;
	std::vector<size_t> m_vacated;

	std::vector<uint32_t> m_visited;
	uint32_t m_visitStamp = 0;
	std::vector<size_t> m_queue;

	void WriteBody(RigidBody& rb, Simulation& sim);
	bool Displace(Simulation& sim, const Displaced& displaced, uint16_t pusher);
	void Restore(RigidBody& rb, Simulation& sim, const Displaced& displaced);
	void Fill(Simulation& sim, size_t hole);

	template <typename Visitor>
	void Search(Simulation& sim, size_t start, size_t limit, Visitor visit);
};
