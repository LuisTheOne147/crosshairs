#pragma once

#include <QVariantMap>

namespace HyprlandShortcuts {
QString trigger(const QVariantMap &binding);
QString bindExpression(const QVariantMap &binding, const QString &command);
bool replace(const QString &socketPath, const QVariantList &bindings, QVariantMap &registered);
}
