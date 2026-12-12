#include <QDir>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusVirtualObject>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScreen>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "filepicker.h"
#include "layerdesign.h"
#include "preset.h"
#include "shortcutinput.h"

#ifdef CROSSHAIRS_TEST_X11
#include <X11/keysym.h>
#include <xcb/xcb_keysyms.h>
#include <xcb/xtest.h>
#endif
#include "theme.h"
#include "translator.h"

namespace {

class TestPicker : public FilePicker {
public:
    QString exportName;
    bool opened = false;
    void openPreset() override { opened = true; }
    void exportPreset(const QString &name) override { exportName = name; }
};

using PortalBindings = QList<QPair<QString, QVariantMap>>;

class TestShortcutPortal : public QDBusVirtualObject {
public:
    QString bindingId;
    QString trigger;
    QString triggerDescription = "Ctrl+Alt+G";
    const QString session = "/org/freedesktop/portal/desktop/session/test/crosshairs";

    QString introspect(const QString &) const override { return {}; }

    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override {
        if (message.member() == "Close")
            return true;
        const auto args = message.arguments();
        if (args.isEmpty())
            return false;
        const auto options = qdbus_cast<QVariantMap>(args.last());
        const auto sender = message.service().mid(1).replace('.', '_');
        const QString path = "/org/freedesktop/portal/desktop/request/" + sender + "/" + options.value("handle_token").toString();
        QVariantMap results;
        if (message.member() == "CreateSession") {
            results["session_handle"] = session;
        } else if (message.member() == "BindShortcuts" && args.size() == 4) {
            const auto request = qdbus_cast<PortalBindings>(args.at(1));
            if (request.size() != 1)
                return false;
            bindingId = request.first().first;
            trigger = request.first().second.value("preferred_trigger").toString();
            const PortalBindings response{{bindingId, {{"trigger_description", triggerDescription}}}};
            results["shortcuts"] = QVariant::fromValue(response);
        } else {
            return false;
        }
        if (!connection.send(message.createReply(QVariant::fromValue(QDBusObjectPath(path)))))
            return false;
        auto response = QDBusMessage::createSignal(path, "org.freedesktop.portal.Request", "Response");
        response << uint(0) << results;
        return connection.send(response);
    }

    void activate(const QDBusConnection &connection, const QString &id) const {
        auto signal = QDBusMessage::createSignal("/org/freedesktop/portal/desktop",
                                                "org.freedesktop.portal.GlobalShortcuts", "Activated");
        signal << QVariant::fromValue(QDBusObjectPath(session)) << id << qulonglong(1) << QVariantMap();
        connection.send(signal);
    }
};

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class CrosshairsTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void editsAndPresetsSurviveRestart() {
        QTemporaryDir dir;
        QString id;
        {
            Backend backend(dir.path());
            backend.setProfile("size", 35);
            backend.setProfile("size", 180);
            QCOMPARE(backend.profile().value("size").toInt(), 40);
            backend.undo();
            QCOMPARE(backend.profile(), Preset::defaults());
            backend.redo();
            QCOMPARE(backend.profile().value("size").toInt(), 40);
            QVERIFY(backend.savePreset("Practice"));
            id = backend.editingId();
            QVERIFY(!id.isEmpty());
            backend.toggleFavorite(id);
            backend.setProfile("color", "#123456");
            backend.updatePreset();
            QVERIFY(backend.renamePreset(id, "Practice 2"));
            backend.setSetting("language", "de");
            backend.setSetting("offsetX", 120);
            backend.setAutostart(true);
            QVERIFY(backend.settings().value("autostart").toBool());
        }
        Backend backend(dir.path());
        QCOMPARE(backend.editingId(), id);
        QCOMPARE(backend.activeName(), "Practice 2");
        QCOMPARE(backend.profile().value("color").toString(), "#123456");
        QVERIFY(backend.presets().last().toMap().value("favorite").toBool());
        QCOMPARE(backend.settings().value("language").toString(), "de");
        backend.resetSettings();
        QCOMPARE(backend.settings().value("offsetX").toInt(), 0);
        QVERIFY(!backend.settings().value("autostart").toBool());
        QCOMPARE(backend.activeName(), "Practice 2");
        backend.deletePreset(id);
        QVERIFY(backend.editingId().isEmpty());
        QCOMPARE(backend.presets().size(), 6);
        for (const auto &preset : backend.presets()) {
            const auto profile = preset.toMap().value("profile").toMap();
            const auto color = profile.value("color").toString();
            const auto outline = profile.value("outlineColor").toString();
            QVERIFY((color == "#ffffff" && outline == "#080810")
                    || (color == "#171717" && outline == "#ffffff"));
        }
    }

    void renamedAppKeepsExistingStateAndAutostart() {
        QTemporaryDir dir;
        const QString appName = QCoreApplication::applicationName();
        const QByteArray dataHome = qgetenv("XDG_DATA_HOME");
        const QByteArray configHome = qgetenv("XDG_CONFIG_HOME");
        const auto restore = qScopeGuard([&] {
            QCoreApplication::setApplicationName(appName);
            dataHome.isNull() ? qunsetenv("XDG_DATA_HOME") : qputenv("XDG_DATA_HOME", dataHome);
            configHome.isNull() ? qunsetenv("XDG_CONFIG_HOME") : qputenv("XDG_CONFIG_HOME", configHome);
        });
        QCoreApplication::setApplicationName("crosshairs");
        qputenv("XDG_DATA_HOME", dir.filePath("data").toUtf8());
        qputenv("XDG_CONFIG_HOME", dir.filePath("config").toUtf8());
        const QString legacyData = dir.filePath("data/crossharis");
        const QString legacyEntry = dir.filePath("config/autostart/crossharis.desktop");
        {
            Backend original(legacyData);
            QVERIFY(original.savePreset("Practice"));
        }
        QVERIFY(QDir().mkpath(QFileInfo(legacyEntry).absolutePath()));
        QVERIFY(write(legacyEntry, "[Desktop Entry]\nType=Application\nName=Crossharis\nExec=crossharis\n"));

        QCOMPARE(Backend::defaultDataDirectory(), legacyData);
        Backend renamed;
        QCOMPARE(renamed.activeName(), "Practice");
        QVERIFY(renamed.settings().value("autostart").toBool());
        QVERIFY(!QFileInfo::exists(legacyEntry));
        QFile entry(dir.filePath("config/autostart/crosshairs.desktop"));
        QVERIFY(entry.open(QIODevice::ReadOnly));
        QVERIFY(entry.readAll().contains("Name=Crosshairs\n"));
        QVERIFY(QFileInfo::exists(legacyData + "/state.json"));
    }

    void layeredDesignsRoundTripWithIndependentColorsAndGroups() {
        QTemporaryDir dir;
        TestPicker picker;
        Backend backend(dir.path(), &picker);
        QCOMPARE(backend.layers().size(), 1);
        QCOMPARE(backend.addLayer(2), 1);
        QCOMPARE(backend.addLayer(13), 2);
        backend.setLayer(1, "color", "#00ffaa");
        backend.setLayer(1, "color2", "#fc50ba");
        backend.setLayer(1, "gradient", true);
        backend.setLayer(1, "opacity", 42);
        backend.setLayer(1, "x", 10);
        backend.setLayer(2, "points", "0,-1 1,1 -1,1");
        backend.setLayer(2, "points", "0,-1 garbage");
        QVERIFY(backend.noticeError());
        QCOMPARE(backend.layers()[2].toMap().value("points").toString(), "0,-1 1,1 -1,1");
        backend.groupLayers({0, 1});
        const auto grouped = backend.layers();
        const QString group = grouped[1].toMap().value("group").toString();
        QVERIFY(!group.isEmpty());
        QCOMPARE(grouped[0].toMap().value("group").toString(), group);
        backend.beginLayerGesture();
        backend.transformLayer(0, 0, 20, -8);
        backend.transformLayer(0, 0, 10, 4);
        backend.endLayerGesture();
        QCOMPARE(backend.layers()[1].toMap().value("x").toReal(), 40.0);
        QCOMPARE(backend.layers()[2].toMap().value("x").toReal(), 0.0);
        backend.undo();
        QCOMPARE(backend.layers(), grouped);
        backend.redo();
        backend.transformLayer(0, 1, 2, 0);
        QCOMPARE(backend.layers()[1].toMap().value("x").toReal(), 50.0);
        QCOMPARE(backend.layers()[1].toMap().value("height").toReal(), 88.0);
        backend.transformLayer(0, 2, 90, 0);
        QCOMPARE(qRound(backend.layers()[1].toMap().value("x").toReal()), 30);
        QCOMPARE(qRound(backend.layers()[1].toMap().value("y").toReal()), 16);
        backend.ungroupLayer(1);
        QVERIFY(backend.layers()[0].toMap().value("group").toString().isEmpty());
        QCOMPARE(backend.duplicateLayer(2), 3);
        QCOMPARE(backend.moveLayer(3, -1), 2);
        backend.deleteLayer(3);
        QCOMPARE(backend.layers().size(), 3);
        QVERIFY(backend.savePreset("Layered"));
        backend.chooseExport(backend.activeId());
        const auto url = QUrl::fromLocalFile(dir.filePath("layered.json"));
        emit picker.exportSelected(url);
        QString error;
        const auto read = Preset::read(url, &error);
        QVERIFY2(!read.isEmpty(), qPrintable(error));
        QCOMPARE(read.value("profile").toMap(), backend.profile());
        QCOMPARE(Preset::document("Layered", backend.profile()).value("version").toInt(), 2);
        for (int shape = 0; shape < LayerDesign::shapeCount; ++shape)
            QVERIFY(!LayerDesign::shape(LayerDesign::make(shape)).isEmpty());
        Backend reloaded(dir.path());
        QCOMPARE(reloaded.layers(), backend.layers());
        QCOMPARE(reloaded.activeName(), "Layered");
    }

    void libraryAndKeybindSettingsPersist() {
        QTemporaryDir dir;
        QString id;
        {
            Backend backend(dir.path());
            QVERIFY(backend.savePreset("Night"));
            id = backend.activeId();
            QVERIFY(backend.setCategory(id, "Practice"));
            backend.duplicatePreset(id);
            QCOMPARE(backend.presets().last().toMap().value("category").toString(), "Practice");
            QVERIFY(backend.recordKeybind(id, Qt::Key_F2, Qt::NoModifier, false));
            QVERIFY(!backend.recordKeybind("vector", Qt::Key_F2, Qt::NoModifier, false));
            QVERIFY(!backend.recordKeybind("vector", Qt::Key_1, Qt::ControlModifier, false));
            QVERIFY(backend.recordKeybind("vector", Qt::Key_K, Qt::NoModifier, false));
            backend.removeKeybind("vector");
            backend.setSetting("theme", "dark");
            backend.setSetting("accentColor", "#005577");
            backend.toggleFavorite(id);
            backend.applyPreset("vector");
            backend.applyPreset(id);
            backend.saveColor("#00ffaa");
            QVERIFY(backend.finish());
            backend.setSetting("autoSave", false);
            backend.setLayer(0, "color", "#00ffaa");
            QVERIFY(!backend.finish());
            backend.setSetting("offsetX", 9);
            QVERIFY(!backend.finish());
        }
        Backend reopened(dir.path());
        QCOMPARE(reopened.activeId(), id);
        QCOMPARE(reopened.recentPresets().first().toMap().value("id").toString(), id);
        QCOMPARE(reopened.layers().first().toMap().value("color").toString(), "#ffffff");
        QVERIFY(reopened.settings().value("colors").toStringList().contains("#00ffaa"));
        QCOMPARE(reopened.keybinds().first().toMap().value("sequence").toString(), "F2");
        QCOMPARE(reopened.settings().value("theme").toString(), "dark");
        QCOMPARE(reopened.settings().value("accentColor").toString(), "#005577");
        QVERIFY(reopened.settings().value("keepOverlay").toBool());
        reopened.deletePreset(id);
        QVERIFY(reopened.keybinds().isEmpty());
    }

    void x11GlobalSwitch() {
#ifdef CROSSHAIRS_TEST_X11
        if (QGuiApplication::platformName() != "xcb" || qEnvironmentVariable("XDG_SESSION_TYPE") == "wayland")
            return;
        QTemporaryDir dir;
        Backend backend(dir.path());
        const auto modifiers = Qt::ShiftModifier | Qt::AltModifier;
        QVERIFY(backend.recordKeybind("ghost", Qt::Key_F8, modifiers, true));
        QVERIFY2(backend.keybinds().first().toMap().value("desktopActive").toBool(), qPrintable(backend.shortcutStatus()));
        QVERIFY(backend.recordMousebind("arcade", Qt::BackButton, Qt::NoModifier, true));
        QCOMPARE(backend.keybinds().first().toMap().value("button").toInt(), int(Qt::BackButton));
        QVERIFY2(backend.keybinds().first().toMap().value("desktopActive").toBool(), qPrintable(backend.shortcutStatus()));
        auto *display = xcb_connect(nullptr, nullptr);
        const auto disconnect = qScopeGuard([&] { xcb_disconnect(display); });
        QVERIFY(!xcb_connection_has_error(display));
        QWindow otherWindow;
        otherWindow.resize(120, 80);
        otherWindow.show();
        QVERIFY(QTest::qWaitForWindowExposed(&otherWindow));
        const auto focus = xcb_set_input_focus_checked(display, XCB_INPUT_FOCUS_PARENT,
                                                       otherWindow.winId(), XCB_CURRENT_TIME);
        auto *focusError = xcb_request_check(display, focus);
        const bool focused = !focusError;
        free(focusError);
        QVERIFY(focused);
        auto *symbols = xcb_key_symbols_alloc(display);
        const auto freeSymbols = qScopeGuard([&] { xcb_key_symbols_free(symbols); });
        QVERIFY(symbols);
        QList<xcb_keycode_t> codes;
        for (const auto symbol : {XK_Alt_L, XK_Shift_L, XK_F8}) {
            auto *keys = xcb_key_symbols_get_keycode(symbols, symbol);
            const auto code = keys ? keys[0] : 0;
            free(keys);
            QVERIFY(code);
            codes.append(code);
        }
        for (const auto key : codes)
            xcb_test_fake_input(display, XCB_KEY_PRESS, key, XCB_CURRENT_TIME, XCB_NONE, 0, 0, 0);
        for (auto it = codes.crbegin(); it != codes.crend(); ++it)
            xcb_test_fake_input(display, XCB_KEY_RELEASE, *it, XCB_CURRENT_TIME, XCB_NONE, 0, 0, 0);
        xcb_flush(display);
        QTRY_COMPARE(backend.activeId(), "ghost");
        xcb_test_fake_input(display, XCB_BUTTON_PRESS, 8, XCB_CURRENT_TIME, XCB_NONE, 0, 0, 0);
        xcb_test_fake_input(display, XCB_BUTTON_RELEASE, 8, XCB_CURRENT_TIME, XCB_NONE, 0, 0, 0);
        xcb_flush(display);
        QTRY_COMPARE(backend.activeId(), "arcade");
#endif
    }

    void keybindsAcceptBareKeysNavigationAndMouseButtons() {
        QTemporaryDir dir;
        Backend backend(dir.path());
        QVERIFY(backend.recordKeybind("vector", Qt::Key_T, Qt::NoModifier, false));
        QVERIFY(backend.recordKeybind("ghost", Qt::Key_Tab, Qt::NoModifier, false));
        QVERIFY(backend.recordKeybind("arcade", Qt::Key_Escape, Qt::NoModifier, false));
        QVERIFY(backend.recordKeybind("arrow", Qt::Key_Control, Qt::ControlModifier, false));
        QVERIFY(backend.recordKeybind("pulse", Qt::Key_VolumeUp, Qt::NoModifier, false));
        QVERIFY(backend.recordMousebind("spectrum", Qt::BackButton, Qt::NoModifier, false));
        backend.setKeybindDesktop("spectrum", true);
        const auto savedMouse = backend.settings().value("keybinds").toMap().value("spectrum").toMap();
        QVERIFY(savedMouse.value("desktop").toBool());
        QCOMPARE(savedMouse.value("button").toInt(), int(Qt::BackButton));
        backend.setKeybindDesktop("spectrum", false);
        QVERIFY(!backend.settings().value("keybinds").toMap().value("spectrum").toMap().value("desktop").toBool());
        QVERIFY(backend.savePreset("Forward"));
        QVERIFY(backend.recordMousebind(backend.activeId(), Qt::ForwardButton, Qt::NoModifier, false));
        QVERIFY(backend.savePreset("Shift Back"));
        QVERIFY(!backend.recordMousebind(backend.activeId(), Qt::BackButton, Qt::NoModifier, false));
        QVERIFY(backend.recordMousebind(backend.activeId(), Qt::BackButton, Qt::ShiftModifier, false));
        QCOMPARE(ShortcutInput::evdevButton(Qt::BackButton), 275);
        QCOMPARE(ShortcutInput::evdevButton(Qt::ForwardButton), 276);
        Backend reopened(dir.path());
        QCOMPARE(reopened.keybinds().size(), 8);
        reopened.applyPreset("spectrum");
        QCOMPARE(reopened.layers().first().toMap().value("shape").toInt(), 2);
    }

    void runningSessionReceivesDesktopCommands() {
        QTemporaryDir dir;
        const QString path = dir.filePath("data/crosshairs");
        Backend initial(path);
        QVERIFY(initial.recordKeybind("spectrum", Qt::Key_F9, Qt::NoModifier, true));
        QVERIFY(initial.recordMousebind("spectrum", Qt::BackButton, Qt::NoModifier, true));
        QString mouseId;
        for (const auto &entry : initial.keybinds())
            if (entry.toMap().value("button").toInt() == int(Qt::BackButton))
                mouseId = entry.toMap().value("id").toString();
        QVERIFY(!mouseId.isEmpty() && mouseId != "spectrum");

        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert("XDG_DATA_HOME", dir.filePath("data"));
        environment.insert("XDG_CONFIG_HOME", dir.filePath("config"));
        environment.insert("QT_QPA_PLATFORM", "offscreen");
        const QString binary = QCoreApplication::applicationDirPath() + "/crosshairs";
        QProcess session;
        session.setProcessEnvironment(environment);
        session.start(binary, {});
        QVERIFY(session.waitForStarted());
        const auto send = [&](const QStringList &arguments) {
            QProcess client;
            client.setProcessEnvironment(environment);
            client.start(binary, arguments);
            return client.waitForFinished(2000) && client.exitCode() == 0;
        };
        QTRY_VERIFY(send({"activate", mouseId}));
        const auto selected = [&] {
            return readCatalog(path + "/state.json").value("selected").toString();
        };
        QTRY_COMPARE(selected(), "spectrum");
        QVERIFY(send({"open"}));
        QVERIFY(session.state() == QProcess::Running);
        QVERIFY(send({"quit"}));
        QVERIFY2(session.waitForFinished(4000), session.readAllStandardError().constData());
        QCOMPARE(session.exitCode(), 0);
    }

    void multipleShortcutsSurviveMigrationAndCanBeEditedIndividually() {
        QTemporaryDir dir;
        const QString path = dir.filePath("state.json");
        const QJsonObject oldBinding{{"sequence", "F2"}, {"desktop", false}};
        const QJsonObject settings{{"keybinds", QJsonObject{{"ghost", oldBinding}}}};
        QString error;
        QVERIFY(Preset::writeAtomic(path, QJsonDocument(QJsonObject{
            {"version", 2}, {"presets", QJsonArray{}}, {"profile", QJsonObject::fromVariantMap(Preset::defaults())},
            {"settings", settings}, {"selected", "ghost"}
        }).toJson(), &error));
        Backend backend(dir.path());
        QCOMPARE(backend.keybinds().size(), 1);
        QCOMPARE(backend.keybinds().first().toMap().value("id").toString(), "ghost");
        QVERIFY(backend.settings().value("startOverlay").toBool());
        QVERIFY(backend.recordMousebind("ghost", Qt::BackButton, Qt::NoModifier, false));
        QVERIFY(!backend.recordKeybind("ghost", Qt::Key_F2, Qt::NoModifier, false));
        QCOMPARE(backend.keybinds().size(), 2);
        QVERIFY(backend.recordKeybind("ghost", Qt::Key_F3, Qt::NoModifier, false, 0, "ghost"));
        backend.setSetting("startOverlay", false);
        Backend reopened(dir.path());
        QVERIFY(!reopened.settings().value("startOverlay").toBool());
        QCOMPARE(reopened.keybinds().size(), 2);
        reopened.removeKeybind("ghost");
        QCOMPARE(reopened.keybinds().size(), 1);
        QCOMPARE(reopened.keybinds().first().toMap().value("button").toInt(), int(Qt::BackButton));
        QCOMPARE(reopened.keybinds().first().toMap().value("presetId").toString(), "ghost");
    }

    void windowCanHideWithoutStoppingOverlay() {
        if (!QGuiApplication::platformName().startsWith("wayland"))
            return;
        QTemporaryDir dir;
        Theme theme(dir.path());
        Translator translator(dir.filePath("language"));
        Backend backend(dir.path());
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        backend.toggleOverlay();
        QVERIFY2(backend.overlayActive(), qPrintable(backend.notice()));
        window->close();
        QTRY_VERIFY(!window->isVisible());
        QVERIFY(backend.overlayActive());
        QVERIFY(QMetaObject::invokeMethod(window, "requestQuit"));
        QTRY_VERIFY(!backend.overlayActive());
    }

    void desktopPortalSwitchesOnlyRegisteredDesigns() {
        const QString connectionName = "crosshairs-tests-portal";
        const QString serviceName = "org.freedesktop.portal.Desktop";
        auto server = QDBusConnection::connectToBus(QDBusConnection::SessionBus, connectionName);
        const auto cleanup = qScopeGuard([&] { QDBusConnection::disconnectFromBus(connectionName); });
        QVERIFY(server.isConnected());
        QVERIFY(server.registerService(serviceName));
        TestShortcutPortal portal;
        QVERIFY(server.registerVirtualObject("/org/freedesktop/portal/desktop", &portal, QDBusConnection::SubPath));
        qDBusRegisterMetaType<PortalBindings::value_type>();
        qDBusRegisterMetaType<PortalBindings>();
        QTemporaryDir dir;
        Backend backend(dir.path());
        QVERIFY(backend.recordKeybind("ghost", Qt::Key_G, Qt::ControlModifier | Qt::AltModifier, true));
        QTRY_COMPARE(portal.bindingId, "ghost");
        QCOMPARE(portal.trigger, "CTRL+ALT+g");
        QTRY_VERIFY(backend.keybinds().first().toMap().value("desktopActive").toBool());
        QCOMPARE(backend.keybinds().first().toMap().value("trigger").toString(), "Ctrl+Alt+G");
        portal.activate(server, "arcade");
        portal.activate(server, "ghost");
        QTRY_COMPARE(backend.activeId(), "ghost");
        QCOMPARE(backend.recentPresets().size(), 1);
        backend.removeKeybind("ghost");
        backend.applyPreset("vector");
        portal.activate(server, "ghost");
        QTest::qWait(50);
        QCOMPARE(backend.activeId(), "vector");
        portal.triggerDescription.clear();
        QVERIFY(backend.recordKeybind("arcade", Qt::Key_H, Qt::NoModifier, true));
        QTRY_COMPARE(portal.bindingId, "arcade");
        QTRY_VERIFY(!backend.shortcutStatus().contains("Waiting"));
        QVERIFY(!backend.keybinds().first().toMap().value("desktopActive").toBool());
        portal.activate(server, "arcade");
        QTRY_COMPARE(backend.activeId(), "arcade");
    }

    void x11OverlayUsesTransparentTopmostWindow() {
#ifdef CROSSHAIRS_X11
        if (QGuiApplication::platformName() != "xcb")
            return;
        QTemporaryDir dir;
        Backend backend(dir.path());
        backend.toggleOverlay();
        QVERIFY2(backend.overlayActive(), qPrintable(backend.notice()));
        auto *window = qobject_cast<QQuickWindow *>(QGuiApplication::topLevelWindows().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QCOMPARE(window->color(), QColor(Qt::transparent));
        QVERIFY(window->flags().testFlag(Qt::WindowStaysOnTopHint));
        QVERIFY(window->flags().testFlag(Qt::WindowTransparentForInput));
        QVERIFY(window->flags().testFlag(Qt::WindowDoesNotAcceptFocus));
        backend.setSetting("offsetY", 30);
        QTRY_COMPARE(window->y(), window->screen()->geometry().y() + (window->screen()->size().height() - 250) / 2 + 30);
        backend.toggleOverlay();
        QVERIFY(!backend.overlayActive());
#endif
    }

    void sharedJsonRoundTripAndValidation() {
        QTemporaryDir dir;
        TestPicker picker;
        Backend backend(dir.path(), &picker);
        backend.chooseImport();
        QVERIFY(picker.opened);
        backend.chooseExport("vector");
        QCOMPARE(picker.exportName, "Vector-Cross.json");
        const QUrl path = QUrl::fromLocalFile(dir.filePath("shared.json"));
        emit picker.exportSelected(path);
        QFile exported(path.toLocalFile());
        QVERIFY(exported.open(QIODevice::ReadOnly));
        auto document = QJsonDocument::fromJson(exported.readAll()).object();
        exported.close();
        QCOMPARE(document.value("format").toString(), "crosshairs-preset");
        QVERIFY(backend.importPreset(path));
        const QVariantMap entry = backend.presets().last().toMap();
        QVERIFY(entry.value("imported").toBool());
        QCOMPARE(entry.value("profile").toMap(), Preset::defaults());
        document["format"] = "crossharis-preset";
        QVERIFY(write(path.toLocalFile(), QJsonDocument(document).toJson()));
        QVERIFY(backend.importPreset(path));
        QVERIFY(write(path.toLocalFile(), "{\"version\":8}"));
        QVERIFY(!backend.importPreset(path));
        QVERIFY(backend.noticeError());
        QCOMPARE(backend.presets().size(), 8);
        const auto stateFile = QUrl::fromLocalFile(dir.filePath("state.json"));
        QVERIFY(!backend.exportPreset(stateFile, entry));
    }

    void invalidStateIsPreserved() {
        QTemporaryDir dir;
        const QString path = dir.filePath("state.json");
        QVERIFY(write(path, "old contents\n"));
        Backend backend(dir.path());
        QVERIFY(backend.noticeError());
        QVERIFY(!backend.savePreset("New"));
        QCOMPARE(lines(path), 1);
        QCOMPARE(backend.presets().size(), 6);
    }

    void overlayUsesCompositorLayer() {
        QTemporaryDir dir;
        Backend backend(dir.path());
        backend.toggleOverlay();
        if (QGuiApplication::platformName() == "offscreen") {
            QVERIFY(!backend.overlayActive());
            QVERIFY(backend.noticeError());
            return;
        }
        QVERIFY(backend.overlayActive());
        auto layer = [] {
            QProcess hyprctl;
            hyprctl.start("hyprctl", {"-j", "layers"});
            if (!hyprctl.waitForFinished(2000))
                return QJsonObject();
            const auto monitors = QJsonDocument::fromJson(hyprctl.readAllStandardOutput()).object();
            for (const auto &monitor : monitors) {
                for (const auto &surface : monitor.toObject().value("levels").toObject().value("3").toArray())
                    if (surface.toObject().value("namespace").toString() == "crosshairs-overlay"
                        && surface.toObject().value("pid").toInteger() == QCoreApplication::applicationPid())
                        return surface.toObject();
            }
            return QJsonObject();
        };
        auto *screen = QGuiApplication::primaryScreen();
        QTRY_VERIFY(!layer().isEmpty());
        QTRY_COMPARE(layer().value("w").toInt(), 250);
        QTRY_COMPARE(layer().value("x").toInt(), screen->geometry().x() + (screen->geometry().width() - 250) / 2);
        QTRY_COMPARE(layer().value("y").toInt(), screen->geometry().y() + (screen->geometry().height() - 250) / 2);
        backend.setSetting("offsetX", 35);
        QTRY_COMPARE(layer().value("x").toInt(), screen->geometry().x() + (screen->geometry().width() - 250) / 2 + 35);
        backend.setSetting("scale", 75);
        QTRY_COMPARE(layer().value("w").toInt(), 188);
        for (auto *other : QGuiApplication::screens()) {
            if (other == screen)
                continue;
            backend.setSetting("screen", other->name());
            QTRY_COMPARE(layer().value("x").toInt(), other->geometry().x() + (other->geometry().width() - 188) / 2 + 35);
            break;
        }
        backend.toggleOverlay();
        QTRY_VERIFY(layer().isEmpty());
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(dir.path());

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *title = item(window->contentItem(), "pageTitle");
        QVERIFY(title);
        QCOMPARE(title->property("text").toString(), "Home");
        for (int page = 1; page <= 5; ++page) {
            auto *card = item(window->contentItem(), "homeNav" + QString::number(page));
            QVERIFY(card);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              card->mapToScene(card->boundingRect().center()).toPoint());
            QTRY_COMPARE(window->property("page").toInt(), page);
            QTest::keyClick(window, Qt::Key_1, Qt::ControlModifier);
            QTRY_COMPARE(window->property("page").toInt(), 0);
        }
        auto *nav = item(window->contentItem(), "nav1");
        QVERIFY(nav);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          nav->mapToScene(nav->boundingRect().center()).toPoint());
        QCOMPARE(title->property("text").toString(), "Crosshair Editor");
        auto *combo = item(window->contentItem(), "shapeSelect");
        QVERIFY(combo);
        combo->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(backend.layers().first().toMap().value("shape").toInt(), 1);
        auto *hex = item(window->contentItem(), "crosshairColorHex");
        QVERIFY(hex);
        hex->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        for (const char key : QByteArray("22ccff"))
            QTest::keyClick(window, key);
        QCOMPARE(backend.layers().first().toMap().value("color").toString(), "#22ccff");
        combo->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(backend.layers().first().toMap().value("color").toString(), "#ffffff");
        auto *preview = item(window->contentItem(), "editorPreview");
        QVERIFY(preview);
        const auto center = preview->mapToScene(preview->boundingRect().center()).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, center);
        QTest::mouseMove(window, center + QPoint(22, 0), 30);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, center + QPoint(22, 0));
        QVERIFY(backend.layers().first().toMap().value("x").toReal() > 5);
        QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
        QQuickItem *name = nullptr;
        QTRY_VERIFY((name = item(window->contentItem(), "presetName")) && name->hasActiveFocus());
        for (const char key : QByteArray("practice"))
            QTest::keyClick(window, key);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(backend.activeName(), "practice");
        auto *dialog = window->findChild<QObject *>("nameDialog");
        QVERIFY(dialog);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        auto *savedGrid = item(window->contentItem(), "savedDesignGrid");
        auto *builtInGrid = item(window->contentItem(), "builtInDesignGrid");
        QVERIFY(savedGrid);
        QVERIFY(builtInGrid);
        for (int page = 3; page <= 6; ++page) {
            QTest::keyClick(window, Qt::Key_0 + page, Qt::ControlModifier);
            QTRY_COMPARE(window->property("page").toInt(), page - 1);
            if (page == 3)
                QCOMPARE(savedGrid->property("count").toInt(), 1);
            if (page == 5)
                QCOMPARE(builtInGrid->property("count").toInt(), 6);
            if (page == 4) {
                auto *recorder = window->findChild<QObject *>("shortcutRecorder");
                QVERIFY(recorder);
                auto *add = item(window->contentItem(), "addShortcut");
                QVERIFY(add);
                QVERIFY(!item(window->contentItem(), "recordShortcut-ghost"));
                QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                                  add->mapToScene(add->boundingRect().center()).toPoint());
                QTRY_VERIFY(recorder->property("opened").toBool());
                auto *design = item(window->contentItem(), "shortcutDesign");
                QVERIFY(design);
                QCOMPARE(design->property("currentIndex").toInt(), -1);
                QTest::keyClick(window, Qt::Key_Space);
                QTest::keyClick(window, Qt::Key_Down);
                QTest::keyClick(window, Qt::Key_Down);
                QTest::keyClick(window, Qt::Key_Return);
                QTRY_COMPARE(recorder->property("presetId").toString(), "ghost");
                QTest::keyClick(window, Qt::Key_F2);
                QTRY_COMPARE(backend.keybinds().size(), 1);
                QTRY_VERIFY(!recorder->property("visible").toBool());
                QQuickItem *assigned = nullptr;
                QTRY_VERIFY((assigned = item(window->contentItem(), "recordShortcut-ghost")));
                QCOMPARE(assigned->property("text").toString(), "F2");
                QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                                  add->mapToScene(add->boundingRect().center()).toPoint());
                QTRY_VERIFY(recorder->property("opened").toBool());
                QTest::keyClick(window, Qt::Key_Space);
                QTest::keyClick(window, Qt::Key_Down);
                QTest::keyClick(window, Qt::Key_Down);
                QTest::keyClick(window, Qt::Key_Return);
                QTRY_COMPARE(recorder->property("presetId").toString(), "ghost");
                auto *capture = item(window->contentItem(), "shortcutCapture");
                QVERIFY(capture);
                QTest::mouseClick(window, Qt::BackButton, Qt::NoModifier,
                                  capture->mapToScene(capture->boundingRect().center()).toPoint());
                QTRY_COMPARE(backend.keybinds().size(), 2);
                QTRY_VERIFY(!recorder->property("visible").toBool());
            }
        }
        QCOMPARE(title->property("text").toString(), "Settings");
        auto *position = item(window->contentItem(), "overlayPosition");
        auto *offset = item(window->contentItem(), "overlayOffsetX");
        auto *appearance = item(window->contentItem(), "settingsSection1");
        QVERIFY(position && offset && appearance);
        QVERIFY(!offset->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          position->mapToScene(position->boundingRect().center()).toPoint());
        QTRY_VERIFY(offset->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          appearance->mapToScene(appearance->boundingRect().center()).toPoint());
        QTRY_VERIFY(!offset->isVisible());
        QTest::mouseClick(window, Qt::BackButton, Qt::NoModifier, QPoint(240, 130));
        QTRY_COMPARE(backend.activeId(), "ghost");
        backend.applyPreset("arcade");
        QTest::keyClick(window, Qt::Key_F2);
        QTRY_COMPARE(backend.activeId(), "ghost");

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QTest::keyClick(window, Qt::Key_2, Qt::ControlModifier);
        auto *pick = item(window->contentItem(), "crosshairColorPick");
        auto *picker = window->findChild<QObject *>("crosshairColorPicker");
        QVERIFY(pick);
        QVERIFY(picker);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          pick->mapToScene(pick->boundingRect().center()).toPoint());
        QTRY_VERIFY(picker->property("visible").toBool());
        QVERIFY(picker->setProperty("selectedColor", QColor("#00ffaa")));
        QTRY_COMPARE(backend.layers().first().toMap().value("color").toString(), "#00ffaa");
        QVERIFY(QMetaObject::invokeMethod(picker, "reject"));
        QTRY_COMPARE(backend.layers().first().toMap().value("color").toString(), "#ffffff");
        QTRY_VERIFY(!picker->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(CrosshairsTests)
#include "crosshairs_tests.moc"
