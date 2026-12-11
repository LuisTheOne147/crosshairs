#include "x11shortcuts.h"
#include "shortcutinput.h"

#ifdef CROSSHAIRS_X11
#include <QHash>
#include <QSocketNotifier>
#include <X11/keysym.h>
#include <xcb/xcb_keysyms.h>
#include <cstdlib>
#ifdef CROSSHAIRS_XKB
#include <xkbcommon/xkbcommon.h>
#endif

namespace {
quint32 signature(int code, quint16 modifiers, bool mouse) {
    return (mouse ? (1U << 31) : 0U) | (quint32(code) << 16) | modifiers;
}
}

struct X11Shortcuts::Connection {
    xcb_connection_t *display = nullptr;
    xcb_screen_t *screen = nullptr;
    xcb_key_symbols_t *symbols = nullptr;
    int number = 0;
    quint16 lockMask = XCB_MOD_MASK_LOCK;
    QHash<quint32, QString> grabs;
    QHash<quint32, quint32> lastActivation;
    std::unique_ptr<QSocketNotifier> notifier;

    Connection() {
        display = xcb_connect(nullptr, &number);
        if (xcb_connection_has_error(display))
            return;
        auto screens = xcb_setup_roots_iterator(xcb_get_setup(display));
        for (int i = 0; i < number && screens.rem; ++i)
            xcb_screen_next(&screens);
        if (!screens.rem)
            return;
        screen = screens.data;
        symbols = xcb_key_symbols_alloc(display);
        if (symbols)
            lockMask |= modifier(XK_Num_Lock) | modifier(XK_Scroll_Lock);
    }

    ~Connection() {
        notifier.reset();
        if (symbols)
            xcb_key_symbols_free(symbols);
        if (display)
            xcb_disconnect(display);
    }

    quint16 modifier(xcb_keysym_t symbol) const {
        auto *reply = xcb_get_modifier_mapping_reply(display, xcb_get_modifier_mapping(display), nullptr);
        if (!reply)
            return 0;
        const auto *keys = xcb_get_modifier_mapping_keycodes(reply);
        quint16 result = 0;
        for (int column = 0; column < 8; ++column) {
            for (int i = 0; i < reply->keycodes_per_modifier; ++i) {
                const auto key = keys[column * reply->keycodes_per_modifier + i];
                if (key && xcb_key_symbols_get_keysym(symbols, key, 0) == symbol)
                    result |= 1U << column;
            }
        }
        free(reply);
        return result;
    }
};

X11Shortcuts::X11Shortcuts() : m_x11(std::make_unique<Connection>()) {}
X11Shortcuts::~X11Shortcuts() = default;

bool X11Shortcuts::compositingActive() {
    Connection connection;
    if (!connection.screen)
        return false;
    const QByteArray name = "_NET_WM_CM_S" + QByteArray::number(connection.number);
    const auto atomCookie = xcb_intern_atom(connection.display, true, name.size(), name.constData());
    auto *atom = xcb_intern_atom_reply(connection.display, atomCookie, nullptr);
    if (!atom)
        return false;
    const auto cookie = xcb_get_selection_owner(connection.display, atom->atom);
    free(atom);
    auto *owner = xcb_get_selection_owner_reply(connection.display, cookie, nullptr);
    const bool active = owner && owner->owner != XCB_WINDOW_NONE;
    free(owner);
    return active;
}

QVariantMap X11Shortcuts::bind(const QVariantList &bindings) {
    QVariantMap registered;
    if (!m_x11->symbols || !m_x11->screen)
        return registered;
    auto *display = m_x11->display;
    const auto root = m_x11->screen->root;
    const quint16 altMask = m_x11->modifier(XK_Alt_L);
    const quint16 superMask = m_x11->modifier(XK_Super_L);
    for (const auto &entry : bindings) {
        const auto binding = entry.toMap();
        const QString sequence = binding.value("sequence").toString();
        const int qtKey = binding.value("key").toInt();
        const int button = ShortcutInput::x11Button(binding.value("button").toInt());
        const bool mouse = button != 0;
        const auto qtModifiers = ShortcutInput::modifiers(binding.value("modifiers").toInt());
        int key = button;
        if (!mouse) {
            xcb_keysym_t symbol;
#ifdef CROSSHAIRS_XKB
            const auto name = ShortcutInput::xkbName(qtKey, qtModifiers.toInt()).toUtf8();
            symbol = xkb_keysym_from_name(name.constData(), XKB_KEYSYM_NO_FLAGS);
#else
            symbol = qtKey;
            if (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F35)
                symbol = XK_F1 + qtKey - Qt::Key_F1;
            else if (qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z)
                symbol = XK_a + qtKey - Qt::Key_A;
#endif
            auto *keycodes = xcb_key_symbols_get_keycode(m_x11->symbols, symbol);
            key = keycodes ? keycodes[0] : 0;
            free(keycodes);
            if (!key)
                key = qBound(0, binding.value("scan").toInt(), 255);
        }
        if (!key)
            continue;
        quint16 modifiers = 0;
        if (qtModifiers.testFlag(Qt::ShiftModifier)) modifiers |= XCB_MOD_MASK_SHIFT;
        if (qtModifiers.testFlag(Qt::ControlModifier)) modifiers |= XCB_MOD_MASK_CONTROL;
        if (qtModifiers.testFlag(Qt::AltModifier)) {
            if (!altMask)
                continue;
            modifiers |= altMask;
        }
        if (qtModifiers.testFlag(Qt::MetaModifier)) {
            if (!superMask)
                continue;
            modifiers |= superMask;
        }
        const auto code = signature(key, modifiers, mouse);
        if (m_x11->grabs.contains(code))
            continue;
        QList<quint16> grabbed;
        const quint16 lockMask = m_x11->lockMask & ~modifiers;
        quint16 subset = lockMask;
        do {
            const auto mask = modifiers | subset;
            const auto cookie = mouse
                ? xcb_grab_button_checked(display, false, root, XCB_EVENT_MASK_BUTTON_PRESS,
                                          XCB_GRAB_MODE_SYNC, XCB_GRAB_MODE_ASYNC, XCB_NONE, XCB_NONE, key, mask)
                : xcb_grab_key_checked(display, false, root, mask, key, XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_SYNC);
            if (auto *error = xcb_request_check(display, cookie)) {
                free(error);
                for (const quint16 prior : grabbed) {
                    if (mouse)
                        xcb_ungrab_button(display, key, root, prior);
                    else
                        xcb_ungrab_key(display, key, root, prior);
                }
                grabbed.clear();
                break;
            }
            grabbed.append(mask);
            if (!subset)
                break;
            subset = (subset - 1) & lockMask;
        } while (true);
        if (grabbed.isEmpty())
            continue;
        const QString id = binding.value("id").toString();
        m_x11->grabs.insert(code, id);
        registered.insert(id, sequence);
    }
    xcb_flush(display);
    m_x11->notifier = std::make_unique<QSocketNotifier>(xcb_get_file_descriptor(display), QSocketNotifier::Read);
    connect(m_x11->notifier.get(), &QSocketNotifier::activated, this, [this] {
        while (auto *event = xcb_poll_for_event(m_x11->display)) {
            const int kind = event->response_type & 0x7f;
            if (kind == XCB_KEY_PRESS || kind == XCB_BUTTON_PRESS) {
                const bool mouse = kind == XCB_BUTTON_PRESS;
                const auto *input = reinterpret_cast<const xcb_key_press_event_t *>(event);
                const auto code = signature(input->detail, (input->state & 0xff) & ~m_x11->lockMask, mouse);
                const auto id = m_x11->grabs.value(code);
                const auto prior = m_x11->lastActivation.value(code);
                m_x11->lastActivation.insert(code, input->time);
                // Replay the original event so it remains usable in the focused app.
                xcb_allow_events(m_x11->display, mouse ? XCB_ALLOW_REPLAY_POINTER : XCB_ALLOW_REPLAY_KEYBOARD, input->time);
                xcb_flush(m_x11->display);
                if (!id.isEmpty() && (mouse || !prior || input->time - prior > 100))
                    emit activated(id);
            }
            free(event);
        }
    });
    return registered;
}
#else
struct X11Shortcuts::Connection {};
X11Shortcuts::X11Shortcuts() = default;
X11Shortcuts::~X11Shortcuts() = default;
QVariantMap X11Shortcuts::bind(const QVariantList &) { return {}; }
bool X11Shortcuts::compositingActive() { return false; }
#endif
