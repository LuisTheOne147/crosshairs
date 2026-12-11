#include "shortcutinput.h"

#include <QCoreApplication>
#include <QKeySequence>

#ifdef CROSSHAIRS_XKB
#include <xkbcommon/xkbcommon.h>
#endif

namespace {
class InputMessages {
    Q_DECLARE_TR_FUNCTIONS(ShortcutInput)
};

int buttonIndex(int button) {
    const unsigned value = button;
    if (!value || value > Qt::ExtraButton24 || (value & (value - 1)))
        return -1;
    int index = 0;
    for (unsigned next = value; next > 1; next >>= 1)
        ++index;
    return index;
}

QString buttonName(int button) {
    switch (button) {
    case Qt::LeftButton: return InputMessages::tr("Left mouse button");
    case Qt::RightButton: return InputMessages::tr("Right mouse button");
    case Qt::MiddleButton: return InputMessages::tr("Middle mouse button");
    case Qt::BackButton: return InputMessages::tr("Mouse Back (button 4)");
    case Qt::ForwardButton: return InputMessages::tr("Mouse Forward (button 5)");
    default: return InputMessages::tr("Mouse button %1").arg(buttonIndex(button) + 1);
    }
}

QString modifierPrefix(Qt::KeyboardModifiers modifiers) {
    QString prefix;
    if (modifiers.testFlag(Qt::ControlModifier)) prefix += "Ctrl+";
    if (modifiers.testFlag(Qt::AltModifier)) prefix += "Alt+";
    if (modifiers.testFlag(Qt::ShiftModifier)) prefix += "Shift+";
    if (modifiers.testFlag(Qt::MetaModifier)) prefix += "Meta+";
    return prefix;
}
}

Qt::KeyboardModifiers ShortcutInput::modifiers(int raw, int key) {
    auto flags = Qt::KeyboardModifiers::fromInt(raw)
        & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier | Qt::KeypadModifier);
    switch (key) {
    case Qt::Key_Shift: flags &= ~Qt::ShiftModifier; break;
    case Qt::Key_Control: flags &= ~Qt::ControlModifier; break;
    case Qt::Key_Alt: flags &= ~Qt::AltModifier; break;
    case Qt::Key_Meta: flags &= ~Qt::MetaModifier; break;
    default: break;
    }
    return flags;
}

bool ShortcutInput::isModifier(int key) {
    return key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Meta
        || key == Qt::Key_AltGr;
}

QVariantMap ShortcutInput::normalize(const QVariantMap &input) {
    const int button = input.value("button").toInt();
    int key = input.value("key").toInt();
    auto mods = modifiers(input.value("modifiers").toInt(), key);
    const int scan = qBound(0, input.value("scan").toInt(), 65535);
    QString text;
    if (button) {
        if (buttonIndex(button) < 0)
            return {};
        key = 0;
        mods &= ~Qt::KeypadModifier;
        text = modifierPrefix(mods) + buttonName(button);
    } else {
        if (!key && input.contains("sequence")) {
            const auto prior = QKeySequence::fromString(input.value("sequence").toString(), QKeySequence::PortableText);
            if (prior.count() != 1)
                return {};
            key = prior[0].key();
            mods = modifiers(prior[0].keyboardModifiers().toInt(), key);
        }
        if (key <= 0 || key > Qt::Key_unknown || (key == Qt::Key_unknown && !scan))
            return {};
        if (isModifier(key)) {
            const auto name = xkbName(key, 0).section('_', 0, 0);
            text = modifierPrefix(mods) + name;
        } else {
            text = QKeySequence(QKeyCombination(mods, static_cast<Qt::Key>(key))).toString(QKeySequence::PortableText);
            if (text.isEmpty() || key == Qt::Key_unknown)
                text = modifierPrefix(mods) + InputMessages::tr("Key code %1").arg(scan);
        }
    }
    return {{"key", key}, {"button", button}, {"modifiers", mods.toInt()}, {"scan", button ? 0 : scan},
            {"desktop", input.value("desktop").toBool()}, {"sequence", text}};
}

QString ShortcutInput::identity(const QVariantMap &binding) {
    const int key = binding.value("key").toInt();
    return QString("%1:%2:%3:%4").arg(key).arg(binding.value("button").toInt())
        .arg(binding.value("modifiers").toInt()).arg(key == Qt::Key_unknown ? binding.value("scan").toInt() : 0);
}

QString ShortcutInput::xkbName(int key, int rawModifiers) {
    const bool keypad = modifiers(rawModifiers).testFlag(Qt::KeypadModifier);
    if (key >= Qt::Key_F1 && key <= Qt::Key_F35)
        return QString("F%1").arg(key - Qt::Key_F1 + 1);
    if (keypad && key >= Qt::Key_0 && key <= Qt::Key_9)
        return QString("KP_%1").arg(key - Qt::Key_0);
    switch (key) {
    case Qt::Key_Escape: return "Escape";
    case Qt::Key_Tab: return "Tab";
    case Qt::Key_Backtab: return "ISO_Left_Tab";
    case Qt::Key_Backspace: return "BackSpace";
    case Qt::Key_Return: return keypad ? "KP_Enter" : "Return";
    case Qt::Key_Enter: return "KP_Enter";
    case Qt::Key_Insert: return keypad ? "KP_Insert" : "Insert";
    case Qt::Key_Delete: return keypad ? "KP_Delete" : "Delete";
    case Qt::Key_Pause: return "Pause";
    case Qt::Key_Print: return "Print";
    case Qt::Key_SysReq: return "Sys_Req";
    case Qt::Key_Clear: return "Clear";
    case Qt::Key_Home: return keypad ? "KP_Home" : "Home";
    case Qt::Key_End: return keypad ? "KP_End" : "End";
    case Qt::Key_PageUp: return keypad ? "KP_Page_Up" : "Page_Up";
    case Qt::Key_PageDown: return keypad ? "KP_Page_Down" : "Page_Down";
    case Qt::Key_Left: return keypad ? "KP_Left" : "Left";
    case Qt::Key_Right: return keypad ? "KP_Right" : "Right";
    case Qt::Key_Up: return keypad ? "KP_Up" : "Up";
    case Qt::Key_Down: return keypad ? "KP_Down" : "Down";
    case Qt::Key_Shift: return "Shift_L";
    case Qt::Key_Control: return "Control_L";
    case Qt::Key_Alt: return "Alt_L";
    case Qt::Key_Meta: return "Super_L";
    case Qt::Key_AltGr: return "ISO_Level3_Shift";
    case Qt::Key_CapsLock: return "Caps_Lock";
    case Qt::Key_NumLock: return "Num_Lock";
    case Qt::Key_ScrollLock: return "Scroll_Lock";
    case Qt::Key_Space: return "space";
    case Qt::Key_Plus: return keypad ? "KP_Add" : "plus";
    case Qt::Key_Minus: return keypad ? "KP_Subtract" : "minus";
    case Qt::Key_Asterisk: return keypad ? "KP_Multiply" : "asterisk";
    case Qt::Key_Slash: return keypad ? "KP_Divide" : "slash";
    case Qt::Key_Period: return keypad ? "KP_Decimal" : "period";
    case Qt::Key_Menu: return "Menu";
    case Qt::Key_VolumeUp: return "XF86AudioRaiseVolume";
    case Qt::Key_VolumeDown: return "XF86AudioLowerVolume";
    case Qt::Key_VolumeMute: return "XF86AudioMute";
    case Qt::Key_MediaPlay:
    case Qt::Key_MediaTogglePlayPause: return "XF86AudioPlay";
    case Qt::Key_MediaPause: return "XF86AudioPause";
    case Qt::Key_MediaStop: return "XF86AudioStop";
    case Qt::Key_MediaNext: return "XF86AudioNext";
    case Qt::Key_MediaPrevious: return "XF86AudioPrev";
    default: break;
    }
    if (key < Qt::Key_Escape && key > 0) {
        const auto lower = QChar::toLower(char32_t(key));
#ifdef CROSSHAIRS_XKB
        char name[64];
        if (xkb_keysym_get_name(xkb_utf32_to_keysym(lower), name, sizeof(name)) > 0)
            return QString::fromLatin1(name);
#else
        return QString::fromUcs4(&lower, 1);
#endif
    }
    return {};
}

int ShortcutInput::x11Button(int button) {
    switch (button) {
    case Qt::LeftButton: return 1;
    case Qt::MiddleButton: return 2;
    case Qt::RightButton: return 3;
    default: return buttonIndex(button) >= 3 ? buttonIndex(button) + 5 : 0;
    }
}

int ShortcutInput::evdevButton(int button) {
    const int index = buttonIndex(button);
    // Qt Wayland maps the contiguous BTN_MOUSE range, ending before BTN_JOYSTICK.
    return index >= 0 && index < 16 ? 272 + index : 0;
}
