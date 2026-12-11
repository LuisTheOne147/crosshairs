// Crossharis — Wayland crosshair editor and overlay.

#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QJsonDocument>
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "preset.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    if (argc > 1 && (QByteArray(argv[1]) == "check" || QByteArray(argv[1]) == "--help"
                     || QByteArray(argv[1]) == "--version" || QByteArray(argv[1]) == "-h"
                     || QByteArray(argv[1]) == "-v"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    app.setApplicationName("crossharis");
    app.setApplicationVersion("0.1.0");

    // Matches the window to crossharis.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("crossharis");
    app.setWindowIcon(QIcon::fromTheme("crossharis", QIcon(":/crossharis.svg")));
    QCommandLineParser parser;
    parser.setApplicationDescription("Crossharis crosshair editor. Open with no arguments, or validate a preset with check.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"json", "Write the validated preset as JSON."});
    parser.addPositionalArgument("check", "Validate a Crossharis preset.", "check <file>");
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
    if ((!arguments.isEmpty() && arguments != QStringList{"open"}) || parser.isSet("json"))
        parser.showHelp(1);

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    const bool look = qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT");
    std::unique_ptr<QTemporaryDir> lookData;
    if (look)
        lookData = std::make_unique<QTemporaryDir>();
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    std::unique_ptr<QLockFile> lock;
    if (!look) {
        if (!QDir().mkpath(dataDir)) {
            QTextStream(stderr) << "Cannot create " << dataDir << Qt::endl;
            return 1;
        }
        lock = std::make_unique<QLockFile>(dataDir + "/session.lock");
        lock->setStaleLockTime(0);
        if (!lock->tryLock()) {
            QTextStream(stderr) << "Crossharis is already running or cannot lock its data directory." << Qt::endl;
            return 1;
        }
    }
    Backend backend(look ? lookData->path() : QString());
    if (look && qEnvironmentVariableIsSet("CROSSHARIS_LOOK_THEME"))
        backend.setSetting("theme", qEnvironmentVariable("CROSSHARIS_LOOK_THEME"));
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
    if (!look && backend.settings().value("autoUpdates").toBool())
        QTimer::singleShot(0, &backend, &Backend::checkUpdates);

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
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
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
