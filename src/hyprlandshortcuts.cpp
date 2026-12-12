#include "hyprlandshortcuts.h"
#include "shortcutinput.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QProcess>
#include <QRegularExpression>
#include <QStringList>

namespace {
QString shellQuote(QString text) {
    return "'" + text.replace("'", "'\\''") + "'";
}

QString luaQuote(const QString &text) {
    QByteArray literal = "\"";
    for (const unsigned char byte : text.toUtf8()) {
        if (byte < 32 || byte >= 127) {
            literal += '\\';
            literal += QByteArray::number(byte).rightJustified(3, '0');
        } else {
            if (byte == '\\' || byte == '"')
                literal += '\\';
            literal += char(byte);
        }
    }
    return QString::fromLatin1(literal + '"');
}

bool evaluate(const QString &script) {
    QProcess process;
    process.start("hyprctl", {"eval", script});
    if (!process.waitForFinished(700)) {
        if (process.state() != QProcess::NotRunning) {
            process.kill();
            process.waitForFinished();
        }
        return false;
    }
    return process.exitStatus() == QProcess::NormalExit
        && process.exitCode() == 0 && process.readAllStandardOutput().trimmed() == "ok";
}
}

QString HyprlandShortcuts::trigger(const QVariantMap &binding) {
    const int key = binding.value("key").toInt();
    const int button = binding.value("button").toInt();
    const int scan = binding.value("scan").toInt();
    const auto mods = ShortcutInput::modifiers(binding.value("modifiers").toInt(), key);
    QString input;
    if (button) {
        const int evdev = ShortcutInput::evdevButton(button);
        if (evdev)
            input = QString("mouse:%1").arg(evdev);
    } else {
        input = ShortcutInput::xkbName(key, mods.toInt());
        if (scan && (input.isEmpty() || ShortcutInput::isModifier(key)))
            input = QString("code:%1").arg(scan);
    }
    if (input.isEmpty())
        return {};

    QStringList parts;
    if (mods.testFlag(Qt::ControlModifier) || key == Qt::Key_Control) parts << "CTRL";
    if (mods.testFlag(Qt::AltModifier) || key == Qt::Key_Alt) parts << "ALT";
    if (mods.testFlag(Qt::ShiftModifier) || key == Qt::Key_Shift) parts << "SHIFT";
    if (mods.testFlag(Qt::MetaModifier) || key == Qt::Key_Meta) parts << "SUPER";
    parts << input;
    return parts.join(" + ");
}

QString HyprlandShortcuts::bindExpression(const QVariantMap &binding, const QString &command) {
    const auto input = trigger(binding);
    if (input.isEmpty())
        return {};
    return QString("hl.bind(%1, hl.dsp.exec_cmd(%2), { non_consuming = true%3, description = %4 })")
        .arg(luaQuote(input), luaQuote(command),
             ShortcutInput::isModifier(binding.value("key").toInt()) ? ", release = true" : "",
             luaQuote(binding.value("description").toString()));
}

bool HyprlandShortcuts::replace(const QString &socketPath, const QVariantList &bindings, QVariantMap &registered) {
    // Keep handles in the compositor so cleanup affects only Crosshairs' own bindings.
    const auto key = QString("__crosshairs_%1").arg(QString::fromLatin1(
        QCryptographicHash::hash(socketPath.toUtf8(), QCryptographicHash::Sha256).toHex().left(24)));
    const auto cleanup = QString("for _, bind in ipairs(%1 or {}) do bind:remove() end; %1 = nil; ").arg(key);
    const QString executable = qEnvironmentVariable("APPIMAGE", QCoreApplication::applicationFilePath());
    QString command = QString("kill -0 %1 2>/dev/null && test -S ").arg(QCoreApplication::applicationPid())
        + shellQuote(socketPath) + " && ";
    if (qEnvironmentVariableIsSet("XDG_DATA_HOME"))
        command += "XDG_DATA_HOME=" + shellQuote(qEnvironmentVariable("XDG_DATA_HOME")) + ' ';
    else
        command += "env -u XDG_DATA_HOME ";
    command += shellQuote(executable) + " activate ";

    static const QRegularExpression validId("\\A[a-zA-Z0-9_-]{1,48}\\z");
    QVariantMap accepted;
    QString script = cleanup + key + " = {}; ";
    for (const auto &entry : bindings) {
        const auto binding = entry.toMap();
        const auto id = binding.value("id").toString();
        if (!validId.match(id).hasMatch())
            continue;
        const auto expression = bindExpression(binding, command + id);
        if (expression.isEmpty())
            continue;
        script += QString("table.insert(%1, assert(%2)); ").arg(key, expression);
        accepted.insert(id, binding.value("sequence"));
    }
    if (!evaluate(accepted.isEmpty() ? cleanup : script)) {
        if (!accepted.isEmpty())
            evaluate(cleanup);
        return false;
    }
    registered = accepted;
    return true;
}
