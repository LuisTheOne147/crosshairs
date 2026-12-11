#include "overlay.h"
#include "layerdesign.h"
#include "reticle.h"
#include "x11shortcuts.h"

#ifdef CROSSHAIRS_LAYER_SHELL
#include <LayerShellQt/Window>
#include <QWaylandClientExtension>
#include <wayland-client-core.h>
#endif
#include <QGuiApplication>
#include <QQuickWindow>
#include <QScreen>
#include <QTimer>

#ifdef CROSSHAIRS_LAYER_SHELL
namespace {
class LayerShellCapability : public QWaylandClientExtension {
public:
    LayerShellCapability() : QWaylandClientExtension(1) { initialize(); }
    const wl_interface *extensionInterface() const override {
        static const wl_interface interface{"zwlr_layer_shell_v1", 1, 0, nullptr, 0, nullptr};
        return &interface;
    }
    // Query the advertised global; LayerShellQt owns the actual protocol objects.
    void bind(wl_registry *, int, int) override {}
};
}
#endif

Overlay::Overlay(QObject *parent) : QObject(parent) {
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        connect(app, &QGuiApplication::screenAdded, this, &Overlay::screensUpdated, Qt::QueuedConnection);
        connect(app, &QGuiApplication::screenRemoved, this, &Overlay::screensUpdated, Qt::QueuedConnection);
        connect(app, &QGuiApplication::primaryScreenChanged, this, &Overlay::screensUpdated, Qt::QueuedConnection);
    }
}

Overlay::~Overlay() { disable(); }
bool Overlay::active() const { return m_window && m_window->isVisible(); }

QStringList Overlay::screens() const {
    QStringList result;
    for (const auto *screen : QGuiApplication::screens())
        result.append(screen->name());
    result.removeDuplicates();
    return result;
}

QScreen *Overlay::target() const {
    const QString preferred = m_settings.value("screen").toString();
    for (auto *screen : QGuiApplication::screens())
        if (screen->name() == preferred)
            return screen;
    return QGuiApplication::primaryScreen();
}

void Overlay::enable(const QVariantMap &profile, const QVariantMap &settings) {
    if (m_window)
        return;
    const QString platform = QGuiApplication::platformName();
    m_wayland = platform.startsWith("wayland");
    bool supported = false;
#ifdef CROSSHAIRS_LAYER_SHELL
    if (m_wayland)
        supported = LayerShellCapability().isActive();
#endif
#ifdef CROSSHAIRS_X11
    if (platform == "xcb")
        supported = X11Shortcuts::compositingActive() || qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE");
#endif
    if (!supported) {
        emit failed(tr("Overlay requires a Wayland compositor with layer-shell support or a composited X11 desktop."));
        return;
    }
    m_profile = profile;
    m_extent = LayerDesign::extent(profile);
    m_settings = settings;
    m_screen = target();
    if (!m_screen) {
        emit failed(tr("No monitor is available for the overlay."));
        return;
    }
    QQuickWindow::setDefaultAlphaBuffer(true);
    m_window = std::make_unique<QQuickWindow>();
    m_window->setColor(Qt::transparent);
    m_window->setScreen(m_screen);
    m_window->setFlags(Qt::FramelessWindowHint | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus
                      | (m_wayland ? Qt::Window : Qt::Tool | Qt::WindowStaysOnTopHint));
#ifdef CROSSHAIRS_LAYER_SHELL
    if (m_wayland) {
        auto *layer = LayerShellQt::Window::get(m_window.get());
        layer->setScope("crosshairs-overlay");
        layer->setLayer(LayerShellQt::Window::LayerOverlay);
        layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        layer->setExclusiveZone(-1);
        layer->setAnchors(LayerShellQt::Window::Anchors{LayerShellQt::Window::AnchorTop, LayerShellQt::Window::AnchorLeft});
#ifdef CROSSHAIRS_LAYER_SHELL_NEW_API
        layer->setActivateOnShow(false);
        layer->setScreen(m_screen);
#endif
    }
#endif
    m_reticle = new Reticle(m_window->contentItem());
    m_reticle->setProfile(profile);
    m_geometryConnection = connect(m_screen, &QScreen::geometryChanged, this, &Overlay::reposition);
    connect(m_window.get(), &QQuickWindow::visibleChanged, m_reticle, [this](bool visible) {
        m_reticle->setAnimated(visible);
        emit changed();
    });
    reposition();
    m_window->show();

    QTimer::singleShot(3000, m_window.get(), [this] {
        if (!m_window->isExposed()) {
            m_window->hide();
            emit failed(tr("The compositor did not show the overlay."));
        }
    });
}

void Overlay::disable() {
    if (!m_window)
        return;
    disconnect(m_geometryConnection);
    m_window->hide();
    m_window.reset();
    m_reticle = nullptr;
    m_screen = nullptr;
}

void Overlay::reposition() {
    if (!m_window || !m_screen)
        return;
    const QRect screen = m_screen->geometry();
    const QSize monitor = screen.size();
    const qreal scale = m_settings.value("scale").toReal() / 100;
    const int side = qCeil(2 * m_extent * scale);
    const QSize size(qMin(side, monitor.width()), qMin(side, monitor.height()));
    const QPoint requested((monitor.width() - size.width()) / 2 + m_settings.value("offsetX").toInt(),
                           (monitor.height() - size.height()) / 2 + m_settings.value("offsetY").toInt());
    const QPoint actual(qBound(0, requested.x(), monitor.width() - size.width()),
                        qBound(0, requested.y(), monitor.height() - size.height()));
#ifdef CROSSHAIRS_LAYER_SHELL
    if (m_wayland) {
        auto *layer = LayerShellQt::Window::get(m_window.get());
#ifdef CROSSHAIRS_LAYER_SHELL_NEW_API
        layer->setDesiredSize(size);
#endif
        layer->setMargins(QMargins(actual.x(), actual.y(), 0, 0));
    }
#endif
    if (m_wayland)
        m_window->resize(size);
    else
        m_window->setGeometry(QRect(screen.topLeft() + actual, size));
    m_reticle->setSize(size);
    m_reticle->setZoom(scale);
    m_reticle->setPan(requested - actual);
    // Layer-shell geometry takes effect with the next Wayland surface commit,
    // even when a static reticle has no visual changes of its own.
    m_reticle->update();
    m_window->update();
}

void Overlay::refresh(const QVariantMap &profile, const QVariantMap &settings) {
    const bool profileChanged = m_profile != profile;
    const bool settingsChanged = m_settings != settings;
    m_settings = settings;
    m_profile = profile;
    if (!m_window)
        return;
    if (target() != m_screen) {
        disable();
        enable(profile, settings);
        return;
    }
    m_reticle->setProfile(profile);
    const qreal extent = profileChanged ? qCeil(LayerDesign::extent(profile)) : m_extent;
    if (settingsChanged || extent != m_extent) {
        m_extent = extent;
        reposition();
    }
}

void Overlay::screensUpdated() {
    emit screensChanged();
    if (!m_window || target() == m_screen)
        return;
    disable();
    enable(m_profile, m_settings);
}
