#include "overlay.h"
#include "reticle.h"

#include <LayerShellQt/Window>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QScreen>
#include <QTimer>

Overlay::Overlay(QObject *parent) : QObject(parent) {
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        connect(app, &QGuiApplication::screenAdded, this, &Overlay::screensUpdated, Qt::QueuedConnection);
        connect(app, &QGuiApplication::screenRemoved, this, &Overlay::screensUpdated, Qt::QueuedConnection);
        connect(app, &QGuiApplication::primaryScreenChanged, this, &Overlay::screensUpdated, Qt::QueuedConnection);
    }
}

Overlay::~Overlay() = default;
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
    if (!QGuiApplication::platformName().startsWith("wayland") || !qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE")) {
        emit failed(tr("Overlay requires a Hyprland Wayland session."));
        return;
    }
    if (m_window)
        return;
    m_profile = profile;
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
    m_window->setFlags(Qt::FramelessWindowHint | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus);
    auto *layer = LayerShellQt::Window::get(m_window.get());
    layer->setScope("crossharis-overlay");
    layer->setLayer(LayerShellQt::Window::LayerOverlay);
    layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
    layer->setActivateOnShow(false);
    layer->setExclusiveZone(-1);
    layer->setAnchors(LayerShellQt::Window::Anchors{LayerShellQt::Window::AnchorTop, LayerShellQt::Window::AnchorLeft});
    layer->setScreen(m_screen);
    m_reticle = new Reticle(m_window->contentItem());
    m_reticle->setProfile(profile);
    m_geometryConnection = connect(m_screen, &QScreen::geometryChanged, this, &Overlay::reposition);
    connect(m_window.get(), &QQuickWindow::visibleChanged, this, [this](bool visible) {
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
    const QSize monitor = m_screen->geometry().size();
    const qreal scale = m_settings.value("scale").toReal() / 100;
    // The maximum rotated shape is a square with its outline. Keep the
    // layer surface small and leave only enough room for the rendered reticle.
    const int side = qCeil(2 * 125 * scale);
    const QSize size(qMin(side, monitor.width()), qMin(side, monitor.height()));
    const int x = qBound(0, (monitor.width() - size.width()) / 2 + m_settings.value("offsetX").toInt(),
                          monitor.width() - size.width());
    const int y = qBound(0, (monitor.height() - size.height()) / 2 + m_settings.value("offsetY").toInt(),
                          monitor.height() - size.height());
    auto *layer = LayerShellQt::Window::get(m_window.get());
    layer->setDesiredSize(size);
    layer->setMargins(QMargins(x, y, 0, 0));
    m_window->resize(size);
    m_reticle->setSize(size);
    m_reticle->setZoom(scale);
    // Layer-shell geometry takes effect with the next Wayland surface commit,
    // even when a static reticle has no visual changes of its own.
    m_reticle->update();
    m_window->update();
}

void Overlay::refresh(const QVariantMap &profile, const QVariantMap &settings) {
    const bool placementChanged = m_settings != settings;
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
    if (placementChanged)
        reposition();
}

void Overlay::screensUpdated() {
    emit screensChanged();
    if (!m_window || target() == m_screen)
        return;
    disable();
    enable(m_profile, m_settings);
}
