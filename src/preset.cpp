#include "preset.h"
#include "layerdesign.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <cmath>

namespace {
struct Number { const char *key; int initial; int low; int high; };
constexpr Number numbers[] = {
    {"shape", 0, 0, 5}, {"size", 15, 1, 40}, {"thickness", 2, 1, 12},
    {"gap", 7, 0, 30}, {"opacity", 100, 0, 100}, {"rotation", 0, 0, 359},
    {"outlineWidth", 1, 1, 8}
};
const QVariantMap appearance = {
    {"color", "#ffffff"}, {"outlineColor", "#080810"}, {"outline", true},
    {"centerDot", true}, {"dynamic", false}
};
const QRegularExpression hexColor("^#[0-9A-Fa-f]{6}$");

class PresetMessages {
    Q_DECLARE_TR_FUNCTIONS(Preset)
};
}

QVariantMap Preset::defaults() { return normalized({}); }

QVariantMap Preset::normalized(const QVariantMap &profile) {
    QVariantMap result = appearance;
    for (const auto &number : numbers) {
        bool ok = false;
        const double value = profile.value(number.key).toDouble(&ok);
        result.insert(number.key, ok && std::isfinite(value)
            ? qRound(qBound<double>(number.low, value, number.high)) : number.initial);
    }
    for (auto it = appearance.cbegin(); it != appearance.cend(); ++it) {
        const QVariant value = profile.value(it.key());
        if (it->metaType().id() == QMetaType::Bool) {
            if (value.metaType().id() == QMetaType::Bool)
                result[it.key()] = value;
        } else if (hexColor.match(value.toString()).hasMatch()) {
            result[it.key()] = value.toString().toLower();
        }
    }
    if (profile.contains("layers")) {
        QVariantList layers;
        const auto entries = profile.value("layers").toList();
        for (const auto &entry : entries.mid(0, LayerDesign::maxLayers))
            layers.append(LayerDesign::normalize(entry.toMap()));
        result["layers"] = layers;
    }
    return result;
}

bool Preset::valid(const QVariantMap &profile) {
    if (profile.contains("layers")) {
        const auto layers = profile.value("layers");
        return layers.metaType().id() == QMetaType::QVariantList && LayerDesign::valid(layers.toList())
            && profile.value("dynamic").metaType().id() == QMetaType::Bool;
    }
    for (const auto &number : numbers) {
        const QJsonValue value = QJsonValue::fromVariant(profile.value(number.key));
        if (!value.isDouble())
            return false;
        const double n = value.toDouble();
        if (n < number.low || n > number.high || n != std::trunc(n))
            return false;
    }
    for (auto it = appearance.cbegin(); it != appearance.cend(); ++it) {
        const QJsonValue value = QJsonValue::fromVariant(profile.value(it.key()));
        if (it->metaType().id() == QMetaType::Bool ? !value.isBool() : !hexColor.match(value.toString()).hasMatch())
            return false;
    }
    return true;
}

QString Preset::cleanName(const QString &name) {
    QString clean;
    for (QChar ch : name.simplified()) {
        if (ch.category() != QChar::Other_Control && ch.category() != QChar::Other_Format)
            clean += ch;
    }
    return clean.trimmed();
}

QJsonObject Preset::document(const QString &name, const QVariantMap &profile) {
    return {{"format", "crosshairs-preset"}, {"version", profile.contains("layers") ? 2 : 1}, {"name", name},
            {"profile", QJsonObject::fromVariantMap(profile)}};
}

QVariantMap Preset::read(const QUrl &url, QString *error) {
    if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isFile()) {
        *error = PresetMessages::tr("Choose a local preset file.");
        return {};
    }
    QFile file(url.toLocalFile());
    if (!file.open(QIODevice::ReadOnly)) {
        *error = PresetMessages::tr("Could not read the preset: %1").arg(file.errorString());
        return {};
    }
    const QByteArray data = file.read(maxFileBytes + 1);
    const auto doc = QJsonDocument::fromJson(data).object();
    const QString name = cleanName(doc.value("name").toString());
    const QVariantMap profile = doc.value("profile").toObject().toVariantMap();
    const QString format = doc.value("format").toString();
    const int version = profile.contains("layers") ? 2 : 1;
    if (data.size() > maxFileBytes || (format != "crosshairs-preset" && format != "crossharis-preset")
        || doc.value("version").toDouble() != version || (version == 2 && format != "crosshairs-preset")
        || name.isEmpty() || name.size() > 48 || !valid(profile)) {
        *error = PresetMessages::tr("Invalid or unsupported Crosshairs preset.");
        return {};
    }
    return {{"name", name}, {"profile", normalized(profile)}};
}

bool Preset::writeAtomic(const QString &path, const QByteArray &contents, QString *error) {
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() && file.commit())
        return true;
    *error = file.errorString();
    return false;
}
