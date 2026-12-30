#pragma once

#include "game/TargetInfo.h"

class Actor;

namespace jades::client {

void enableBreedingPreview();
void disableBreedingPreview();
void resetBreedingPreview();

/// Appends a breeding-cooldown line when the target is a breedable adult.
/// Reads the client component when present (local/server builds), otherwise
/// uses the optional server bridge to fetch the server-side cooldown.
void fillBreedingPreview(TargetInfo& info, Actor const& actor);

} // namespace jades::client
