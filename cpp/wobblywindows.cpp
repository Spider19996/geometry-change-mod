/*
    KWin - the KDE window manager
    This file is part of the KDE project.

    SPDX-FileCopyrightText: 2008 Cédric Borgese <cedric.borgese@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "wobblywindows.h"
#include "effect/effecthandler.h"
#include "geometrychangemodconfig.h"

#include <QLocale>
#include <KConfigGroup>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QElapsedTimer>
#include <QProcess>
#include <QTimer>

#include <cmath>

// #define COMPUTE_STATS

// if you enable it and run kwin in a terminal from the session it manages,
// be sure to redirect the output of kwin in a file or
// you'll probably get deadlocks.
// #define VERBOSE_MODE

#if defined COMPUTE_STATS && !defined VERBOSE_MODE
#ifdef __GNUC__
#warning "You enable COMPUTE_STATS without VERBOSE_MODE, computed stats will not be printed."
#endif
#endif

Q_LOGGING_CATEGORY(KWIN_WOBBLYWINDOWS, "kwin_effect_wobblywindows", QtWarningMsg)

namespace KWin
{

struct ParameterSet
{
    qreal stiffness;
    qreal drag;
    qreal move_factor;

    qreal xTessellation;
    qreal yTessellation;

    qreal minVelocity;
    qreal maxVelocity;
    qreal stopVelocity;
    qreal minAcceleration;
    qreal maxAcceleration;
    qreal stopAcceleration;
};

static const ParameterSet set_0 = {
    0.15,
    0.80,
    0.10,
    20.0,
    20.0,
    0.0,
    1000.0,
    0.5,
    0.0,
    1000.0,
    0.5,
};

static const ParameterSet set_1 = {
    0.10,
    0.85,
    0.10,
    20.0,
    20.0,
    0.0,
    1000.0,
    0.5,
    0.0,
    1000.0,
    0.5,
};

static const ParameterSet set_2 = {
    0.06,
    0.90,
    0.10,
    20.0,
    20.0,
    0.0,
    1000.0,
    0.5,
    0.0,
    1000.0,
    0.5,
};

static const ParameterSet set_3 = {
    0.03,
    0.92,
    0.20,
    20.0,
    20.0,
    0.0,
    1000.0,
    0.5,
    0.0,
    1000.0,
    0.5,
};

static const ParameterSet set_4 = {
    0.01,
    0.97,
    0.25,
    20.0,
    20.0,
    0.0,
    1000.0,
    0.5,
    0.0,
    1000.0,
    0.5,
};

static const ParameterSet pset[5] = {set_0, set_1, set_2, set_3, set_4};

static qint64 now()
{
    static QElapsedTimer timer = [] {
        QElapsedTimer t;
        t.start();
        return t;
    }();
    return timer.elapsed();
}

// German on German systems, English everywhere else
static QString tr2(const char *german, const char *english)
{
    return QString::fromUtf8(QLocale::system().language() == QLocale::German ? german : english);
}

GeometryChangeModEffect::GeometryChangeModEffect()
{
    GeometryChangeModConfig::instance(effects->config());
    reconfigure(ReconfigureAll);
    showNoticeOnce();
    QTimer::singleShot(5000, this, &GeometryChangeModEffect::originalActive);
    connect(effects, &EffectsHandler::windowAdded, this, &GeometryChangeModEffect::slotWindowAdded);

    const auto windows = effects->stackingOrder();
    for (EffectWindow *window : windows) {
        slotWindowAdded(window);
    }
}

GeometryChangeModEffect::~GeometryChangeModEffect()
{
    if (!windows.empty()) {
        // we should be empty at this point...
        qCDebug(KWIN_WOBBLYWINDOWS) << "Windows list not empty. Left items : " << windows.count();
    }
}

void GeometryChangeModEffect::reconfigure(ReconfigureFlags)
{
    GeometryChangeModConfig::self()->read();

    QString settingsMode = GeometryChangeModConfig::settings();
    if (settingsMode != QStringLiteral("Custom")) {
        unsigned int wobblynessLevel = GeometryChangeModConfig::wobblynessLevel();
        if (wobblynessLevel > 4) {
            qCDebug(KWIN_WOBBLYWINDOWS) << "Wrong value for \"WobblynessLevel\" : " << wobblynessLevel;
            wobblynessLevel = 4;
        }
        setParameterSet(pset[wobblynessLevel]);

        if (GeometryChangeModConfig::advancedMode()) {
            m_stiffness = GeometryChangeModConfig::stiffness() / 100.0;
            m_drag = GeometryChangeModConfig::drag() / 100.0;
            m_move_factor = GeometryChangeModConfig::moveFactor() / 100.0;
        }
    } else { // Custom method, read all values from config file.
        m_stiffness = GeometryChangeModConfig::stiffness() / 100.0;
        m_drag = GeometryChangeModConfig::drag() / 100.0;
        m_move_factor = GeometryChangeModConfig::moveFactor() / 100.0;

        m_xTessellation = GeometryChangeModConfig::xTessellation();
        m_yTessellation = GeometryChangeModConfig::yTessellation();

        m_minVelocity = GeometryChangeModConfig::minVelocity();
        m_maxVelocity = GeometryChangeModConfig::maxVelocity();
        m_stopVelocity = GeometryChangeModConfig::stopVelocity();
        m_minAcceleration = GeometryChangeModConfig::minAcceleration();
        m_maxAcceleration = GeometryChangeModConfig::maxAcceleration();
        m_stopAcceleration = GeometryChangeModConfig::stopAcceleration();
    }

    m_excludedClasses = GeometryChangeModConfig::excludedWindowClasses().split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (QString &name : m_excludedClasses) {
        name = name.trimmed();
    }
    // 250 ms, the default of Geometry Change, is the unchanged speed
    m_snapSpeed = 250.0 / std::max<uint>(GeometryChangeModConfig::duration(), 50);
    m_glide = GeometryChangeModConfig::snapStyle() == 1;
    m_crossFade = GeometryChangeModConfig::crossFade();
    m_glideDuration = std::max(1.0, GeometryChangeModConfig::duration() * effects->animationTimeFactor());
    m_moveWobble = GeometryChangeModConfig::moveWobble();
    m_resizeWobble = GeometryChangeModConfig::resizeWobble();

#if defined VERBOSE_MODE
    qCDebug(KWIN_WOBBLYWINDOWS) << "Parameters :\n"
                                << "grid(" << m_stiffness << ", " << m_drag << ", " << m_move_factor << ")\n"
                                << "velocity(" << m_minVelocity << ", " << m_maxVelocity << ", " << m_stopVelocity << ")\n"
                                << "acceleration(" << m_minAcceleration << ", " << m_maxAcceleration << ", " << m_stopAcceleration << ")\n"
                                << "tessellation(" << m_xTessellation << ", " << m_yTessellation << ")";
#endif
}

// The original wobbly windows effect would deform the same windows a second time,
// so this effect stays idle while it is loaded and asks whether to switch it off.
bool GeometryChangeModEffect::originalActive()
{
    const QString original = QStringLiteral("wobblywindows");
    if (!effects->isEffectLoaded(original)) {
        m_asked = false;
        return false;
    }
    if (m_asked) {
        return true;
    }
    m_asked = true;

    // A separate process: the compositor must not open (let alone block on) its own dialog.
    auto dialog = new QProcess(this);
    connect(dialog, &QProcess::finished, this, [dialog, original](int exitCode, QProcess::ExitStatus status) {
        dialog->deleteLater();
        if (status != QProcess::NormalExit || exitCode != 0) {
            return;
        }
        effects->unloadEffect(original);
        KConfigGroup plugins(effects->config(), QStringLiteral("Plugins"));
        plugins.writeEntry("wobblywindowsEnabled", false);
        plugins.sync();
    });
    dialog->start(QStringLiteral("systemd-run"),
                  {QStringLiteral("--user"), QStringLiteral("--quiet"), QStringLiteral("--collect"), QStringLiteral("--wait"),
                   QStringLiteral("kdialog"), QStringLiteral("--title"), QStringLiteral("Geometry Change Mod"),
                   QStringLiteral("--yes-label"), tr2("„Wabernde Fenster“ deaktivieren",
                       "Disable Wobbly Windows"),
                   QStringLiteral("--no-label"), tr2("Aktiviert lassen",
                       "Keep enabled"),
                   QStringLiteral("--warningyesno"),
                   tr2("„Wabernde Fenster“ und Geometry Change Mod sind gleichzeitig aktiv. Beide verformen dieselben Fenster.\n\nSolange „Wabernde Fenster“ läuft, pausiert Geometry Change Mod.",
                       "Wobbly Windows and Geometry Change Mod are both enabled. Both deform the same windows.\n\nGeometry Change Mod pauses as long as Wobbly Windows is running.")});
    return true;
}

void GeometryChangeModEffect::showNoticeOnce()
{
    KConfigGroup group(effects->config(), QStringLiteral("Effect-geometry_change_mod"));
    if (group.readEntry("NoticeShown", false)) {
        return;
    }
    group.writeEntry("NoticeShown", true);
    group.sync();
    notify(tr2("Dieser Effekt ersetzt „Wabernde Fenster“, bitte nicht beide aktivieren. Die Stärke stellst du in den Einstellungen von Geometry Change Mod ein.",
                       "This effect replaces Wobbly Windows, please don't enable both. Set the wobbliness in the settings of Geometry Change Mod."));
}

void GeometryChangeModEffect::notify(const QString &text)
{
    QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.Notifications"),
                                                          QStringLiteral("/org/freedesktop/Notifications"),
                                                          QStringLiteral("org.freedesktop.Notifications"),
                                                          QStringLiteral("Notify"));
    message << QStringLiteral("Geometry Change Mod") << 0u << QStringLiteral("preferences-system-windows")
            << QStringLiteral("Geometry Change Mod") << text << QStringList() << QVariantMap() << 15000;
    QDBusConnection::sessionBus().asyncCall(message);
}

bool GeometryChangeModEffect::supported()
{
    return OffscreenEffect::supported() && effects->animationsSupported();
}

void GeometryChangeModEffect::setParameterSet(const ParameterSet &pset)
{
    m_stiffness = pset.stiffness;
    m_drag = pset.drag;
    m_move_factor = pset.move_factor;

    m_xTessellation = pset.xTessellation;
    m_yTessellation = pset.yTessellation;

    m_minVelocity = pset.minVelocity;
    m_maxVelocity = pset.maxVelocity;
    m_stopVelocity = pset.stopVelocity;
    m_minAcceleration = pset.minAcceleration;
    m_maxAcceleration = pset.maxAcceleration;
    m_stopAcceleration = pset.stopAcceleration;
}

void GeometryChangeModEffect::setVelocityThreshold(qreal m_minVelocity)
{
    this->m_minVelocity = m_minVelocity;
}

void GeometryChangeModEffect::setMoveFactor(qreal factor)
{
    m_move_factor = factor;
}

void GeometryChangeModEffect::setStiffness(qreal stiffness)
{
    m_stiffness = stiffness;
}

void GeometryChangeModEffect::setDrag(qreal drag)
{
    m_drag = drag;
}

static const std::chrono::milliseconds integrationStep(10);

void GeometryChangeModEffect::prePaintWindow(RenderView *view, EffectWindow *w, WindowPrePaintData &data)
{
    auto infoIt = windows.find(w);
    if (infoIt != windows.end()) {
        std::chrono::milliseconds delta = infoIt->clock.tick(view);
        delta = std::chrono::milliseconds(qRound(delta.count() * infoIt->speed));
        while (delta.count() > 0) {
            const auto dt = std::min(delta, integrationStep);
            delta -= dt;

            if (!updateWindowWobblyDatas(w, dt.count())) {
                break;
            }
        }

        if (windows.contains(w)) {
            data.setTransformed();
        }
    }

    if (m_glides.contains(w)) {
        data.setTransformed();
    }

    effects->prePaintWindow(view, w, data);
}

void GeometryChangeModEffect::apply(EffectWindow *w, int mask, WindowPaintData &data, WindowQuadList &quads)
{
    if (windows.contains(w)) {
        WindowWobblyInfos &wwi = windows[w];
        if (!wwi.wobblying) {
            return;
        }

        int tx = w->frameGeometry().x();
        int ty = w->frameGeometry().y();
        int width = w->frameGeometry().width();
        int height = w->frameGeometry().height();
        double left = 0.0;
        double top = 0.0;
        double right = w->width();
        double bottom = w->height();

        quads = quads.makeRegularGrid(m_xTessellation, m_yTessellation);
        for (int i = 0; i < quads.count(); ++i) {
            for (int j = 0; j < 4; ++j) {
                WindowVertex &v = quads[i][j];
                Pair uv = {v.x() / width, v.y() / height};
                Pair newPos = computeBezierPoint(wwi, uv);
                v.move(newPos.x - tx, newPos.y - ty);
            }
            left = std::min(left, quads[i].left());
            top = std::min(top, quads[i].top());
            right = std::max(right, quads[i].right());
            bottom = std::max(bottom, quads[i].bottom());
        }
        RectF dirtyRect(
            left * data.xScale() + w->x() + data.xTranslation(),
            top * data.yScale() + w->y() + data.yTranslation(),
            (right - left + 1.0) * data.xScale(),
            (bottom - top + 1.0) * data.yScale());
        // Expand the dirty region by 1px to fix potential round/floor issues.
        dirtyRect.adjust(-1.0, -1.0, 1.0, 1.0);
        m_updateRegion = m_updateRegion.united(dirtyRect.toAlignedRect());
    }
}

void GeometryChangeModEffect::startGlide(EffectWindow *w, const RectF &from)
{
    Glide glide;
    // a window that is still gliding continues from where it is
    const auto it = m_glides.constFind(w);
    glide.from = it == m_glides.constEnd() ? from : glideRect(w, *it);
    stopGlide(w);
    glide.crossFade = m_crossFade;
    if (glide.crossFade) {
        // keeps a picture of the old content
        m_crossFader.redirect(w);
    }
    glide.time.start();
    m_glides.insert(w, glide);
    effects->addRepaintFull();
}

void GeometryChangeModEffect::stopGlide(EffectWindow *w)
{
    const auto it = m_glides.find(w);
    if (it == m_glides.end()) {
        return;
    }
    if (it->crossFade) {
        m_crossFader.unredirect(w);
    }
    m_glides.erase(it);
    effects->addRepaintFull();
}

qreal GeometryChangeModEffect::glideProgress(const Glide &glide) const
{
    return std::min(1.0, glide.time.elapsed() / m_glideDuration);
}

RectF GeometryChangeModEffect::glideRect(EffectWindow *w, const Glide &glide) const
{
    const qreal p = QEasingCurve(QEasingCurve::OutExpo).valueForProgress(glideProgress(glide));
    const RectF to = w->frameGeometry();
    const auto mix = [p](qreal a, qreal b) {
        return a + (b - a) * p;
    };
    return RectF(mix(glide.from.x(), to.x()), mix(glide.from.y(), to.y()),
                 mix(glide.from.width(), to.width()), mix(glide.from.height(), to.height()));
}

void GeometryChangeModEffect::paintWindow(const RenderTarget &renderTarget, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &deviceRegion, WindowPaintData &data)
{
    const auto it = m_glides.constFind(w);
    if (it != m_glides.constEnd() && !w->frameGeometry().isEmpty()) {
        const RectF rect = glideRect(w, *it);
        const RectF to = w->frameGeometry();
        data.translate(rect.x() - to.x(), rect.y() - to.y());
        data.setXScale(data.xScale() * rect.width() / to.width());
        data.setYScale(data.yScale() * rect.height() / to.height());
        data.setCrossFadeProgress(glideProgress(*it));
    }
    effects->paintWindow(renderTarget, viewport, w, mask, deviceRegion, data);
}

void GeometryChangeModEffect::drawWindow(const RenderTarget &renderTarget, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &deviceRegion, WindowPaintData &data)
{
    const auto it = m_glides.constFind(w);
    if (it != m_glides.constEnd() && it->crossFade) {
        m_crossFader.drawWindow(renderTarget, viewport, w, mask, deviceRegion, data);
    } else {
        OffscreenEffect::drawWindow(renderTarget, viewport, w, mask, deviceRegion, data);
    }
}

void GeometryChangeModEffect::postPaintScreen()
{
    if (!m_updateRegion.isEmpty()) {
        effects->addRepaint(m_updateRegion);
        m_updateRegion = Region();
    }

    // a snap can cross the whole screen, the region of the last shape is not enough then
    if (!windows.isEmpty()) {
        effects->addRepaintFull();
    }
    if (!m_glides.isEmpty()) {
        const auto gliding = m_glides.keys();
        for (EffectWindow *w : gliding) {
            if (glideProgress(m_glides[w]) >= 1.0) {
                stopGlide(w);
            }
        }
        effects->addRepaintFull();
    }

    // Call the next effect.
    effects->postPaintScreen();
}

void GeometryChangeModEffect::slotWindowAdded(EffectWindow *w)
{
    connect(w, &EffectWindow::windowStartUserMovedResized, this, &GeometryChangeModEffect::slotWindowStartUserMovedResized);
    connect(w, &EffectWindow::windowStepUserMovedResized, this, &GeometryChangeModEffect::slotWindowStepUserMovedResized);
    connect(w, &EffectWindow::windowFinishUserMovedResized, this, &GeometryChangeModEffect::slotWindowFinishUserMovedResized);
    connect(w, &EffectWindow::windowFrameGeometryChanged, this, &GeometryChangeModEffect::slotWindowFrameGeometryChanged);
    m_addedAt.insert(w, now());
    connect(w, &QObject::destroyed, this, [this, w]() {
        m_glides.remove(w);
        m_addedAt.remove(w);
        windows.remove(w);
    });
}

void GeometryChangeModEffect::slotWindowStartUserMovedResized(EffectWindow *w)
{
    if (w->isSpecialWindow()) {
        return;
    }
    if (originalActive()) {
        return;
    }

    if ((w->isUserMove() && m_moveWobble) || (w->isUserResize() && m_resizeWobble)) {
        startMovedResized(w);
    }
}

void GeometryChangeModEffect::slotWindowStepUserMovedResized(EffectWindow *w, const RectF &geometry)
{
    if (windows.contains(w)) {
        WindowWobblyInfos &wwi = windows[w];
        const RectF rect = w->frameGeometry();
        if (rect.y() != wwi.resize_original_rect.y()) {
            wwi.can_wobble_top = true;
        }
        if (rect.x() != wwi.resize_original_rect.x()) {
            wwi.can_wobble_left = true;
        }
        if (rect.right() != wwi.resize_original_rect.right()) {
            wwi.can_wobble_right = true;
        }
        if (rect.bottom() != wwi.resize_original_rect.bottom()) {
            wwi.can_wobble_bottom = true;
        }
        setVertexSnappingMode(RenderGeometry::VertexSnappingMode::None);
    }
}

void GeometryChangeModEffect::slotWindowFinishUserMovedResized(EffectWindow *w)
{
    if (windows.contains(w)) {
        WindowWobblyInfos &wwi = windows[w];
        wwi.status = Free;
        const RectF rect = w->frameGeometry();
        if (rect.y() != wwi.resize_original_rect.y()) {
            wwi.can_wobble_top = true;
        }
        if (rect.x() != wwi.resize_original_rect.x()) {
            wwi.can_wobble_left = true;
        }
        if (rect.right() != wwi.resize_original_rect.right()) {
            wwi.can_wobble_right = true;
        }
        if (rect.bottom() != wwi.resize_original_rect.bottom()) {
            wwi.can_wobble_bottom = true;
        }
    }
}

// Wobble into place when something other than the user moves or resizes a window,
// e.g. a tiling script.
void GeometryChangeModEffect::slotWindowFrameGeometryChanged(EffectWindow *w, const RectF &oldGeometry)
{
    if (w->isUserMove() || w->isUserResize() || w->isSpecialWindow() || w->isMinimized()
        || !w->isVisible() || !w->isOnCurrentDesktop() || effects->activeFullScreenEffect()
        || !(w->isNormalWindow() || w->isDialog() || w->isModal())) {
        return;
    }
    const QStringList classes = w->windowClass().split(QLatin1Char(' '));
    for (const QString &name : classes) {
        if (m_excludedClasses.contains(name)) {
            return;
        }
    }
    if (originalActive()) {
        return;
    }
    if (now() - m_addedAt.value(w) < 10 || oldGeometry.isEmpty() || oldGeometry == w->frameGeometry()) {
        return;
    }

    if (m_glide) {
        // a leftover drag wobble would move the window twice
        if (windows.remove(w)) {
            unredirect(w);
        }
        startGlide(w, oldGeometry);
        return;
    }
    stopGlide(w);

    // Start the grid at the old geometry; a window that still wobbles keeps its current shape.
    if (!windows.contains(w)) {
        WindowWobblyInfos new_wwi;
        initWobblyInfo(new_wwi, oldGeometry);
        windows[w] = new_wwi;
        redirect(w);
    }

    WindowWobblyInfos &wwi = windows[w];
    wwi.status = Free;
    wwi.speed = m_snapSpeed;
    // A far jump must not tear the window apart. A change of size needs at least that much room.
    const RectF to = w->frameGeometry();
    wwi.slackX = std::max(0.15 * to.width(), std::fabs(to.width() - oldGeometry.width()));
    wwi.slackY = std::max(0.15 * to.height(), std::fabs(to.height() - oldGeometry.height()));
    wwi.can_wobble_top = wwi.can_wobble_left = wwi.can_wobble_right = wwi.can_wobble_bottom = true;
    // Pull at a single point near the title bar, as if the window was grabbed there.
    // Pinning more points moves the window almost rigidly.
    wwi.constraint.fill(false);
    wwi.constraint[1] = true;
    setVertexSnappingMode(RenderGeometry::VertexSnappingMode::None);
    w->addRepaintFull();
    effects->addRepaintFull();
}

void GeometryChangeModEffect::startMovedResized(EffectWindow *w)
{
    stopGlide(w);
    if (!windows.contains(w)) {
        WindowWobblyInfos new_wwi;
        initWobblyInfo(new_wwi, w->frameGeometry());
        windows[w] = new_wwi;
        redirect(w);
    }

    WindowWobblyInfos &wwi = windows[w];
    wwi.status = Moving;
    wwi.speed = 1.0;
    wwi.slackX = wwi.slackY = 0.0;
    const RectF &rect = w->frameGeometry();

    qreal x_increment = rect.width() / (wwi.width - 1.0);
    qreal y_increment = rect.height() / (wwi.height - 1.0);

    Pair picked = {static_cast<qreal>(cursorPos().x()), static_cast<qreal>(cursorPos().y())};
    int indx = (picked.x - rect.x()) / x_increment + 0.5;
    int indy = (picked.y - rect.y()) / y_increment + 0.5;
    int pickedPointIndex = indy * wwi.width + indx;
    if (pickedPointIndex < 0) {
        qCDebug(KWIN_WOBBLYWINDOWS) << "Picked index == " << pickedPointIndex << " with (" << cursorPos().x() << "," << cursorPos().y() << ")";
        pickedPointIndex = 0;
    } else if (static_cast<unsigned int>(pickedPointIndex) > wwi.count - 1) {
        qCDebug(KWIN_WOBBLYWINDOWS) << "Picked index == " << pickedPointIndex << " with (" << cursorPos().x() << "," << cursorPos().y() << ")";
        pickedPointIndex = wwi.count - 1;
    }
#if defined VERBOSE_MODE
    qCDebug(KWIN_WOBBLYWINDOWS) << "Original Picked point -- x : " << picked.x << " - y : " << picked.y;
#endif
    wwi.constraint[pickedPointIndex] = true;

    if (w->isUserResize()) {
        // on a resize, do not allow any edges to wobble until it has been moved from
        // its original location
        wwi.can_wobble_top = wwi.can_wobble_left = wwi.can_wobble_right = wwi.can_wobble_bottom = false;
        wwi.resize_original_rect = w->frameGeometry();
    } else {
        wwi.can_wobble_top = wwi.can_wobble_left = wwi.can_wobble_right = wwi.can_wobble_bottom = true;
    }
}

void GeometryChangeModEffect::stepMovedResized(EffectWindow *w)
{
    RectF new_geometry = w->frameGeometry();
    if (!windows.contains(w)) {
        WindowWobblyInfos new_wwi;
        initWobblyInfo(new_wwi, new_geometry);
        windows[w] = new_wwi;
    }

    WindowWobblyInfos &wwi = windows[w];
    wwi.status = Free;

    RectF maximized_area = effects->clientArea(MaximizeArea, w);
    bool throb_direction_out = (new_geometry.top() == maximized_area.top() && new_geometry.bottom() == maximized_area.bottom()) || (new_geometry.left() == maximized_area.left() && new_geometry.right() == maximized_area.right());
    qreal magnitude = throb_direction_out ? 10 : -30; // a small throb out when maximized, a larger throb inwards when restored
    for (unsigned int j = 0; j < wwi.height; ++j) {
        for (unsigned int i = 0; i < wwi.width; ++i) {
            Pair v = {magnitude * (i / qreal(wwi.width - 1) - 0.5), magnitude * (j / qreal(wwi.height - 1) - 0.5)};
            wwi.velocity[j * wwi.width + i] = v;
        }
    }

    // constrain the middle of the window, so that any asymmetry won't cause it to drift off-center
    for (unsigned int j = 1; j < wwi.height - 1; ++j) {
        for (unsigned int i = 1; i < wwi.width - 1; ++i) {
            wwi.constraint[j * wwi.width + i] = true;
        }
    }
}

void GeometryChangeModEffect::initWobblyInfo(WindowWobblyInfos &wwi, RectF geometry) const
{
    wwi.count = 4 * 4;
    wwi.width = 4;
    wwi.height = 4;

    wwi.bezierWidth = m_xTessellation;
    wwi.bezierHeight = m_yTessellation;
    wwi.bezierCount = m_xTessellation * m_yTessellation;

    wwi.origin.resize(wwi.count);
    wwi.position.resize(wwi.count);
    wwi.velocity.resize(wwi.count);
    wwi.acceleration.resize(wwi.count);
    wwi.buffer.resize(wwi.count);
    wwi.constraint.resize(wwi.count);

    wwi.bezierSurface.resize(wwi.bezierCount);

    wwi.status = Moving;

    qreal x = geometry.x(), y = geometry.y();
    qreal width = geometry.width(), height = geometry.height();

    Pair initValue = {x, y};
    static const Pair nullPair = {0.0, 0.0};

    qreal x_increment = width / (wwi.width - 1.0);
    qreal y_increment = height / (wwi.height - 1.0);

    for (unsigned int j = 0; j < 4; ++j) {
        for (unsigned int i = 0; i < 4; ++i) {
            unsigned int idx = j * 4 + i;
            wwi.origin[idx] = initValue;
            wwi.position[idx] = initValue;
            wwi.velocity[idx] = nullPair;
            wwi.constraint[idx] = false;
            if (i != 4 - 2) { // x grid count - 2, i.e. not the last point
                initValue.x += x_increment;
            } else {
                initValue.x = width + x;
            }
            initValue.x = initValue.x;
        }
        initValue.x = x;
        initValue.x = initValue.x;
        if (j != 4 - 2) { // y grid count - 2, i.e. not the last point
            initValue.y += y_increment;
        } else {
            initValue.y = height + y;
        }
        initValue.y = initValue.y;
    }
}

GeometryChangeModEffect::Pair GeometryChangeModEffect::computeBezierPoint(const WindowWobblyInfos &wwi, Pair point) const
{
    const qreal tx = point.x;
    const qreal ty = point.y;

    // compute polynomial coeff

    qreal px[4];
    px[0] = (1 - tx) * (1 - tx) * (1 - tx);
    px[1] = 3 * (1 - tx) * (1 - tx) * tx;
    px[2] = 3 * (1 - tx) * tx * tx;
    px[3] = tx * tx * tx;

    qreal py[4];
    py[0] = (1 - ty) * (1 - ty) * (1 - ty);
    py[1] = 3 * (1 - ty) * (1 - ty) * ty;
    py[2] = 3 * (1 - ty) * ty * ty;
    py[3] = ty * ty * ty;

    Pair res = {0.0, 0.0};

    for (unsigned int j = 0; j < 4; ++j) {
        for (unsigned int i = 0; i < 4; ++i) {
            // this assume the grid is 4*4
            res.x += px[i] * py[j] * wwi.position[i + j * wwi.width].x;
            res.y += px[i] * py[j] * wwi.position[i + j * wwi.width].y;
        }
    }

    return res;
}

namespace
{

static inline void fixVectorBounds(GeometryChangeModEffect::Pair &vec, qreal min, qreal max)
{
    if (fabs(vec.x) < min) {
        vec.x = 0.0;
    } else if (fabs(vec.x) > max) {
        if (vec.x > 0.0) {
            vec.x = max;
        } else {
            vec.x = -max;
        }
    }

    if (fabs(vec.y) < min) {
        vec.y = 0.0;
    } else if (fabs(vec.y) > max) {
        if (vec.y > 0.0) {
            vec.y = max;
        } else {
            vec.y = -max;
        }
    }
}

#if defined COMPUTE_STATS
static inline void computeVectorBounds(GeometryChangeModEffect::Pair &vec, GeometryChangeModEffect::Pair &bound)
{
    if (fabs(vec.x) < bound.x) {
        bound.x = fabs(vec.x);
    } else if (fabs(vec.x) > bound.y) {
        bound.y = fabs(vec.x);
    }
    if (fabs(vec.y) < bound.x) {
        bound.x = fabs(vec.y);
    } else if (fabs(vec.y) > bound.y) {
        bound.y = fabs(vec.y);
    }
}
#endif

} // close the anonymous namespace

bool GeometryChangeModEffect::updateWindowWobblyDatas(EffectWindow *w, qreal time)
{
    RectF rect = w->frameGeometry();
    WindowWobblyInfos &wwi = windows[w];

    qreal x_length = rect.width() / (wwi.width - 1.0);
    qreal y_length = rect.height() / (wwi.height - 1.0);

#if defined VERBOSE_MODE
    qCDebug(KWIN_WOBBLYWINDOWS) << "time " << time;
    qCDebug(KWIN_WOBBLYWINDOWS) << "increment x " << x_length << " // y" << y_length;
#endif

    Pair origine = {rect.x(), rect.y()};

    for (unsigned int j = 0; j < wwi.height; ++j) {
        for (unsigned int i = 0; i < wwi.width; ++i) {
            wwi.origin[wwi.width * j + i] = origine;
            if (i != wwi.width - 2) {
                origine.x += x_length;
            } else {
                origine.x = rect.width() + rect.x();
            }
        }
        origine.x = rect.x();
        if (j != wwi.height - 2) {
            origine.y += y_length;
        } else {
            origine.y = rect.height() + rect.y();
        }
    }

    Pair neighbors[4];
    Pair acceleration;

    qreal acc_sum = 0.0;
    qreal vel_sum = 0.0;

    // compute acceleration, velocity and position for each point

    // for corners

    // top-left

    if (wwi.constraint[0]) {
        Pair window_pos = wwi.origin[0];
        Pair current_pos = wwi.position[0];
        Pair move = {window_pos.x - current_pos.x, window_pos.y - current_pos.y};
        Pair accel = {move.x * m_stiffness, move.y * m_stiffness};
        wwi.acceleration[0] = accel;
    } else {
        Pair &pos = wwi.position[0];
        neighbors[0] = wwi.position[1];
        neighbors[1] = wwi.position[wwi.width];

        acceleration.x = ((neighbors[0].x - pos.x) - x_length) * m_stiffness + (neighbors[1].x - pos.x) * m_stiffness;
        acceleration.y = ((neighbors[1].y - pos.y) - y_length) * m_stiffness + (neighbors[0].y - pos.y) * m_stiffness;

        acceleration.x /= 2;
        acceleration.y /= 2;

        wwi.acceleration[0] = acceleration;
    }

    // top-right

    if (wwi.constraint[wwi.width - 1]) {
        Pair window_pos = wwi.origin[wwi.width - 1];
        Pair current_pos = wwi.position[wwi.width - 1];
        Pair move = {window_pos.x - current_pos.x, window_pos.y - current_pos.y};
        Pair accel = {move.x * m_stiffness, move.y * m_stiffness};
        wwi.acceleration[wwi.width - 1] = accel;
    } else {
        Pair &pos = wwi.position[wwi.width - 1];
        neighbors[0] = wwi.position[wwi.width - 2];
        neighbors[1] = wwi.position[2 * wwi.width - 1];

        acceleration.x = (x_length - (pos.x - neighbors[0].x)) * m_stiffness + (neighbors[1].x - pos.x) * m_stiffness;
        acceleration.y = ((neighbors[1].y - pos.y) - y_length) * m_stiffness + (neighbors[0].y - pos.y) * m_stiffness;

        acceleration.x /= 2;
        acceleration.y /= 2;

        wwi.acceleration[wwi.width - 1] = acceleration;
    }

    // bottom-left

    if (wwi.constraint[wwi.width * (wwi.height - 1)]) {
        Pair window_pos = wwi.origin[wwi.width * (wwi.height - 1)];
        Pair current_pos = wwi.position[wwi.width * (wwi.height - 1)];
        Pair move = {window_pos.x - current_pos.x, window_pos.y - current_pos.y};
        Pair accel = {move.x * m_stiffness, move.y * m_stiffness};
        wwi.acceleration[wwi.width * (wwi.height - 1)] = accel;
    } else {
        Pair &pos = wwi.position[wwi.width * (wwi.height - 1)];
        neighbors[0] = wwi.position[wwi.width * (wwi.height - 1) + 1];
        neighbors[1] = wwi.position[wwi.width * (wwi.height - 2)];

        acceleration.x = ((neighbors[0].x - pos.x) - x_length) * m_stiffness + (neighbors[1].x - pos.x) * m_stiffness;
        acceleration.y = (y_length - (pos.y - neighbors[1].y)) * m_stiffness + (neighbors[0].y - pos.y) * m_stiffness;

        acceleration.x /= 2;
        acceleration.y /= 2;

        wwi.acceleration[wwi.width * (wwi.height - 1)] = acceleration;
    }

    // bottom-right

    if (wwi.constraint[wwi.count - 1]) {
        Pair window_pos = wwi.origin[wwi.count - 1];
        Pair current_pos = wwi.position[wwi.count - 1];
        Pair move = {window_pos.x - current_pos.x, window_pos.y - current_pos.y};
        Pair accel = {move.x * m_stiffness, move.y * m_stiffness};
        wwi.acceleration[wwi.count - 1] = accel;
    } else {
        Pair &pos = wwi.position[wwi.count - 1];
        neighbors[0] = wwi.position[wwi.count - 2];
        neighbors[1] = wwi.position[wwi.width * (wwi.height - 1) - 1];

        acceleration.x = (x_length - (pos.x - neighbors[0].x)) * m_stiffness + (neighbors[1].x - pos.x) * m_stiffness;
        acceleration.y = (y_length - (pos.y - neighbors[1].y)) * m_stiffness + (neighbors[0].y - pos.y) * m_stiffness;

        acceleration.x /= 2;
        acceleration.y /= 2;

        wwi.acceleration[wwi.count - 1] = acceleration;
    }

    // for borders

    // top border
    for (unsigned int i = 1; i < wwi.width - 1; ++i) {
        if (wwi.constraint[i]) {
            Pair window_pos = wwi.origin[i];
            Pair current_pos = wwi.position[i];
            Pair move = {window_pos.x - current_pos.x, window_pos.y - current_pos.y};
            Pair accel = {move.x * m_stiffness, move.y * m_stiffness};
            wwi.acceleration[i] = accel;
        } else {
            Pair &pos = wwi.position[i];
            neighbors[0] = wwi.position[i - 1];
            neighbors[1] = wwi.position[i + 1];
            neighbors[2] = wwi.position[i + wwi.width];

            acceleration.x = (x_length - (pos.x - neighbors[0].x)) * m_stiffness + ((neighbors[1].x - pos.x) - x_length) * m_stiffness + (neighbors[2].x - pos.x) * m_stiffness;
            acceleration.y = ((neighbors[2].y - pos.y) - y_length) * m_stiffness + (neighbors[0].y - pos.y) * m_stiffness + (neighbors[1].y - pos.y) * m_stiffness;

            acceleration.x /= 3;
            acceleration.y /= 3;

            wwi.acceleration[i] = acceleration;
        }
    }

    // bottom border
    for (unsigned int i = wwi.width * (wwi.height - 1) + 1; i < wwi.count - 1; ++i) {
        if (wwi.constraint[i]) {
            Pair window_pos = wwi.origin[i];
            Pair current_pos = wwi.position[i];
            Pair move = {window_pos.x - current_pos.x, window_pos.y - current_pos.y};
            Pair accel = {move.x * m_stiffness, move.y * m_stiffness};
            wwi.acceleration[i] = accel;
        } else {
            Pair &pos = wwi.position[i];
            neighbors[0] = wwi.position[i - 1];
            neighbors[1] = wwi.position[i + 1];
            neighbors[2] = wwi.position[i - wwi.width];

            acceleration.x = (x_length - (pos.x - neighbors[0].x)) * m_stiffness + ((neighbors[1].x - pos.x) - x_length) * m_stiffness + (neighbors[2].x - pos.x) * m_stiffness;
            acceleration.y = (y_length - (pos.y - neighbors[2].y)) * m_stiffness + (neighbors[0].y - pos.y) * m_stiffness + (neighbors[1].y - pos.y) * m_stiffness;

            acceleration.x /= 3;
            acceleration.y /= 3;

            wwi.acceleration[i] = acceleration;
        }
    }

    // left border
    for (unsigned int i = wwi.width; i < wwi.width * (wwi.height - 1); i += wwi.width) {
        if (wwi.constraint[i]) {
            Pair window_pos = wwi.origin[i];
            Pair current_pos = wwi.position[i];
            Pair move = {window_pos.x - current_pos.x, window_pos.y - current_pos.y};
            Pair accel = {move.x * m_stiffness, move.y * m_stiffness};
            wwi.acceleration[i] = accel;
        } else {
            Pair &pos = wwi.position[i];
            neighbors[0] = wwi.position[i + 1];
            neighbors[1] = wwi.position[i - wwi.width];
            neighbors[2] = wwi.position[i + wwi.width];

            acceleration.x = ((neighbors[0].x - pos.x) - x_length) * m_stiffness + (neighbors[1].x - pos.x) * m_stiffness + (neighbors[2].x - pos.x) * m_stiffness;
            acceleration.y = (y_length - (pos.y - neighbors[1].y)) * m_stiffness + ((neighbors[2].y - pos.y) - y_length) * m_stiffness + (neighbors[0].y - pos.y) * m_stiffness;

            acceleration.x /= 3;
            acceleration.y /= 3;

            wwi.acceleration[i] = acceleration;
        }
    }

    // right border
    for (unsigned int i = 2 * wwi.width - 1; i < wwi.count - 1; i += wwi.width) {
        if (wwi.constraint[i]) {
            Pair window_pos = wwi.origin[i];
            Pair current_pos = wwi.position[i];
            Pair move = {window_pos.x - current_pos.x, window_pos.y - current_pos.y};
            Pair accel = {move.x * m_stiffness, move.y * m_stiffness};
            wwi.acceleration[i] = accel;
        } else {
            Pair &pos = wwi.position[i];
            neighbors[0] = wwi.position[i - 1];
            neighbors[1] = wwi.position[i - wwi.width];
            neighbors[2] = wwi.position[i + wwi.width];

            acceleration.x = (x_length - (pos.x - neighbors[0].x)) * m_stiffness + (neighbors[1].x - pos.x) * m_stiffness + (neighbors[2].x - pos.x) * m_stiffness;
            acceleration.y = (y_length - (pos.y - neighbors[1].y)) * m_stiffness + ((neighbors[2].y - pos.y) - y_length) * m_stiffness + (neighbors[0].y - pos.y) * m_stiffness;

            acceleration.x /= 3;
            acceleration.y /= 3;

            wwi.acceleration[i] = acceleration;
        }
    }

    // for the inner points
    for (unsigned int j = 1; j < wwi.height - 1; ++j) {
        for (unsigned int i = 1; i < wwi.width - 1; ++i) {
            unsigned int index = i + j * wwi.width;

            if (wwi.constraint[index]) {
                Pair window_pos = wwi.origin[index];
                Pair current_pos = wwi.position[index];
                Pair move = {window_pos.x - current_pos.x, window_pos.y - current_pos.y};
                Pair accel = {move.x * m_stiffness, move.y * m_stiffness};
                wwi.acceleration[index] = accel;
            } else {
                Pair &pos = wwi.position[index];
                neighbors[0] = wwi.position[index - 1];
                neighbors[1] = wwi.position[index + 1];
                neighbors[2] = wwi.position[index - wwi.width];
                neighbors[3] = wwi.position[index + wwi.width];

                acceleration.x = ((neighbors[0].x - pos.x) - x_length) * m_stiffness + (x_length - (pos.x - neighbors[1].x)) * m_stiffness + (neighbors[2].x - pos.x) * m_stiffness + (neighbors[3].x - pos.x) * m_stiffness;
                acceleration.y = (y_length - (pos.y - neighbors[2].y)) * m_stiffness + ((neighbors[3].y - pos.y) - y_length) * m_stiffness + (neighbors[0].y - pos.y) * m_stiffness + (neighbors[1].y - pos.y) * m_stiffness;

                acceleration.x /= 4;
                acceleration.y /= 4;

                wwi.acceleration[index] = acceleration;
            }
        }
    }

    heightRingLinearMean(wwi.acceleration, wwi);

#if defined COMPUTE_STATS
    Pair accBound = {m_maxAcceleration, m_minAcceleration};
    Pair velBound = {m_maxVelocity, m_minVelocity};
#endif

    // compute the new velocity of each vertex.
    for (unsigned int i = 0; i < wwi.count; ++i) {
        Pair acc = wwi.acceleration[i];
        fixVectorBounds(acc, m_minAcceleration, m_maxAcceleration);

#if defined COMPUTE_STATS
        computeVectorBounds(acc, accBound);
#endif

        Pair &vel = wwi.velocity[i];
        vel.x = acc.x * time + vel.x * m_drag;
        vel.y = acc.y * time + vel.y * m_drag;

        acc_sum += fabs(acc.x) + fabs(acc.y);
    }

    heightRingLinearMean(wwi.velocity, wwi);

    // compute the new pos of each vertex.
    for (unsigned int i = 0; i < wwi.count; ++i) {
        Pair &pos = wwi.position[i];
        Pair &vel = wwi.velocity[i];

        fixVectorBounds(vel, m_minVelocity, m_maxVelocity);
#if defined COMPUTE_STATS
        computeVectorBounds(vel, velBound);
#endif

        pos.x += vel.x * time * m_move_factor;
        pos.y += vel.y * time * m_move_factor;

        vel_sum += fabs(vel.x) + fabs(vel.y);

#if defined VERBOSE_MODE
        if (wwi.constraint[i]) {
            qCDebug(KWIN_WOBBLYWINDOWS) << "Constraint point ** vel : " << vel.x << "," << vel.y << " ** move : " << vel.x * time << "," << vel.y * time;
        }
#endif
    }

    if (wwi.slackX > 0.0 && wwi.status != Moving) {
        const Pair pulled = wwi.position[1];
        for (unsigned int i = 0; i < wwi.count; ++i) {
            const qreal restX = pulled.x + wwi.origin[i].x - wwi.origin[1].x;
            const qreal restY = pulled.y + wwi.origin[i].y - wwi.origin[1].y;
            wwi.position[i].x = std::clamp(wwi.position[i].x, restX - wwi.slackX, restX + wwi.slackX);
            wwi.position[i].y = std::clamp(wwi.position[i].y, restY - wwi.slackY, restY + wwi.slackY);
        }
    }

    if (!wwi.can_wobble_top) {
        for (unsigned int i = 0; i < wwi.width; ++i) {
            for (unsigned j = 0; j < wwi.width - 1; ++j) {
                wwi.position[i + wwi.width * j].y = wwi.origin[i + wwi.width * j].y;
            }
        }
    }
    if (!wwi.can_wobble_bottom) {
        for (unsigned int i = wwi.width * (wwi.height - 1); i < wwi.count; ++i) {
            for (unsigned j = 0; j < wwi.width - 1; ++j) {
                wwi.position[i - wwi.width * j].y = wwi.origin[i - wwi.width * j].y;
            }
        }
    }
    if (!wwi.can_wobble_left) {
        for (unsigned int i = 0; i < wwi.count; i += wwi.width) {
            for (unsigned j = 0; j < wwi.width - 1; ++j) {
                wwi.position[i + j].x = wwi.origin[i + j].x;
            }
        }
    }
    if (!wwi.can_wobble_right) {
        for (unsigned int i = wwi.width - 1; i < wwi.count; i += wwi.width) {
            for (unsigned j = 0; j < wwi.width - 1; ++j) {
                wwi.position[i - j].x = wwi.origin[i - j].x;
            }
        }
    }

#if defined VERBOSE_MODE
#if defined COMPUTE_STATS
    qCDebug(KWIN_WOBBLYWINDOWS) << "Acceleration bounds (" << accBound.x << ", " << accBound.y << ")";
    qCDebug(KWIN_WOBBLYWINDOWS) << "Velocity bounds (" << velBound.x << ", " << velBound.y << ")";
#endif
    qCDebug(KWIN_WOBBLYWINDOWS) << "sum_acc : " << acc_sum << "  ***  sum_vel :" << vel_sum;
#endif

    // Let go of, the window eases towards its real shape. The thresholds below are about motion only,
    // so without this it could stop a few pixels off and jump when it is drawn normally again.
    qreal offset = 0.0;
    if (wwi.status != Moving) {
        const qreal pull = std::min(1.0, 0.004 * time);
        for (unsigned int i = 0; i < wwi.count; ++i) {
            Pair &pos = wwi.position[i];
            pos.x += (wwi.origin[i].x - pos.x) * pull;
            pos.y += (wwi.origin[i].y - pos.y) * pull;
            offset = std::max({offset, std::fabs(wwi.origin[i].x - pos.x), std::fabs(wwi.origin[i].y - pos.y)});
        }
    }

    wwi.wobblying = !(acc_sum < m_stopAcceleration && vel_sum < m_stopVelocity && offset < 0.5);
    if (wwi.status != Moving && !wwi.wobblying) {
        windows.remove(w);
        unredirect(w);
        if (windows.isEmpty()) {
            effects->addRepaintFull();
        }
        return false;
    } else if (!wwi.wobblying) {
        setVertexSnappingMode(RenderGeometry::VertexSnappingMode::Round);
    }

    return true;
}

void GeometryChangeModEffect::heightRingLinearMean(QList<Pair> &data, WindowWobblyInfos &wwi)
{
    Pair neighbors[8];

    // for corners

    // top-left
    {
        Pair &res = wwi.buffer[0];
        Pair vit = data[0];
        neighbors[0] = data[1];
        neighbors[1] = data[wwi.width];
        neighbors[2] = data[wwi.width + 1];

        res.x = (neighbors[0].x + neighbors[1].x + neighbors[2].x + 3.0 * vit.x) / 6.0;
        res.y = (neighbors[0].y + neighbors[1].y + neighbors[2].y + 3.0 * vit.y) / 6.0;
    }

    // top-right
    {
        Pair &res = wwi.buffer[wwi.width - 1];
        Pair vit = data[wwi.width - 1];
        neighbors[0] = data[wwi.width - 2];
        neighbors[1] = data[2 * wwi.width - 1];
        neighbors[2] = data[2 * wwi.width - 2];

        res.x = (neighbors[0].x + neighbors[1].x + neighbors[2].x + 3.0 * vit.x) / 6.0;
        res.y = (neighbors[0].y + neighbors[1].y + neighbors[2].y + 3.0 * vit.y) / 6.0;
    }

    // bottom-left
    {
        Pair &res = wwi.buffer[wwi.width * (wwi.height - 1)];
        Pair vit = data[wwi.width * (wwi.height - 1)];
        neighbors[0] = data[wwi.width * (wwi.height - 1) + 1];
        neighbors[1] = data[wwi.width * (wwi.height - 2)];
        neighbors[2] = data[wwi.width * (wwi.height - 2) + 1];

        res.x = (neighbors[0].x + neighbors[1].x + neighbors[2].x + 3.0 * vit.x) / 6.0;
        res.y = (neighbors[0].y + neighbors[1].y + neighbors[2].y + 3.0 * vit.y) / 6.0;
    }

    // bottom-right
    {
        Pair &res = wwi.buffer[wwi.count - 1];
        Pair vit = data[wwi.count - 1];
        neighbors[0] = data[wwi.count - 2];
        neighbors[1] = data[wwi.width * (wwi.height - 1) - 1];
        neighbors[2] = data[wwi.width * (wwi.height - 1) - 2];

        res.x = (neighbors[0].x + neighbors[1].x + neighbors[2].x + 3.0 * vit.x) / 6.0;
        res.y = (neighbors[0].y + neighbors[1].y + neighbors[2].y + 3.0 * vit.y) / 6.0;
    }

    // for borders

    // top border
    for (unsigned int i = 1; i < wwi.width - 1; ++i) {
        Pair &res = wwi.buffer[i];
        Pair vit = data[i];
        neighbors[0] = data[i - 1];
        neighbors[1] = data[i + 1];
        neighbors[2] = data[i + wwi.width];
        neighbors[3] = data[i + wwi.width - 1];
        neighbors[4] = data[i + wwi.width + 1];

        res.x = (neighbors[0].x + neighbors[1].x + neighbors[2].x + neighbors[3].x + neighbors[4].x + 5.0 * vit.x) / 10.0;
        res.y = (neighbors[0].y + neighbors[1].y + neighbors[2].y + neighbors[3].y + neighbors[4].y + 5.0 * vit.y) / 10.0;
    }

    // bottom border
    for (unsigned int i = wwi.width * (wwi.height - 1) + 1; i < wwi.count - 1; ++i) {
        Pair &res = wwi.buffer[i];
        Pair vit = data[i];
        neighbors[0] = data[i - 1];
        neighbors[1] = data[i + 1];
        neighbors[2] = data[i - wwi.width];
        neighbors[3] = data[i - wwi.width - 1];
        neighbors[4] = data[i - wwi.width + 1];

        res.x = (neighbors[0].x + neighbors[1].x + neighbors[2].x + neighbors[3].x + neighbors[4].x + 5.0 * vit.x) / 10.0;
        res.y = (neighbors[0].y + neighbors[1].y + neighbors[2].y + neighbors[3].y + neighbors[4].y + 5.0 * vit.y) / 10.0;
    }

    // left border
    for (unsigned int i = wwi.width; i < wwi.width * (wwi.height - 1); i += wwi.width) {
        Pair &res = wwi.buffer[i];
        Pair vit = data[i];
        neighbors[0] = data[i + 1];
        neighbors[1] = data[i - wwi.width];
        neighbors[2] = data[i + wwi.width];
        neighbors[3] = data[i - wwi.width + 1];
        neighbors[4] = data[i + wwi.width + 1];

        res.x = (neighbors[0].x + neighbors[1].x + neighbors[2].x + neighbors[3].x + neighbors[4].x + 5.0 * vit.x) / 10.0;
        res.y = (neighbors[0].y + neighbors[1].y + neighbors[2].y + neighbors[3].y + neighbors[4].y + 5.0 * vit.y) / 10.0;
    }

    // right border
    for (unsigned int i = 2 * wwi.width - 1; i < wwi.count - 1; i += wwi.width) {
        Pair &res = wwi.buffer[i];
        Pair vit = data[i];
        neighbors[0] = data[i - 1];
        neighbors[1] = data[i - wwi.width];
        neighbors[2] = data[i + wwi.width];
        neighbors[3] = data[i - wwi.width - 1];
        neighbors[4] = data[i + wwi.width - 1];

        res.x = (neighbors[0].x + neighbors[1].x + neighbors[2].x + neighbors[3].x + neighbors[4].x + 5.0 * vit.x) / 10.0;
        res.y = (neighbors[0].y + neighbors[1].y + neighbors[2].y + neighbors[3].y + neighbors[4].y + 5.0 * vit.y) / 10.0;
    }

    // for the inner points
    for (unsigned int j = 1; j < wwi.height - 1; ++j) {
        for (unsigned int i = 1; i < wwi.width - 1; ++i) {
            unsigned int index = i + j * wwi.width;

            Pair &res = wwi.buffer[index];
            Pair &vit = data[index];
            neighbors[0] = data[index - 1];
            neighbors[1] = data[index + 1];
            neighbors[2] = data[index - wwi.width];
            neighbors[3] = data[index + wwi.width];
            neighbors[4] = data[index - wwi.width - 1];
            neighbors[5] = data[index - wwi.width + 1];
            neighbors[6] = data[index + wwi.width - 1];
            neighbors[7] = data[index + wwi.width + 1];

            res.x = (neighbors[0].x + neighbors[1].x + neighbors[2].x + neighbors[3].x + neighbors[4].x + neighbors[5].x + neighbors[6].x + neighbors[7].x + 8.0 * vit.x) / 16.0;
            res.y = (neighbors[0].y + neighbors[1].y + neighbors[2].y + neighbors[3].y + neighbors[4].y + neighbors[5].y + neighbors[6].y + neighbors[7].y + 8.0 * vit.y) / 16.0;
        }
    }

    auto tmp = data;
    data = wwi.buffer;
    wwi.buffer = tmp;
}

bool GeometryChangeModEffect::isActive() const
{
    return !windows.isEmpty() || !m_glides.isEmpty();
}

qreal GeometryChangeModEffect::stiffness() const
{
    return m_stiffness;
}

qreal GeometryChangeModEffect::drag() const
{
    return m_drag;
}

qreal GeometryChangeModEffect::moveFactor() const
{
    return m_move_factor;
}

qreal GeometryChangeModEffect::xTessellation() const
{
    return m_xTessellation;
}

qreal GeometryChangeModEffect::yTessellation() const
{
    return m_yTessellation;
}

qreal GeometryChangeModEffect::minVelocity() const
{
    return m_minVelocity;
}

qreal GeometryChangeModEffect::maxVelocity() const
{
    return m_maxVelocity;
}

qreal GeometryChangeModEffect::stopVelocity() const
{
    return m_stopVelocity;
}

qreal GeometryChangeModEffect::minAcceleration() const
{
    return m_minAcceleration;
}

qreal GeometryChangeModEffect::maxAcceleration() const
{
    return m_maxAcceleration;
}

qreal GeometryChangeModEffect::stopAcceleration() const
{
    return m_stopAcceleration;
}

bool GeometryChangeModEffect::isMoveWobble() const
{
    return m_moveWobble;
}

bool GeometryChangeModEffect::isResizeWobble() const
{
    return m_resizeWobble;
}

} // namespace KWin

#include "moc_wobblywindows.cpp"
