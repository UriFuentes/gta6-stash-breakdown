#pragma once
#include "core/rows.h"
#include "game/image.h"

// Checks the game, installs the hook and starts. False: the mod stays idle.
bool modStart(const ImageInfo& image, const rows::Settings& settings);
// New settings while the game runs. Any thread.
void modSetSettings(const rows::Settings& settings);
