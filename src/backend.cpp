#include "backend.h"
#include "layerdesign.h"
#include "preset.h"
#include "portalfilepicker.h"
#include "shortcutinput.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>

namespace {
const QVariantMap defaultSettings = {
    {"language", "system"}, {"screen", ""},
    {"scale", 100}, {"offsetX", 0}, {"offsetY", 0}, {"autoUpdates", false}, {"autoSave", true},
    {"colors", QStringList{"#171717", "#6c9eff", "#ffffff"}}, {"keybinds", QVariantMap()},
    {"theme", "light"}, {"accentColor", ""}, {"keepOverlay", true}
};
constexpr qsizetype maxStateBytes = 64 * 1024 * 1024;
const QRegularExpression hexColor("^#[0-9a-f]{6}$");

QVariantMap makePreset(const QString &id, const QString &name, const QVariantMap &profile,
                       bool builtin, bool imported = false) {
    return {{"id", id}, {"name", name}, {"profile", Preset::normalized(profile)},
            {"builtin", builtin}, {"imported", imported}};
}

QVariantMap fortnitePreset(const QString &id, const QString &name, const QVariantMap &shape,
                           bool centerDot = true) {
    QVariantList layers{LayerDesign::normalize(shape)};
    if (centerDot)
        layers.append(LayerDesign::normalize({{"shape", 3}, {"width", 2}, {"height", 2},
                                               {"color", "#ffffff"}, {"outlineColor", "#222222"}}));
    auto preset = makePreset(id, name, {{"layers", layers}}, true);
    preset["category"] = "Fortnite Style";
    return preset;
}

QVariantMap normalizeSettings(const QVariantMap &input) {
    QVariantMap result = defaultSettings;
    const QString theme = input.value("theme").toString();
    if (QStringList{"light", "dark", "system"}.contains(theme))
        result["theme"] = theme;
    const QString accent = input.value("accentColor").toString().toLower();
    if (hexColor.match(accent).hasMatch())
        result["accentColor"] = accent;
    result["keepOverlay"] = input.value("keepOverlay", true).toBool();
    const auto language = input.value("language").toString();
    if (QStringList{"system", "en", "de", "da"}.contains(language))
        result["language"] = language;
    result["screen"] = input.value("screen").toString().left(128);
    result["scale"] = qBound(25, input.value("scale", 100).toInt(), 300);
    for (const QString &axis : {QString("offsetX"), QString("offsetY")})
        result[axis] = qBound(-400, input.value(axis).toInt(), 400);
    result["autoUpdates"] = input.value("autoUpdates").toBool();
    result["autoSave"] = input.value("autoSave", true).toBool();
    if (input.contains("colors")) {
        QStringList colors;
        const auto entries = input.value("colors").toStringList();
        for (const QString &color : entries) {
            if (hexColor.match(color).hasMatch() && !colors.contains(color) && colors.size() < 32)
                colors.append(color);
        }
        result["colors"] = colors;
    }
    QVariantMap bindings;
    QSet<QString> sequences;
    const auto entries = input.value("keybinds").toMap();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        const auto binding = ShortcutInput::normalize(it.value().toMap());
        const QString identity = ShortcutInput::identity(binding);
        if (!binding.isEmpty() && !sequences.contains(identity)) {
            bindings.insert(it.key(), binding);
            sequences.insert(identity);
        }
    }
    result["keybinds"] = bindings;
    return result;
}
}

QString Backend::defaultDataDirectory() {
    const QDir current(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    const QDir legacy(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/crossharis");
    // Keep using existing data in place, including the lock shared with older builds.
    if (!current.exists("state.json") && !current.exists("session.lock")
        && (legacy.exists("state.json") || legacy.exists("session.lock")))
        return legacy.path();
    return current.path();
}

Backend::Backend(const QString &dataDir, FilePicker *picker, QObject *parent)
    : QObject(parent),
      m_dataDir(dataDir.isEmpty() ? defaultDataDirectory() : dataDir),
      m_autostartPath((dataDir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) : dataDir)
                      + "/autostart/crosshairs.desktop"),
      m_legacyAutostartPath(dataDir.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
                                              + "/autostart/crossharis.desktop" : QString()),
      m_profile(Preset::defaults()), m_settings(defaultSettings),
      m_picker(picker ? picker : new PortalFilePicker(this)) {
    m_builtin = {
        makePreset("vector", "Vector Mint", {}, true),
        makePreset("ghost", "Ghost Point", {{"shape", 3}, {"size", 5}, {"color", "#ffffff"}}, true),
        makePreset("spectrum", "Spectrum Ring", {{"shape", 2}, {"size", 10}, {"gap", 2}, {"color", "#c5a5ff"}, {"centerDot", false}}, true),
        makePreset("arcade", "Arcade Amber", {{"shape", 1}, {"size", 12}, {"gap", 4}, {"color", "#ffc467"}}, true),
        makePreset("arrow", "Ice Arrow", {{"shape", 4}, {"size", 12}, {"gap", 4}, {"color", "#70dfff"}, {"centerDot", false}}, true),
        makePreset("pulse", "Pulse Frame", {{"shape", 5}, {"size", 8}, {"gap", 3}, {"rotation", 45},
                                           {"color", "#ff8fb7"}, {"dynamic", true}}, true),
        fortnitePreset("fortnite-hip", "Fortnite Style — Hip Fire",
                       {{"shape", 0}, {"width", 34}, {"height", 34}, {"length", 6}, {"gap", 11},
                        {"thickness", 1.5}, {"color", "#ffffff"}, {"outlineColor", "#222222"}}),
        fortnitePreset("fortnite-shotgun", "Fortnite Style — Shotgun",
                       {{"shape", 2}, {"width", 34}, {"height", 34}, {"thickness", 1.5},
                        {"color", "#ffffff"}, {"outlineColor", "#222222"}}),
        fortnitePreset("fortnite-ads", "Fortnite Style — ADS",
                       {{"shape", 0}, {"width", 13}, {"height", 13}, {"length", 4}, {"gap", 2.5},
                        {"thickness", 1}, {"color", "#ffffff"}, {"outlineColor", "#222222"}}),
        fortnitePreset("fortnite-scope", "Fortnite Style — Scope",
                       {{"shape", 0}, {"width", 82}, {"height", 82}, {"length", 39}, {"gap", 2},
                        {"thickness", 1}, {"color", "#171717"}, {"outlineColor", "#ffffff"}}, false)
    };
    m_selected = "vector";
    load();
    m_saved = {m_profile, m_selected};
    if (!m_legacyAutostartPath.isEmpty() && QFileInfo::exists(m_legacyAutostartPath))
        writeAutostart(true);

    if (QCoreApplication::applicationFilePath() == "/usr/bin/crosshairs")
        m_updateCommand = QStandardPaths::findExecutable("checkupdates");
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(240);
    connect(&m_saveTimer, &QTimer::timeout, this, [this] { finish(); });
    connect(&m_overlay, &Overlay::changed, this, &Backend::overlayChanged);
    connect(&m_overlay, &Overlay::screensChanged, this, &Backend::screensChanged);
    connect(&m_overlay, &Overlay::failed, this, [this](const QString &message) { report(message, true); });
    connect(&m_shortcuts, &DesktopShortcuts::activated, this, &Backend::activateDesktopBinding);
    connect(&m_shortcuts, &DesktopShortcuts::changed, this, &Backend::keybindsChanged);
    if (dataDir.isEmpty())
        QTimer::singleShot(0, this, &Backend::registerDesktopShortcuts);
    connect(m_picker, &FilePicker::openSelected, this, &Backend::importPreset);
    connect(m_picker, &FilePicker::exportSelected, this, [this](const QUrl &url) { exportPreset(url, m_pendingExport); });
    connect(m_picker, &FilePicker::failed, this, [this](const QString &message) { report(message, true); });
    connect(&m_update, &QProcess::stateChanged, this, &Backend::updateBusyChanged);
    connect(&m_update, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_updateDeadline.stop();
            report(tr("Could not start the update check."), true);
            m_updateLocker.reset();
        }
    });
    connect(&m_update, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_updateDeadline.stop();
        const QString output = QString::fromUtf8(m_update.readAllStandardOutput());
        static const QRegularExpression available("(?:^|\\n)crosshairs\\s+\\S+\\s+->\\s+(\\S+)");
        const auto match = available.match(output);
        if (status != QProcess::NormalExit || (code != 0 && code != 2))
            report(tr("Update check failed. Try again when online."), true);
        else if (match.hasMatch())
            report(tr("Crosshairs %1 is available. Update through Omarchy.").arg(match.captured(1)));
        else
            report(tr("No Crosshairs package update was found."));
        m_updateLocker.reset();
    });
    m_updateDeadline.setSingleShot(true);
    m_updateDeadline.setInterval(30000);
    connect(&m_updateDeadline, &QTimer::timeout, &m_update, &QProcess::kill);
}

void Backend::load() {
    QFile file(m_dataDir + "/state.json");
    if (!file.exists())
        return;
    QJsonObject data;
    if (file.open(QIODevice::ReadOnly)) {
        const QByteArray bytes = file.read(maxStateBytes + 1);
        if (bytes.size() <= maxStateBytes)
            data = QJsonDocument::fromJson(bytes).object();
    }
    const auto version = data.value("version").toDouble();
    if ((version != 1 && version != 2) || !data.value("presets").isArray()
        || !data.value("profile").isObject() || !data.value("settings").isObject()) {
        m_unreadable = true;
        report(tr("Local data could not be loaded. The original state file has been kept."), true);
        return;
    }
    m_settings = normalizeSettings(data.value("settings").toObject().toVariantMap());
    m_profile = Preset::normalized(data.value("profile").toObject().toVariantMap());
    QSet<QString> seen;
    for (const QJsonValue &entry : data.value("presets").toArray()) {
        const auto item = entry.toObject();
        const QString id = item.value("id").toString();
        const QString name = Preset::cleanName(item.value("name").toString());
        const auto profile = item.value("profile").toObject().toVariantMap();
        if (!QUuid(id).isNull() && !seen.contains(id) && !name.isEmpty() && name.size() <= 48
            && Preset::valid(profile)) {
            seen.insert(id);
            auto saved = makePreset(id, name, profile, false, item.value("imported").toBool());
            saved["category"] = Preset::cleanName(item.value("category").toString()).left(48);
            m_users.append(saved);
        }
    }
    for (const QJsonValue &entry : data.value("recent").toArray()) {
        const QString id = entry.toString();
        if (!preset(id).isEmpty() && !m_recent.contains(id) && m_recent.size() < 12)
            m_recent.append(id);
    }
    for (const QJsonValue &entry : data.value("favorites").toArray()) {
        const QString id = entry.toString();
        if (!preset(id).isEmpty() && !m_favorites.contains(id))
            m_favorites.append(id);
    }
    m_selected = data.value("selected").toString();
    if (preset(m_selected).isEmpty())
        m_selected.clear();
}

bool Backend::store(const QVariantList &users, const QStringList &favorites,
                    const QVariantMap &settings, const QString &selection, bool forceDraft) {
    if (m_unreadable) {
        report(tr("Cannot save while the existing state file is unreadable."), true);
        return false;
    }
    const bool saveDraft = forceDraft || settings.value("autoSave").toBool();
    Draft draft = saveDraft ? Draft{m_profile, selection} : m_saved;
    if (!saveDraft && !draft.id.isEmpty()) {
        const auto all = m_builtin + users;
        if (std::none_of(all.cbegin(), all.cend(), [&draft](const QVariant &entry) {
            return entry.toMap().value("id").toString() == draft.id;
        }))
            draft.id.clear();
    }
    // Older builds must not overwrite state containing layer and shortcut data.
    const QJsonObject data = {{"version", 2}, {"profile", QJsonObject::fromVariantMap(draft.profile)},
                              {"presets", QJsonArray::fromVariantList(users)}, {"selected", draft.id},
                              {"favorites", QJsonArray::fromStringList(favorites)}, {"recent", QJsonArray::fromStringList(m_recent)},
                              {"settings", QJsonObject::fromVariantMap(settings)}};
    const auto bytes = QJsonDocument(data).toJson(QJsonDocument::Compact);
    QString error;
    if (bytes.size() > maxStateBytes)
        error = tr("The local library exceeds the storage limit.");
    else if (!QDir().mkpath(m_dataDir))
        error = tr("Could not create the data directory.");
    else if (Preset::writeAtomic(m_dataDir + "/state.json", bytes, &error)) {
        m_saved = draft;
        m_dirty = m_saved.profile != m_profile || (m_saved.id != m_selected && !saveDraft);
        m_saveTimer.stop();
        return true;
    }
    report(tr("Could not save local data: %1").arg(error), true);
    return false;
}

bool Backend::finish() {
    if (!m_settings.value("autoSave").toBool())
        return m_saved.profile == m_profile && m_saved.id == m_selected;
    return !m_dirty || store(m_users, m_favorites, m_settings, m_selected);
}

QVariantList Backend::presets() const {
    QVariantList result;
    for (const auto &value : m_builtin + m_users) {
        auto item = value.toMap();
        item["favorite"] = m_favorites.contains(item.value("id").toString());
        result.append(item);
    }
    return result;
}

QVariantList Backend::recentPresets() const {
    QVariantList result;
    for (const QString &id : m_recent) {
        const auto value = preset(id);
        if (!value.isEmpty())
            result.append(value);
    }
    return result;
}

QVariantMap Backend::preset(const QString &id) const {
    const int index = userIndex(id);
    if (index >= 0)
        return m_users.at(index).toMap();
    for (const QVariant &entry : m_builtin)
        if (entry.toMap().value("id").toString() == id)
            return entry.toMap();
    return {};
}

int Backend::userIndex(const QString &id) const {
    for (qsizetype index = 0; index < m_users.size(); ++index)
        if (m_users.at(index).toMap().value("id").toString() == id)
            return index;
    return -1;
}

QString Backend::activeName() const {
    const auto selected = preset(m_selected);
    return selected.value("profile").toMap() == m_profile ? selected.value("name").toString() : QString();
}

QString Backend::editingId() const { return userIndex(m_selected) >= 0 ? m_selected : QString(); }

void Backend::remember() {
    if (m_undo.size() >= 80)
        m_undo.removeFirst();
    m_undo.append({m_profile, m_selected});
    m_redo.clear();
}

void Backend::applyDraft(const Draft &draft) {
    m_profile = draft.profile;
    m_selected = draft.id;
    m_dirty = true;
    if (m_settings.value("autoSave").toBool())
        m_saveTimer.start();
    m_overlay.refresh(m_profile, m_settings);
    emit profileChanged();
    emit selectionChanged();
}

void Backend::setProfile(const QString &key, const QVariant &value) {
    if (!m_profile.contains(key))
        return;
    auto next = m_profile;
    next[key] = value;
    next = Preset::normalized(next);
    if (next == m_profile)
        return;
    if (m_lastKey != key || !m_editClock.isValid() || m_editClock.elapsed() > 350)
        remember();
    m_lastKey = key;
    m_editClock.restart();
    applyDraft({next, m_selected});
}

void Backend::undo() {
    if (m_undo.isEmpty())
        return;
    m_lastKey.clear();
    m_redo.append({m_profile, m_selected});
    applyDraft(m_undo.takeLast());
}

void Backend::redo() {
    if (m_redo.isEmpty())
        return;
    m_lastKey.clear();
    m_undo.append({m_profile, m_selected});
    applyDraft(m_redo.takeLast());
}

void Backend::applyPreset(const QString &id) {
    const auto entry = preset(id);
    if (entry.isEmpty()) {
        report(tr("That preset is no longer available."), true);
        return;
    }
    const QVariantMap profile = entry.value("profile").toMap();
    if (id != m_selected || profile != m_profile) {
        remember();
        m_lastKey.clear();
        applyDraft({profile, id});
    }
    if (m_recent.value(0) != id) {
        m_recent.removeAll(id);
        m_recent.prepend(id);
        if (m_recent.size() > 12)
            m_recent.removeLast();
        emit recentChanged();
        m_dirty = true;
    }
    if (!m_settings.value("autoSave").toBool()) {
        if (!store(m_users, m_favorites, m_settings, m_selected, true))
            return;
    } else if (m_dirty) {
        m_saveTimer.start();
    }
    report(tr("Applied %1.").arg(entry.value("name").toString()));
}

bool Backend::addPreset(const QString &name, const QVariantMap &profile, bool imported, bool select, const QString &category) {
    const QString cleaned = Preset::cleanName(name);
    if (cleaned.isEmpty() || cleaned.size() > 48) {
        report(tr("Use a name of 1–48 characters."), true);
        return false;
    }
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    auto next = m_users;
    auto entry = makePreset(id, cleaned, profile, false, imported);
    entry["category"] = category;
    next.append(entry);
    const QString selection = select ? id : m_selected;
    if (!store(next, m_favorites, m_settings, selection, select))
        return false;
    m_users = next;
    m_selected = selection;
    m_lastKey.clear();
    emit presetsChanged();
    emit selectionChanged();
    report(imported ? tr("Imported %1.").arg(cleaned) : tr("Saved %1.").arg(cleaned));
    return true;
}

bool Backend::savePreset(const QString &name) { return addPreset(name, m_profile, false, true); }

void Backend::duplicatePreset(const QString &id) {
    const auto entry = preset(id);
    if (!entry.isEmpty()) {
        const auto copyName = tr("%1 copy").arg(entry.value("name").toString().left(40));
        addPreset(copyName, entry.value("profile").toMap(), false, false, entry.value("category").toString());
    }
}

void Backend::updatePreset() {
    const int index = userIndex(m_selected);
    if (index < 0)
        return;
    auto next = m_users;
    auto item = next.at(index).toMap();
    item["profile"] = m_profile;
    next[index] = item;
    if (!store(next, m_favorites, m_settings, m_selected, true))
        return;
    m_users = next;
    m_lastKey.clear();
    emit presetsChanged();
    emit recentChanged();
    emit selectionChanged();
    report(tr("Updated %1.").arg(item.value("name").toString()));
}

bool Backend::renamePreset(const QString &id, const QString &name) {
    const int index = userIndex(id);
    const QString cleaned = Preset::cleanName(name);
    if (index < 0 || cleaned.isEmpty() || cleaned.size() > 48) {
        report(tr("The preset could not be renamed."), true);
        return false;
    }
    auto next = m_users;
    auto entry = next.at(index).toMap();
    entry["name"] = cleaned;
    next[index] = entry;
    if (!store(next, m_favorites, m_settings, m_selected))
        return false;
    m_users = next;
    emit presetsChanged();
    emit recentChanged();
    emit selectionChanged();
    report(tr("Renamed to %1.").arg(cleaned));
    return true;
}

bool Backend::setCategory(const QString &id, const QString &category) {
    const int index = userIndex(id);
    if (index < 0)
        return false;
    auto next = m_users;
    auto entry = next.at(index).toMap();
    entry["category"] = Preset::cleanName(category).left(48);
    next[index] = entry;
    if (!store(next, m_favorites, m_settings, m_selected))
        return false;
    m_users = next;
    emit presetsChanged();
    return true;
}

void Backend::deletePreset(const QString &id) {
    const int index = userIndex(id);
    if (index < 0)
        return;
    auto next = m_users;
    auto favorites = m_favorites;
    auto settings = m_settings;
    auto bindings = settings.value("keybinds").toMap();
    bindings.remove(id);
    settings["keybinds"] = bindings;
    const QString name = next.takeAt(index).toMap().value("name").toString();
    favorites.removeAll(id);
    const QString selection = id == m_selected ? QString() : m_selected;
    if (!store(next, favorites, settings, selection))
        return;
    m_users = next;
    m_favorites = favorites;
    m_selected = selection;
    const bool refreshBindings = m_settings != settings;
    m_settings = settings;
    m_recent.removeAll(id);
    for (auto *history : {&m_undo, &m_redo})
        for (auto &draft : *history)
            if (draft.id == id)
                draft.id.clear();
    emit presetsChanged();
    emit recentChanged();
    emit selectionChanged();
    if (refreshBindings) {
        emit keybindsChanged();
        registerDesktopShortcuts();
    }
    report(tr("Deleted %1.").arg(name));
}

void Backend::toggleFavorite(const QString &id) {
    if (preset(id).isEmpty())
        return;
    auto next = m_favorites;
    if (!next.removeAll(id))
        next.append(id);
    if (!store(m_users, next, m_settings, m_selected))
        return;
    m_favorites = next;
    emit presetsChanged();
}

void Backend::chooseImport() { m_picker->openPreset(); }

void Backend::chooseExport(const QString &id) {
    const QString name = activeName().isEmpty() ? tr("Custom crosshair") : activeName();
    const auto selected = id.isEmpty() ? makePreset({}, name, m_profile, false) : preset(id);
    if (selected.isEmpty()) {
        report(tr("That preset is no longer available."), true);
        return;
    }
    m_pendingExport = selected;
    QString filename = m_pendingExport.value("name").toString();
    filename.replace(QRegularExpression("[^\\p{L}\\p{N}_-]+"), "-");
    m_picker->exportPreset(filename + ".json");
}

bool Backend::importPreset(const QUrl &url) {
    QString error;
    const auto entry = Preset::read(url, &error);
    if (entry.isEmpty()) {
        report(error, true);
        return false;
    }
    return addPreset(entry.value("name").toString(), entry.value("profile").toMap(), true, false);
}

bool Backend::exportPreset(const QUrl &url, const QVariantMap &entry) {
    if (!url.isLocalFile()) {
        report(tr("Choose a local file for export."), true);
        return false;
    }
    const QString path = url.toLocalFile();
    const QString canonical = QFileInfo(path).canonicalFilePath();
    if (!canonical.isEmpty() && canonical == QFileInfo(m_dataDir + "/state.json").canonicalFilePath()) {
        report(tr("Choose a destination outside the app state file."), true);
        return false;
    }
    const auto doc = Preset::document(entry.value("name").toString(), entry.value("profile").toMap());
    QString error;
    if (!Preset::writeAtomic(path, QJsonDocument(doc).toJson(), &error)) {
        report(tr("Could not export the preset: %1").arg(error), true);
        return false;
    }
    report(tr("Exported %1.").arg(QFileInfo(path).fileName()));
    return true;
}

QVariantMap Backend::settings() const {
    auto result = m_settings;
    result["autostart"] = QFileInfo::exists(m_autostartPath)
        || (!m_legacyAutostartPath.isEmpty() && QFileInfo::exists(m_legacyAutostartPath));
    return result;
}

void Backend::applySettings(const QVariantMap &settings) {
    if (settings == m_settings)
        return;
    if (!store(m_users, m_favorites, settings, m_selected)) {
        emit settingsChanged();
        return;
    }
    const bool startCheck = settings.value("autoUpdates").toBool() && !m_settings.value("autoUpdates").toBool();
    const bool refreshBindings = settings.value("keybinds") != m_settings.value("keybinds");
    m_settings = settings;
    m_overlay.refresh(m_profile, m_settings);
    emit settingsChanged();
    if (refreshBindings) {
        emit keybindsChanged();
        registerDesktopShortcuts();
    }
    if (startCheck && updateSupported())
        checkUpdates();
}

void Backend::setSetting(const QString &key, const QVariant &value) {
    if (!defaultSettings.contains(key))
        return;
    auto next = m_settings;
    next[key] = value;
    applySettings(normalizeSettings(next));
}

void Backend::centerOverlay() {
    auto next = m_settings;
    next["offsetX"] = 0;
    next["offsetY"] = 0;
    applySettings(next);
}

void Backend::saveColor(const QString &color) {
    if (!hexColor.match(color).hasMatch())
        return;
    auto colors = m_settings.value("colors").toStringList();
    if (colors.contains(color))
        return;
    if (colors.size() >= 32) {
        report(tr("The color palette is full. Press and hold a swatch to remove it."), true);
        return;
    }
    colors.append(color);
    setSetting("colors", colors);
}

void Backend::removeColor(const QString &color) {
    auto colors = m_settings.value("colors").toStringList();
    if (colors.removeAll(color))
        setSetting("colors", colors);
}

bool Backend::writeAutostart(bool enabled) {
    QFile file(m_autostartPath);
    QString error;
    bool ok = enabled == file.exists();
    if (!ok && !enabled) {
        ok = file.remove();
        error = file.errorString();
    } else if (!ok && QDir().mkpath(QFileInfo(m_autostartPath).absolutePath())) {
        const QFileInfo appImage(qEnvironmentVariable("APPIMAGE"));
        QString path = appImage.isAbsolute() && appImage.isFile() && appImage.isExecutable()
            ? appImage.absoluteFilePath() : QCoreApplication::applicationFilePath();
        path.replace("\\", "\\\\\\\\").replace("\"", "\\\\\"").replace("$", "\\\\$").replace("`", "\\\\`").replace("%", "%%");
        const QByteArray content = "[Desktop Entry]\nType=Application\nName=Crosshairs\nExec=\"" + path.toUtf8() + "\"\n";
        ok = Preset::writeAtomic(m_autostartPath, content, &error);
    } else if (!ok) {
        error = tr("Could not create the autostart directory.");
    }
    if (ok && !m_legacyAutostartPath.isEmpty()) {
        QFile legacy(m_legacyAutostartPath);
        if (legacy.exists() && !legacy.remove()) {
            ok = false;
            error = legacy.errorString();
        }
    }
    if (!ok)
        report(tr("Could not change launch at login: %1").arg(error), true);
    return ok;
}

void Backend::setAutostart(bool enabled) {
    writeAutostart(enabled);
    emit settingsChanged();
}

void Backend::resetSettings() {
    const bool startedAtLogin = settings().value("autostart").toBool();
    if (!writeAutostart(false))
        return;
    if (!store(m_users, m_favorites, defaultSettings, m_selected)) {
        if (startedAtLogin)
            writeAutostart(true);
        emit settingsChanged();
        return;
    }
    m_settings = defaultSettings;
    m_overlay.disable();
    emit settingsChanged();
    registerDesktopShortcuts();
    emit keybindsChanged();
    report(tr("Settings reset."));
}

void Backend::toggleOverlay() {
    if (m_overlay.active()) {
        m_overlay.disable();
        return;
    }
    m_overlay.disable();
    m_overlay.enable(m_profile, m_settings);
}

void Backend::checkUpdates() {
    if (!updateSupported() || updateBusy())
        return;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    m_update.setProcessEnvironment(env);
    report(tr("Checking for updates…"));
    m_updateLocker = std::make_unique<QEventLoopLocker>();
    m_update.start(m_updateCommand, {"--nocolor"});
    m_updateDeadline.start();
}

void Backend::report(const QString &message, bool error) {
    m_notice = message;
    m_noticeError = error;
    emit noticeChanged();
}

void Backend::clearNotice() { report({}); }
