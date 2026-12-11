#include "backend.h"
#include "layerdesign.h"

#include <QUuid>
#include <QtMath>
#include <cmath>

namespace {
bool isIndex(const QVariantList &layers, int index) { return index >= 0 && index < layers.size(); }
}

QVariantList Backend::layers() const { return LayerDesign::layers(m_profile); }

void Backend::replaceLayers(const QVariantList &layers, const QString &editKey) {
    if (layers == this->layers())
        return;
    if (m_gestureActive) {
        if (!m_gestureChanged)
            remember();
        m_gestureChanged = true;
    } else if (editKey.isEmpty() || m_lastKey != editKey || !m_editClock.isValid() || m_editClock.elapsed() > 350) {
        remember();
    }
    m_lastKey = editKey;
    m_editClock.restart();
    auto next = m_profile;
    next["layers"] = layers;
    applyDraft({next, m_selected});
}

int Backend::addLayer(int shape) {
    auto next = layers();
    if (next.size() >= LayerDesign::maxLayers) {
        report(tr("A design can contain up to 64 layers."), true);
        return -1;
    }
    if (shape < 0 || shape >= LayerDesign::shapeCount)
        return -1;
    next.append(LayerDesign::make(shape));
    replaceLayers(next);
    return next.size() - 1;
}

void Backend::setLayer(int index, const QString &key, const QVariant &value) {
    auto next = layers();
    if (!isIndex(next, index))
        return;
    auto layer = next.at(index).toMap();
    if (!layer.contains(key) || key == "group")
        return;
    if (key == "points" && LayerDesign::vertices(value.toString()).isEmpty()) {
        report(tr("Enter 3–32 polygon vertices using coordinates between −1 and 1."), true);
        return;
    }
    if (key == "shape" && layer.value("shape") != value) {
        const auto shape = LayerDesign::make(value.toInt());
        // A newly selected dot or rectangle should have its recognizable proportions.
        layer["width"] = shape.value("width");
        layer["height"] = shape.value("height");
    }
    layer[key] = value;
    next[index] = LayerDesign::normalize(layer);
    replaceLayers(next, QString("layer:%1:%2").arg(index).arg(key));
}

int Backend::duplicateLayer(int index) {
    auto next = layers();
    if (next.size() >= LayerDesign::maxLayers) {
        report(tr("A design can contain up to 64 layers."), true);
        return -1;
    }
    if (!isIndex(next, index))
        return -1;
    auto duplicate = next.at(index).toMap();
    duplicate["group"] = QString();
    duplicate["x"] = duplicate.value("x").toReal() + 5;
    duplicate["y"] = duplicate.value("y").toReal() + 5;
    next.insert(index + 1, LayerDesign::normalize(duplicate));
    replaceLayers(next);
    return index + 1;
}

void Backend::deleteLayer(int index) {
    auto next = layers();
    if (!isIndex(next, index))
        return;
    next.removeAt(index);
    replaceLayers(next);
}

int Backend::moveLayer(int index, int delta) {
    auto next = layers();
    if (!isIndex(next, index) || !isIndex(next, index + delta))
        return index;
    next.move(index, index + delta);
    replaceLayers(next);
    return index + delta;
}

void Backend::groupLayers(const QVariantList &indices) {
    auto next = layers();
    QSet<int> selected;
    QSet<QString> existingGroups;
    for (const auto &entry : indices) {
        const int index = entry.toInt();
        if (isIndex(next, index)) {
            selected.insert(index);
            const auto group = next.at(index).toMap().value("group").toString();
            if (!group.isEmpty())
                existingGroups.insert(group);
        }
    }
    if (selected.size() < 2)
        return;
    const QString group = QUuid::createUuid().toString(QUuid::Id128);
    for (qsizetype i = 0; i < next.size(); ++i) {
        auto layer = next.at(i).toMap();
        if (selected.contains(i) || existingGroups.contains(layer.value("group").toString())) {
            layer["group"] = group;
            next[i] = layer;
        }
    }
    replaceLayers(next);
}

void Backend::ungroupLayer(int index) {
    auto next = layers();
    if (!isIndex(next, index))
        return;
    const QString group = next.at(index).toMap().value("group").toString();
    if (group.isEmpty())
        return;
    for (auto &entry : next) {
        auto layer = entry.toMap();
        if (layer.value("group").toString() == group) {
            layer["group"] = QString();
            entry = layer;
        }
    }
    replaceLayers(next);
}

void Backend::beginLayerGesture() {
    m_gestureActive = true;
    m_gestureChanged = false;
}

void Backend::endLayerGesture() {
    m_gestureActive = false;
    m_lastKey.clear();
}

void Backend::transformLayer(int index, int mode, qreal x, qreal y) {
    auto next = layers();
    if (!isIndex(next, index) || !std::isfinite(x) || !std::isfinite(y) || mode < 0 || mode > 2)
        return;
    const auto selected = next.at(index).toMap();
    const QString group = selected.value("group").toString();
    const QPointF pivot(selected.value("x").toReal(), selected.value("y").toReal());
    const qreal angle = qDegreesToRadians(x);
    const qreal factor = qBound(0.25, x, 4.0);
    for (qsizetype i = 0; i < next.size(); ++i) {
        auto layer = next.at(i).toMap();
        if (i != index && (group.isEmpty() || layer.value("group").toString() != group))
            continue;
        QPointF point(layer.value("x").toReal(), layer.value("y").toReal());
        const QPointF relative = point - pivot;
        switch (mode) {
        case 0:
            point += QPointF(x, y);
            break;
        case 1:
            point = pivot + relative * factor;
            for (const auto *key : {"width", "height", "length", "gap", "thickness", "outlineWidth"})
                layer[key] = layer.value(key).toReal() * factor;
            break;
        case 2:
            point = pivot + QPointF(relative.x() * qCos(angle) - relative.y() * qSin(angle),
                                     relative.x() * qSin(angle) + relative.y() * qCos(angle));
            const qreal wrapped = std::fmod(layer.value("rotation").toReal() + x, 360);
            layer["rotation"] = wrapped < 0 ? wrapped + 360 : wrapped;
            break;
        }
        layer["x"] = point.x();
        layer["y"] = point.y();
        next[i] = LayerDesign::normalize(layer);
    }
    replaceLayers(next);
}
