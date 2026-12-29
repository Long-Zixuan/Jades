#pragma once

namespace jades::ui {

/// True from Chinese New Year's Eve (lunar month 12 last day, including a
/// 29-day month) through the Lantern Festival (lunar month 1 day 15).
/// Uses the Windows ChineseLunar calendar in China Standard Time.
[[nodiscard]] bool isSpringFestivalSeason();

} // namespace jades::ui
