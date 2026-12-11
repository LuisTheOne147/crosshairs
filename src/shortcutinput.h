#pragma once

#include <QVariantMap>
#include <Qt>

namespace ShortcutInput {
Qt::KeyboardModifiers modifiers(int raw, int key = 0);
bool isModifier(int key);
QVariantMap normalize(const QVariantMap &binding);
QString identity(const QVariantMap &binding);
QString xkbName(int key, int modifiers);
int x11Button(int button);
int evdevButton(int button);
}
