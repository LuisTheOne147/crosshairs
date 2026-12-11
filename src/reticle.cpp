#include "reticle.h"
#include "preset.h"

#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QtQml/qqmlextensionplugin.h>
#include <cmath>

Q_IMPORT_QML_PLUGIN(CrosshairsPlugin)

Reticle::Reticle(QQuickItem *parent) : QQuickPaintedItem(parent), m_profile(Preset::defaults()) {
    setFillColor(Qt::transparent);
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_pulse = (1 - std::cos(m_clock.elapsed() * 0.006)) * 3;
        update();
    });
}

void Reticle::setProfile(const QVariantMap &profile) {
    const auto normalized = Preset::normalized(profile);
    if (m_profile == normalized)
        return;
    m_profile = normalized;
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

void Reticle::refreshTimer() {
    if (m_animated && m_profile.value("dynamic").toBool()) {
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
    const qreal size = m_profile.value("size").toReal();
    const qreal thickness = m_profile.value("thickness").toReal();
    const qreal half = thickness / 2;
    const qreal gap = m_profile.value("gap").toReal() + m_pulse;
    const int shape = m_profile.value("shape").toInt();
    QPainterPath shapePath;
    shapePath.setFillRule(Qt::WindingFill);
    QPainterPathStroker stroke;
    stroke.setWidth(thickness);
    stroke.setJoinStyle(Qt::RoundJoin);
    stroke.setCapStyle(Qt::FlatCap);

    switch (shape) {
    case 0:
    case 1:
        shapePath.addRect(gap, -half, size, thickness);
        shapePath.addRect(-gap - size, -half, size, thickness);
        shapePath.addRect(-half, gap, thickness, size);
        if (shape == 0)
            shapePath.addRect(-half, -gap - size, thickness, size);
        break;
    case 2:
        shapePath.addEllipse(QPointF(), size + gap, size + gap);
        shapePath = stroke.createStroke(shapePath);
        break;
    case 3: {
        const qreal radius = (size + m_pulse) / 2;
        shapePath.addEllipse(QPointF(), radius, radius);
        break;
    }
    case 4: {
        const qreal point = -gap;
        shapePath.moveTo(-size, point + size * 0.65);
        shapePath.lineTo(0, point);
        shapePath.lineTo(size, point + size * 0.65);
        shapePath = stroke.createStroke(shapePath);
        break;
    }
    case 5: {
        const qreal radius = size + gap;
        shapePath.addRect(-radius, -radius, 2 * radius, 2 * radius);
        shapePath = stroke.createStroke(shapePath);
        break;
    }
    }
    if (shape != 3 && m_profile.value("centerDot").toBool()) {
        QPainterPath dot;
        dot.addEllipse(QPointF(), qMax(1.0, half), qMax(1.0, half));
        shapePath = shapePath.united(dot);
    }

    painter->setRenderHint(QPainter::Antialiasing);
    painter->translate(width() / 2, height() / 2);
    painter->scale(m_zoom, m_zoom);
    painter->rotate(m_profile.value("rotation").toReal());
    painter->setOpacity(m_profile.value("opacity").toReal() / 100);
    if (m_profile.value("outline").toBool()) {
        stroke.setWidth(2 * m_profile.value("outlineWidth").toReal());
        stroke.setCapStyle(Qt::RoundCap);
        const auto boundary = shapePath.simplified();
        const auto outline = stroke.createStroke(boundary).subtracted(boundary);
        painter->fillPath(outline, QColor(m_profile.value("outlineColor").toString()));
    }
    painter->fillPath(shapePath, QColor(m_profile.value("color").toString()));
}
