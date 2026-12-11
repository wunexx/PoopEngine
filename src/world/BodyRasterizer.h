#pragma once

#include "RigidBody.h"
#include "Simulation.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class BodyRasterizer {
public:
	void RemoveBodies(std::vector<RigidBody>& bodies, Simulation& sim);
	void RemoveBody(RigidBody& rb, Simulation& sim);
	void WriteBodies(std::vector<RigidBody>& bodies, Simulation& sim);

private:
	struct Displaced {
		size_t index = 0;
		Cell cell;
		uint32_t color = 0;
	};

	struct Vacated {
		size_t index = 0;
		int span = 0;
	};

	enum class Visit {
		Skip,
		Expand,
		Stop
	};

	std::vector<Displaced> m_displaced;
	std::vector<Vacated> m_vacated;

	std::vector<uint32_t> m_visited;
	std::vector<size_t> m_parent;
	uint32_t m_visitStamp = 0;
	std::vector<size_t> m_queue;
	std::vector<size_t> m_path;

	void WriteBody(RigidBody& rb, Simulation& sim);
	bool Displace(Simulation& sim, const RigidBody& rb, const Displaced& displaced);
	bool PushLine(Simulation& sim, const Displaced& displaced, uint16_t pusher, int dx, int dy, size_t reach);
	bool RiseToSurface(Simulation& sim, const Displaced& displaced, uint16_t pusher);
	size_t FindAir(Simulation& sim, size_t start, uint16_t pusher, bool throughPusher, size_t limit);
	bool PushPath(Simulation& sim, const Displaced& displaced, uint16_t pusher, bool throughPusher, size_t limit);
	void Carry(Simulation& sim, const Displaced& displaced);
	void TracePath(size_t from, size_t to);
	void Restore(RigidBody& rb, Simulation& sim, const Displaced& displaced);
	void Fill(Simulation& sim, const Vacated& hole);
	bool SinkFromSurface(Simulation& sim, size_t hole);
	static int DepthBelowAir(Simulation& sim, size_t hole);

	template <typename Visitor>
	void Search(Simulation& sim, size_t start, size_t limit, Visitor visit);
};
