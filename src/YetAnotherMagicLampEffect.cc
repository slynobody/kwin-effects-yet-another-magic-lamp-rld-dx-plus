/*
 * Copyright (C) 2018 Vlad Zagorodniy <vladzzag@gmail.com>
 * Copyright (C) 2026 Roy Bock <koryboc@hotmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Own
#include "YetAnotherMagicLampEffect.h"
#include "Model.h"
#include "kwincompat.h"

// Auto-generated
#include "YetAnotherMagicLampConfig.h"

// kwineffects
#include <core/renderviewport.h>

// Qt
#include <QTimer>

// std
#include <cmath>

// Returns which screen edge a dock panel is closest to.
static Direction dockEdge(KWin::EffectWindow* dock)
{
    KWin::LogicalOutput* screen = KWin::effects->screenAt(
        dock->frameGeometry().center().toPoint());
    const QRectF screenRect = KWinCompat::fullScreenArea(KWin::effects, screen);
    const QPointF c = dock->frameGeometry().center();

    const qreal l = qAbs(c.x() - screenRect.left());
    const qreal t = qAbs(c.y() - screenRect.top());
    const qreal r = qAbs(screenRect.right() - c.x());
    const qreal b = qAbs(screenRect.bottom() - c.y());
    const qreal m = qMin(qMin(l, t), qMin(r, b));

    if (qFuzzyCompare(l, m))
        return Direction::Left;
    if (qFuzzyCompare(t, m))
        return Direction::Top;
    if (qFuzzyCompare(r, m))
        return Direction::Right;
    return Direction::Bottom;
}

// Returns the icon geometry on the screen that contains the window's center.
// When iconGeometry() points to a panel on a different screen (race condition
// with multiple task managers writing _NET_WM_ICON_GEOMETRY), the icon is
// remapped to the correct screen.
//
// Screen identity is determined via dock window pointers (always in global
// coordinates) rather than screenAt(iconRect.center()), which is unreliable
// when iconGeometry() uses screen-local coordinates (as on Wayland).
// When the target screen has multiple panels, the panel on the same screen
// edge as the source panel is preferred (picks task bar over status bar).
// Position is translated by the screen-origin offset so that an icon at local
// position (x, y) within the source panel maps to the same local position in
// the target panel — exact for identical panel layouts, reasonable otherwise.
static QRectF resolveIconGeometry(KWin::EffectWindow* w)
{
    const QRectF iconRect = w->iconGeometry();

    // Window center determines the authoritative screen (robust against decorations
    // extending a few pixels into an adjacent screen).
    KWin::LogicalOutput* primaryScreen = KWin::effects->screenAt(
        w->frameGeometry().center().toPoint());
    if (!primaryScreen) {
        return iconRect;
    }

    // Find which dock (panel) the iconGeometry falls into.
    // Dock frameGeometry is always in global coordinates, making this reliable
    // regardless of whether iconGeometry itself uses global or screen-local coords.
    KWin::EffectWindow* sourceDock = nullptr;
    for (KWin::EffectWindow* candidate : KWin::effects->stackingOrder()) {
        if (!candidate->isDock()) {
            continue;
        }
        // Use intersects, not contains: Plasma sometimes publishes icon geometry
        // slightly larger than the panel (KDE's own Magic Lamp has the same note).
        if (candidate->frameGeometry().intersects(iconRect)) {
            sourceDock = candidate;
            break;
        }
    }

    // If the dock containing the icon is already on the primary screen, the
    // iconGeometry is correct — use it directly.
    if (sourceDock) {
        KWin::LogicalOutput* sourceDockScreen = KWin::effects->screenAt(
            sourceDock->frameGeometry().center().toPoint());
        if (sourceDockScreen == primaryScreen) {
            return iconRect;
        }
    }

    // Icon is on the wrong screen. Find the best-matching dock on primaryScreen:
    // prefer the dock on the same edge as the source (so we pick the task bar,
    // not an unrelated status bar on screens with multiple panels).
    Direction preferredEdge = Direction::Bottom;
    if (sourceDock) {
        KWin::LogicalOutput* srcScreen = KWin::effects->screenAt(
            sourceDock->frameGeometry().center().toPoint());
        const QRectF srcRect = KWinCompat::fullScreenArea(KWin::effects, srcScreen);
        const QRectF tgtRect = KWinCompat::fullScreenArea(KWin::effects, primaryScreen);

        const auto closestEdge = [](const QRectF& rect, const QPointF& p) -> Direction {
            const qreal l = qAbs(p.x() - rect.left());
            const qreal t = qAbs(p.y() - rect.top());
            const qreal r = qAbs(rect.right() - p.x());
            const qreal b = qAbs(rect.bottom() - p.y());
            const qreal m = qMin(qMin(l, t), qMin(r, b));
            if (qFuzzyCompare(l, m))
                return Direction::Left;
            if (qFuzzyCompare(t, m))
                return Direction::Top;
            if (qFuzzyCompare(r, m))
                return Direction::Right;
            return Direction::Bottom;
        };
        const auto opposite = [](Direction d) -> Direction {
            switch (d) {
            case Direction::Top:
                return Direction::Bottom;
            case Direction::Bottom:
                return Direction::Top;
            case Direction::Left:
                return Direction::Right;
            default:
                return Direction::Left;
            }
        };

        const Direction srcFacingEdge = closestEdge(srcRect, tgtRect.center());
        const Direction tgtFacingEdge = closestEdge(tgtRect, srcRect.center());
        const Direction sourceDockEdge = dockEdge(sourceDock);
        preferredEdge = (sourceDockEdge == srcFacingEdge) ? tgtFacingEdge : opposite(tgtFacingEdge);
    }

    KWin::EffectWindow* targetDock = nullptr;
    KWin::EffectWindow* fallbackDock = nullptr;
    for (KWin::EffectWindow* candidate : KWin::effects->stackingOrder()) {
        if (!candidate->isDock()) {
            continue;
        }
        if (KWin::effects->screenAt(candidate->frameGeometry().center().toPoint()) != primaryScreen) {
            continue;
        }
        if (dockEdge(candidate) == preferredEdge) {
            targetDock = candidate;
            break;
        }
        if (!fallbackDock) {
            fallbackDock = candidate;
        }
    }
    if (!targetDock) {
        targetDock = fallbackDock;
    }
    if (!targetDock) {
        // No visible panel on this screen (e.g. auto-hidden). Plasma's icon
        // geometry may point anywhere, possibly near the cursor, so use the
        // bottom-center of the window's screen instead of the raw rect.
        const QRectF scr = KWinCompat::fullScreenArea(KWin::effects, primaryScreen);
        return QRectF(scr.center().x() - iconRect.width() / 2,
            scr.bottom() - iconRect.height(),
            iconRect.width(), iconRect.height());
    }

    // Translate the icon by the offset between the two screens' origins so that
    // a button at local position (lx, ly) within the source panel appears at the
    // same local position within the target panel.
    // Falls back to dock center when sourceDock is unknown.
    if (!sourceDock) {
        const QRectF tgt = targetDock->frameGeometry();
        return QRectF(tgt.center().x() - iconRect.width() / 2,
            tgt.center().y() - iconRect.height() / 2,
            iconRect.width(), iconRect.height());
    }

    KWin::LogicalOutput* sourceDockScreen = KWin::effects->screenAt(
        sourceDock->frameGeometry().center().toPoint());
    const QRectF srcScreenRect = KWinCompat::fullScreenArea(KWin::effects, sourceDockScreen);
    const QRectF tgtScreenRect = KWinCompat::fullScreenArea(KWin::effects, primaryScreen);

    const QPointF screenOffset = tgtScreenRect.topLeft() - srcScreenRect.topLeft();
    const QRectF translatedRect = iconRect.translated(screenOffset);

    // Clamp to the target dock so the icon stays within the panel.
    const QRectF tgt = targetDock->frameGeometry();
    const qreal cx = qBound(tgt.left() + iconRect.width() / 2,
        translatedRect.center().x(),
        tgt.right() - iconRect.width() / 2);
    const qreal cy = qBound(tgt.top() + iconRect.height() / 2,
        translatedRect.center().y(),
        tgt.bottom() - iconRect.height() / 2);
    return QRectF(cx - iconRect.width() / 2, cy - iconRect.height() / 2,
        iconRect.width(), iconRect.height());
}

enum ShapeCurve {
    Linear = 0,
    Quad = 1,
    Cubic = 2,
    Quart = 3,
    Quint = 4,
    Sine = 5,
    Circ = 6,
    Bounce = 7,
    Bezier = 8
};

YetAnotherMagicLampEffect::YetAnotherMagicLampEffect()
{
    // Better Blur DX mesh-provider handshake. Same pattern as
    // WobblyWindowsEffect: the provider struct is owned by the effect and the
    // static callback receives the effect back through `context`.
    m_meshProvider.apiVersion = BetterBlurDxApi::Version;
    m_meshProvider.structSize = sizeof(BetterBlurDxApi::MeshProvider);
    m_meshProvider.context = reinterpret_cast<quintptr>(this);
    m_meshProvider.buildMesh = &YetAnotherMagicLampEffect::buildMesh;

    reconfigure(ReconfigureAll);

    for (KWin::EffectWindow* w : KWin::effects->stackingOrder()) {
        slotWindowAdded(w);
    }

    connect(KWin::effects, &KWin::EffectsHandler::windowAdded,
        this, &YetAnotherMagicLampEffect::slotWindowAdded);
    connect(KWin::effects, &KWin::EffectsHandler::windowDeleted,
        this, &YetAnotherMagicLampEffect::slotWindowDeleted);
    connect(KWin::effects, &KWin::EffectsHandler::activeFullScreenEffectChanged,
        this, &YetAnotherMagicLampEffect::slotActiveFullScreenEffectChanged);
}

YetAnotherMagicLampEffect::~YetAnotherMagicLampEffect()
{
    // Plugin reload can destroy the effect while an animation is still running.
    // RequestRole contains a pointer to m_meshProvider; clear it BEFORE this
    // object dies so Better Blur DX can never invoke a stale mesh callback.
    const auto windows = m_animations.keys();
    for (KWin::EffectWindow* w : windows) {
        if (w) {
            clearMeshRequest(w);
            unredirect(w);
        }
    }
    m_animations.clear();
}

void YetAnotherMagicLampEffect::reconfigure(ReconfigureFlags flags)
{
    Q_UNUSED(flags)

    YetAnotherMagicLampConfig::self()->read();

    QEasingCurve curve;
    const auto shapeCurve = static_cast<ShapeCurve>(YetAnotherMagicLampConfig::shapeCurve());
    switch (shapeCurve) {
    case ShapeCurve::Linear:
        curve.setType(QEasingCurve::Linear);
        break;

    case ShapeCurve::Quad:
        curve.setType(QEasingCurve::InOutQuad);
        break;

    case ShapeCurve::Cubic:
        curve.setType(QEasingCurve::InOutCubic);
        break;

    case ShapeCurve::Quart:
        curve.setType(QEasingCurve::InOutQuart);
        break;

    case ShapeCurve::Quint:
        curve.setType(QEasingCurve::InOutQuint);
        break;

    case ShapeCurve::Sine:
        curve.setType(QEasingCurve::InOutSine);
        break;

    case ShapeCurve::Circ:
        curve.setType(QEasingCurve::InOutCirc);
        break;

    case ShapeCurve::Bounce:
        curve.setType(QEasingCurve::InOutBounce);
        break;

    case ShapeCurve::Bezier:
        // With the cubic bezier curve, "0" corresponds to the furtherst edge
        // of a window, "1" corresponds to the closest edge.
        curve.setType(QEasingCurve::BezierSpline);
        curve.addCubicBezierSegment(
            QPointF(0.3, 0.0),
            QPointF(0.7, 1.0),
            QPointF(1.0, 1.0));
        break;
    default:
        // Fallback to the sine curve.
        curve.setType(QEasingCurve::InOutSine);
        break;
    }
    m_modelParameters.shapeCurve = curve;

    const auto baseDuration = KWinCompat::toMilliseconds(
        animationTime<YetAnotherMagicLampConfig>(std::chrono::milliseconds(300)));
    const auto configuredSquashDuration = YetAnotherMagicLampConfig::squashDuration();
    m_modelParameters.squashDuration = configuredSquashDuration > 0
        ? std::chrono::milliseconds(configuredSquashDuration)
        : baseDuration;
    const auto configuredStretchDuration = YetAnotherMagicLampConfig::stretchDuration();
    m_modelParameters.stretchDuration = configuredStretchDuration > 0
        ? std::chrono::milliseconds(configuredStretchDuration)
        : std::chrono::milliseconds(qMax(qRound(baseDuration.count() * 0.7), 1));
    const auto configuredUnminimizeStretchDuration = YetAnotherMagicLampConfig::unminimizeStretchDuration();
    m_modelParameters.unminimizeStretchDuration = configuredUnminimizeStretchDuration > 0
        ? std::chrono::milliseconds(configuredUnminimizeStretchDuration)
        : m_modelParameters.stretchDuration;
    const auto configuredBumpDuration = YetAnotherMagicLampConfig::bumpDuration();
    m_modelParameters.bumpDuration = configuredBumpDuration > 0
        ? std::chrono::milliseconds(configuredBumpDuration)
        : baseDuration;
    m_modelParameters.shapeFactor = YetAnotherMagicLampConfig::initialShapeFactor();

    // Speed profile of the flight. The timeline runs backwards for
    // unminimize, so "accelerate into the icon" also means "leave it fast,
    // then slow down" on the way out.
    QEasingCurve motion;
    switch (YetAnotherMagicLampConfig::motion()) {
    case 1: // accelerate into the icon, like being sucked in
        motion.setType(QEasingCurve::InQuad);
        break;
    case 2: // smooth start and end
        motion.setType(QEasingCurve::InOutCubic);
        break;
    case 3: // fast start, gentle arrival
        motion.setType(QEasingCurve::OutCubic);
        break;
    case 4: // anticipate: a small pull back first
        motion.setType(QEasingCurve::InBack);
        motion.setOvershoot(1.2);
        break;
    default: // 0: even speed (classic)
        motion.setType(QEasingCurve::Linear);
        break;
    }
    m_modelParameters.motionCurve = motion;
    m_modelParameters.spring = qBound(0, YetAnotherMagicLampConfig::spring(), 100) / 100.0;
    m_modelParameters.settleDuration = std::chrono::milliseconds(qRound(350 + 250 * m_modelParameters.spring));
    m_modelParameters.fade = qBound(0, YetAnotherMagicLampConfig::fade(), 100) / 100.0;
    m_modelParameters.wave = qBound(0, YetAnotherMagicLampConfig::wave(), 100) / 100.0;
    m_modelParameters.neckCurve = qBound(-100, YetAnotherMagicLampConfig::neckCurve(), 100) / 100.0;
    m_modelParameters.bumpDistance = YetAnotherMagicLampConfig::maxBumpDistance();

    m_gridResolution = YetAnotherMagicLampConfig::gridResolution();
}

#ifdef KWIN_PREPAINT_HAS_PRESENT_TIME
void YetAnotherMagicLampEffect::prePaintScreen(KWin::ScreenPrePaintData& data, std::chrono::milliseconds presentTime)
{
    for (MagicLampAnimationData& animData : m_animations) {
        animData.model.advance(presentTime);
    }

    data.mask |= PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS;

    KWinCompat::prePaintScreen(KWin::effects, data, presentTime);
}

void YetAnotherMagicLampEffect::prePaintWindow(KWin::RenderView* view, KWin::EffectWindow* w, KWin::WindowPrePaintData& data, std::chrono::milliseconds presentTime)
{
    if (m_animations.contains(w)) {
        data.mask |= PAINT_WINDOW_TRANSFORMED;
    }
    KWinCompat::prePaintWindow(KWin::effects, view, w, data, presentTime);
}
#else
void YetAnotherMagicLampEffect::prePaintScreen(KWin::ScreenPrePaintData& data)
{
    const auto presentTime = KWinCompat::monotonicTimestamp();
    for (MagicLampAnimationData& animData : m_animations) {
        animData.model.advance(presentTime);
    }

    data.mask |= PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS;

    KWinCompat::prePaintScreen(KWin::effects, data, presentTime);
}

void YetAnotherMagicLampEffect::prePaintWindow(KWin::RenderView* view, KWin::EffectWindow* w, KWin::WindowPrePaintData& data)
{
    if (m_animations.contains(w)) {
        data.mask |= PAINT_WINDOW_TRANSFORMED;
    }
    KWinCompat::prePaintWindow(KWin::effects, view, w, data, KWinCompat::monotonicTimestamp());
}
#endif

void YetAnotherMagicLampEffect::postPaintScreen()
{
    for (auto it = m_animations.begin(); it != m_animations.end();) {
        if (it->model.done()) {
            // Release the provider handoff together with the animation;
            // leaving RequestRole set would make Better Blur DX keep routing
            // this window through the (now stale) mesh path.
            clearMeshRequest(it.key());
            unredirect(it.key());
            it = m_animations.erase(it);
        } else {
            ++it;
        }
    }

    KWin::effects->addRepaintFull();
    KWin::effects->postPaintScreen();
}

YetAnotherMagicLampEffect::PaintWindowResult YetAnotherMagicLampEffect::paintWindow(const KWin::RenderTarget& renderTarget,
    const KWin::RenderViewport& viewport,
    KWin::EffectWindow* w, int mask,
    const KWin::Region& region,
    KWin::WindowPaintData& data)
{
    const KWin::Region* paintRegion = &region;
    KWin::Region clip;
    auto it = m_animations.constFind(w);
    if (it != m_animations.constEnd()) {
        if (it->model.needsClip()) {
            const KWin::Region clipLogical(it->model.clipRegion());
            clip = viewport.mapToDeviceCoordinatesAligned(clipLogical);
            paintRegion = &clip;
        }
        const qreal opacity = it->model.opacity();
        if (opacity < 1.0) {
            data.multiplyOpacity(opacity); // "fade" option
        }
    }
    return KWin::effects->paintWindow(renderTarget, viewport, w, mask, *paintRegion, data);
}

void YetAnotherMagicLampEffect::apply(KWin::EffectWindow* window, int mask, KWin::WindowPaintData& data, KWin::WindowQuadList& quads)
{
    Q_UNUSED(mask)
    Q_UNUSED(data)

    auto it = m_animations.constFind(window);
    if (it == m_animations.constEnd()) {
        return;
    }

    quads = quads.makeGrid(m_gridResolution);
    (*it).model.apply(quads);
}

bool YetAnotherMagicLampEffect::isActive() const
{
    return !m_animations.isEmpty();
}

bool YetAnotherMagicLampEffect::supported()
{
    if (!KWin::effects->animationsSupported()) {
        return false;
    }
    if (KWin::effects->isOpenGLCompositing()) {
        return true;
    }
    return false;
}

void YetAnotherMagicLampEffect::publishMeshRequest(KWin::EffectWindow* w)
{
    if (!w) {
        return;
    }
    // Same contract as Better Wobbly Windows: clear the short-lived result
    // role, then publish the provider. suppressDefaultComposite=true and
    // requireFreshCache=true, exactly like the documented v1 handoff.
    w->setData(BetterBlurDxApi::ResultRole, QVariant());
    w->setData(BetterBlurDxApi::RequestRole,
        BetterBlurDxApi::makeRequest(&m_meshProvider, true, true));
}

void YetAnotherMagicLampEffect::clearMeshRequest(KWin::EffectWindow* w)
{
    if (!w) {
        return;
    }
    w->setData(BetterBlurDxApi::RequestRole, QVariant());
    w->setData(BetterBlurDxApi::ResultRole, QVariant());
}

bool YetAnotherMagicLampEffect::buildMesh(quintptr context,
    const BetterBlurDxApi::MeshBuildInput* input,
    BetterBlurDxApi::MeshView* output)
{
    if (!context || !input || !output || input->renderScale <= 0.0
        || input->textureWidth <= 0 || input->textureHeight <= 0) {
        return false;
    }

    auto* effect = reinterpret_cast<YetAnotherMagicLampEffect*>(context);
    auto* w = reinterpret_cast<KWin::EffectWindow*>(input->effectWindow);
    auto* data = reinterpret_cast<KWin::WindowPaintData*>(input->windowPaintData);
    if (!effect || !w || !data) {
        return false;
    }

    const auto it = effect->m_animations.constFind(w);
    if (it == effect->m_animations.constEnd()) {
        return false;
    }

    // Build the SAME grid over the window that apply() deforms, so the blur
    // mesh follows the lamp deformation exactly. Quads live in window-local
    // logical coordinates (0..width, 0..height), like Model::apply expects.
    const qreal width = std::max<qreal>(1.0, w->width());
    const qreal height = std::max<qreal>(1.0, w->height());

    KWin::WindowQuad base;
    base[0] = KWin::WindowVertex(QPointF(0.0, 0.0), QPointF(0.0, 0.0));
    base[1] = KWin::WindowVertex(QPointF(width, 0.0), QPointF(1.0, 0.0));
    base[2] = KWin::WindowVertex(QPointF(width, height), QPointF(1.0, 1.0));
    base[3] = KWin::WindowVertex(QPointF(0.0, height), QPointF(0.0, 1.0));

    KWin::WindowQuadList grid;
    grid.append(base);
    grid = grid.makeGrid(effect->m_gridResolution);

    KWin::WindowQuadList originalQuads = grid;
    KWin::WindowQuadList quads = grid;
    it->model.apply(quads);

    const long quadCount = std::min(quads.count(), originalQuads.count());
    if (quadCount <= 0) {
        return false;
    }

    const qreal scale = input->renderScale;
    const qreal windowLogicalX = w->x() + data->xTranslation();
    const qreal windowLogicalY = w->y() + data->yTranslation();

    auto& vertices = effect->m_meshVertices;
    vertices.clear();
    vertices.reserve(static_cast<size_t>(quadCount) * 6);

    const auto writeVertex = [&](const KWin::WindowVertex& deformed, const KWin::WindowVertex& original) {
        const qreal deformedLogicalX = windowLogicalX + deformed.x() * data->xScale();
        const qreal deformedLogicalY = windowLogicalY + deformed.y() * data->yScale();
        const qreal sourceLogicalX = windowLogicalX + original.x() * data->xScale();
        const qreal sourceLogicalY = windowLogicalY + original.y() * data->yScale();

        BetterBlurDxApi::MeshVertex vertex;
        vertex.x = static_cast<float>(deformedLogicalX * scale);
        vertex.y = static_cast<float>(deformedLogicalY * scale);
        vertex.cacheX = static_cast<float>(sourceLogicalX - input->cacheOriginX);
        vertex.cacheY = static_cast<float>(sourceLogicalY - input->cacheOriginY);
        vertices.push_back(vertex);
    };

    // Two triangles per quad, same winding as the Better Wobbly provider:
    // (0,2,3) and (0,1,2).
    for (int qi = 0; qi < quadCount; ++qi) {
        const KWin::WindowQuad& quad = quads[qi];
        const KWin::WindowQuad& original = originalQuads[qi];
        writeVertex(quad[0], original[0]);
        writeVertex(quad[2], original[2]);
        writeVertex(quad[3], original[3]);
        writeVertex(quad[0], original[0]);
        writeVertex(quad[1], original[1]);
        writeVertex(quad[2], original[2]);
    }

    output->vertices = vertices.data();
    output->vertexCount = static_cast<int>(vertices.size());
    // Pass the model's fade so the deformed blur fades in sync with the window.
    output->opacity = static_cast<float>(qBound(0.0, it->model.opacity(), 1.0));

    return output->vertices && output->vertexCount > 0 && output->opacity > 0.0f;
}

void YetAnotherMagicLampEffect::slotWindowAdded(KWin::EffectWindow* w)
{
    connect(w, &KWin::EffectWindow::minimizedChanged,
        this, &YetAnotherMagicLampEffect::slotMinimizedChanged);
}

void YetAnotherMagicLampEffect::slotMinimizedChanged(KWin::EffectWindow* w)
{
    if (w->isMinimized()) {
        startMinimize(w);
    } else {
        startUnminimize(w);
    }
}

void YetAnotherMagicLampEffect::startMinimize(KWin::EffectWindow* w)
{
    if (KWin::effects->activeFullScreenEffect()) {
        return;
    }

    const QRectF iconRect = w->iconGeometry();
    if (!iconRect.isValid()) {
        // On Wayland secondary screens the Plasma taskbar sets iconGeometry
        // asynchronously (after QML layout). Keep the window visible and retry
        // once the geometry arrives.
        if (m_pendingMinimize.contains(w)) {
            return;
        }
        // Give up after ~1.5 s so the window is never stuck visible forever;
        // it then minimizes without animation.
        constexpr int maxMinimizeRetries = 10;
        int& retries = m_minimizeRetries[w];
        if (retries >= maxMinimizeRetries) {
            m_minimizeRetries.remove(w);
            return;
        }
        ++retries;
        m_pendingMinimize[w] = KWin::EffectWindowVisibleRef(w, KWin::EffectWindow::PAINT_DISABLED_BY_MINIMIZE);
        QPointer<KWin::EffectWindow> weakRef(w);
        QTimer::singleShot(150, this, [this, weakRef]() {
            KWin::EffectWindow* win = weakRef.data();
            m_pendingMinimize.remove(win);
            if (win && win->isMinimized()) {
                startMinimize(win);
            } else {
                m_minimizeRetries.remove(win);
            }
        });
        return;
    }

    m_minimizeRetries.remove(w);
    MagicLampAnimationData& animData = m_animations[w];
    animData.model.setWindow(w);
    animData.model.setParameters(m_modelParameters);
    animData.model.setIconGeometry(resolveIconGeometry(w));
    animData.model.start(Model::AnimationKind::Minimize);
    animData.visibleRef = KWin::EffectWindowVisibleRef(w, KWin::EffectWindow::PAINT_DISABLED_BY_MINIMIZE);

    redirect(w);

    // Ask Better Blur DX+ to composite its blur through our deformed mesh.
    // If the effect is not installed, disabled, or declines the window through
    // its blur policy, this is a no-op for the animation: the lamp effect has
    // no standalone blur to fall back to, so nothing else is needed.
    publishMeshRequest(w);

    KWin::effects->addRepaintFull();
}

void YetAnotherMagicLampEffect::startUnminimize(KWin::EffectWindow* w)
{
    if (KWin::effects->activeFullScreenEffect()) {
        return;
    }

    const QRectF iconRect = w->iconGeometry();
    if (!iconRect.isValid()) {
        return;
    }

    MagicLampAnimationData& animData = m_animations[w];
    animData.model.setWindow(w);
    animData.model.setParameters(m_modelParameters);
    animData.model.setIconGeometry(resolveIconGeometry(w));
    animData.model.start(Model::AnimationKind::Unminimize);

    redirect(w);

    publishMeshRequest(w);

    KWin::effects->addRepaintFull();
}

void YetAnotherMagicLampEffect::slotWindowDeleted(KWin::EffectWindow* w)
{
    m_pendingMinimize.remove(w);
    m_minimizeRetries.remove(w);
    clearMeshRequest(w);
    m_animations.remove(w);
}

void YetAnotherMagicLampEffect::slotActiveFullScreenEffectChanged()
{
    if (KWin::effects->activeFullScreenEffect() != nullptr) {
        m_pendingMinimize.clear();
        m_minimizeRetries.clear();
        for (auto it = m_animations.constBegin(); it != m_animations.constEnd(); ++it) {
            clearMeshRequest(it.key());
            unredirect(it.key());
        }
        m_animations.clear();
    }
}
