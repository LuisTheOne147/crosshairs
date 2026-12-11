#pragma once

#include <QPainterPath>
#include <QPolygonF>
#include <QTransform>
#include <QVariantMap>

namespace LayerDesign {
constexpr qsizetype maxLayers = 64;
constexpr int shapeCount = 14;
QVariantMap make(int shape);
QVariantMap normalize(const QVariantMap &layer);
QVariantList layers(const QVariantMap &profile);
bool valid(const QVariantList &layers);
QPolygonF vertices(const QString &text);
QPainterPath shape(const QVariantMap &layer, qreal pulse = 0);
QTransform placement(const QVariantMap &layer);
qreal extent(const QVariantMap &profile);
}
