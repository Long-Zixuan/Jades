#pragma once

#include "mc/world/item/ItemStackBase.h"

namespace jades {

/// Created icon stacks have never been picked up. renderGuiItemNew reads these
/// fields for the pickup-pop animation, so they must be reset explicitly for
/// fresh ItemStacks reconstructed from snapshots or reinit().
inline void clearPickupAnimation(ItemStackBase& stack) {
    stack.mShowPickUp  = false;
    stack.mWasPickedUp = false;
    stack.mPickupTime  = {};
}

} // namespace jades
