#pragma once

#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QVariantMap>
#include <memory>

class QScreen;
class QQuickWindow;
class Reticle;

class Overlay : public QObject {
    Q_OBJECT
public:
    explicit Overlay(QObject *parent = nullptr);
    ~Overlay() override;
    bool active() const;
    QStringList screens() const;
    void enable(const QVariantMap &profile, const QVariantMap &settings);
    void disable();
    void refresh(const QVariantMap &profile, const QVariantMap &settings);

signals:
    void changed();
    void screensChanged();
    void failed(const QString &message);

private:
    QScreen *target() const;
    void reposition();
    void screensUpdated();
    std::unique_ptr<QQuickWindow> m_window;
    QPointer<QScreen> m_screen;
    Reticle *m_reticle = nullptr;
    QMetaObject::Connection m_geometryConnection;
    QVariantMap m_profile;
    QVariantMap m_settings;
    qreal m_extent = 125;
    bool m_wayland = false;
};
