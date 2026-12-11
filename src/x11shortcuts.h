#pragma once

#include <QObject>
#include <QVariantMap>
#include <memory>

class X11Shortcuts : public QObject {
    Q_OBJECT
public:
    X11Shortcuts();
    ~X11Shortcuts() override;
    QVariantMap bind(const QVariantList &bindings);
    static bool compositingActive();

signals:
    void activated(const QString &id);

private:
    struct Connection;
    std::unique_ptr<Connection> m_x11;
};
