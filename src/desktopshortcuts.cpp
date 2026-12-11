#include "desktopshortcuts.h"
#include "x11shortcuts.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QGuiApplication>
#include <QKeySequence>
#include <QUuid>

namespace {
const QString service = "org.freedesktop.portal.Desktop";
const QString portalPath = "/org/freedesktop/portal/desktop";
const QString globalInterface = "org.freedesktop.portal.GlobalShortcuts";
const QString requestInterface = "org.freedesktop.portal.Request";
const QString sessionInterface = "org.freedesktop.portal.Session";
using Shortcuts = QList<QPair<QString, QVariantMap>>;

QString preferredTrigger(const QString &sequence) {
    const auto combination = QKeySequence::fromString(sequence, QKeySequence::PortableText)[0];
    const auto modifiers = combination.keyboardModifiers();
    QStringList parts;
    if (modifiers.testFlag(Qt::ControlModifier)) parts << "CTRL";
    if (modifiers.testFlag(Qt::AltModifier)) parts << "ALT";
    if (modifiers.testFlag(Qt::ShiftModifier)) parts << "SHIFT";
    if (modifiers.testFlag(Qt::MetaModifier)) parts << "LOGO";
    const int key = combination.key();
    if (key >= Qt::Key_F1 && key <= Qt::Key_F35)
        parts << QString("F%1").arg(key - Qt::Key_F1 + 1);
    else
        parts << QChar(key).toLower();
    return parts.join('+');
}
}

DesktopShortcuts::DesktopShortcuts() {
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        fail(tr("The desktop did not respond to the shortcut request."));
    });
}

DesktopShortcuts::~DesktopShortcuts() { close(); }

QString DesktopShortcuts::status() const {
    return m_status.isEmpty() ? tr("Shortcuts work in Crosshairs unless desktop-wide registration is active.") : m_status;
}

void DesktopShortcuts::bind(const QVariantList &bindings) {
    close();
    m_bindings = bindings;
    m_registered.clear();
    m_status.clear();
    if (bindings.isEmpty()) {
        emit changed();
        return;
    }

#ifdef CROSSHAIRS_X11
    if (QGuiApplication::platformName() == "xcb" && qEnvironmentVariable("XDG_SESSION_TYPE") != "wayland") {
        m_x11 = std::make_unique<X11Shortcuts>();
        connect(m_x11.get(), &X11Shortcuts::activated, this, &DesktopShortcuts::activated);
        m_registered = m_x11->bind(bindings);
        m_status = m_registered.size() == bindings.size()
            ? tr("Desktop shortcuts are active on X11.")
            : tr("Some X11 shortcuts are unavailable or already in use.");
        emit changed();
        return;
    }
#endif

    if (!m_portalConnected) {
        qDBusRegisterMetaType<Shortcuts::value_type>();
        qDBusRegisterMetaType<Shortcuts>();
        auto bus = QDBusConnection::sessionBus();
        const bool activated = bus.connect(service, portalPath, globalInterface, "Activated", this,
                                           SLOT(onActivation(QDBusObjectPath,QString,qulonglong,QVariantMap)));
        const bool updated = bus.connect(service, portalPath, globalInterface, "ShortcutsChanged", this,
                                         SLOT(onShortcutsChanged(QDBusObjectPath,QList<QPair<QString,QVariantMap>>)));
        const bool closed = bus.connect(service, QString(), sessionInterface, "Closed", this,
                                        SLOT(onSessionClosed(QDBusMessage)));
        if (!(activated && updated && closed)) {
            fail(tr("The desktop shortcut portal is unavailable."));
            return;
        }
        m_portalConnected = true;
    }
    m_status = tr("Waiting for desktop shortcut approval…");
    emit changed();
    request("CreateSession", {}, {{"session_handle_token", "crosshairs_" + QUuid::createUuid().toString(QUuid::Id128)}});
}

void DesktopShortcuts::request(const QString &method, const QVariantList &arguments, QVariantMap options) {
    auto bus = QDBusConnection::sessionBus();
    const QString token = "crosshairs_" + QUuid::createUuid().toString(QUuid::Id128);
    const QString sender = bus.baseService().mid(1).replace('.', '_');
    m_request = QString("%1/request/%2/%3").arg(portalPath, sender, token);
    if (!bus.connect(service, m_request, requestInterface, "Response", this, SLOT(onResponse(uint,QVariantMap)))) {
        fail(tr("The desktop shortcut portal is unavailable."));
        return;
    }
    options["handle_token"] = token;
    auto call = QDBusMessage::createMethodCall(service, portalPath, globalInterface, method);
    call.setArguments(arguments + QVariantList{options});
    const auto generation = ++m_generation;
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call, 6000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, generation] {
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (generation != m_generation)
            return;
        if (reply.isError())
            fail(tr("The desktop could not register shortcuts: %1").arg(reply.error().message()));
        else if (reply.value().path() != m_request)
            fail(tr("The desktop returned an unexpected shortcut request."));
    });
    m_timeout.start(120000);
}

void DesktopShortcuts::onResponse(uint code, const QVariantMap &results) {
    clearRequest();
    if (code != 0) {
        fail(tr("Desktop shortcut registration was declined or is not supported."));
        return;
    }
    if (m_session.isEmpty()) {
        const auto session = results.value("session_handle");
        m_session = session.canConvert<QDBusObjectPath>() ? session.value<QDBusObjectPath>().path() : session.toString();
        if (!m_session.startsWith(portalPath + "/session/")) {
            fail(tr("The desktop returned an invalid shortcut session."));
            return;
        }
        Shortcuts shortcuts;
        for (const auto &entry : m_bindings) {
            const auto binding = entry.toMap();
            shortcuts.append({binding.value("id").toString(),
                              {{"description", binding.value("description")},
                               {"preferred_trigger", preferredTrigger(binding.value("sequence").toString())}}});
        }
        request("BindShortcuts", {QVariant::fromValue(QDBusObjectPath(m_session)), QVariant::fromValue(shortcuts), QString()});
        return;
    }
    const auto response = results.value("shortcuts");
    setRegistered(qdbus_cast<Shortcuts>(response));
}

void DesktopShortcuts::setRegistered(const Shortcuts &shortcuts) {
    m_registered.clear();
    for (const auto &shortcut : shortcuts)
        m_registered.insert(shortcut.first, shortcut.second.value("trigger_description").toString());
    m_status = m_registered.isEmpty() ? tr("The desktop did not activate any shortcuts.")
                                      : tr("Desktop shortcuts are managed by your desktop.");
    emit changed();
}

void DesktopShortcuts::onActivation(const QDBusObjectPath &session, const QString &id, qulonglong, const QVariantMap &) {
    if (session.path() == m_session && m_registered.contains(id))
        emit activated(id);
}

void DesktopShortcuts::onShortcutsChanged(const QDBusObjectPath &session, const Shortcuts &bindings) {
    if (session.path() == m_session)
        setRegistered(bindings);
}

void DesktopShortcuts::onSessionClosed(const QDBusMessage &message) {
    if (message.path() == m_session) {
        m_session.clear();
        fail(tr("The desktop closed the shortcut session."));
    }
}

void DesktopShortcuts::clearRequest() {
    ++m_generation;
    m_timeout.stop();
    if (m_request.isEmpty())
        return;
    QDBusConnection::sessionBus().disconnect(service, m_request, requestInterface, "Response",
                                             this, SLOT(onResponse(uint,QVariantMap)));
    m_request.clear();
}

void DesktopShortcuts::close() {
    m_x11.reset();
    if (!m_request.isEmpty())
        QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(service, m_request, requestInterface, "Close"));
    clearRequest();
    if (!m_session.isEmpty()) {
        QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(service, m_session, sessionInterface, "Close"));
        m_session.clear();
    }
}

void DesktopShortcuts::fail(const QString &message) {
    close();
    m_registered.clear();
    m_status = message;
    emit changed();
}
