#pragma once
#include <filesystem>

#include "core/rows.h"

// Writes the commented default ini if there is none. Never overwrites.
void writeDefaultConfig(const std::filesystem::path& ini);
// Missing values come back as the defaults, others are kept within reason.
rows::Settings loadConfig(const std::filesystem::path& ini);
