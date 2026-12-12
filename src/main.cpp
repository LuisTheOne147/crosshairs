// Crosshairs — Wayland crosshair editor and overlay.

#include <QCommandLineParser>
#include <QCryptographicHash>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "preset.h"
#include "theme.h"
#include "translator.h"

namespace {
bool sendCommand(const QString &endpoint, const QByteArray &command) {
    QLocalSocket socket;
    socket.connectToServer(endpoint);
    if (!socket.waitForConnected(700))
        return false;
    return socket.write(command + '\n') == command.size() + 1
        && (socket.bytesToWrite() == 0 || socket.waitForBytesWritten(700));
}
}

int main(int argc, char *argv[]) {
    if (argc > 1 && (QByteArray(argv[1]) == "check" || QByteArray(argv[1]) == "--help"
                     || QByteArray(argv[1]) == "--version" || QByteArray(argv[1]) == "-h"
                     || QByteArray(argv[1]) == "-v" || QByteArray(argv[1]) == "quit"
                     || QByteArray(argv[1]) == "activate"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    app.setApplicationName("crosshairs");
    app.setApplicationVersion(CROSSHAIRS_VERSION);

    // Matches the window to crosshairs.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("crosshairs");
    app.setWindowIcon(QIcon::fromTheme("crosshairs", QIcon(":/crosshairs.svg")));
    QCommandLineParser parser;
    parser.setApplicationDescription("Crosshairs editor. Open with no arguments, or validate a preset with check.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"json", "Write the validated preset as JSON."});
    parser.addPositionalArgument("check", "Validate a Crosshairs preset.", "check <file>");
    parser.addPositionalArgument("quit", "Quit the existing Crosshairs session.");
    parser.addPositionalArgument("activate", "Apply an enabled desktop binding to the existing session.", "activate <binding-id>");
    parser.process(app);
    auto arguments = parser.positionalArguments();
    if (arguments.value(0) == "check" && arguments.size() == 2) {
        QString error;
        const auto entry = Preset::read(QUrl::fromLocalFile(arguments[1]), &error);
        if (entry.isEmpty()) {
            QTextStream(stderr) << error << Qt::endl;
            return 1;
        }
        if (parser.isSet("json"))
            QTextStream(stdout) << QJsonDocument(Preset::document(entry.value("name").toString(),
                                    entry.value("profile").toMap())).toJson(QJsonDocument::Compact) << Qt::endl;
        return 0;
    }
    const bool quit = arguments == QStringList{"quit"};
    const bool activate = arguments.value(0) == "activate" && arguments.size() == 2 && arguments[1].size() <= 48;
    if ((!arguments.isEmpty() && arguments != QStringList{"open"} && !quit && !activate) || parser.isSet("json"))
        parser.showHelp(1);

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    const bool look = qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT");
    std::unique_ptr<QTemporaryDir> lookData;
    if (look) {
        lookData = std::make_unique<QTemporaryDir>();
        if (!lookData->isValid())
            return 1;
    }
    std::unique_ptr<QLockFile> lock;
    QLocalServer commands;
    if (!look) {
        const QString dataDir = Backend::defaultDataDirectory();
        const QString endpoint = "crosshairs-" + QString::fromLatin1(
            QCryptographicHash::hash(dataDir.toUtf8(), QCryptographicHash::Sha256).toHex().left(24));
        if (quit || activate) {
            if (sendCommand(endpoint, quit ? QByteArray("quit") : "activate " + arguments[1].toUtf8()))
                return 0;
            QTextStream(stderr) << "No running Crosshairs session could be reached." << Qt::endl;
            return 1;
        }
        if (!QDir().mkpath(dataDir)) {
            QTextStream(stderr) << "Cannot create " << dataDir << Qt::endl;
            return 1;
        }
        lock = std::make_unique<QLockFile>(dataDir + "/session.lock");
        lock->setStaleLockTime(0);
        if (!lock->tryLock()) {
            if (sendCommand(endpoint, "open"))
                return 0;
            QTextStream(stderr) << "Crosshairs is already running or cannot lock its data directory." << Qt::endl;
            return 1;
        }
        commands.setSocketOptions(QLocalServer::UserAccessOption);
        QLocalServer::removeServer(endpoint);
        if (!commands.listen(endpoint)) {
            QTextStream(stderr) << "Cannot open the Crosshairs session socket: " << commands.errorString() << Qt::endl;
            return 1;
        }
    }
    Backend backend(look ? lookData->path() : QString());
    if (!look && backend.hyprland() && app.platformName().startsWith("wayland")) {
        backend.setHyprlandSocket(commands.fullServerName());
        QObject::connect(&theme, &Theme::hyprlandConfigReloaded, &backend, &Backend::registerDesktopShortcuts);
    }
    if (look && qEnvironmentVariableIsSet("CROSSHAIRS_LOOK_THEME"))
        backend.setSetting("theme", qEnvironmentVariable("CROSSHAIRS_LOOK_THEME"));
    const auto refreshLanguage = [&] { translator.setLanguageOverride(backend.settings().value("language").toString()); };
    refreshLanguage();
    QObject::connect(&backend, &Backend::settingsChanged, &translator, refreshLanguage);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *mainWindow = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QObject::connect(&commands, &QLocalServer::newConnection, &app, [&] {
        while (auto *socket = commands.nextPendingConnection()) {
            socket->setReadBufferSize(80);
            QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            const auto receive = [&, socket] {
                if (!socket->canReadLine()) {
                    if (socket->bytesAvailable() >= 80)
                        socket->disconnectFromServer();
                    return;
                }
                const auto message = socket->readLine().trimmed();
                if (message == "open" && mainWindow) {
                    mainWindow->show();
                    mainWindow->raise();
                    mainWindow->requestActivate();
                } else if (message == "quit" && mainWindow) {
                    QMetaObject::invokeMethod(mainWindow, "requestQuit");
                } else if (message.startsWith("activate ")
                           && !(mainWindow && mainWindow->isActive() && mainWindow->isVisible()
                                && !mainWindow->property("localInputEnabled").toBool())) {
                    backend.activateDesktopBinding(QString::fromUtf8(message.mid(9)));
                }
                socket->disconnectFromServer();
            };
            QObject::connect(socket, &QLocalSocket::readyRead, socket, receive);
            receive();
        }
    });
    if (!look && backend.settings().value("autoUpdates").toBool())
        QTimer::singleShot(0, &backend, &Backend::checkUpdates);
    if (!look && backend.settings().value("startOverlay").toBool()
        && (app.platformName() == "xcb" || app.platformName().startsWith("wayland"))) {
        QTimer::singleShot(0, &backend, [&backend] {
            if (!backend.overlayActive())
                backend.toggleOverlay();
        });
    }

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (shortcut->inherits("QQuickShortcut")
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
