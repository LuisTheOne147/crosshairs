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
    Q_PROPERTY(QPointF pan READ pan WRITE setPan NOTIFY panChanged)
    Q_PROPERTY(int selectedLayer READ selectedLayer WRITE setSelectedLayer NOTIFY selectedLayerChanged)

public:
    explicit Reticle(QQuickItem *parent = nullptr);
    QVariantMap profile() const { return m_profile; }
    qreal zoom() const { return m_zoom; }
    bool animated() const { return m_animated; }
    QPointF pan() const { return m_pan; }
    int selectedLayer() const { return m_selectedLayer; }
    void setProfile(const QVariantMap &profile);
    void setZoom(qreal zoom);
    void setAnimated(bool animated);
    void setPan(const QPointF &pan);
    void setSelectedLayer(int layer);
    Q_INVOKABLE int hitLayer(const QPointF &point) const;
    Q_INVOKABLE QPointF layerCenter(int layer) const;
    void paint(QPainter *painter) override;

signals:
    void profileChanged();
    void zoomChanged();
    void animatedChanged();
    void panChanged();
    void selectedLayerChanged();

private:
    void refreshTimer();
    QVariantMap m_profile;
    QVariantList m_layers;
    QTimer m_timer;
    QElapsedTimer m_clock;
    qreal m_zoom = 1;
    qreal m_pulse = 0;
    bool m_animated = false;
    QPointF m_pan;
    int m_selectedLayer = -1;
};
