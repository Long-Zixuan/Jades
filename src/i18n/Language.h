#pragma once

#include <initializer_list>
#include <string>
#include <string_view>

namespace jades::i18n {

/// Loads mods/jades/lang/*.json and selects the language matching the game's
/// current locale. Missing keys fall back to en_us, then to the key itself.
void initialize();

[[nodiscard]] std::string tr(std::string_view key);

/// Translates a pattern containing "{}" placeholders and fills them in order.
[[nodiscard]] std::string format(std::string_view key, std::initializer_list<std::string> arguments);

/// Normalized current locale, e.g. "zh_cn" / "en_us".
[[nodiscard]] std::string const& locale();

} // namespace jades::i18n
