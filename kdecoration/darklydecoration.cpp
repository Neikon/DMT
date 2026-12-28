/*
 * Copyright 2014  Martin Gräßlin <mgraesslin@kde.org>
 * Copyright 2014  Hugo Pereira Da Costa <hugo.pereira@free.fr>
 * Copyright 2018  Vlad Zahorodnii <vlad.zahorodnii@kde.org>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of
 * the License or (at your option) version 3 or any later version
 * accepted by the membership of KDE e.V. (or its successor approved
 * by the membership of KDE e.V.), which shall act as a proxy
 * defined in Section 14 of version 3 of the license.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "darklydecoration.h"
#include "dmtcolors.h"
#include "dmtmotion.h"

#include "config-darkly.h"
#include "darkly.h"
#include "darklysettingsprovider.h"

#include "darklybutton.h"

#include "darklyboxshadowrenderer.h"

#include <KDecoration3/DecorationButtonGroup>
#include <KDecoration3/DecorationShadow>
#include <KDecoration3/ScaleHelpers>

#include <KColorScheme>
#include <KColorUtils>
#include <KConfigGroup>
#include <KPluginFactory>
#include <KSharedConfig>

#include <QPainter>
#include <QPainterPath>
#include <QTextStream>
#include <QTimer>
#include <QVariantAnimation>

#include <vector>

K_PLUGIN_FACTORY_WITH_JSON(DarklyDecoFactory, "darkly.json", registerPlugin<Darkly::Decoration>(); registerPlugin<Darkly::Button>();)

namespace
{
struct ShadowParams {
    ShadowParams()
        : offset(QPoint(0, 0))
        , radius(0)
        , opacity(0)
    {
    }

    ShadowParams(const QPoint &offset, int radius, qreal opacity)
        : offset(offset)
        , radius(radius)
        , opacity(opacity)
    {
    }

    QPoint offset;
    int radius;
    qreal opacity;
};

struct CompositeShadowParams {
    CompositeShadowParams() = default;

    CompositeShadowParams(const QPoint &offset, const ShadowParams &shadow1, const ShadowParams &shadow2)
        : offset(offset)
        , shadow1(shadow1)
        , shadow2(shadow2)
    {
    }

    bool isNone() const
    {
        return qMax(shadow1.radius, shadow2.radius) == 0;
    }

    QPoint offset;
    ShadowParams shadow1;
    ShadowParams shadow2;
};

const CompositeShadowParams s_shadowParams[] = {
    // None
    CompositeShadowParams(),
    // Small
    CompositeShadowParams(QPoint(0, 4), ShadowParams(QPoint(0, 0), 16, 1), ShadowParams(QPoint(0, -2), 8, 0.4)),
    // Medium
    CompositeShadowParams(QPoint(0, 8), ShadowParams(QPoint(0, 0), 32, 0.9), ShadowParams(QPoint(0, -4), 16, 0.3)),
    // Large
    CompositeShadowParams(QPoint(0, 12), ShadowParams(QPoint(0, 0), 48, 0.8), ShadowParams(QPoint(0, -6), 24, 0.2)),
    // Very large
    CompositeShadowParams(QPoint(0, 16), ShadowParams(QPoint(0, 0), 64, 0.7), ShadowParams(QPoint(0, -8), 32, 0.1)),
};

inline CompositeShadowParams lookupShadowParams(int size)
{
    switch (size) {
    case Darkly::InternalSettings::ShadowNone:
        return s_shadowParams[0];
    case Darkly::InternalSettings::ShadowSmall:
        return s_shadowParams[1];
    case Darkly::InternalSettings::ShadowMedium:
        return s_shadowParams[2];
    case Darkly::InternalSettings::ShadowLarge:
        return s_shadowParams[3];
    case Darkly::InternalSettings::ShadowVeryLarge:
        return s_shadowParams[4];
    default:
        // Fallback to the Large size.
        return s_shadowParams[3];
    }
}
}

namespace Darkly
{

using KDecoration3::ColorGroup;
using KDecoration3::ColorRole;

//________________________________________________________________
static int g_sDecoCount = 0;

// window()->isMaximized() tells what was asked for: it changes as soon as the
// window is told to maximize, while the window stays as it was, borders and
// size, until the application has drawn itself at the new size. What is shown
// in between has to be made for the window as it is, so whether it is maximized
// goes along with the borders, which KWin applies together with the new size.
class ShownState : public KDecoration3::DecorationState
{
public:
    std::shared_ptr<KDecoration3::DecorationState> clone() const override
    {
        return std::make_shared<ShownState>(*this);
    }

    bool maximized = false;
};

std::shared_ptr<KDecoration3::DecorationState> Decoration::createState()
{
    return std::make_shared<ShownState>();
}

// Whether the window is maximized as it is shown now, see ShownState
static bool shownMaximized(const Decoration *decoration)
{
    return std::static_pointer_cast<ShownState>(decoration->currentState())->maximized;
}

// The same, for what isMaximized() is asked for when painting
static bool paintedMaximized(const Decoration *decoration, const InternalSettingsPtr &settings)
{
    return shownMaximized(decoration) && !settings->drawBorderOnMaximizedWindows();
}

// Whether what is behind the window shows through what the decoration paints,
// which is the only thing that blur is there for
static bool paintsTranslucent(const Decoration *decoration)
{
    if (decoration->titleBarColor().alpha() < 255) {
        return true;
    }
    // The borders are in the title bar's colour when the window is shown maximized,
    // and in their own colour otherwise.
    if (shownMaximized(decoration)) {
        return false;
    }
    const auto c = decoration->window();
    return c->color(c->isActive() ? ColorGroup::Active : ColorGroup::Inactive, ColorRole::Frame).alpha() < 255;
}

struct ShadowKey {
    int size = 0;
    int strength = 0;
    QRgb color = 0;
    qreal radius = 0;
    bool preview = false;

    bool operator==(const ShadowKey &other) const
    {
        return size == other.size && strength == other.strength && color == other.color && radius == other.radius && preview == other.preview;
    }
};

// The shadows that were made, the most lately used last. A window that is
// maximized or moved to a screen edge has other borders, and goes back to the
// shadow it had.
static std::vector<std::pair<ShadowKey, std::shared_ptr<KDecoration3::DecorationShadow>>> g_shadows;
static constexpr size_t MaxShadows = 8;

//________________________________________________________________
Decoration::Decoration(QObject *parent, const QVariantList &args)
    : KDecoration3::Decoration(parent, args)
    , m_animation(new QVariantAnimation(this))
{
    g_sDecoCount++;
}

//________________________________________________________________
Decoration::~Decoration()
{
    g_sDecoCount--;
    if (g_sDecoCount == 0) {
        // last deco destroyed, clean up shadows
        g_shadows.clear();
    }
}

//________________________________________________________________
void Decoration::setOpacity(qreal value)
{
    if (m_opacity == value)
        return;
    m_opacity = value;
    update();
}

//________________________________________________________________
QColor Decoration::titleBarColor() const
{
    auto c = window();
    if (hideTitleBar())
        return c->color(ColorGroup::Inactive, ColorRole::TitleBar);

    const auto windowClass = c->windowClass().section(QLatin1Char(' '), -1).toLower();
    const bool dolphin = windowClass == QLatin1String("dolphin") || windowClass == QLatin1String("org.kde.dolphin");
    const auto titleColor = [&](ColorGroup group) {
        const QColor title = c->color(group, ColorRole::TitleBar);
        if (!dolphin)
            return title;

        // Dolphin's navigation toolbar uses the window surface color.
        const auto paletteGroup = group == ColorGroup::Active ? QPalette::Active : QPalette::Inactive;
        const auto palette = c->palette();
        QColor color = tintSurface(palette.color(paletteGroup, QPalette::Window), palette.color(paletteGroup, QPalette::Highlight));
        color.setAlpha(title.alpha());
        return color;
    };

    QColor color;
    if (!m_internalSettings->matchInactiveTitleBar() &&
        m_animation->state() == QAbstractAnimation::Running) {
        color = KColorUtils::mix(titleColor(ColorGroup::Inactive), titleColor(ColorGroup::Active), m_opacity);
    } else {
        const ColorGroup group = (c->isActive() || m_internalSettings->matchInactiveTitleBar())
                                 ? ColorGroup::Active : ColorGroup::Inactive;
        color = titleColor(group);
    }

    if (m_internalSettings->blurTransparentTitleBar()) {
        const KConfigGroup style = KSharedConfig::openConfig(QStringLiteral("dmtrc"))->group(QStringLiteral("Style"));
        int opacity = style.readEntry("ToolBarOpacity", 90);
        // the style paints the toolbar opaque in inactive windows with OpaqueInactiveWindows
        if (!c->isActive() && style.readEntry("OpaqueInactiveWindows", false))
            opacity = 100;
        color.setAlpha(qRound(qBound(0, opacity, 100) * 255.0 / 100));
    }

    return color;
}
//________________________________________________________________
QColor Decoration::fontColor() const
{
    auto c = window();
    const bool useActive = c->isActive() || m_internalSettings->matchInactiveTitleBar();
    return c->color(useActive ? ColorGroup::Active : ColorGroup::Inactive, ColorRole::Foreground);
}

//________________________________________________________________
bool Decoration::init()
{
    auto c = window();

    // active state change animation
    // It is important start and end value are of the same type, hence 0.0 and not just 0
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->setEasingCurve(QEasingCurve::InOutQuad);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        setOpacity(value.toReal());
    });

    // System Settings paints a plain background in its decoration preview.
    QObject *preview = property("visualParent").value<QObject *>();
    if (preview && preview->property("drawBackground").toBool()) {
        m_preview = preview;

        // Its colour is the one of an active window, until it is given another
        const auto setContentColor = [this] {
            if (m_preview) {
                const QPalette::ColorGroup group = window()->isActive() ? QPalette::Active : QPalette::Inactive;
                m_preview->setProperty("windowColor", window()->palette().color(group, QPalette::Window));
            }
        };
        connect(c, &KDecoration3::DecoratedWindow::activeChanged, this, setContentColor);
        connect(c, &KDecoration3::DecoratedWindow::paletteChanged, this, setContentColor);
        setContentColor();
    }

    reconfigure();
    updateTitleBar();
    updateBlur();
    auto s = settings();
    connect(s.get(), &KDecoration3::DecorationSettings::borderSizeChanged, this, &Decoration::recalculateBorders);

    // a change in font might cause the borders to change
    connect(s.get(), &KDecoration3::DecorationSettings::fontChanged, this, &Decoration::recalculateBorders);
    connect(s.get(), &KDecoration3::DecorationSettings::spacingChanged, this, &Decoration::recalculateBorders);

    // buttons
    connect(s.get(), &KDecoration3::DecorationSettings::spacingChanged, this, &Decoration::updateButtonsGeometryDelayed);
    connect(s.get(), &KDecoration3::DecorationSettings::decorationButtonsLeftChanged, this, &Decoration::updateButtonsGeometryDelayed);
    connect(s.get(), &KDecoration3::DecorationSettings::decorationButtonsRightChanged, this, &Decoration::updateButtonsGeometryDelayed);

    // full reconfiguration
    // (the provider goes first, or the first window of all has its borders and its blur
    // made for the settings as they were before)
    connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, SettingsProvider::self(), &SettingsProvider::reconfigure, Qt::UniqueConnection);
    connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, this, &Decoration::reconfigure);
    connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, this, &Decoration::updateButtonsGeometryDelayed);

    connect(window(), &KDecoration3::DecoratedWindow::activeChanged, this, &Decoration::recalculateBorders);
    connect(c, &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::recalculateBorders);
    connect(c, &KDecoration3::DecoratedWindow::maximizedHorizontallyChanged, this, &Decoration::recalculateBorders);
    connect(c, &KDecoration3::DecoratedWindow::maximizedVerticallyChanged, this, &Decoration::recalculateBorders);
    connect(c, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateBlur);
    connect(c, &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::updateBlur);
    connect(this, &KDecoration3::Decoration::bordersChanged, this, &Decoration::updateBlur);
    // KWin applies the borders first and puts the content between them after that, which
    // it does not tell if the content keeps its size. So once more when it is done.
    connect(this, &KDecoration3::Decoration::bordersChanged, this, &Decoration::updateBlur, Qt::QueuedConnection);
    connect(c, &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::recalculateBorders);
    connect(c, &KDecoration3::DecoratedWindow::captionChanged, this, [this]() {
        // update the caption area
        update(titleBar());
    });

    connect(c, &KDecoration3::DecoratedWindow::activeChanged, this, &Decoration::updateAnimationState);
    connect(c, &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::updateTitleBar);
    connect(this, &KDecoration3::Decoration::bordersChanged, this, &Decoration::updateTitleBar);

    connect(c, &KDecoration3::DecoratedWindow::activeChanged, this, &Decoration::updateBlur);
    connect(c, &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateTitleBar);
    connect(c, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateTitleBar);

    connect(c, &KDecoration3::DecoratedWindow::sizeChanged, this, &Decoration::updateBlur); // recalculate blur region on resize

    connect(c, &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateButtonsGeometry);
    connect(c, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateButtonsGeometry);
    connect(c, &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::updateButtonsGeometry);
    connect(c, &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::updateButtonsGeometry);

    // shade button doesn't resize properly so this is now required
    connect(this, &KDecoration3::Decoration::bordersChanged, this, &Decoration::updateButtonsGeometryDelayed);

    // the shadow is cut to the borders and the title bar
    connect(this, &KDecoration3::Decoration::bordersChanged, this, &Decoration::createShadow);

    // maximized or restored for real, also where the borders are the same in both
    connect(this, &KDecoration3::Decoration::currentStateChanged, this, &Decoration::updateBlur);
    connect(this, &KDecoration3::Decoration::currentStateChanged, this, &Decoration::createShadow);
    connect(c, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::createShadow);
    connect(c, &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::createShadow);

    // Tiled, or maximized in one direction, or in the other one, instead of in both.
    // KWin does not send maximizedChanged for all of these, and the borders can be
    // the same before and after. These come after recalculateBorders, see above.
    for (const auto changed : {&KDecoration3::DecoratedWindow::maximizedHorizontallyChanged, &KDecoration3::DecoratedWindow::maximizedVerticallyChanged}) {
        connect(c, changed, this, &Decoration::updateBlur);
        connect(c, changed, this, &Decoration::updateTitleBar);
        connect(c, changed, this, &Decoration::updateButtonsGeometry);
        connect(c, changed, this, &Decoration::createShadow);
    }
    connect(c, &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::createShadow);

    // A tile can come to lie against the screen's edge, or no longer do so, with the
    // window in it, when the gap between tiles is changed. KWin says nothing then,
    // but the window gets another size.
    connect(c, &KDecoration3::DecoratedWindow::sizeChanged, this, [this, c] {
        if (c->isMaximized() != std::static_pointer_cast<ShownState>(nextState())->maximized) {
            recalculateBorders();
        }
    });

    createButtons();
    createShadow();
    return true;
}

//________________________________________________________________

void Decoration::updateBlur()
{
    // As the window is shown, not as it was asked to be: a region for the whole
    // window, set while it is not maximized yet, is a square blurred outline
    // around it that lasts until the application has resized.
    const bool maximized = shownMaximized(this);
    setOpaque(titleBarColor().alpha() == 255 && maximized);

    // Recalculate the window shape before generating the blur region.
    calculateWindowAndTitleBarShapes(true);

    const QRegion region = paintsTranslucent(this) ? QRegion(m_windowPath->toFillPolygon().toPolygon()) : QRegion();

    // KWin's blur effects look at the region when it changes. At the same time they look at
    // how much of it lies behind the content, which they leave out, and at what the
    // application wants blurred behind that, which can be all of it. When the window gets
    // another size or other borders, those are not the same any more, but the region can
    // be, above all an empty one. So the effects are told to look again in any case. If not,
    // the blur, and the corners that are cut out of it, would stay where they were.
    if (region != blurRegion()) {
        setBlurRegion(region);
    } else {
        Q_EMIT blurRegionChanged();
    }
}

//________________________________________________________________
void Decoration::calculateWindowAndTitleBarShapes(const bool windowShapeOnly)
{
    const bool maximized = paintedMaximized(this, m_internalSettings);

    auto c = window();
    auto s = settings();

    if (!windowShapeOnly || c->isShaded()) {
        // set titleBar geometry and path
        m_titleRect = QRectF(0, 0, size().width(), borderTop());
        m_titleBarPath->clear(); // clear the path for subsequent calls to this function
        if (maximized || !s->isAlphaChannelSupported()) {
            m_titleBarPath->addRect(m_titleRect);

        } else if (c->isShaded()) {
            m_titleBarPath->addRoundedRect(m_titleRect, m_scaledCornerRadius, m_scaledCornerRadius);

        } else {
            QPainterPath clipRect;
            clipRect.addRect(m_titleRect);

            // the rect is made a little bit larger to be able to clip away the rounded corners at the bottom and sides
            m_titleBarPath->addRoundedRect(m_titleRect.adjusted(isLeftEdge() ? -m_scaledCornerRadius : 0,
                                                                isTopEdge() ? -m_scaledCornerRadius : 0,
                                                                isRightEdge() ? m_scaledCornerRadius : 0,
                                                                m_scaledCornerRadius),
                                           m_scaledCornerRadius,
                                           m_scaledCornerRadius);

            *m_titleBarPath = m_titleBarPath->intersected(clipRect);
        }
    }

    // set windowPath
    m_windowPath->clear(); // clear the path for subsequent calls to this function
    if (!c->isShaded()) {
        if (s->isAlphaChannelSupported() && !maximized)
            m_windowPath->addRoundedRect(rect(), m_scaledCornerRadius, m_scaledCornerRadius);
        else
            m_windowPath->addRect(rect());

    } else {
        *m_windowPath = *m_titleBarPath;
    }
}

//________________________________________________________________
void Decoration::updateTitleBar()
{
    // The titlebar rect has margins around it so the window can be resized by dragging a decoration edge.
    auto s = settings();
    const bool maximized = isMaximized();
    const qreal width = maximized ? window()->width() : window()->width() - 2 * s->smallSpacing() * Metrics::TitleBar_SideMargin;
    const qreal height = (maximized || isTopEdge()) ? borderTop() : borderTop() - s->smallSpacing() * Metrics::TitleBar_TopMargin;
    const qreal x = maximized ? 0 : s->smallSpacing() * Metrics::TitleBar_SideMargin;
    const qreal y = (maximized || isTopEdge()) ? 0 : s->smallSpacing() * Metrics::TitleBar_TopMargin;
    setTitleBar(QRectF(x, y, width, height));
}

//________________________________________________________________
void Decoration::updateAnimationState()
{
    if (m_animation->duration() > 0 && m_internalSettings->animationsEnabled()) {
        auto c = window();
        m_animation->setDirection(c->isActive() ? QAbstractAnimation::Forward : QAbstractAnimation::Backward);
        if (m_animation->state() != QAbstractAnimation::Running)
            m_animation->start();

    } else {
        update();
    }
}

//________________________________________________________________
qreal Decoration::borderSize(bool bottom, qreal scale) const
{
    const qreal pixelSize = KDecoration3::pixelSize(scale);
    const qreal baseSize = std::max<qreal>(pixelSize, KDecoration3::snapToPixelGrid(settings()->smallSpacing(), scale));

    if (m_internalSettings && (m_internalSettings->mask() & BorderSize)) {
        switch (m_internalSettings->borderSize()) {
        case InternalSettings::BorderNone:
            return 0;
        case InternalSettings::BorderNoSides:
            if (bottom) {
                return KDecoration3::snapToPixelGrid(std::max(4.0, baseSize + Metrics::Frame_FrameRadius), scale);
            } else {
                return 0;
            }
        default:
        case InternalSettings::BorderTiny:
            if (bottom) {
                return KDecoration3::snapToPixelGrid(std::max(4.0, baseSize), scale);
            } else {
                return baseSize;
            }
        case InternalSettings::BorderNormal:
            return baseSize * 2;
        case InternalSettings::BorderLarge:
            return baseSize * 3;
        case InternalSettings::BorderVeryLarge:
            return baseSize * 4;
        case InternalSettings::BorderHuge:
            return baseSize * 5;
        case InternalSettings::BorderVeryHuge:
            return baseSize * 6;
        case InternalSettings::BorderOversized:
            return baseSize * 10;
        }

    } else {
        switch (settings()->borderSize()) {
        case KDecoration3::BorderSize::None:
            return 0;
        case KDecoration3::BorderSize::NoSides:
            if (bottom) {
                return KDecoration3::snapToPixelGrid(std::max(4.0, baseSize + Metrics::Frame_FrameRadius), scale);
            } else {
                return 0;
            }
        default:
        case KDecoration3::BorderSize::Tiny:
            if (bottom) {
                return KDecoration3::snapToPixelGrid(std::max(4.0, baseSize), scale);
            } else {
                return baseSize;
            }
        case KDecoration3::BorderSize::Normal:
            return baseSize * 2;
        case KDecoration3::BorderSize::Large:
            return baseSize * 3;
        case KDecoration3::BorderSize::VeryLarge:
            return baseSize * 4;
        case KDecoration3::BorderSize::Huge:
            return baseSize * 5;
        case KDecoration3::BorderSize::VeryHuge:
            return baseSize * 6;
        case KDecoration3::BorderSize::Oversized:
            return baseSize * 10;
        }
    }
}

//________________________________________________________________
void Decoration::reconfigure()
{
    m_internalSettings = SettingsProvider::self()->internalSettings(this);

    setScaledCornerRadius();

    // animation
    m_animation->setDuration(desktopAnimationDuration(m_internalSettings->animationsDuration()));

    // borders
    recalculateBorders();

    // shadow
    createShadow();

    updateBlur();
}

//________________________________________________________________
void Decoration::recalculateBorders()
{
    // goes first, so that it is there when the borders made for it are applied
    const bool maximized = window()->isMaximized();
    if (std::static_pointer_cast<ShownState>(nextState())->maximized != maximized) {
        setState([maximized](KDecoration3::DecorationState *state) {
            static_cast<ShownState *>(state)->maximized = maximized;
        });
    }

    setBorders(bordersFor(window()->nextScale()));

    // extended sizes
    const qreal extSize = KDecoration3::snapToPixelGrid(settings()->largeSpacing(), window()->nextScale());
    qreal extSides = 0;
    qreal extBottom = 0;
    if (hasNoBorders()) {
        if (!isMaximizedHorizontally()) {
            extSides = extSize;
        }
        if (!isMaximizedVertically()) {
            extBottom = extSize;
        }

    } else if (hasNoSideBorders() && !isMaximizedHorizontally()) {
        extSides = extSize;
    }

    setResizeOnlyBorders(QMarginsF(extSides, 0, extSides, extBottom));
#if KDECORATION_VERSION >= KDECORATION_VERSION_CHECK(6, 6, 0)
    qreal bottomLeftRadius = 0;
    qreal bottomRightRadius = 0;

    if (!window()->isMaximized() && hasNoBorders() && m_internalSettings->roundedCorners()) {
        if (!isBottomEdge()) {
            if (!isLeftEdge()) {
                bottomLeftRadius = m_scaledCornerRadius;
            }
            if (!isRightEdge()) {
                bottomRightRadius = m_scaledCornerRadius;
            }
        }
    }
#endif
#if KDECORATION_VERSION >= KDECORATION_VERSION_CHECK(6, 6, 0)
    setBorderRadius(KDecoration3::BorderRadius(0, 0, bottomRightRadius, bottomLeftRadius));
#endif
    if (isMaximized() || !outlinesEnabled()) {
#if KDECORATION_VERSION >= KDECORATION_VERSION_CHECK(6, 6, 0)
        setBorderOutline(KDecoration3::BorderOutline());
#endif
    } else {
        const QColor frameColor = window()->color(
            window()->isActive() ? ColorGroup::Active : ColorGroup::Inactive,
            ColorRole::Frame);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0) && KDECORATION_VERSION >= KDECORATION_VERSION_CHECK(6, 6, 0)
        const auto color = window()->isMaximized()
            ? titleBarColor()
            : KColorUtils::mix(frameColor, window()->palette().text().color(), KColorScheme::frameContrast());
#else
        const auto color = window()->isMaximized()
            ? titleBarColor()
            : KColorUtils::mix(frameColor, window()->palette().text().color(), 0.2);
#endif

#if KDECORATION_VERSION >= KDECORATION_VERSION_CHECK(6, 6, 0)
        const qreal thickness = std::max(KDecoration3::pixelSize(window()->scale()), KDecoration3::snapToPixelGrid(1, window()->scale()));

        qreal bottomLeftRadius = 0;
        qreal bottomRightRadius = 0;

        if (!window()->isMaximized() && (!hasNoBorders() || m_internalSettings->roundedCorners())) {
            bottomLeftRadius = m_scaledCornerRadius;
            bottomRightRadius = m_scaledCornerRadius;
        }
#endif

#if KDECORATION_VERSION >= KDECORATION_VERSION_CHECK(6, 6, 0)
        const auto radius = KDecoration3::BorderRadius(m_scaledCornerRadius, m_scaledCornerRadius, bottomRightRadius, bottomLeftRadius);
        setBorderOutline(KDecoration3::BorderOutline(thickness, color, radius));
#endif
    }
}

//________________________________________________________________
void Decoration::createButtons()
{
    m_leftButtons = new KDecoration3::DecorationButtonGroup(KDecoration3::DecorationButtonGroup::Position::Left, this, &Button::create);
    m_rightButtons = new KDecoration3::DecorationButtonGroup(KDecoration3::DecorationButtonGroup::Position::Right, this, &Button::create);
    updateButtonsGeometry();
}

//________________________________________________________________
void Decoration::updateButtonsGeometryDelayed()
{
    QTimer::singleShot(0, this, &Decoration::updateButtonsGeometry);
}

//________________________________________________________________
void Decoration::updateButtonsGeometry()
{
    const auto s = settings();

    // adjust button position
    const auto buttonList = m_leftButtons->buttons() + m_rightButtons->buttons();
    for (KDecoration3::DecorationButton *button : buttonList) {
        auto btn = static_cast<Button *>(button);

        const int verticalOffset = (isTopEdge() ? s->smallSpacing() * Metrics::TitleBar_TopMargin : 0);

        const QSizeF preferredSize = btn->preferredSize();
        const int bHeight = preferredSize.height() + verticalOffset;
        const int bWidth = preferredSize.width();

        btn->setGeometry(QRectF(QPoint(0, 0), QSizeF(bWidth, bHeight)));
        btn->setPadding(QMargins(0, verticalOffset, 0, 0));
        btn->setOffset(QPointF(0, verticalOffset));
        btn->setIconSize(QSizeF(bHeight, bWidth));
    }

    // left buttons
    if (!m_leftButtons->buttons().isEmpty()) {
        // spacing
        m_leftButtons->setSpacing(s->smallSpacing() * Metrics::TitleBar_ButtonSpacing);

        // padding
        const int vPadding = isTopEdge() ? 0 : s->smallSpacing() * Metrics::TitleBar_TopMargin;
        const int hPadding = s->smallSpacing() * Metrics::TitleBar_SideMargin;
        if (isLeftEdge()) {
            // add offsets on the side buttons, to preserve padding, but satisfy Fitts law
            auto button = static_cast<Button *>(m_leftButtons->buttons().front());

            QRectF geometry = button->geometry();
            geometry.adjust(-hPadding, 0, 0, 0);
            button->setGeometry(geometry);
            button->setFlag(Button::FlagFirstInList);
            button->setLeftPadding(hPadding);
            button->setIconSize(button->preferredSize());

            m_leftButtons->setPos(QPointF(0, vPadding));

        } else {
            m_leftButtons->setPos(QPointF(hPadding + borderLeft(), vPadding));
        }
    }

    // right buttons
    if (!m_rightButtons->buttons().isEmpty()) {
        // spacing
        m_rightButtons->setSpacing(s->smallSpacing() * Metrics::TitleBar_ButtonSpacing);

        // padding
        const int vPadding = isTopEdge() ? 0 : s->smallSpacing() * Metrics::TitleBar_TopMargin;
        const int hPadding = s->smallSpacing() * Metrics::TitleBar_SideMargin;
        if (isRightEdge()) {
            auto button = static_cast<Button *>(m_rightButtons->buttons().back());

            QRectF geometry = button->geometry();
            geometry.adjust(0, 0, hPadding, 0);
            button->setGeometry(geometry);
            button->setFlag(Button::FlagFirstInList);
            button->setRightPadding(hPadding);
            button->setIconSize(button->preferredSize());

            m_rightButtons->setPos(QPointF(size().width() - m_rightButtons->geometry().width(), vPadding));

        } else {
            m_rightButtons->setPos(QPointF(size().width() - m_rightButtons->geometry().width() - hPadding - borderRight(), vPadding));
        }
    }

    update();
}

//________________________________________________________________
void Decoration::paint(QPainter *painter, const QRectF &repaintRegion)
{
    // TODO: optimize based on repaintRegion
    auto c = window();
    auto s = settings();
    const bool maximized = shownMaximized(this);

    // The colours can change without any of what updateBlur() is connected to: the
    // opacity is one of the style's settings, and KWin is not told of those. Not
    // done right here, as the blur effects must not be changed while painting.
    if (paintsTranslucent(this) == blurRegion().isEmpty()) {
        QTimer::singleShot(0, this, &Decoration::updateBlur);
    }

    calculateWindowAndTitleBarShapes();

    // paint background
    if (!c->isShaded()) {
        painter->fillRect(rect(), Qt::transparent);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(maximized
            ? titleBarColor()
            : c->color(c->isActive() ? ColorGroup::Active : ColorGroup::Inactive, ColorRole::Frame));

        // clip away the top part
        if (!hideTitleBar()) {
            const QRectF frameRect(0, borderTop(), size().width(), size().height() - borderTop());
            painter->setClipRect(frameRect, Qt::IntersectClip);
        }


        if (s->isAlphaChannelSupported() && !maximized)
            painter->drawRoundedRect(rect(), m_scaledCornerRadius, m_scaledCornerRadius);
        else
            painter->drawRect(rect());

        painter->restore();
    }


    if (!hideTitleBar())
        paintTitleBar(painter, repaintRegion);

    if (hasBorders() && !s->isAlphaChannelSupported()) {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, false);
        painter->setBrush(Qt::NoBrush);
        painter->setPen(c->isActive() ? c->color(ColorGroup::Active, ColorRole::TitleBar) : c->color(ColorGroup::Inactive, ColorRole::Foreground));

        painter->drawRect(rect().adjusted(0, 0, -1, -1));
        painter->restore();
    }
}

//________________________________________________________________
void Decoration::paintTitleBar(QPainter *painter, const QRectF &repaintRegion)
{
    const auto c = window();
    const QColor titleBarColor = this->titleBarColor();
    QRectF rect(QPointF(0, 0), QSizeF(size().width(), borderTop()));
    if (!rect.intersects(repaintRegion)) {
        return;
    }

    painter->save();
    painter->setPen(Qt::NoPen);

    // render a linear gradient on title area
    if (c->isActive() && m_internalSettings->drawBackgroundGradient()) {
        QLinearGradient gradient(0, 0, 0, m_titleRect.height());
        gradient.setColorAt(0.0, titleBarColor.lighter(120));
        gradient.setColorAt(0.8, titleBarColor);
        painter->setBrush(gradient);

    } else {
        painter->setBrush(titleBarColor);
    }

    auto s = settings();
    painter->drawPath(*m_titleBarPath);

    painter->restore();

    // draw caption
    painter->setFont(s->font());
    painter->setPen(fontColor());
    const auto cR = captionRect();
    const QString caption = painter->fontMetrics().elidedText(c->caption(), Qt::ElideMiddle, cR.first.width());
    painter->drawText(cR.first, cR.second | Qt::TextSingleLine, caption);

    // draw all buttons
    m_leftButtons->paint(painter, repaintRegion);
    m_rightButtons->paint(painter, repaintRegion);
}

//________________________________________________________________
int Decoration::buttonSize() const
{
    const int baseSize = settings()->gridUnit();
    switch (m_internalSettings->buttonSize()) {
    case InternalSettings::ButtonTiny:
        return baseSize;
    case InternalSettings::ButtonSmall:
        return baseSize * 1.5;
    default:
    case InternalSettings::ButtonDefault:
        return baseSize * 2;
    case InternalSettings::ButtonLarge:
        return baseSize * 2.5;
    case InternalSettings::ButtonVeryLarge:
        return baseSize * 3.5;
    }
}

//________________________________________________________________
int Decoration::captionHeight() const
{
    return hideTitleBar() ? borderTop() : borderTop() - settings()->smallSpacing() * (Metrics::TitleBar_BottomMargin + Metrics::TitleBar_TopMargin) - 1;
}

//________________________________________________________________
QPair<QRectF, Qt::Alignment> Decoration::captionRect() const
{
    if (hideTitleBar())
        return qMakePair(QRect(), Qt::AlignCenter);
    else {
        auto c = window();
        const qreal leftOffset = KDecoration3::snapToPixelGrid(m_leftButtons->buttons().isEmpty() ? Metrics::TitleBar_SideMargin * settings()->smallSpacing()
                                                                                       : m_leftButtons->geometry().x() + m_leftButtons->geometry().width()
                                                            + Metrics::TitleBar_SideMargin * settings()->smallSpacing(), window()->scale());

        const qreal rightOffset = KDecoration3::snapToPixelGrid(m_rightButtons->buttons().isEmpty() ? Metrics::TitleBar_SideMargin * settings()->smallSpacing()
                                                                                         : size().width() - m_rightButtons->geometry().x()
                                                             + Metrics::TitleBar_SideMargin * settings()->smallSpacing(), window()->scale());

        const qreal yOffset = KDecoration3::snapToPixelGrid(settings()->smallSpacing() * Metrics::TitleBar_TopMargin, window()->scale());
        const QRectF maxRect(leftOffset, yOffset, size().width() - leftOffset - rightOffset, captionHeight());

        switch (m_internalSettings->titleAlignment()) {
        case InternalSettings::AlignLeft:
            return qMakePair(maxRect, Qt::AlignVCenter | Qt::AlignLeft);

        case InternalSettings::AlignRight:
            return qMakePair(maxRect, Qt::AlignVCenter | Qt::AlignRight);

        case InternalSettings::AlignCenter:
            return qMakePair(maxRect, Qt::AlignCenter);

        default:
        case InternalSettings::AlignCenterFullWidth: {
            // full caption rect
            const QRectF fullRect = QRect(0, yOffset, size().width(), captionHeight());
            QRectF boundingRect(settings()->fontMetrics().boundingRect(c->caption()));

            // text bounding rect
            boundingRect.setTop(yOffset);
            boundingRect.setHeight(captionHeight());
            boundingRect.moveLeft((size().width() - boundingRect.width()) / 2);

            if (boundingRect.left() < leftOffset)
                return qMakePair(maxRect, Qt::AlignVCenter | Qt::AlignLeft);
            else if (boundingRect.right() > size().width() - rightOffset)
                return qMakePair(maxRect, Qt::AlignVCenter | Qt::AlignRight);
            else
                return qMakePair(fullRect, Qt::AlignCenter);
        }
        }
    }
}

//________________________________________________________________
void Decoration::createShadow()
{
    if (!m_internalSettings) {
        return;
    }
    ShadowKey key;
    key.size = m_internalSettings->shadowSize();
    const QColor configuredShadow = m_internalSettings->shadowColor();
    const bool paletteShadow = configuredShadow == QColor(Qt::black);
    const QColor shadowColor = paletteShadow ? titleBarColor().darker(130) : configuredShadow;
    key.color = shadowColor.rgba();
    key.strength = qRound(m_internalSettings->shadowStrength() * (paletteShadow ? 0.75 : 1.0));
    key.radius = m_scaledCornerRadius;
    key.preview = m_preview;

    for (auto it = g_shadows.begin(); it != g_shadows.end(); ++it) {
        if (it->first == key) {
            auto entry = *it;
            g_shadows.erase(it);
            g_shadows.push_back(entry);
            setShadow(entry.second);
            return;
        }
    }

    const CompositeShadowParams params = lookupShadowParams(key.size);
    if (params.isNone()) {
        setShadow(std::shared_ptr<KDecoration3::DecorationShadow>());
        return;
    }

    auto withOpacity = [](const QColor &color, qreal opacity) -> QColor {
        QColor c(color);
        c.setAlphaF(opacity);
        return c;
    };

    const QSize boxSize = BoxShadowRenderer::calculateMinimumBoxSize(params.shadow1.radius)
                              .expandedTo(BoxShadowRenderer::calculateMinimumBoxSize(params.shadow2.radius));

    BoxShadowRenderer shadowRenderer;
    shadowRenderer.setBorderRadius(key.radius > 0 ? key.radius + 0.5 : 0);
    shadowRenderer.setBoxSize(boxSize);

    const qreal strength = static_cast<qreal>(key.strength) / 255.0;
    shadowRenderer.addShadow(params.shadow1.offset, params.shadow1.radius, withOpacity(shadowColor, params.shadow1.opacity * strength));
    shadowRenderer.addShadow(params.shadow2.offset, params.shadow2.radius, withOpacity(shadowColor, params.shadow2.opacity * strength));

    QImage shadowTexture = shadowRenderer.render();

    QPainter painter(&shadowTexture);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRect outerRect = shadowTexture.rect();

    QRect boxRect(QPoint(0, 0), boxSize);
    boxRect.moveCenter(outerRect.center());

    const QMargins padding = QMargins(boxRect.left() - outerRect.left() - Metrics::Shadow_Overlap - params.offset.x(),
                                      boxRect.top() - outerRect.top() - Metrics::Shadow_Overlap - params.offset.y(),
                                      outerRect.right() - boxRect.right() - Metrics::Shadow_Overlap + params.offset.x(),
                                      outerRect.bottom() - boxRect.bottom() - Metrics::Shadow_Overlap + params.offset.y());
    const QRect innerRect = outerRect - padding;

    // Mask out what the window covers.
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);
    painter.setCompositionMode(QPainter::CompositionMode_DestinationOut);
    const qreal outline = key.radius > 0 ? key.radius + 0.5 : 0;
    QPainterPath frame;
    frame.addRoundedRect(QRectF(innerRect), outline, outline);
    painter.drawPath(frame);

    // A preview takes what is between the corners from one pixel too far in, at the right and
    // at the bottom. That left a bright line along the window.
    if (key.preview) {
        const QPoint middle = outerRect.center();
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.drawImage(middle, shadowTexture.copy(middle.x() + 1, middle.y(), outerRect.right() - middle.x(), 1));
        painter.drawImage(middle, shadowTexture.copy(middle.x(), middle.y() + 1, 1, outerRect.bottom() - middle.y()));
    }

    painter.end();

    auto shadow = std::make_shared<KDecoration3::DecorationShadow>();
    shadow->setPadding(padding);
    shadow->setInnerShadowRect(QRect(outerRect.center(), QSize(1, 1)));
    shadow->setShadow(shadowTexture);

    if (g_shadows.size() >= MaxShadows) {
        g_shadows.erase(g_shadows.begin());
    }
    g_shadows.emplace_back(key, shadow);
    setShadow(shadow);
}

QMarginsF Decoration::bordersFor(qreal scale) const
{
    qreal left = isLeftEdge() ? 0 : borderSize(false, scale);
    qreal right = isRightEdge() ? 0 : borderSize(false, scale);
    qreal bottom = (window()->isShaded() || isBottomEdge()) ? 0 : borderSize(true, scale);

    qreal top = 0;
    if (hideTitleBar()) {
        top = bottom;
    } else {
        QFontMetrics fm(settings()->font());
        top += KDecoration3::snapToPixelGrid(std::max(fm.height(), buttonSize()), scale);

        // padding below
        const int baseSize = settings()->smallSpacing();
        top += KDecoration3::snapToPixelGrid(baseSize * Metrics::TitleBar_BottomMargin, scale);
        // padding above
        top += KDecoration3::snapToPixelGrid(baseSize * Metrics::TitleBar_TopMargin, scale);
    }

    return QMarginsF(left, top, right, bottom);
}

void Decoration::setScaledCornerRadius()
{
    m_scaledCornerRadius = KDecoration3::snapToPixelGrid(((m_internalSettings->otherCornerRadius() < 0) ? m_internalSettings->cornerRadius() : m_internalSettings->otherCornerRadius()) * settings()->smallSpacing(), window()->nextScale());
}

void Decoration::updateScale()
{
    setScaledCornerRadius();
    recalculateBorders();
}

} // namespace

#include "darklydecoration.moc"
