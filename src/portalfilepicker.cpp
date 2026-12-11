// Adapted from omacom/omacut (MIT); see README.md for attribution.
#include "portalfilepicker.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QUuid>

namespace {
const QString service = "org.freedesktop.portal.Desktop";
const QString requestInterface = "org.freedesktop.portal.Request";
}

PortalFilePicker::PortalFilePicker(QObject *parent) : FilePicker(parent) {}
PortalFilePicker::~PortalFilePicker() { closePendingRequest(); }

void PortalFilePicker::openPreset() {
    requestFile("OpenFile", tr("Import crosshair preset"), {{"multiple", false}}, Action::Open);
}

void PortalFilePicker::exportPreset(const QString &suggestedName) {
    requestFile("SaveFile", tr("Export crosshair preset"), {{"current_name", suggestedName}}, Action::Export);
}

bool PortalFilePicker::connectToRequestPath(const QString &path) {
    m_pendingPath = path;
    return QDBusConnection::sessionBus().connect(service, path, requestInterface, "Response",
                                                this, SLOT(handleResponse(uint,QVariantMap)));
}

void PortalFilePicker::closePendingRequest() {
    if (!m_pendingPath.isEmpty())
        QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(service, m_pendingPath,
                                                                         requestInterface, "Close"));
}

void PortalFilePicker::requestFile(const QString &method, const QString &title, QVariantMap options, Action action) {
    closePendingRequest();
    clearPending();
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        emit failed(tr("The desktop file chooser is unavailable."));
        return;
    }

    // Subscribe before the call so an immediate response is never lost.
    const QString token = "crosshairs_" + QUuid::createUuid().toString(QUuid::Id128);
    options.insert("handle_token", token);
    options.insert("modal", true);
    QString sender = bus.baseService().mid(1).replace('.', '_');
    const QString predicted = QString("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);
    m_pendingAction = action;
    if (!connectToRequestPath(predicted)) {
        clearPending();
        emit failed(tr("Could not listen for the file chooser response."));
        return;
    }

    auto message = QDBusMessage::createMethodCall(service, "/org/freedesktop/portal/desktop",
                                                  "org.freedesktop.portal.FileChooser", method);
    message << QString() << title << options;
    const int generation = ++m_pendingGeneration;
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(message, 6000), this);
    m_pendingWatcher = watcher;
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, generation] {
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (m_pendingWatcher == watcher)
            m_pendingWatcher = nullptr;
        if (generation != m_pendingGeneration || m_pendingAction == Action::None)
            return;
        if (reply.isError()) {
            clearPending();
            emit failed(tr("The file chooser failed: %1").arg(reply.error().message()));
            return;
        }
        const QString path = reply.value().path();
        if (path == m_pendingPath)
            return;
        QDBusConnection::sessionBus().disconnect(service, m_pendingPath, requestInterface, "Response",
                                                 this, SLOT(handleResponse(uint,QVariantMap)));
        if (!connectToRequestPath(path)) {
            clearPending();
            emit failed(tr("Could not listen for the file chooser response."));
        }
    });
}

void PortalFilePicker::handleResponse(uint response, const QVariantMap &results) {
    const Action action = m_pendingAction;
    clearPending();
    if (response == 1)
        return;
    const QStringList uris = results.value("uris").toStringList();
    if (response != 0 || uris.isEmpty()) {
        emit failed(tr("The file chooser did not return a file."));
        return;
    }
    const QUrl url(uris.first());
    if (action == Action::Open)
        emit openSelected(url);
    else if (action == Action::Export)
        emit exportSelected(url);
}

void PortalFilePicker::clearPending() {
    if (m_pendingWatcher) {
        m_pendingWatcher->deleteLater();
        m_pendingWatcher = nullptr;
    }
    if (!m_pendingPath.isEmpty()) {
        QDBusConnection::sessionBus().disconnect(service, m_pendingPath, requestInterface, "Response",
                                                 this, SLOT(handleResponse(uint,QVariantMap)));
        m_pendingPath.clear();
    }
    m_pendingAction = Action::None;
}
