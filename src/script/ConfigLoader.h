#pragma once

#include "core/GameConfig.h"

#include <filesystem>
#include <string>

bool LoadGameConfig(const std::filesystem::path& gameDir, GameConfig& config, std::string& error);
