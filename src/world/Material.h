#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

constexpr uint32_t MakeColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
	return (a << 24) | (b << 16) | (g << 8) | r;
}

enum class MaterialState {   
	Air, 
	Powder,
	Liquid,
	Solid,
	Gas
};

struct Material {
	std::string name;
	uint32_t color = MakeColor(0, 0, 0, 0);

	float density = 0.0;
	MaterialState state = MaterialState::Air;
	float drag = 0.0f;
	float viscosity = 0.0f;
	float friction = 0.0f;
	float fallSpeed = 0.0f;
};

inline bool IsFluid(const Material& material) {
	return material.state == MaterialState::Liquid
		|| material.state == MaterialState::Powder
		|| material.state == MaterialState::Gas;
}

class MaterialRegistry {
public:
	static constexpr size_t kMaxMaterials = 0xFFFF;

	const Material& operator[](size_t id) const { return m_materials[id]; }
	size_t Size() const { return m_materials.size(); }

	int Find(std::string_view name) const {
		for (size_t i = 0; i < m_materials.size(); i++) {
			const std::string& candidate = m_materials[i].name;
			bool same = std::equal(candidate.begin(), candidate.end(), name.begin(), name.end(), [](char a, char b) {
				return std::tolower((unsigned char)a) == std::tolower((unsigned char)b);
			});
			if (same) return (int)i;
		}
		return -1;
	}

	int Register(const Material& material) {
		if (material.name.empty() || Find(material.name) >= 0 || m_materials.size() >= kMaxMaterials) return -1;
		m_materials.push_back(material);
		return (int)m_materials.size() - 1;
	}

private:
	std::vector<Material> m_materials = { { "Air", MakeColor(0, 0, 0, 0), 0.0f, MaterialState::Air } };
};

inline MaterialRegistry g_materials;
