#pragma once

#include <QJsonObject>
#include <QUrl>
#include <QVariantMap>

namespace Preset {
constexpr qsizetype maxFileBytes = 256 * 1024;
QVariantMap defaults();
QVariantMap normalized(const QVariantMap &profile);
bool valid(const QVariantMap &profile);
QString cleanName(const QString &name);
QJsonObject document(const QString &name, const QVariantMap &profile);
QVariantMap read(const QUrl &url, QString *error);
bool writeAtomic(const QString &path, const QByteArray &contents, QString *error);
}
