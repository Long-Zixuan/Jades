#include "api/JadesProvider.h"

#include "game/ItemStackUtil.h"
#include "game/TargetInfo.h"

#include "jades/JadesApi.h"

#include "mc/world/item/ItemStack.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <vector>

struct jades_context {
    jades::TargetInfo* info     = nullptr;
    bool               iconSet  = false;
};

namespace jades::api {

namespace {

struct ProviderRecord {
    std::uint64_t   id             = 0;
    std::string     uid;
    std::string     displayName;
    std::string     targets; // comma-separated, empty means all
    std::string     configIcon;
    int             target         = JADES_TARGET_BLOCK;
    int             priority       = 0;
    bool            enabled        = true;
    jades_callback_t append        = nullptr;
    jades_callback_t icon          = nullptr;
    void*           user           = nullptr;
};

std::shared_mutex              gMutex;
std::vector<ProviderRecord>    gProviders;
std::atomic<std::uint64_t>     gNextId{1};

std::string copyString(char const* text, std::size_t maxBytes) {
    if (text == nullptr) return {};
    std::string value(text);
    if (value.size() > maxBytes) value.resize(maxBytes);
    return value;
}

bool validNamespace(std::string_view uid) {
    auto const colon = uid.find(':');
    if (colon == std::string_view::npos || colon == 0 || colon + 1 >= uid.size()) return false;
    std::string_view const ns = uid.substr(0, colon);
    for (std::string_view const reserved : {"minecraft", "jades", "jade", "jade_access", "debug"}) {
        if (ns == reserved) return false;
    }
    return true;
}

std::vector<std::string> parseTargets(std::string const& csv) {
    std::vector<std::string> out;
    if (csv.empty()) return out;
    std::size_t start = 0;
    while (start <= csv.size()) {
        auto const comma = csv.find(',', start);
        std::string part = csv.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
        auto const first = part.find_first_not_of(" \t");
        auto const last = part.find_last_not_of(" \t");
        if (first != std::string::npos) out.push_back(part.substr(first, last - first + 1));
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    return out;
}

bool matches(ProviderRecord const& provider, TargetInfo const& info) {
    if (!provider.enabled) return false;
    if (provider.target != (info.kind == TargetKind::Block ? JADES_TARGET_BLOCK : JADES_TARGET_ENTITY)) return false;
    auto const targets = parseTargets(provider.targets);
    if (targets.empty()) return true;
    return std::find(targets.begin(), targets.end(), info.typeId) != targets.end();
}

int targetKind(jades_context const* ctx) {
    if (ctx == nullptr || ctx->info == nullptr) return -1;
    return ctx->info->kind == TargetKind::Block ? JADES_TARGET_BLOCK : JADES_TARGET_ENTITY;
}

} // namespace

void applyProviders(TargetInfo& info) {
    if (!info.valid()) return;
    std::shared_lock lock(gMutex);

    std::vector<ProviderRecord const*> selected;
    selected.reserve(gProviders.size());
    for (auto const& provider : gProviders) {
        if (matches(provider, info)) selected.push_back(&provider);
    }
    std::stable_sort(selected.begin(), selected.end(), [](ProviderRecord const* a, ProviderRecord const* b) {
        return a->priority < b->priority;
    });

    bool iconDone = false;
    for (ProviderRecord const* provider : selected) {
        jades_context ctx{&info, false};
        if (provider->append != nullptr) {
            try {
                provider->append(&ctx, provider->user);
            } catch (...) {
            }
        }
        if (provider->icon != nullptr && !iconDone) {
            jades_context iconCtx{&info, false};
            try {
                provider->icon(&iconCtx, provider->user);
            } catch (...) {
            }
            if (iconCtx.iconSet) iconDone = true;
        }
    }
}

std::vector<ProviderSummary> listProviders() {
    std::shared_lock lock(gMutex);
    std::vector<ProviderSummary> out;
    for (auto const& provider : gProviders) {
        out.push_back(ProviderSummary{
            provider.id,
            provider.uid,
            provider.displayName.empty() ? provider.uid : provider.displayName,
            provider.configIcon,
            provider.enabled,
        });
    }
    return out;
}

bool toggleProvider(std::uint64_t id) {
    std::unique_lock lock(gMutex);
    for (auto& provider : gProviders) {
        if (provider.id == id) {
            provider.enabled = !provider.enabled;
            return provider.enabled;
        }
    }
    return false;
}

} // namespace jades::api

extern "C" {

__declspec(dllexport) int jades_api_version() { return JADES_API_VERSION; }

__declspec(dllexport) std::uint64_t jades_register_provider(jades_provider_desc const* desc) {
    if (desc == nullptr || desc->struct_size != sizeof(jades_provider_desc)) return 0;
    if (desc->append == nullptr && desc->icon == nullptr) return 0;
    if (desc->uid == nullptr || desc->target < JADES_TARGET_BLOCK || desc->target > JADES_TARGET_ENTITY) return 0;

    jades::api::ProviderRecord record;
    record.uid        = jades::api::copyString(desc->uid, 128);
    record.displayName = jades::api::copyString(desc->display_name, 128);
    record.targets    = jades::api::copyString(desc->targets, 1024);
    record.configIcon = jades::api::copyString(desc->config_icon, 128);
    record.target     = desc->target;
    record.priority   = desc->priority;
    record.enabled    = desc->enabled_by_default != 0;
    record.append     = desc->append;
    record.icon       = desc->icon;
    record.user       = desc->user;
    if (!jades::api::validNamespace(record.uid)) return 0;

    std::unique_lock lock(jades::api::gMutex);
    for (auto const& existing : jades::api::gProviders) {
        if (existing.uid == record.uid) return 0;
    }
    record.id = jades::api::gNextId.fetch_add(1, std::memory_order_relaxed);
    if (record.id == 0) record.id = jades::api::gNextId.fetch_add(1, std::memory_order_relaxed);
    jades::api::gProviders.push_back(std::move(record));
    return jades::api::gProviders.back().id;
}

__declspec(dllexport) int jades_unregister_provider(std::uint64_t id) {
    std::unique_lock lock(jades::api::gMutex);
    auto const it = std::find_if(
        jades::api::gProviders.begin(),
        jades::api::gProviders.end(),
        [id](jades::api::ProviderRecord const& p) { return p.id == id; }
    );
    if (it == jades::api::gProviders.end()) return 0;
    jades::api::gProviders.erase(it);
    return 1;
}

__declspec(dllexport) int jades_ctx_target(jades_context const* ctx) { return jades::api::targetKind(ctx); }

__declspec(dllexport) char const* jades_ctx_type_id(jades_context* ctx) {
    if (ctx == nullptr || ctx->info == nullptr) return nullptr;
    return ctx->info->typeId.c_str();
}

__declspec(dllexport) void jades_ctx_set_name(jades_context* ctx, char const* utf8) {
    if (ctx == nullptr || ctx->info == nullptr || utf8 == nullptr) return;
    std::string text(utf8);
    if (text.empty()) return;
    ctx->info->name = std::move(text);
}

__declspec(dllexport) void jades_ctx_position(jades_context const* ctx, int* x, int* y, int* z) {
    if (x != nullptr) *x = ctx != nullptr && ctx->info != nullptr ? ctx->info->posX : 0;
    if (y != nullptr) *y = ctx != nullptr && ctx->info != nullptr ? ctx->info->posY : 0;
    if (z != nullptr) *z = ctx != nullptr && ctx->info != nullptr ? ctx->info->posZ : 0;
}

__declspec(dllexport) void jades_ctx_add_line(jades_context* ctx, char const* utf8) {
    if (ctx == nullptr || ctx->info == nullptr || utf8 == nullptr) return;
    std::string text(utf8);
    if (text.empty() || ctx->info->extraLines.size() >= 64) return;
    std::size_t start = 0;
    while (start <= text.size() && ctx->info->extraLines.size() < 64) {
        auto const newline = text.find('\n', start);
        std::string line = text.substr(start, newline == std::string::npos ? std::string::npos : newline - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) {
            if (line.size() > 256) line.resize(256);
            jades::InfoLine infoLine{};
            infoLine.text = std::move(line);
            ctx->info->extraLines.push_back(std::move(infoLine));
        }
        if (newline == std::string::npos) break;
        start = newline + 1;
    }
}

__declspec(dllexport) void jades_ctx_set_icon_item(jades_context* ctx, char const* itemId) {
    if (ctx == nullptr || ctx->info == nullptr || itemId == nullptr || itemId[0] == '\0') return;
    ItemStack stack{};
    stack.reinit(itemId, 1, 0);
    if (stack.isNull() || !stack.mItem) return;
    jades::clearPickupAnimation(stack);
    ctx->info->iconStack = std::move(stack);
    ctx->info->hasItemIcon = true;
    ctx->iconSet = true;
}

} // extern "C"
