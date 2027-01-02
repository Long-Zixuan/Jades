#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>

#include <Windows.h>

extern "C" {

typedef struct jades_context jades_context;
typedef void (*jades_callback_t)(jades_context* ctx, void* user);

enum {
    JADES_API_VERSION = 1,
    JADES_TARGET_BLOCK = 0,
    JADES_TARGET_ENTITY = 1,
};

typedef struct jades_provider_desc {
    uint32_t        struct_size;
    char const*     uid;
    char const*     display_name;
    int             target;
    char const*     targets;
    int             priority;
    int             enabled_by_default;
    char const*     config_icon;
    jades_callback_t append;
    jades_callback_t icon;
    void*           user;
} jades_provider_desc;

typedef int (*jades_api_version_t)(void);
typedef uint64_t (*jades_register_provider_t)(jades_provider_desc const* desc);
typedef int (*jades_unregister_provider_t)(uint64_t id);
typedef int (*jades_ctx_target_t)(jades_context const* ctx);
typedef char const* (*jades_ctx_type_id_t)(jades_context* ctx);
typedef void (*jades_ctx_position_t)(jades_context const* ctx, int* x, int* y, int* z);
typedef void (*jades_ctx_add_line_t)(jades_context* ctx, char const* utf8);
typedef void (*jades_ctx_set_icon_item_t)(jades_context* ctx, char const* itemId);
typedef void (*jades_ctx_set_name_t)(jades_context* ctx, char const* utf8);

}

namespace jadesapi {

/// Header-only loader for jades.dll's C API. No import library is required.
/// If jades is not installed, available() is false and all calls are no-ops.
class Api {
public:
    static Api& get() {
        static Api instance;
        return instance;
    }

    [[nodiscard]] bool available() const {
        return mVersion != nullptr && mRegister != nullptr && mUnregister != nullptr && mVersion() >= JADES_API_VERSION;
    }

    uint64_t registerProvider(jades_provider_desc desc) const {
        desc.struct_size = sizeof(jades_provider_desc);
        if (!available()) return 0;
        return mRegister(&desc);
    }

    bool unregisterProvider(uint64_t id) const {
        return mUnregister != nullptr && mUnregister(id) != 0;
    }

    [[nodiscard]] int target(jades_context const* ctx) const {
        return mTarget != nullptr ? mTarget(ctx) : -1;
    }

    [[nodiscard]] char const* typeId(jades_context* ctx) const {
        return mTypeId != nullptr ? mTypeId(ctx) : nullptr;
    }

    void position(jades_context const* ctx, int& x, int& y, int& z) const {
        if (mPosition != nullptr) mPosition(ctx, &x, &y, &z);
    }

    void addLine(jades_context* ctx, std::string_view utf8) const {
        if (mAddLine != nullptr) {
            std::string storage(utf8);
            mAddLine(ctx, storage.c_str());
        }
    }

    void setIconItem(jades_context* ctx, std::string_view itemId) const {
        if (mSetIconItem != nullptr) {
            std::string storage(itemId);
            mSetIconItem(ctx, storage.c_str());
        }
    }

    /// Replace the displayed target name (UTF-8). No-op on older jades builds.
    void setName(jades_context* ctx, std::string_view utf8) const {
        if (mSetName != nullptr) {
            std::string storage(utf8);
            mSetName(ctx, storage.c_str());
        }
    }

private:
    Api() {
        HMODULE module = GetModuleHandleW(L"jades.dll");
        if (module == nullptr) return;
        auto load = [module](auto& fn, char const* name) {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(
                reinterpret_cast<void*>(GetProcAddress(module, name))
            );
        };
        load(mVersion, "jades_api_version");
        load(mRegister, "jades_register_provider");
        load(mUnregister, "jades_unregister_provider");
        load(mTarget, "jades_ctx_target");
        load(mTypeId, "jades_ctx_type_id");
        load(mPosition, "jades_ctx_position");
        load(mAddLine, "jades_ctx_add_line");
        load(mSetIconItem, "jades_ctx_set_icon_item");
        load(mSetName, "jades_ctx_set_name");
    }

    jades_api_version_t           mVersion       = nullptr;
    jades_register_provider_t     mRegister      = nullptr;
    jades_unregister_provider_t   mUnregister    = nullptr;
    jades_ctx_target_t            mTarget        = nullptr;
    jades_ctx_type_id_t           mTypeId        = nullptr;
    jades_ctx_position_t          mPosition      = nullptr;
    jades_ctx_add_line_t          mAddLine       = nullptr;
    jades_ctx_set_icon_item_t     mSetIconItem   = nullptr;
    jades_ctx_set_name_t          mSetName       = nullptr;
};

} // namespace jadesapi
