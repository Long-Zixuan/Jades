#include "mod/JadesMod.h"

#include "server/ContainerServer.h"
#include "server/ServerSettings.h"

#include "ll/api/mod/RegisterHelper.h"

#if defined(JADES_CLIENT)
#include "client/ContainerPreview.h"
#include "client/BreedingPreview.h"
#include "client/ServerFeatureState.h"
#include "config/Settings.h"
#include "i18n/Language.h"
#include "game/TargetInfo.h"
#include "jei/JeiIntegration.h"
#include "ui/JadesHud.h"
#include "ui/KeyNames.h"
#include "ui/SettingsScreen.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/command/ClientCommandRegisterEvent.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"
#include "ll/api/event/render/UIRenderEvent.h"
#include "ll/api/service/Bedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/player/LocalPlayer.h"

#include "mc/deps/input/HIDController.h"
#include "mc/deps/input/Keyboard.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"

#include <atomic>
#include <exception>
#include <string>
#endif

namespace jades {

enum class JadesSettingsAction {
    open,
    reset,
};

struct JadesSettingsCommandParam {
    JadesSettingsAction action;
};

namespace {

#if defined(JADES_CLIENT)
ll::event::ListenerPtr g_renderListener;
ll::event::ListenerPtr g_keyListener;
ll::event::ListenerPtr g_mouseListener;
ll::event::ListenerPtr g_commandListener;
bool                   g_hudVisible    = true;
bool                   g_toggleKeyHeld = false;
std::atomic<bool>      g_toggleRequested{false};
bool                   g_recipeKeyHeld = false;
std::atomic<bool>      g_recipeRequested{false};
bool                   g_usesKeyHeld = false;
std::atomic<bool>      g_usesRequested{false};

void registerClientCommands() {
    auto& command = ll::command::CommandRegistrar::getClientInstance().getOrCreateCommand(
        "jades",
        "Jades settings commands",
        CommandPermissionLevel::Any,
        CommandFlagValue::NotCheat
    );
    command.overload<JadesSettingsCommandParam>()
        .text("settings")
        .required("action")
        .execute([](CommandOrigin const&, CommandOutput& output, JadesSettingsCommandParam const& params) {
            switch (params.action) {
            case JadesSettingsAction::open:
                if (!ui::openSettingsFromCommand()) {
                    output.error(i18n::tr("command.settings.clientUnavailable"));
                }
                break;
            case JadesSettingsAction::reset:
                config::resetCurrentProfile();
                output.success(i18n::tr("command.settings.resetDone"));
                break;
            }
        });
}

void onClientCommandRegister(ll::event::command::ClientCommandRegisterEvent&) {
    registerClientCommands();
}

void sendChatMessage(LocalPlayer& player, char const* key) {
    player.sendMessage("§b[jades] §f" + i18n::tr(key));
}

void handleIngredientLookup(ClientInstance& client, bool uses) {
    auto* player = client.getLocalPlayer();
    if (player == nullptr) return;
    if (!client.isInWorldAndNotShowingAnyMenuScreens()) return;

    TargetInfo const target = queryTarget(client);
    if (!target.valid() || target.iconStack.isNull() || !target.iconStack.mItem) {
        sendChatMessage(*player, uses ? "chat.usesNoTarget" : "chat.recipeNoTarget");
        return;
    }

    auto const result = uses ? jei::showUses(target.iconStack) : jei::showRecipes(target.iconStack);
    switch (result) {
    case jei::RecipeLookupResult::Ok:
        player->openInventory();
        break;
    case jei::RecipeLookupResult::JeiMissing:
        sendChatMessage(*player, uses ? "chat.usesJeiMissing" : "chat.recipeJeiMissing");
        break;
    case jei::RecipeLookupResult::UnsupportedVersion:
        sendChatMessage(*player, uses ? "chat.usesUnsupported" : "chat.recipeUnsupported");
        break;
    case jei::RecipeLookupResult::RuntimeNotReady:
        sendChatMessage(*player, uses ? "chat.usesNotReady" : "chat.recipeNotReady");
        break;
    case jei::RecipeLookupResult::ItemNotFound:
    case jei::RecipeLookupResult::NoRecipes:
        sendChatMessage(*player, uses ? "chat.usesNotFound" : "chat.recipeNotFound");
        break;
    }
}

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
                    player->sendMessage("§b[jades] §f" + i18n::tr("chat.shown"));
                } else {
                    player->sendMessage(
                        "§b[jades] §f"
                        + i18n::format("chat.hidden", {ui::keyDisplayName(config::settingsConst().keyToggleHud)})
                    );
                }
            }
        }

        if (!client) {
            return;
        }

        // Host feature changes are queued by the network handler and consumed
        // here on the game's UI thread before any early HUD visibility return.
        if (auto* player = client->getLocalPlayer(); player != nullptr) {
            for (auto const& notice : client::takeServerFeatureNotifications()) {
                player->sendMessage("§b[jades] §f" + notice);
            }
        }

        // The settings screen is a client-side modal overlay. While it is open
        // the normal target HUD is hidden and the panel owns mouse/key input.
        if (ui::isSettingsOpen()) {
            ui::renderSettings(event.uiRenderContext(), *client);
            return;
        }
        if (g_recipeRequested.exchange(false, std::memory_order_acq_rel)) {
            handleIngredientLookup(*client, false);
        }
        if (g_usesRequested.exchange(false, std::memory_order_acq_rel)) {
            handleIngredientLookup(*client, true);
        }
        if (!g_hudVisible) {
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
        auto const& cfg = config::settingsConst();
        if ((target.kind == TargetKind::Block && !cfg.showBlocks)
            || (target.kind == TargetKind::Entity && !cfg.showEntities)) {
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
    if (ui::handleSettingsKeyInput(event)) {
        return;
    }
    if (event.keyCode() == config::settingsConst().keyToggleHud) {
        // React to the Down edge only. Holding the toggle key generates Down repeats that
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
        return;
    }

    if (event.keyCode() == config::settingsConst().keyOpenRecipes) {
        bool const down = event.isDown();
        if (down == g_recipeKeyHeld) {
            return;
        }
        g_recipeKeyHeld = down;
        if (!down || event.controller().mTextboxIsFocused) {
            return;
        }
        g_recipeRequested.store(true, std::memory_order_release);
        return;
    }

    if (event.keyCode() != config::settingsConst().keyOpenUses) {
        return;
    }
    bool const down = event.isDown();
    if (down == g_usesKeyHeld) {
        return;
    }
    g_usesKeyHeld = down;
    if (!down || event.controller().mTextboxIsFocused) {
        return;
    }
    g_usesRequested.store(true, std::memory_order_release);
}

void onMouseInput(ll::event::input::MouseInputEvent& event) { ui::handleSettingsMouseInput(event); }

void removeMouseListener() {
    if (!g_mouseListener) {
        return;
    }
    ll::event::EventBus::getInstance().removeListener<ll::event::input::MouseInputEvent>(g_mouseListener);
    g_mouseListener.reset();
}

void removeCommandListener() {
    if (!g_commandListener) {
        return;
    }
    ll::event::EventBus::getInstance().removeListener<ll::event::command::ClientCommandRegisterEvent>(g_commandListener);
    g_commandListener.reset();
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

#endif

} // namespace

JadesMod& JadesMod::getInstance() {
    static JadesMod instance;
    return instance;
}

bool JadesMod::load() {
#if defined(JADES_CLIENT)
    getSelf().getLogger().info("jades 0.0.2-alpha loading (client HUD + local host bridge, LeviLamina 26.60.13)");
#else
    getSelf().getLogger().info("jades 0.0.2-alpha loading (server container bridge, LeviLamina 26.60.13)");
#endif
    return true;
}

bool JadesMod::enable() {
#if defined(JADES_CLIENT)
    auto& bus = ll::event::EventBus::getInstance();
    if (!g_renderListener) {
        g_renderListener = bus.emplaceListener<ll::event::AfterUIRenderEvent>(&onAfterUIRender);
    }
    if (!g_keyListener) {
        g_keyListener = bus.emplaceListener<ll::event::input::KeyInputEvent>(&onKeyInput);
    }
    if (!g_mouseListener) {
        g_mouseListener = bus.emplaceListener<ll::event::input::MouseInputEvent>(&onMouseInput);
    }
    if (!g_commandListener) {
        g_commandListener = bus.emplaceListener<ll::event::command::ClientCommandRegisterEvent>(&onClientCommandRegister);
    }
    i18n::initialize();
    config::loadSettings();
    ui::installSettingsScreen();
    g_hudVisible    = true;
    g_toggleKeyHeld = false;
    g_toggleRequested.store(false, std::memory_order_release);
    g_recipeKeyHeld = false;
    g_recipeRequested.store(false, std::memory_order_release);
    g_usesKeyHeld = false;
    g_usesRequested.store(false, std::memory_order_release);
    client::enableContainerPreview();
    client::enableBreedingPreview();
    client::enableServerFeatureState();
#endif
    server::loadServerSettings();
    server::enableContainerServer();
#if defined(JADES_CLIENT)
    getSelf().getLogger().info("jades enabled: HUD, NumPad0 settings, NumPad1 toggle and local host bridge registered.");
#else
    getSelf().getLogger().info("jades enabled: server container request handler registered.");
#endif
    return true;
}

bool JadesMod::disable() {
#if defined(JADES_CLIENT)
    removeRenderListener();
    removeKeyListener();
    removeMouseListener();
    removeCommandListener();
    ui::uninstallSettingsScreen();
    config::saveSettings();
    client::disableContainerPreview();
    client::disableBreedingPreview();
    client::disableServerFeatureState();
    g_hudVisible    = true;
    g_toggleKeyHeld = false;
    g_toggleRequested.store(false, std::memory_order_release);
    g_recipeKeyHeld = false;
    g_recipeRequested.store(false, std::memory_order_release);
    g_usesKeyHeld = false;
    g_usesRequested.store(false, std::memory_order_release);
#endif
    server::disableContainerServer();
    getSelf().getLogger().info("jades disabled.");
    return true;
}

bool JadesMod::unload() {
#if defined(JADES_CLIENT)
    removeRenderListener();
    removeKeyListener();
    removeMouseListener();
    removeCommandListener();
    ui::uninstallSettingsScreen();
    config::saveSettings();
    client::disableContainerPreview();
    client::disableBreedingPreview();
    client::disableServerFeatureState();
    g_hudVisible    = true;
    g_toggleKeyHeld = false;
    g_toggleRequested.store(false, std::memory_order_release);
    g_recipeKeyHeld = false;
    g_recipeRequested.store(false, std::memory_order_release);
    g_usesKeyHeld = false;
    g_usesRequested.store(false, std::memory_order_release);
#endif
    server::disableContainerServer();
    return true;
}

} // namespace jades

LL_REGISTER_MOD(jades::JadesMod, jades::JadesMod::getInstance());
