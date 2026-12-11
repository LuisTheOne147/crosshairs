#include "backend.h"

#include <QKeySequence>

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
        auto binding = it.value().toMap();
        binding["id"] = it.key();
        binding["description"] = tr("Apply %1.").arg(entry.value("name").toString());
        binding["desktopActive"] = binding.value("desktop").toBool() && registered.contains(it.key());
        binding["trigger"] = registered.value(it.key());
        result.append(binding);
    }
    return result;
}

bool Backend::recordKeybind(const QString &id, int key, int modifiers, bool desktop) {
    if (preset(id).isEmpty())
        return false;
    if (key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Shift || key == Qt::Key_Meta
        || key == Qt::Key_Tab || key == Qt::Key_Backtab)
        return false;
    const bool functionKey = key >= Qt::Key_F1 && key <= Qt::Key_F35;
    const bool character = (key >= Qt::Key_A && key <= Qt::Key_Z) || (key >= Qt::Key_0 && key <= Qt::Key_9);
    const auto allowed = Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
    const auto combination = Qt::KeyboardModifiers::fromInt(modifiers) & allowed;
    if (!functionKey && !(character && (combination & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))) {
        report(tr("Choose a function key, or hold Ctrl, Alt or Super with a letter or number."), true);
        return false;
    }
    const QString sequence = QKeySequence(QKeyCombination(combination, static_cast<Qt::Key>(key)))
        .toString(QKeySequence::PortableText);
    if (reserved.contains(sequence)) {
        report(tr("That shortcut is reserved for an app command."), true);
        return false;
    }
    auto bindings = m_settings.value("keybinds").toMap();
    for (auto it = bindings.cbegin(); it != bindings.cend(); ++it) {
        if (it.key() != id && it.value().toMap().value("sequence").toString() == sequence) {
            report(tr("That shortcut is already assigned to another design."), true);
            return false;
        }
    }
    bindings[id] = QVariantMap{{"sequence", sequence}, {"desktop", desktop}};
    clearNotice();
    setSetting("keybinds", bindings);
    return m_settings.value("keybinds").toMap() == bindings;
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
