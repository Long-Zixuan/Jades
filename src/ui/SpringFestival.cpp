#include "ui/SpringFestival.h"

#include <windows.h>

#include <array>

namespace jades::ui {

namespace {

struct SpringFestivalDate {
    int year;
    int month;
    int day;
};

// Gregorian dates of Chinese New Year (lunar 1/1), 2026-2036.
constexpr std::array<SpringFestivalDate, 11> kSpringFestivalDates{{
    {2026, 2, 17},
    {2027, 2, 6},
    {2028, 1, 26},
    {2029, 2, 13},
    {2030, 2, 3},
    {2031, 1, 23},
    {2032, 2, 11},
    {2033, 1, 31},
    {2034, 2, 19},
    {2035, 2, 8},
    {2036, 1, 28},
}};

// Days since 1970-01-01 in the proleptic Gregorian calendar.
constexpr int daysFromCivil(int year, int month, int day) {
    year -= month <= 2;
    int const era = (year >= 0 ? year : year - 399) / 400;
    int const yoe = year - era * 400;
    int const doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    int const doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

} // namespace

bool isSpringFestivalSeason() {
    SYSTEMTIME local{};
    GetLocalTime(&local);
    int const today = daysFromCivil(local.wYear, local.wMonth, local.wDay);

    for (auto const& date : kSpringFestivalDates) {
        if (date.year != local.wYear) continue;
        int const newYear = daysFromCivil(date.year, date.month, date.day);
        // Start on New Year's Eve (the day immediately before lunar 1/1,
        // whether it is lunar 12/29 or 12/30), end on Lantern Festival (1/15).
        return today >= newYear - 1 && today <= newYear + 14;
    }
    return false;
}

} // namespace jades::ui
