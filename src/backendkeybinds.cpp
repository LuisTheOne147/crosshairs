#include "backend.h"
#include "shortcutinput.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>

namespace {
const QSet<QString> reserved{
    "Ctrl+1", "Ctrl+2", "Ctrl+3", "Ctrl+4", "Ctrl+5", "Ctrl+6", "Ctrl+O", "Ctrl+S",
    "Ctrl+Shift+O", "Ctrl+Q", "Ctrl+W", "Ctrl+Z", "Ctrl+Shift+Z", "Ctrl+?"
};
}

QVariantList Backend::keybinds() const {
    QVariantList result;
    const auto bindings = m_settings.value("keybinds").toMap();
    const auto registered = m_shortcuts.registered();
    for (auto it = bindings.cbegin(); it != bindings.cend(); ++it) {
        const auto entry = preset(it.key());
        if (entry.isEmpty())
            continue;
        auto binding = ShortcutInput::normalize(it.value().toMap());
        binding["id"] = it.key();
        binding["description"] = tr("Apply %1.").arg(entry.value("name").toString());
        binding["desktopActive"] = binding.value("desktop").toBool() && registered.contains(it.key());
        binding["trigger"] = registered.value(it.key());
        result.append(binding);
    }
    return result;
}

bool Backend::recordKeybind(const QString &id, int key, int modifiers, bool desktop, int scan) {
    return setKeybind(id, {{"key", key}, {"modifiers", modifiers}, {"desktop", desktop}, {"scan", scan}});
}

bool Backend::recordMousebind(const QString &id, int button, int modifiers, bool desktop) {
    return setKeybind(id, {{"button", button}, {"modifiers", modifiers}, {"desktop", desktop}});
}

bool Backend::setKeybind(const QString &id, const QVariantMap &input) {
    const auto binding = ShortcutInput::normalize(input);
    if (binding.isEmpty() || preset(id).isEmpty())
        return false;
    if (reserved.contains(binding.value("sequence").toString())) {
        report(tr("That shortcut is reserved for an app command."), true);
        return false;
    }
    const QString identity = ShortcutInput::identity(binding);
    auto bindings = m_settings.value("keybinds").toMap();
    for (auto it = bindings.cbegin(); it != bindings.cend(); ++it) {
        if (it.key() != id && ShortcutInput::identity(it.value().toMap()) == identity) {
            report(tr("That shortcut is already assigned to another design."), true);
            return false;
        }
    }
    bindings[id] = binding;
    clearNotice();
    setSetting("keybinds", bindings);
    return ShortcutInput::identity(m_settings.value("keybinds").toMap().value(id).toMap()) == identity
        && !noticeError();
}

void Backend::observeInput(QObject *window) {
    if (window)
        window->installEventFilter(this);
}

bool Backend::eventFilter(QObject *watched, QEvent *event) {
    const auto kind = event->type();
    if (kind == QEvent::FocusOut || kind == QEvent::WindowDeactivate)
        m_modifierCandidate = 0;
    if (kind != QEvent::KeyPress && kind != QEvent::KeyRelease && kind != QEvent::MouseButtonPress)
        return false;
    if (!watched->property("localInputEnabled").toBool()) {
        m_modifierCandidate = 0;
        return false;
    }
    if (kind == QEvent::MouseButtonPress) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        m_modifierCandidate = 0;
        triggerLocalBinding(0, mouse->button(), mouse->modifiers().toInt(), 0);
        // A primary click can change the design without preventing normal UI clicks.
        return false;
    }
    const auto *key = static_cast<QKeyEvent *>(event);
    if (key->isAutoRepeat())
        return false;
    if (ShortcutInput::isModifier(key->key())) {
        if (kind == QEvent::KeyPress)
            m_modifierCandidate = key->key();
        else if (m_modifierCandidate == key->key()) {
            m_modifierCandidate = 0;
            return triggerLocalBinding(key->key(), 0, key->modifiers().toInt(), key->nativeScanCode());
        }
        return false;
    }
    if (kind == QEvent::KeyPress) {
        m_modifierCandidate = 0;
        return triggerLocalBinding(key->key(), 0, key->modifiers().toInt(), key->nativeScanCode());
    }
    return false;
}

bool Backend::triggerLocalBinding(int key, int button, int modifiers, int scan) {
    const auto bindings = m_settings.value("keybinds").toMap();
    if (bindings.isEmpty())
        return false;
    const auto input = ShortcutInput::normalize({{"key", key}, {"button", button}, {"modifiers", modifiers}, {"scan", scan}});
    if (input.isEmpty())
        return false;
    const auto identity = ShortcutInput::identity(input);
    const auto registered = m_shortcuts.registered();
    for (auto it = bindings.cbegin(); it != bindings.cend(); ++it) {
        if (ShortcutInput::identity(it.value().toMap()) == identity
            && !registered.contains(it.key()) && !preset(it.key()).isEmpty()) {
            applyPreset(it.key());
            return true;
        }
    }
    return false;
}

void Backend::activateDesktopBinding(const QString &id) {
    if (m_settings.value("keybinds").toMap().value(id).toMap().value("desktop").toBool() && !preset(id).isEmpty())
        applyPreset(id);
}

void Backend::copyHyprlandBind(const QString &id) {
    const auto input = m_settings.value("keybinds").toMap().value(id).toMap();
    if (!hyprland() || !input.value("desktop").toBool() || preset(id).isEmpty())
        return;
    const int key = input.value("key").toInt();
    const int button = ShortcutInput::evdevButton(input.value("button").toInt());
    const int scan = input.value("scan").toInt();
    const auto mods = ShortcutInput::modifiers(input.value("modifiers").toInt(), key);
    auto trigger = button ? QString("mouse:%1").arg(button) : ShortcutInput::xkbName(key, mods.toInt());
    if (trigger.isEmpty() && scan)
        trigger = QString("code:%1").arg(scan);
    if (trigger.isEmpty()) {
        report(tr("Hyprland does not recognize this input."), true);
        return;
    }
    QStringList parts;
    if (mods.testFlag(Qt::ControlModifier) || key == Qt::Key_Control) parts << "CTRL";
    if (mods.testFlag(Qt::AltModifier) || key == Qt::Key_Alt) parts << "ALT";
    if (mods.testFlag(Qt::ShiftModifier) || key == Qt::Key_Shift) parts << "SHIFT";
    if (mods.testFlag(Qt::MetaModifier) || key == Qt::Key_Meta) parts << "SUPER";
    parts << trigger;
    const QString bind = QString("hl.bind(\"%1\", hl.dsp.exec_cmd(\"crosshairs activate %2\"), { non_consuming = true%3 })")
        .arg(parts.join(" + "), id, ShortcutInput::isModifier(key) ? ", release = true" : "");
    QGuiApplication::clipboard()->setText(bind);
    report(tr("Hyprland binding copied. Add it to your Hyprland Lua configuration."));
}

void Backend::removeKeybind(const QString &id) {
    auto bindings = m_settings.value("keybinds").toMap();
    if (bindings.remove(id))
        setSetting("keybinds", bindings);
}

void Backend::registerDesktopShortcuts() {
    QVariantList desktop;
    for (const auto &entry : keybinds()) {
        if (entry.toMap().value("desktop").toBool())
            desktop.append(entry);
    }
    m_shortcuts.bind(desktop);
}
