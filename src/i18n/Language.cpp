#include "i18n/Language.h"

#include "ll/api/mod/NativeMod.h"

#include "mc/locale/I18n.h"
#include "mc/locale/Localization.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <utility>

namespace jades::i18n {

namespace {

using Table = std::unordered_map<std::string, std::string>;
using Tables = std::unordered_map<std::string, Table>;

Tables      gTables;
std::string gLocale = "en_us";

std::string lower(std::string value) {
    for (char& c : value) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return value;
}

std::string detectLocale() {
    try {
        auto language = getI18n().getCurrentLanguage();
        std::string code = lower(std::string(language->mCode.get()));
        if (!code.empty()) {
            return code;
        }
    } catch (...) {
    }
    return "en_us";
}

bool loadFile(std::filesystem::path const& path, Table& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    auto json = nlohmann::json::parse(in, nullptr, false);
    if (json.is_discarded() || !json.is_object()) return false;
    for (auto const& [key, value] : json.items()) {
        if (value.is_string()) {
            out[key] = value.get<std::string>();
        }
    }
    return true;
}

std::string const* lookup(std::string const& localeCode, std::string const& key) {
    auto const table = gTables.find(localeCode);
    if (table == gTables.end()) return nullptr;
    auto const found = table->second.find(key);
    return found == table->second.end() ? nullptr : &found->second;
}

} // namespace

void initialize() {
    gTables.clear();
    gLocale = detectLocale();

    auto mod = ll::mod::NativeMod::current();
    if (!mod) return;

    std::error_code ec;
    auto const      langDir = std::filesystem::path(mod->getModDir()) / "lang";
    if (!std::filesystem::is_directory(langDir, ec)) return;

    for (auto const& entry : std::filesystem::directory_iterator(langDir, ec)) {
        if (ec || !entry.is_regular_file() || entry.path().extension() != ".json") continue;
        loadFile(entry.path(), gTables[lower(entry.path().stem().string())]);
    }
}

std::string tr(std::string_view key) {
    std::string storage(key);
    for (std::string const* candidate : {lookup(gLocale, storage), lookup("en_us", storage)}) {
        if (candidate != nullptr) return *candidate;
    }
    return storage;
}

std::string format(std::string_view key, std::initializer_list<std::string> arguments) {
    std::string pattern = tr(key);
    if (arguments.size() == 0) return pattern;

    auto args = arguments.begin();
    std::string out;
    out.reserve(pattern.size() + 16);
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == '{' && i + 1 < pattern.size() && pattern[i + 1] == '}') {
            if (args != arguments.end()) {
                out += *args++;
            } else {
                out += "{}";
            }
            ++i;
        } else {
            out.push_back(pattern[i]);
        }
    }
    return out;
}

std::string const& locale() { return gLocale; }

} // namespace jades::i18n
