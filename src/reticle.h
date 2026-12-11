#pragma once

#include <QElapsedTimer>
#include <QtQmlIntegration/qqmlintegration.h>
#include <QQuickPaintedItem>
#include <QTimer>
#include <QVariantMap>

class Reticle : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariantMap profile READ profile WRITE setProfile NOTIFY profileChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    Q_PROPERTY(bool animated READ animated WRITE setAnimated NOTIFY animatedChanged)

public:
    explicit Reticle(QQuickItem *parent = nullptr);
    QVariantMap profile() const { return m_profile; }
    qreal zoom() const { return m_zoom; }
    bool animated() const { return m_animated; }
    void setProfile(const QVariantMap &profile);
    void setZoom(qreal zoom);
    void setAnimated(bool animated);
    void paint(QPainter *painter) override;

signals:
    void profileChanged();
    void zoomChanged();
    void animatedChanged();

private:
    void refreshTimer();
    QVariantMap m_profile;
    QTimer m_timer;
    QElapsedTimer m_clock;
    qreal m_zoom = 1;
    qreal m_pulse = 0;
    bool m_animated = false;
};
