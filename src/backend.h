#pragma once

#include "overlay.h"
#include "desktopshortcuts.h"
#include <QElapsedTimer>
#include <QEventLoopLocker>
#include <QProcess>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

class FilePicker;

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap profile READ profile NOTIFY profileChanged)
    Q_PROPERTY(QVariantList layers READ layers NOTIFY profileChanged)
    Q_PROPERTY(QVariantList presets READ presets NOTIFY presetsChanged)
    Q_PROPERTY(QVariantList recentPresets READ recentPresets NOTIFY recentChanged)
    Q_PROPERTY(QVariantList keybinds READ keybinds NOTIFY keybindsChanged)
    Q_PROPERTY(QString shortcutStatus READ shortcutStatus NOTIFY keybindsChanged)
    Q_PROPERTY(bool hyprland READ hyprland CONSTANT)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    Q_PROPERTY(QString activeName READ activeName NOTIFY selectionChanged)
    Q_PROPERTY(QString activeId READ activeId NOTIFY selectionChanged)
    Q_PROPERTY(QString editingId READ editingId NOTIFY selectionChanged)
    Q_PROPERTY(bool overlayActive READ overlayActive NOTIFY overlayChanged)
    Q_PROPERTY(QStringList screens READ screens NOTIFY screensChanged)
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
    Q_PROPERTY(bool noticeError READ noticeError NOTIFY noticeChanged)
    Q_PROPERTY(bool updateSupported READ updateSupported CONSTANT)
    Q_PROPERTY(bool updateBusy READ updateBusy NOTIFY updateBusyChanged)

public:
    explicit Backend(const QString &dataDir = {}, FilePicker *picker = nullptr, QObject *parent = nullptr);
    static QString defaultDataDirectory();
    QVariantMap profile() const { return m_profile; }
    QVariantList layers() const;
    QVariantList presets() const;
    QVariantList recentPresets() const;
    QVariantList keybinds() const;
    QString shortcutStatus() const { return m_shortcuts.status(); }
    bool hyprland() const { return qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE"); }
    QVariantMap settings() const;
    QString activeName() const;
    QString activeId() const { return activeName().isEmpty() ? QString() : m_selected; }
    QString editingId() const;
    bool overlayActive() const { return m_overlay.active(); }
    QStringList screens() const { return m_overlay.screens(); }
    QString notice() const { return m_notice; }
    bool noticeError() const { return m_noticeError; }
    bool updateSupported() const { return !m_updateCommand.isEmpty(); }
    bool updateBusy() const { return m_update.state() != QProcess::NotRunning; }

    Q_INVOKABLE void setProfile(const QString &key, const QVariant &value);
    Q_INVOKABLE int addLayer(int shape);
    Q_INVOKABLE void setLayer(int index, const QString &key, const QVariant &value);
    Q_INVOKABLE int duplicateLayer(int index);
    Q_INVOKABLE void deleteLayer(int index);
    Q_INVOKABLE int moveLayer(int index, int delta);
    Q_INVOKABLE void groupLayers(const QVariantList &indices);
    Q_INVOKABLE void ungroupLayer(int index);
    Q_INVOKABLE void beginLayerGesture();
    Q_INVOKABLE void endLayerGesture();
    Q_INVOKABLE void transformLayer(int index, int mode, qreal x, qreal y);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void applyPreset(const QString &id);
    Q_INVOKABLE bool savePreset(const QString &name);
    Q_INVOKABLE void updatePreset();
    Q_INVOKABLE bool renamePreset(const QString &id, const QString &name);
    Q_INVOKABLE bool setCategory(const QString &id, const QString &category);
    Q_INVOKABLE void duplicatePreset(const QString &id);
    Q_INVOKABLE void deletePreset(const QString &id);
    Q_INVOKABLE void toggleFavorite(const QString &id);
    Q_INVOKABLE void chooseImport();
    Q_INVOKABLE void chooseExport(const QString &id);
    bool importPreset(const QUrl &url);
    bool exportPreset(const QUrl &url, const QVariantMap &preset);
    Q_INVOKABLE void setSetting(const QString &key, const QVariant &value);
    Q_INVOKABLE void saveColor(const QString &color);
    Q_INVOKABLE void removeColor(const QString &color);
    Q_INVOKABLE bool recordKeybind(const QString &presetId, int key, int modifiers, bool desktop,
                                   int scan = 0, const QString &bindingId = {});
    Q_INVOKABLE bool recordMousebind(const QString &presetId, int button, int modifiers, bool desktop,
                                     const QString &bindingId = {});
    Q_INVOKABLE void observeInput(QObject *window);
    Q_INVOKABLE void copyHyprlandBind(const QString &id);
    void activateDesktopBinding(const QString &id);
    Q_INVOKABLE void removeKeybind(const QString &id);
    Q_INVOKABLE void registerDesktopShortcuts();
    Q_INVOKABLE void setKeybindDesktop(const QString &id, bool desktop);
    void setHyprlandSocket(const QString &path) { m_shortcuts.setHyprlandSocket(path); }
    Q_INVOKABLE void setAutostart(bool enabled);
    Q_INVOKABLE void resetSettings();
    Q_INVOKABLE void centerOverlay();
    Q_INVOKABLE void toggleOverlay();
    Q_INVOKABLE void checkUpdates();
    Q_INVOKABLE void clearNotice();
    Q_INVOKABLE bool finish();

signals:
    void profileChanged();
    void presetsChanged();
    void recentChanged();
    void keybindsChanged();
    void settingsChanged();
    void selectionChanged();
    void overlayChanged();
    void screensChanged();
    void noticeChanged();
    void updateBusyChanged();

private:
    struct Draft { QVariantMap profile; QString id; };
    void load();
    bool store(const QVariantList &users, const QStringList &favorites, const QVariantMap &settings,
               const QString &selection, bool forceDraft = false);
    QVariantMap preset(const QString &id) const;
    int userIndex(const QString &id) const;
    bool addPreset(const QString &name, const QVariantMap &profile, bool imported, bool select,
                   const QString &category = {});
    void replaceLayers(const QVariantList &layers, const QString &editKey = {});
    void applyDraft(const Draft &draft);
    void remember();
    void report(const QString &message, bool error = false);
    bool writeAutostart(bool enabled);
    void applySettings(const QVariantMap &settings);
    bool setKeybind(const QString &presetId, const QVariantMap &input, const QString &bindingId);
    bool triggerLocalBinding(int key, int button, int modifiers, int scan);
    bool eventFilter(QObject *watched, QEvent *event) override;

    QString m_dataDir;
    QString m_autostartPath;
    QString m_legacyAutostartPath;
    QVariantMap m_profile;
    QVariantMap m_settings;
    QVariantList m_builtin;
    QVariantList m_users;
    QStringList m_favorites;
    QStringList m_recent;
    QString m_selected;
    Draft m_saved;
    QList<Draft> m_undo;
    QList<Draft> m_redo;
    QString m_lastKey;
    QElapsedTimer m_editClock;
    QTimer m_saveTimer;
    bool m_dirty = false;
    bool m_gestureActive = false;
    bool m_gestureChanged = false;
    int m_modifierCandidate = 0;
    bool m_unreadable = false;
    Overlay m_overlay;
    DesktopShortcuts m_shortcuts;
    FilePicker *m_picker;
    QVariantMap m_pendingExport;
    QString m_notice;
    bool m_noticeError = false;
    QString m_updateCommand;
    QProcess m_update;
    QTimer m_updateDeadline;
    std::unique_ptr<QEventLoopLocker> m_updateLocker;
};
