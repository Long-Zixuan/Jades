#include "ui/SpringFestival.h"

#include <windows.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Globalization.h>

#include <chrono>
#include <mutex>

namespace jades::ui {

bool isSpringFestivalSeason() {
    static std::mutex                       mutex;
    static std::chrono::steady_clock::time_point nextCheck{};
    static bool                             cached = false;

    auto const now = std::chrono::steady_clock::now();
    std::lock_guard lock(mutex);
    if (now < nextCheck) return cached;
    nextCheck = now + std::chrono::minutes(1);
    cached    = false;

    try {
        static std::once_flag apartmentInit;
        std::call_once(apartmentInit, [] {
            try {
                winrt::init_apartment(winrt::apartment_type::multi_threaded);
            } catch (...) {
                // The game may already have initialized COM in another mode.
            }
        });

        using winrt::Windows::Globalization::Calendar;
        Calendar calendar{};
        using winrt::Windows::Globalization::CalendarIdentifiers;
        calendar.ChangeCalendarSystem(CalendarIdentifiers::ChineseLunar());
        try {
            calendar.ChangeTimeZone(L"China Standard Time");
        } catch (...) {
            // Newer Windows builds may only accept the IANA identifier.
            try { calendar.ChangeTimeZone(L"Asia/Shanghai"); } catch (...) {}
        }
        calendar.SetDateTime(winrt::clock::now());

        int const lunarMonth = calendar.Month();
        int const lunarDay   = calendar.Day();

        // Lantern Festival is the 15th day of the first lunar month.
        if (lunarMonth == 1 && lunarDay >= 1 && lunarDay <= 15) {
            cached = true;
            return cached;
        }

        // New Year's Eve can be lunar 12/29 or 12/30. The next day being
        // 1/1 identifies it without assuming which month length this year has.
        if (lunarMonth == 12 && lunarDay >= 29) {
            calendar.AddDays(1);
            cached = calendar.Month() == 1 && calendar.Day() == 1;
        }
    } catch (...) {
        cached = false;
    }
    return cached;
}

} // namespace jades::ui
