#include "ui/KeyNames.h"

#include "i18n/Language.h"

#include "mc/deps/input/Keyboard.h"

#include <string>

namespace jades::ui {

std::string keyDisplayName(int keyCode) {
    if (keyCode >= Keyboard::Numpad0 && keyCode <= Keyboard::Numpad9) {
        return i18n::format("key.numpad", {std::to_string(keyCode - Keyboard::Numpad0)});
    }
    if (keyCode >= Keyboard::F1 && keyCode <= Keyboard::F13) {
        return "F" + std::to_string(keyCode - Keyboard::F1 + 1);
    }
    if ((keyCode >= Keyboard::A && keyCode <= Keyboard::Z)
        || (keyCode >= Keyboard::Key0 && keyCode <= Keyboard::Key9)) {
        return std::string(1, static_cast<char>(keyCode));
    }

    switch (keyCode) {
    case Keyboard::Goback: return "Back";
    case Keyboard::Backspace: return "Backspace";
    case Keyboard::Tab: return "Tab";
    case Keyboard::Return: return "Enter";
    case Keyboard::Pause: return "Pause";
    case Keyboard::Lshift: return "Shift";
    case Keyboard::Control: return "Ctrl";
    case Keyboard::Menu: return "Alt";
    case Keyboard::CapsLock: return "Caps Lock";
    case Keyboard::Escape: return "Esc";
    case Keyboard::Space: return "Space";
    case Keyboard::PgUp: return "Page Up";
    case Keyboard::PgDown: return "Page Down";
    case Keyboard::End: return "End";
    case Keyboard::Home: return "Home";
    case Keyboard::Left: return "Left";
    case Keyboard::Up: return "Up";
    case Keyboard::Right: return "Right";
    case Keyboard::Down: return "Down";
    case Keyboard::Insert: return "Insert";
    case Keyboard::Delete: return "Delete";
    case Keyboard::AsciiDelete: return "Delete";
    case Keyboard::NumLock: return "Num Lock";
    case Keyboard::Scroll: return "Scroll Lock";
    case Keyboard::Multiply: return "Num *";
    case Keyboard::Add: return "Num +";
    case Keyboard::Subtract: return "Num -";
    case Keyboard::Decimal: return "Num .";
    case Keyboard::Divide: return "Num /";
    case Keyboard::Semicolon: return ";";
    case Keyboard::Equals: return "=";
    case Keyboard::Comma: return ",";
    case Keyboard::Minus: return "-";
    case Keyboard::Period: return ".";
    case Keyboard::Slash: return "/";
    case Keyboard::Grave: return "`";
    case Keyboard::Lbracket: return "[";
    case Keyboard::Backslash: return "\\";
    case Keyboard::Rbracket: return "]";
    case Keyboard::Apostrophe: return "'";
    case Keyboard::AndroidMenu: return "Menu";
    default: return i18n::format("key.unknown", {std::to_string(keyCode)});
    }
}

} // namespace jades::ui
