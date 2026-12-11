#include "reticle.h"
#include "layerdesign.h"
#include "preset.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPathStroker>
#include <QtMath>
#include <QtQml/qqmlextensionplugin.h>

Q_IMPORT_QML_PLUGIN(CrosshairsPlugin)

Reticle::Reticle(QQuickItem *parent)
    : QQuickPaintedItem(parent), m_profile(Preset::defaults()), m_layers(LayerDesign::layers(m_profile)) {
    setFillColor(Qt::transparent);
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_pulse = (1 - qCos(m_clock.elapsed() * 0.006)) * 3;
        update();
    });
}

void Reticle::setProfile(const QVariantMap &profile) {
    const auto normalized = Preset::normalized(profile);
    if (m_profile == normalized)
        return;
    m_profile = normalized;
    m_layers = LayerDesign::layers(m_profile);
    refreshTimer();
    update();
    emit profileChanged();
}

void Reticle::setZoom(qreal zoom) {
    if (m_zoom == zoom)
        return;
    m_zoom = zoom;
    update();
    emit zoomChanged();
}

void Reticle::setAnimated(bool animated) {
    if (m_animated == animated)
        return;
    m_animated = animated;
    refreshTimer();
    emit animatedChanged();
}

void Reticle::setPan(const QPointF &pan) {
    if (m_pan == pan)
        return;
    m_pan = pan;
    update();
    emit panChanged();
}

void Reticle::setSelectedLayer(int layer) {
    if (m_selectedLayer == layer)
        return;
    m_selectedLayer = layer;
    update();
    emit selectedLayerChanged();
}

QPointF Reticle::layerCenter(int index) const {
    const auto layer = m_layers.value(index).toMap();
    return QPointF(width() / 2, height() / 2) + m_pan
        + QPointF(layer.value("x").toReal(), layer.value("y").toReal()) * m_zoom;
}

int Reticle::hitLayer(const QPointF &point) const {
    if (m_zoom <= 0)
        return -1;
    const QPointF local = (point - m_pan - QPointF(width() / 2, height() / 2)) / m_zoom;
    for (qsizetype index = m_layers.size() - 1; index >= 0; --index) {
        const auto layer = m_layers.at(index).toMap();
        const auto shape = LayerDesign::shape(layer, m_pulse);
        const QPointF inLayer = LayerDesign::placement(layer).inverted().map(local);
        QPainterPathStroker hitMargin;
        hitMargin.setWidth(8 / m_zoom + (layer.value("outline").toBool() ? 2 * layer.value("outlineWidth").toReal() : 0));
        if (shape.contains(inLayer) || hitMargin.createStroke(shape).contains(inLayer))
            return index;
    }
    return -1;
}

void Reticle::refreshTimer() {
    if (m_animated && !m_layers.isEmpty() && m_profile.value("dynamic").toBool()) {
        if (!m_timer.isActive()) {
            m_clock.start();
            m_timer.start();
        }
    } else {
        m_timer.stop();
        m_pulse = 0;
        update();
    }
}

void Reticle::paint(QPainter *painter) {
    painter->setRenderHint(QPainter::Antialiasing);
    painter->translate(QPointF(width() / 2, height() / 2) + m_pan);
    painter->scale(m_zoom, m_zoom);
    for (const auto &entry : m_layers) {
        const auto layer = entry.toMap();
        const auto path = LayerDesign::shape(layer, m_pulse);
        painter->save();
        painter->setWorldTransform(LayerDesign::placement(layer), true);
        painter->setOpacity(layer.value("opacity").toReal() / 100);
        if (layer.value("outline").toBool()) {
            QPainterPathStroker stroke;
            stroke.setWidth(2 * layer.value("outlineWidth").toReal());
            stroke.setJoinStyle(Qt::RoundJoin);
            stroke.setCapStyle(Qt::RoundCap);
            const auto boundary = path.simplified();
            const auto outline = stroke.createStroke(boundary).subtracted(boundary);
            painter->fillPath(outline, QColor(layer.value("outlineColor").toString()));
        }
        const QColor color(layer.value("color").toString());
        if (layer.value("gradient").toBool()) {
            const QRectF bounds = path.boundingRect();
            const qreal angle = qDegreesToRadians(layer.value("gradientAngle").toReal());
            const QPointF direction(qCos(angle), qSin(angle));
            const qreal distance = qMax(0.5, (qAbs(direction.x()) * bounds.width()
                                             + qAbs(direction.y()) * bounds.height()) / 2);
            QLinearGradient gradient(bounds.center() - distance * direction, bounds.center() + distance * direction);
            gradient.setColorAt(0, color);
            gradient.setColorAt(1, QColor(layer.value("color2").toString()));
            painter->fillPath(path, gradient);
        } else {
            painter->fillPath(path, color);
        }
        painter->restore();
    }
    if (m_selectedLayer >= 0 && m_selectedLayer < m_layers.size()) {
        const auto layer = m_layers.at(m_selectedLayer).toMap();
        const qreal pad = (layer.value("outline").toBool() ? layer.value("outlineWidth").toReal() : 0) + 3 / m_zoom;
        const QRectF bounds = LayerDesign::shape(layer, m_pulse).boundingRect().adjusted(-pad, -pad, pad, pad);
        painter->setWorldTransform(LayerDesign::placement(layer), true);
        QPen pen(QColor("#4077d0"));
        pen.setStyle(Qt::DashLine);
        pen.setCosmetic(true);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(bounds);
    }
}
