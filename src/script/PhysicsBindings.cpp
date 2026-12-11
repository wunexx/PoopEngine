#include "Bindings.h"
#include "core/EngineControl.h"
#include "world/Physics.h"
#include "world/Simulation.h"

#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace {

uint16_t BodyId(int id) {
	return id > 0 && id <= kMaxBodyId ? (uint16_t)id : 0;
}

void RequireSize(const Simulation& sim, int width, int height) {
	if (width < 1 || height < 1 || width > sim.GetWidth() || height > sim.GetHeight()) {
		throw std::runtime_error("body size must be from 1x1 to the world size (" + std::to_string(sim.GetWidth()) + "x" + std::to_string(sim.GetHeight()) + ")");
	}
}

uint16_t RequireBody(uint16_t id) {
	if (id == 0) throw std::runtime_error("could not create body (size, materials or body limit)");
	return id;
}

}

void BindPhysics(sol::state& lua, Physics& physics, Simulation& sim, bool enabled, const EngineControl& control) {
	sol::table table = lua.create_named_table("physics");

	table.set_function("create_box", [&physics, &sim](float x, float y, int width, int height, const sol::object& material, sol::optional<float> angle, sol::optional<bool> varyColor) {
		RequireSize(sim, width, height);
		uint16_t id = (uint16_t)ResolveMaterial(material);
		return (int)RequireBody(physics.CreateBoxBody(x, y, angle.value_or(0.0f), width, height, id, varyColor.value_or(false)));
	});

	table.set_function("create_body", [&physics, &sim](float x, float y, int width, int height, const sol::table& pixels, sol::optional<float> angle, sol::optional<bool> varyColor) {
		RequireSize(sim, width, height);
		size_t count = (size_t)width * height;
		if (pixels.size() != count) throw std::runtime_error("pixels must have width * height entries");

		std::vector<uint16_t> materials(count);
		for (size_t i = 0; i < count; i++) {
			materials[i] = (uint16_t)ResolveMaterial(pixels[i + 1]);
		}

		return (int)RequireBody(physics.CreateBody(x, y, angle.value_or(0.0f), width, height, materials, varyColor.value_or(false)));
	});

	table.set_function("destroy", [&physics, &sim](int id) { return physics.DestroyBody(BodyId(id), sim); });
	table.set_function("exists", [&physics](int id) { return physics.BodyExists(BodyId(id)); });

	table["TERRAIN"] = (int)Physics::kTerrainId;

	table.set_function("set_tag", [&physics](int id, const std::string& tag) { physics.SetTag(BodyId(id), tag); });

	table.set_function("tag", [&physics](int id) -> std::optional<std::string> {
		const std::string* tag = physics.GetTag(BodyId(id));
		if (!tag) return std::nullopt;
		return *tag;
	});

	table.set_function("find_by_tag", [&physics](const std::string& tag, sol::this_state state) {
		sol::state_view lua(state);
		sol::table ids = lua.create_table();
		for (uint16_t id : physics.FindByTag(tag)) ids.add((int)id);
		return ids;
	});

	table.set_function("apply_force", [&physics, &control](int id, float fx, float fy) {
		if (!control.paused) physics.ApplyForce(BodyId(id), fx, fy);
	});
	table.set_function("apply_impulse", [&physics](int id, float ix, float iy) { physics.ApplyImpulse(BodyId(id), ix, iy); });
	table.set_function("apply_torque", [&physics, &control](int id, float torque) {
		if (!control.paused) physics.ApplyTorque(BodyId(id), torque);
	});
	table.set_function("set_velocity", [&physics](int id, float vx, float vy) { physics.SetVelocity(BodyId(id), vx, vy); });

	table.set_function("position", [&physics](int id) {
		b2Vec2 p = physics.GetPosition(BodyId(id));
		return std::make_tuple(p.x, p.y);
	});

	table.set_function("velocity", [&physics](int id) {
		b2Vec2 v = physics.GetVelocity(BodyId(id));
		return std::make_tuple(v.x, v.y);
	});

	table.set_function("angle", [&physics](int id) { return physics.GetAngle(BodyId(id)); });
	table.set_function("mass", [&physics](int id) { return physics.GetMass(BodyId(id)); });

	table.set_function("set_gravity", [&physics](float gravity) {
		if (!std::isfinite(gravity)) throw std::runtime_error("gravity must be a finite number");
		physics.SetGravity(gravity);
	});
	table.set_function("gravity", [&physics]() { return physics.GetGravity(); });

	if (!enabled) {
		std::vector<std::string> names;
		for (const auto& entry : table) {
			if (entry.second.get_type() == sol::type::function) names.push_back(entry.first.as<std::string>());
		}
		for (const std::string& name : names) {
			table.set_function(name, [name](sol::variadic_args) -> int {
				throw std::runtime_error("physics." + name + " can't be used, physics is disabled in conf.lua");
			});
		}
	}

	table.set_function("enabled", [enabled]() { return enabled; });
}
