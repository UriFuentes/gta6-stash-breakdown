#pragma once
#include <string_view>

// Appends one timestamped line to <asi folder>\StashBreakdown\StashBreakdown.log.
// Thread-safe; never throws.
void logLine(std::string_view line);
