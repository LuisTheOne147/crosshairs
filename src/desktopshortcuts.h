#pragma once

#include <QDBusObjectPath>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantMap>
#include <memory>

class QDBusMessage;
class X11Shortcuts;

class DesktopShortcuts : public QObject {
    Q_OBJECT
public:
    DesktopShortcuts();
    ~DesktopShortcuts() override;
    QString status() const;
    QVariantMap registered() const { return m_registered; }
    void setHyprlandSocket(const QString &path) { m_hyprlandSocket = path; }
    void bind(const QVariantList &bindings);

signals:
    void activated(const QString &id);
    void changed();

private slots:
    void onResponse(uint code, const QVariantMap &results);
    void onActivation(const QDBusObjectPath &session, const QString &id, qulonglong timestamp, const QVariantMap &options);
    void onShortcutsChanged(const QDBusObjectPath &session, const QList<QPair<QString, QVariantMap>> &bindings);
    void onSessionClosed(const QDBusMessage &message);

private:
    void request(const QString &method, const QVariantList &arguments, QVariantMap options = {});
    void close();
    void clearRequest();
    void setRegistered(const QList<QPair<QString, QVariantMap>> &bindings);
    void fail(const QString &message);

    QString m_status;
    QVariantList m_bindings;
    QVariantMap m_registered;
    QSet<QString> m_sessionBindings;
    QString m_hyprlandSocket;
    bool m_hyprlandHasBindings = false;
    QString m_request;
    QString m_session;
    quint64 m_generation = 0;
    bool m_portalConnected = false;
    QTimer m_timeout;
    std::unique_ptr<X11Shortcuts> m_x11;
};
