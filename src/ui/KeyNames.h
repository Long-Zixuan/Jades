#pragma once

#include <string>

namespace jades::ui {

/// Human-readable key label used by the key-binding UI and chat hints.
[[nodiscard]] std::string keyDisplayName(int keyCode);

} // namespace jades::ui
