#include "backend.h"
#include "hyprlandshortcuts.h"
#include "shortcutinput.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QUuid>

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
        auto binding = it.value().toMap();
        const auto entry = preset(binding.value("presetId").toString());
        if (entry.isEmpty())
            continue;
        binding["sequence"] = ShortcutInput::normalize(binding).value("sequence");
        binding["id"] = it.key();
        binding["description"] = tr("Apply %1.").arg(entry.value("name").toString());
        binding["desktopActive"] = binding.value("desktop").toBool() && registered.contains(it.key());
        binding["trigger"] = registered.value(it.key());
        result.append(binding);
    }
    return result;
}

bool Backend::recordKeybind(const QString &presetId, int key, int modifiers, bool desktop, int scan,
                            const QString &bindingId) {
    return setKeybind(presetId, {{"key", key}, {"modifiers", modifiers}, {"desktop", desktop}, {"scan", scan}}, bindingId);
}

bool Backend::recordMousebind(const QString &presetId, int button, int modifiers, bool desktop,
                              const QString &bindingId) {
    return setKeybind(presetId, {{"button", button}, {"modifiers", modifiers}, {"desktop", desktop}}, bindingId);
}

bool Backend::setKeybind(const QString &presetId, const QVariantMap &input, const QString &bindingId) {
    auto binding = ShortcutInput::normalize(input);
    if (binding.isEmpty() || preset(presetId).isEmpty())
        return false;
    if (reserved.contains(binding.value("sequence").toString())) {
        report(tr("That shortcut is reserved for an app command."), true);
        return false;
    }
    const QString identity = ShortcutInput::identity(binding);
    auto bindings = m_settings.value("keybinds").toMap();
    if (!bindingId.isEmpty() && bindings.value(bindingId).toMap().value("presetId").toString() != presetId)
        return false;
    const QString id = !bindingId.isEmpty() ? bindingId
        : bindings.contains(presetId) ? QUuid::createUuid().toString(QUuid::Id128) : presetId;
    for (auto it = bindings.cbegin(); it != bindings.cend(); ++it) {
        if (it.key() != id && ShortcutInput::identity(it.value().toMap()) == identity) {
            report(tr("That shortcut is already in use."), true);
            return false;
        }
    }
    binding["presetId"] = presetId;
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
        const auto binding = it.value().toMap();
        const auto presetId = binding.value("presetId").toString();
        if (ShortcutInput::identity(binding) == identity
            && !registered.contains(it.key()) && !preset(presetId).isEmpty()) {
            applyPreset(presetId);
            return true;
        }
    }
    return false;
}

void Backend::activateDesktopBinding(const QString &id) {
    const auto binding = m_settings.value("keybinds").toMap().value(id).toMap();
    const auto presetId = binding.value("presetId").toString();
    if (binding.value("desktop").toBool() && !preset(presetId).isEmpty())
        applyPreset(presetId);
}

void Backend::copyHyprlandBind(const QString &id) {
    auto input = m_settings.value("keybinds").toMap().value(id).toMap();
    const auto entry = preset(input.value("presetId").toString());
    if (!hyprland() || !input.value("desktop").toBool() || entry.isEmpty())
        return;
    input["description"] = tr("Apply %1.").arg(entry.value("name").toString());
    const auto bind = HyprlandShortcuts::bindExpression(input, "crosshairs activate " + id);
    if (bind.isEmpty()) {
        report(tr("Hyprland does not recognize this input."), true);
        return;
    }
    QGuiApplication::clipboard()->setText(bind);
    report(tr("Hyprland binding copied. Add it to your Hyprland Lua configuration."));
}

void Backend::setKeybindDesktop(const QString &id, bool desktop) {
    auto binding = m_settings.value("keybinds").toMap().value(id).toMap();
    if (!binding.isEmpty()) {
        binding["desktop"] = desktop;
        if (!setKeybind(binding.value("presetId").toString(), binding, id))
            emit keybindsChanged();
    }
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
