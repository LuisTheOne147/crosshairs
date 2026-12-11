#include "layerdesign.h"

#include <QJsonValue>
#include <QRegularExpression>
#include <QtMath>
#include <cmath>

namespace {
struct Number { const char *key; qreal initial; qreal low; qreal high; };
constexpr Number numbers[] = {
    {"shape", 0, 0, LayerDesign::shapeCount - 1}, {"width", 44, 1, 180}, {"height", 44, 1, 180},
    {"length", 15, 1, 90}, {"thickness", 2, 1, 24}, {"gap", 7, 0, 60},
    {"x", 0, -180, 180}, {"y", 0, -180, 180}, {"rotation", 0, 0, 359.999},
    {"opacity", 100, 0, 100}, {"outlineWidth", 1, 1, 12}, {"gradientAngle", 0, 0, 359.999}
};
const QVariantMap colors = {{"color", "#171717"}, {"color2", "#6c9eff"}, {"outlineColor", "#ffffff"}};
const QVariantMap switches = {{"outline", true}, {"gradient", false}, {"centerDot", false}};
const QString defaultPoints = "-1,0 -0.5,-1 0.7,-0.65 1,0.2 0.15,1";
const QRegularExpression hexColor("^#[0-9a-fA-F]{6}$");
const QRegularExpression groupId("^[a-f0-9]{32}$");

QPolygonF regularPolygon(int sides, qreal width, qreal height, qreal inner = 1) {
    QPolygonF polygon;
    for (int i = 0; i < sides; ++i) {
        const qreal angle = -M_PI_2 + i * (2 * M_PI / sides);
        const qreal radius = i % 2 == 0 ? 1 : inner;
        polygon << QPointF(qCos(angle) * width * radius, qSin(angle) * height * radius);
    }
    return polygon;
}
}

QPolygonF LayerDesign::vertices(const QString &text) {
    if (text.size() > 900)
        return {};
    QPolygonF vertices;
    for (const QString &pair : text.simplified().split(' ', Qt::SkipEmptyParts)) {
        const auto parts = pair.split(',');
        if (parts.size() != 2 || vertices.size() == 32)
            return {};
        bool xOk = false, yOk = false;
        const qreal x = parts[0].toDouble(&xOk), y = parts[1].toDouble(&yOk);
        if (!xOk || !yOk || !(qAbs(x) <= 1) || !(qAbs(y) <= 1))
            return {};
        vertices << QPointF(x, y);
    }
    return vertices.size() >= 3 ? vertices : QPolygonF();
}

QVariantMap LayerDesign::normalize(const QVariantMap &layer) {
    QVariantMap result = colors;
    for (const auto &number : numbers) {
        bool ok = false;
        const qreal value = layer.value(number.key).toDouble(&ok);
        result.insert(number.key, ok && std::isfinite(value) ? qBound(number.low, value, number.high) : number.initial);
    }
    result["shape"] = result.value("shape").toInt();
    for (auto it = colors.cbegin(); it != colors.cend(); ++it) {
        const QString value = layer.value(it.key()).toString();
        if (hexColor.match(value).hasMatch())
            result[it.key()] = value.toLower();
    }
    for (auto it = switches.cbegin(); it != switches.cend(); ++it) {
        const QVariant value = layer.value(it.key());
        result.insert(it.key(), value.metaType().id() == QMetaType::Bool ? value : it.value());
    }
    const QString points = layer.value("points").toString();
    result["points"] = vertices(points).isEmpty() ? defaultPoints : points.simplified();
    const QString group = layer.value("group").toString();
    result["group"] = groupId.match(group).hasMatch() ? group : QString();
    return result;
}

QVariantMap LayerDesign::make(int shape) {
    QVariantMap value{{"shape", shape}};
    if (shape == 3) {
        value["width"] = 6;
        value["height"] = 6;
    } else if (shape == 6) {
        value["length"] = 27;
    } else if (shape == 7) {
        value["height"] = 24;
    }
    return normalize(value);
}

QVariantList LayerDesign::layers(const QVariantMap &profile) {
    if (profile.contains("layers"))
        return profile.value("layers").toList();
    const int shape = profile.value("shape").toInt();
    const int size = profile.value("size").toInt();
    const int gap = profile.value("gap").toInt();
    const int dimension = shape == 3 ? size : shape == 4 ? 2 * size : 2 * (size + gap);
    QVariantMap layer = profile;
    layer["length"] = size;
    layer["width"] = dimension;
    layer["height"] = dimension;
    return {normalize(layer)};
}

bool LayerDesign::valid(const QVariantList &layers) {
    if (layers.size() > maxLayers)
        return false;
    for (const QVariant &entry : layers) {
        if (entry.metaType().id() != QMetaType::QVariantMap)
            return false;
        const auto layer = entry.toMap();
        for (const auto &number : numbers) {
            const auto value = QJsonValue::fromVariant(layer.value(number.key));
            const qreal n = value.toDouble();
            if (!value.isDouble() || !std::isfinite(n) || n < number.low || n > number.high
                || (qstrcmp(number.key, "shape") == 0 && n != std::trunc(n)))
                return false;
        }
        for (auto it = colors.cbegin(); it != colors.cend(); ++it)
            if (!hexColor.match(layer.value(it.key()).toString()).hasMatch())
                return false;
        for (auto it = switches.cbegin(); it != switches.cend(); ++it)
            if (layer.value(it.key()).metaType().id() != QMetaType::Bool)
                return false;
        const QString group = layer.value("group").toString();
        if ((!group.isEmpty() && !groupId.match(group).hasMatch()) || vertices(layer.value("points").toString()).isEmpty())
            return false;
    }
    return true;
}

QPainterPath LayerDesign::shape(const QVariantMap &layer, qreal pulse) {
    const int kind = layer.value("shape").toInt();
    const qreal w = layer.value("width").toReal() / 2;
    const qreal h = layer.value("height").toReal() / 2;
    const qreal length = layer.value("length").toReal();
    const qreal gap = layer.value("gap").toReal() + pulse;
    const qreal thickness = layer.value("thickness").toReal();
    const qreal half = thickness / 2;
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    QPainterPathStroker stroke;
    stroke.setWidth(thickness);
    stroke.setJoinStyle(Qt::RoundJoin);
    stroke.setCapStyle(Qt::FlatCap);
    auto closed = [&path](const QPolygonF &polygon) { path.addPolygon(polygon); path.closeSubpath(); };
    switch (kind) {
    case 0:
    case 1: {
        const qreal span = length + layer.value("gap").toReal();
        const qreal sx = w / span;
        const qreal sy = h / span;
        const qreal gx = gap * sx;
        const qreal gy = gap * sy;
        const qreal lx = length * sx;
        const qreal ly = length * sy;
        path.addRect(gx, -half, lx, thickness);
        path.addRect(-gx - lx, -half, lx, thickness);
        path.addRect(-half, gy, thickness, ly);
        if (kind == 0)
            path.addRect(-half, -gy - ly, thickness, ly);
        break;
    }
    case 2:
        path.addEllipse(QPointF(), w + pulse, h + pulse);
        path = stroke.createStroke(path);
        break;
    case 3:
        path.addEllipse(QPointF(), w + pulse / 2, h + pulse / 2);
        break;
    case 4:
        path.moveTo(-w, -gap + h * 0.65);
        path.lineTo(0, -gap);
        path.lineTo(w, -gap + h * 0.65);
        path = stroke.createStroke(path);
        break;
    case 5:
    case 7:
        path.addRect(-w - pulse, -h - pulse, 2 * (w + pulse), 2 * (h + pulse));
        path = stroke.createStroke(path);
        break;
    case 6:
        path.addRect(-length / 2, -half, length, thickness);
        break;
    case 8:
        closed({{0, -h}, {w, h}, {-w, h}});
        path = stroke.createStroke(path);
        break;
    case 9:
        closed({{0, -h}, {w, 0}, {0, h}, {-w, 0}});
        path = stroke.createStroke(path);
        break;
    case 10:
        closed(regularPolygon(10, w, h, 0.42));
        path = stroke.createStroke(path);
        break;
    case 11:
        closed(regularPolygon(6, w, h));
        path = stroke.createStroke(path);
        break;
    case 12:
        path.moveTo(-w, 0);
        path.lineTo(w, 0);
        path.moveTo(w * 0.25, -h);
        path.lineTo(w, 0);
        path.lineTo(w * 0.25, h);
        path = stroke.createStroke(path);
        break;
    case 13: {
        auto polygon = vertices(layer.value("points").toString());
        for (auto &point : polygon)
            point = QPointF(point.x() * w, point.y() * h);
        closed(polygon);
        path = stroke.createStroke(path);
        break;
    }
    }
    if (kind != 3 && layer.value("centerDot").toBool()) {
        QPainterPath dot;
        dot.addEllipse(QPointF(), qMax(1.0, half), qMax(1.0, half));
        path = path.united(dot);
    }
    return path;
}

QTransform LayerDesign::placement(const QVariantMap &layer) {
    QTransform transform;
    transform.translate(layer.value("x").toReal(), layer.value("y").toReal());
    return transform.rotate(layer.value("rotation").toReal());
}

qreal LayerDesign::extent(const QVariantMap &profile) {
    qreal extent = 125;
    for (const auto &item : layers(profile)) {
        const auto layer = item.toMap();
        const QRectF bounds = placement(layer).map(shape(layer, 6)).boundingRect();
        const qreal padding = layer.value("outline").toBool() ? layer.value("outlineWidth").toReal() + 2 : 2;
        extent = qMax(extent, qMax(qMax(qAbs(bounds.left()), qAbs(bounds.right())),
                                 qMax(qAbs(bounds.top()), qAbs(bounds.bottom()))) + padding);
    }
    return extent;
}
