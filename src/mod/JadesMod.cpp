#include "mod/JadesMod.h"

#include "game/TargetInfo.h"
#include "ui/JadesHud.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/render/UIRenderEvent.h"
#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/service/Bedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/deps/input/HIDController.h"
#include "mc/deps/input/Keyboard.h"

#include <atomic>
#include <exception>
#include <string>

namespace jades {

namespace {

ll::event::ListenerPtr g_renderListener;
ll::event::ListenerPtr g_keyListener;
bool                   g_hudVisible    = true;
bool                   g_toggleKeyHeld = false;
std::atomic<bool>      g_toggleRequested{false};

void onAfterUIRender(ll::event::AfterUIRenderEvent& event) {
    try {
        auto client = ll::service::getClientInstance();

        // Key events arrive from the input path. Consume the request on the UI/render
        // callback before drawing so HUD state and the chat notification are always
        // touched on the game's UI thread.
        if (g_toggleRequested.exchange(false, std::memory_order_acq_rel)) {
            LocalPlayer* player = client ? client->getLocalPlayer() : nullptr;
            if (player != nullptr) {
                g_hudVisible = !g_hudVisible;
                if (g_hudVisible) {
                    player->sendMessage("§b[jades] §f已显示信息提示。");
                } else {
                    player->sendMessage("§b[jades] §f已隐藏信息提示，再次按小键盘 1 可显示。");
                }
            }
        }

        if (!client || !g_hudVisible) {
            return;
        }

        // Never draw over the inventory, a container, pause/death screens, chat,
        // loading screens or the main menu. The same check is repeated against the
        // live client state inside queryTarget().
        std::string const renderingScreen = event.screenView().getScreenName();
        if (!isGameplayHud(*client, renderingScreen)) {
            return;
        }

        TargetInfo const target = queryTarget(*client);
        if (!target.valid()) {
            return;
        }

        renderJadesHud(event.uiRenderContext(), *client, target);
    } catch (std::exception const& error) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            if (auto mod = ll::mod::NativeMod::current()) {
                mod->getLogger().error("[hud] render callback failed: {}", error.what());
            }
        }
    } catch (...) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            if (auto mod = ll::mod::NativeMod::current()) {
                mod->getLogger().error("[hud] render callback failed (unknown exception)");
            }
        }
    }
}

void onKeyInput(ll::event::input::KeyInputEvent& event) {
    if (event.keyCode() != Keyboard::Numpad1) {
        return;
    }

    // React to the Down edge only. Holding NumPad1 generates Down repeats that
    // must not flicker the HUD; the Up event rearms the toggle.
    bool const down = event.isDown();
    if (down == g_toggleKeyHeld) {
        return;
    }
    g_toggleKeyHeld = down;
    if (!down || event.controller().mTextboxIsFocused) {
        return;
    }

    g_toggleRequested.store(true, std::memory_order_release);
}

void removeRenderListener() {
    if (!g_renderListener) {
        return;
    }
    ll::event::EventBus::getInstance().removeListener<ll::event::AfterUIRenderEvent>(g_renderListener);
    g_renderListener.reset();
}

void removeKeyListener() {
    if (!g_keyListener) {
        return;
    }
    ll::event::EventBus::getInstance().removeListener<ll::event::input::KeyInputEvent>(g_keyListener);
    g_keyListener.reset();
}

} // namespace

JadesMod& JadesMod::getInstance() {
    static JadesMod instance;
    return instance;
}

bool JadesMod::load() {
    getSelf().getLogger().info("jades 0.0.1-alpha loading (client HUD, LeviLamina 26.60.13)");
    return true;
}

bool JadesMod::enable() {
    auto& bus = ll::event::EventBus::getInstance();
    if (!g_renderListener) {
        g_renderListener = bus.emplaceListener<ll::event::AfterUIRenderEvent>(&onAfterUIRender);
    }
    if (!g_keyListener) {
        g_keyListener = bus.emplaceListener<ll::event::input::KeyInputEvent>(&onKeyInput);
    }
    g_hudVisible    = true;
    g_toggleKeyHeld = false;
    g_toggleRequested.store(false, std::memory_order_release);
    getSelf().getLogger().info("jades enabled: HUD and NumPad1 toggle listeners registered.");
    return true;
}

bool JadesMod::disable() {
    removeRenderListener();
    removeKeyListener();
    g_hudVisible    = true;
    g_toggleKeyHeld = false;
    g_toggleRequested.store(false, std::memory_order_release);
    getSelf().getLogger().info("jades disabled.");
    return true;
}

bool JadesMod::unload() {
    removeRenderListener();
    removeKeyListener();
    g_hudVisible    = true;
    g_toggleKeyHeld = false;
    g_toggleRequested.store(false, std::memory_order_release);
    return true;
}

} // namespace jades

LL_REGISTER_MOD(jades::JadesMod, jades::JadesMod::getInstance());
