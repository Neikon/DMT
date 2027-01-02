// SPDX-License-Identifier: GPL-2.0-or-later

#include "darklywindowalpha.h"

#include <QAction>
#include <QCoreApplication>
#include <QDockWidget>
#include <QDialog>
#include <QFile>
#include <QMainWindow>
#include <QGraphicsWidget>
#include <QHeaderView>
#include <QImage>
#include <QListView>
#include <QScrollArea>
#include <QLineEdit>
#include <QStyleOption>
#include <QPainter>
#include <QPluginLoader>
#include <QProxyStyle>
#include <QScopeGuard>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionFrame>
#include <QStyleOptionTab>
#include <QStyleOptionToolButton>
#include <QStyleOptionViewItem>
#include <QStylePlugin>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QTemporaryDir>
#include <QToolBar>
#include <QtTest>

#include <KConfig>
#include <KConfigGroup>

#include <memory>

// Named like Dolphin's real widgets so QObject::inherits() (non-virtual,
// metaObject-based) matches the style's Dolphin gates. No Dolphin headers
// are available to the test, so these stand in by class name only.
class KItemListWidget : public QGraphicsWidget
{
    Q_OBJECT
};

class KItemListContainer : public QScrollArea
{
    Q_OBJECT
};

class DolphinTabWidget : public QTabWidget
{
    Q_OBJECT
};

class DolphinDockWidget : public QDockWidget
{
    Q_OBJECT
public:
    DolphinDockWidget(const QString &title, QWidget *parent)
        : QDockWidget(title, parent)
    {
    }
};

// Replica of KPageView's NoPaddingToolBarProxyStyle: it zeroes only
// PM_ToolBarItemMargin and delegates the rest (including
// PM_ToolBarFrameWidth) to the base style, after the toolbar already has
// its "KPageView::TitleWidget" objectName.
class NoPaddingToolBarProxyStyle : public QProxyStyle
{
public:
    int pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const override
    {
        if (metric == QStyle::PM_ToolBarItemMargin)
            return 0;
        return QProxyStyle::pixelMetric(metric, option, widget);
    }
};

class DmtStyleTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_tempDir.isValid());
        // Never touch the real dmtrc: the plugin loads its config on construction.
        // XDG_CONFIG_HOME alone isolates KConfig/QStandardPaths; QStandardPaths
        // test mode would additionally redirect to ~/.qttest.
        qputenv("XDG_CONFIG_HOME", m_tempDir.filePath(QStringLiteral("config")).toLocal8Bit());
    }
    void toolButtonLabelRespectsQuickDisplayMode()
    {
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        QWidget widget;
        QStyleOptionToolButton option;
        option.initFrom(&widget);
        option.rect = QRect(0, 0, 144, 36);
        option.fontMetrics = widget.fontMetrics();
        option.iconSize = QSize(16, 16);

        const auto render = [&](const QWidget *owner) {
            QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            style->drawControl(QStyle::CE_ToolButtonLabel, &option, &painter, owner);
            painter.end();
            return image;
        };

        option.toolButtonStyle = Qt::ToolButtonIconOnly;
        const QImage empty = render(nullptr);
        option.text = QStringLiteral("Reorder");
        QCOMPARE(render(nullptr), empty);
        QVERIFY(render(&widget) != empty);

        QPixmap icon(option.iconSize);
        icon.fill(Qt::black);
        option.icon = QIcon(icon);
        QVERIFY(render(nullptr) != empty);

        option.toolButtonStyle = Qt::ToolButtonTextOnly;
        option.text.clear();
        QCOMPARE(render(nullptr), empty);
        QVERIFY(render(&widget) != empty);
        option.text = QStringLiteral("Reorder");
        QVERIFY(render(nullptr) != empty);
    }

    void pageSearchFollowsHeaderPaletteChanges()
    {
        QTemporaryDir schemes;
        QVERIFY(schemes.isValid());
        const QString first = schemes.filePath(QStringLiteral("first.colors"));
        const QString second = schemes.filePath(QStringLiteral("second.colors"));
        const auto writeScheme = [](const QString &path, const QByteArray &header, const QByteArray &view) {
            QFile file(path);
            const QByteArray contents = "[Colors:Header]\nBackgroundNormal=" + header + "\n[Colors:View]\nBackgroundNormal=" + view + "\n";
            return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
        };
        QVERIFY(writeScheme(first, "31,52,40", "18,36,23"));
        QVERIFY(writeScheme(second, "57,37,48", "39,20,33"));

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        const char property[] = "KDE_COLOR_SCHEME_PATH";
        const QVariant originalPath = qApp->property(property);
        const auto restorePath = qScopeGuard([&] { qApp->setProperty(property, originalPath); });
        qApp->setProperty(property, first);
        style->polish(qApp);

        QWidget searchContainer;
        searchContainer.setObjectName(QStringLiteral("KPageView::Search"));
        QLineEdit search(&searchContainer);
        style->polish(&searchContainer);
        QCOMPARE(search.palette().color(QPalette::Active, QPalette::Base), QColor(18, 36, 23));

        qApp->setProperty(property, second);
        QCOMPARE(search.palette().color(QPalette::Active, QPalette::Window), QColor(57, 37, 48));
        QCOMPARE(search.palette().color(QPalette::Active, QPalette::Base), QColor(39, 20, 33));

        style->unpolish(&searchContainer);
        QVERIFY(!searchContainer.testAttribute(Qt::WA_SetPalette));
        style->unpolish(qApp);
    }

    void kPageViewTitleToolBarHasNoReservedWidth()
    {
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        // KPageView order: objectName first, then the no-padding proxy style.
        // setBaseStyle takes ownership, so release the unique_ptr into it.
        NoPaddingToolBarProxyStyle proxy;
        proxy.setBaseStyle(style.release());
        QStyle *baseStyle = proxy.baseStyle();
        QToolBar headerToolBar;
        headerToolBar.setObjectName(QStringLiteral("KPageView::TitleWidget"));
        headerToolBar.setStyle(&proxy);
        QCOMPARE(headerToolBar.sizeHint().width(), 0);

        // The gate must not depend on the toolbar being empty: a page with
        // actions still gets no frame width, but keeps its action's width.
        headerToolBar.addAction(QStringLiteral("Action"));
        QCOMPARE(baseStyle->pixelMetric(QStyle::PM_ToolBarFrameWidth, nullptr, &headerToolBar), 0);
        QVERIFY(headerToolBar.sizeHint().width() > 0);

        // Ordinary toolbars keep their frame width and reserved empty width.
        QToolBar ordinaryToolBar;
        ordinaryToolBar.setStyle(baseStyle);
        QCOMPARE(baseStyle->pixelMetric(QStyle::PM_ToolBarFrameWidth, nullptr, &ordinaryToolBar), 2);
        QCOMPARE(ordinaryToolBar.sizeHint().width(), 8);

        // The real KTitleWidget shares the objectName but is not a QToolBar.
        QWidget titleWidget;
        titleWidget.setObjectName(QStringLiteral("KPageView::TitleWidget"));
        QCOMPARE(baseStyle->pixelMetric(QStyle::PM_ToolBarFrameWidth, nullptr, &titleWidget), 2);
    }

    void wellsRecedeBelowTheWindowInBothPalettes()
    {
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        for (const QColor &surface : {QColor("#22262d"), QColor("#eceff2")}) {
            QPalette palette;
            palette.setColor(QPalette::Window, surface);
            palette.setColor(QPalette::WindowText, surface.lightness() < 128 ? Qt::white : Qt::black);

            QStyleOptionFrame frame;
            frame.state = QStyle::State_Enabled;
            frame.palette = palette;
            frame.rect = QRect(0, 0, 144, 48);

            QStyleOptionComboBox combo;
            combo.state = frame.state;
            combo.palette = palette;
            combo.rect = frame.rect;
            combo.frame = true;
            combo.subControls = QStyle::SC_ComboBoxFrame;

            const auto render = [&](auto draw) {
                QImage image(frame.rect.size(), QImage::Format_ARGB32_Premultiplied);
                image.fill(Qt::transparent);
                QPainter painter(&image);
                draw(&painter);
                painter.end();
                return image.pixelColor(frame.rect.center());
            };
            const QColor card = render([&](QPainter *painter) {
                style->drawPrimitive(QStyle::PE_FrameGroupBox, &frame, painter);
            });
            const QColor field = render([&](QPainter *painter) {
                style->drawPrimitive(QStyle::PE_FrameLineEdit, &frame, painter);
            });
            const QColor dropdown = render([&](QPainter *painter) {
                style->drawComplexControl(QStyle::CC_ComboBox, &combo, painter);
            });
            QCOMPARE(card.alpha(), 255);
            QVERIFY(card.lightness() < surface.lightness());
            QVERIFY(field.lightness() < card.lightness());
            QCOMPARE(dropdown, field);
        }
    }

    void glazeKeepsPrimaryAndToggleDistinct()
    {
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);
        QVERIFY(plugin->create(QStringLiteral("Darkly")) == nullptr);

        QStyleOptionButton button;
        button.rect = QRect(0, 0, 144, 44);
        button.state = QStyle::State_Enabled;
        button.palette.setColor(QPalette::Button, QColor("#343a50"));
        button.palette.setColor(QPalette::Highlight, QColor("#b8c5ff"));

        const auto paint = [&] {
            QImage image(button.rect.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            style->drawPrimitive(QStyle::PE_PanelButtonCommand, &button, &painter);
            painter.end();
            return image;
        };

        const auto regular = paint();
        QCOMPARE(regular.pixelColor(button.rect.center()), button.palette.color(QPalette::Button));
        QCOMPARE(regular.pixelColor(0, 0).alpha(), 0);

        button.features = QStyleOptionButton::DefaultButton;
        const auto primary = paint();
        QCOMPARE(primary.pixelColor(button.rect.center()), button.palette.color(QPalette::Highlight));

        button.features = QStyleOptionButton::None;
        button.state |= QStyle::State_On;
        const auto toggled = paint();
        QVERIFY(toggled.pixelColor(button.rect.center()) != regular.pixelColor(button.rect.center()));
        QCOMPARE(toggled.pixelColor(7, 7).alpha(), regular.pixelColor(7, 7).alpha());
    }
    void buttonShadowIsSubtleAndSitsBelowTheRaisedButton()
    {
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        QStyleOptionButton button;
        button.rect = QRect(0, 0, 144, 44);
        const auto paint = [&] {
            QImage image(button.rect.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            style->drawPrimitive(QStyle::PE_PanelButtonCommand, &button, &painter);
            painter.end();
            return image;
        };

        for (const auto &surface : {QColor("#1a2b1f"), QColor("#e6ebe0")}) {
            button.palette.setColor(QPalette::Window, surface);
            button.palette.setColor(QPalette::Button, surface);
            button.state = QStyle::State_Enabled;
            const auto raised = paint();
            const auto shadow = raised.pixelColor(72, 43);
            QVERIFY(shadow.alpha() > 0 && shadow.alpha() < 60);
            QVERIFY(shadow.green() >= shadow.red());
            QCOMPARE(raised.pixelColor(72, 0).alpha(), 0);

            button.state |= QStyle::State_Sunken;
            QCOMPARE(paint().pixelColor(72, 43).alpha(), 0);
            button.state = QStyle::State_None;
            QCOMPARE(paint().pixelColor(72, 43).alpha(), 0);
        }
    }

    void dolphinItemViewSelectionKeepsBreezeColorsWithExplicitRadius()
    {
        // An explicit radius bypasses Dolphin's breeze self-paint, so DMT
        // must keep its translucent fill and hover (Highlight 0.32,
        // selected+hover 0.40, hover-only Text 0.06).
        KConfig config(QStringLiteral("dmtrc"));
        KConfigGroup common(&config, QStringLiteral("Common"));
        const int originalCornerRadius = common.readEntry(QStringLiteral("CornerRadius"), 12);
        const int originalButtonRadius = common.readEntry(QStringLiteral("ButtonCornerRadius"), -1);
        KConfigGroup styleGroup(&config, QStringLiteral("Style"));
        const auto restoreConfig = qScopeGuard([&] {
            common.writeEntry(QStringLiteral("CornerRadius"), originalCornerRadius);
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), originalButtonRadius);
            config.sync();
        });
        common.writeEntry(QStringLiteral("CornerRadius"), 1);

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        KItemListWidget graphicsWidget;
        QWidget viewport;
        const auto renderWithRadius = [&](int buttonRadius, QStyle::State state) {
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), buttonRadius);
            config.sync();
            std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
            if (!style)
                return QImage();
            QStyleOptionViewItem option;
            option.rect = QRect(0, 0, 120, 28);
            option.state = state | QStyle::State_Enabled | QStyle::State_Active;
            option.viewItemPosition = QStyleOptionViewItem::OnlyOne;
            option.styleObject = &graphicsWidget;
            option.palette.setColor(QPalette::Highlight, QColor("#3f7fbf"));
            option.palette.setColor(QPalette::Text, QColor("#eef0fa"));
            QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            style->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, &painter, &viewport);
            painter.end();
            return image;
        };

        const QImage selected = renderWithRadius(8, QStyle::State_Selected);
        QCOMPARE(selected.pixelColor(1, 1).alpha(), 0);
        QVERIFY2(selected.pixelColor(60, 14).alpha() > 40 && selected.pixelColor(60, 14).alpha() < 140, "selected should be Highlight at 0.32 alpha");
        const QImage selectedHover = renderWithRadius(8, QStyle::State_Selected | QStyle::State_MouseOver);
        QVERIFY2(selectedHover.pixelColor(60, 14).alpha() > 80 && selectedHover.pixelColor(60, 14).alpha() < 140, "selected+hover should be Highlight at 0.40 alpha");
        const QImage hovered = renderWithRadius(8, QStyle::State_MouseOver);
        QCOMPARE(hovered.pixelColor(1, 1).alpha(), 0);
        QVERIFY2(hovered.pixelColor(60, 14).alpha() > 0 && hovered.pixelColor(60, 14).alpha() < 40, "hover-only should be Text at 0.06 alpha");
        QVERIFY(renderWithRadius(0, QStyle::State_Selected).pixelColor(0, 0).alpha() > 40);
        // Auto does not use the explicit-radius route: opaque CornerRadius fill.
        QVERIFY(renderWithRadius(-1, QStyle::State_Selected).pixelColor(60, 14).alpha() > 200);
    }

    void dolphinSelectionStyleNameUsesBreezeOnlyForAuto()
    {
        KConfig config(QStringLiteral("dmtrc"));
        KConfigGroup common(&config, QStringLiteral("Common"));
        const int originalButtonRadius = common.readEntry(QStringLiteral("ButtonCornerRadius"), -1);
        KConfigGroup styleGroup(&config, QStringLiteral("Style"));
        const auto restoreConfig = qScopeGuard([&] {
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), originalButtonRadius);
            config.sync();
        });

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        KItemListContainer container;
        const auto nameForRadius = [&](int buttonRadius) {
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), buttonRadius);
            config.sync();
            std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
            if (!style)
                return QString();
            style->polish(&container); // marks the style as Dolphin
            return style->name();
        };
        QCOMPARE(nameForRadius(-1), QStringLiteral("breeze"));
        QCOMPARE(nameForRadius(8), QStringLiteral("dmt"));
    }

    void dolphinCurrentFocusKeepsRoundedOutlineWithExplicitRadius()
    {
        // Dolphin asks DMT for PE_FrameFocusRect only for the current item, with
        // styleObject = KItemListWidget. With an explicit radius the Breeze
        // self-paint is bypassed, so DMT must draw the same-radius outline
        // itself -- even when the generic view focus indicator is off, as the
        // Breeze route drew its own outline independently.
        KConfig config(QStringLiteral("dmtrc"));
        KConfigGroup common(&config, QStringLiteral("Common"));
        KConfigGroup styleGroup(&config, QStringLiteral("Style"));
        const int originalButtonRadius = common.readEntry(QStringLiteral("ButtonCornerRadius"), -1);
        const int originalCornerRadius = common.readEntry(QStringLiteral("CornerRadius"), 12);
        const bool originalFocusIndicator = styleGroup.readEntry(QStringLiteral("ViewDrawFocusIndicator"), true);
        const auto restoreConfig = qScopeGuard([&] {
            common.writeEntry(QStringLiteral("CornerRadius"), originalCornerRadius);
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), originalButtonRadius);
            styleGroup.writeEntry(QStringLiteral("ViewDrawFocusIndicator"), originalFocusIndicator);
            config.sync();
        });
        common.writeEntry(QStringLiteral("CornerRadius"), 1);
        styleGroup.writeEntry(QStringLiteral("ViewDrawFocusIndicator"), false);

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        KItemListWidget graphicsWidget;
        QWidget viewport;
        const auto renderFocus = [&](int buttonRadius, QStyle::State state, bool withFill) {
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), buttonRadius);
            config.sync();
            std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
            if (!style)
                return QImage();
            QImage image(QSize(120, 28), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            if (withFill) {
                QStyleOptionViewItem fill;
                fill.rect = QRect(0, 0, 120, 28);
                fill.state = QStyle::State_Selected | QStyle::State_Enabled | QStyle::State_Active;
                fill.viewItemPosition = QStyleOptionViewItem::OnlyOne;
                fill.styleObject = &graphicsWidget;
                fill.palette.setColor(QPalette::Highlight, QColor("#3f7fbf"));
                fill.palette.setColor(QPalette::Base, QColor("#1a1d24"));
                style->drawPrimitive(QStyle::PE_PanelItemViewItem, &fill, &painter, &viewport);
            }
            QStyleOptionFocusRect focus;
            focus.rect = QRect(0, 0, 120, 28);
            focus.state = state | QStyle::State_Enabled;
            focus.styleObject = &graphicsWidget;
            focus.palette.setColor(QPalette::Highlight, QColor("#3f7fbf"));
            focus.palette.setColor(QPalette::Base, QColor("#1a1d24"));
            style->drawPrimitive(QStyle::PE_FrameFocusRect, &focus, &painter, &viewport);
            painter.end();
            return image;
        };

        // Focus only (no fill): outline on the top edge, nothing inside.
        const QImage sharp = renderFocus(0, QStyle::State_HasFocus | QStyle::State_Selected, false);
        QVERIFY2(sharp.pixelColor(60, 0).alpha() > 200, "radius 0 should draw a focus outline");
        QCOMPARE(sharp.pixelColor(60, 14).alpha(), 0);
        const QImage rounded = renderFocus(8, QStyle::State_HasFocus | QStyle::State_Selected, false);
        QVERIFY2(rounded.pixelColor(60, 0).alpha() > 200, "radius 8 should draw a focus outline");
        QCOMPARE(rounded.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(rounded.pixelColor(60, 14).alpha(), 0);
        // Not current (no HasFocus): no outline, so multi-selection is not outlined.
        QCOMPARE(renderFocus(8, QStyle::State_Selected, false).pixelColor(60, 0).alpha(), 0);

        // Outline over the selected fill, same radius.
        const QImage sharpFill = renderFocus(0, QStyle::State_HasFocus | QStyle::State_Selected, true);
        QVERIFY2(sharpFill.pixelColor(60, 0).alpha() > 200, "radius 0 outline should sit over the fill");
        QVERIFY2(sharpFill.pixelColor(60, 14).alpha() > 40 && sharpFill.pixelColor(60, 14).alpha() < 140,
                 "selected fill should keep its translucent alpha under the outline");
        const QImage roundedFill = renderFocus(8, QStyle::State_HasFocus | QStyle::State_Selected, true);
        QVERIFY2(roundedFill.pixelColor(60, 0).alpha() > 200, "radius 8 outline should sit over the fill");
        QCOMPARE(roundedFill.pixelColor(0, 0).alpha(), 0);
        QVERIFY2(roundedFill.pixelColor(60, 14).alpha() > 40 && roundedFill.pixelColor(60, 14).alpha() < 140,
                 "selected fill should keep its translucent alpha under the outline");
    }

    void checkboxUsesAUniformEdge()
    {
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        QStyleOptionButton check;
        check.rect = QRect(6, 6, 20, 20);
        check.state = QStyle::State_Enabled | QStyle::State_Off;
        check.palette.setColor(QPalette::Button, QColor("#343a50"));
        check.palette.setColor(QPalette::ButtonText, QColor("#eef0fa"));

        QImage image(32, 32, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        style->drawPrimitive(QStyle::PE_IndicatorCheckBox, &check, &painter);
        painter.end();

        QCOMPARE(image.pixelColor(16, 8), image.pixelColor(16, 23));
        QVERIFY(image.pixelColor(16, 8) != image.pixelColor(16, 16));
        QCOMPARE(image.pixelColor(16, 26).alpha(), 0);
    }

    void controlBackgroundOpacity()
    {
        KConfig config(QStringLiteral("dmtrc"));
        auto settings = config.group("Style");
        const QStringList keys{QStringLiteral("QtButtonOpacity"), QStringLiteral("QtInputOpacity"),
                               QStringLiteral("QtTabOpacity"), QStringLiteral("QtSelectionOpacity")};
        const auto restore = qScopeGuard([&] {
            for (const auto &key : keys)
                settings.deleteEntry(key);
            config.sync();
        });

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto *plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));

        for (const int opacity : {100, 0}) {
            for (const auto &key : keys)
                settings.writeEntry(key, opacity);
            config.sync();
            std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
            QVERIFY(style);
            const auto render = [&](QStyleOption &option, auto draw) {
                option.rect = QRect(0, 0, 180, 48);
                option.state = QStyle::State_Enabled | QStyle::State_Active | QStyle::State_Selected;
                QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
                image.fill(Qt::transparent);
                QPainter painter(&image);
                draw(painter);
                painter.end();
                return image.pixelColor(90, 20).alpha();
            };

            QStyleOptionButton button;
            QStyleOptionFrame input;
            QStyleOptionTab tab;
            tab.shape = QTabBar::RoundedNorth;
            tab.position = QStyleOptionTab::OnlyOneTab;
            QStyleOptionViewItem selection;
            const int alphas[] = {
                render(button, [&](QPainter &p) { style->drawPrimitive(QStyle::PE_PanelButtonCommand, &button, &p); }),
                render(input, [&](QPainter &p) { style->drawPrimitive(QStyle::PE_FrameLineEdit, &input, &p); }),
                render(tab, [&](QPainter &p) { style->drawControl(QStyle::CE_TabBarTabShape, &tab, &p); }),
                render(selection, [&](QPainter &p) { style->drawPrimitive(QStyle::PE_PanelItemViewItem, &selection, &p); }),
            };
            for (const int alpha : alphas) {
                if (opacity == 0)
                    QCOMPARE(alpha, 0);
                else
                    QVERIFY(alpha > 0);
            }
        }
    }

    void itemViewFramesFollowItemViewOpacity()
    {
        // The 4px band around a side-panel viewport (frameContentsRect inset)
        // must follow QtItemViewOpacity like the viewport fill, not stay opaque.
        KConfig config(QStringLiteral("dmtrc"));
        KConfigGroup styleGroup(&config, QStringLiteral("Style"));
        const int originalItemViewOpacity = styleGroup.readEntry(QStringLiteral("QtItemViewOpacity"), 100);
        const bool originalSidePanelDrawFrame = styleGroup.readEntry(QStringLiteral("SidePanelDrawFrame"), false);
        const auto restoreConfig = qScopeGuard([&] {
            styleGroup.writeEntry(QStringLiteral("QtItemViewOpacity"), originalItemViewOpacity);
            styleGroup.writeEntry(QStringLiteral("SidePanelDrawFrame"), originalSidePanelDrawFrame);
            config.sync();
        });
        styleGroup.writeEntry(QStringLiteral("QtItemViewOpacity"), 25);
        styleGroup.writeEntry(QStringLiteral("SidePanelDrawFrame"), false);
        config.sync();

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        QDialog dialog;
        dialog.setAttribute(Qt::WA_TranslucentBackground);
        QListView list(&dialog);
        list.viewport()->setBackgroundRole(QPalette::Base);
        QPalette palette;
        palette.setColor(QPalette::Base, QColor(34, 52, 68));
        list.setPalette(palette);
        list.viewport()->setPalette(palette);

        QStyleOptionFrame frame;
        frame.state = QStyle::State_Sunken | QStyle::State_Enabled;
        frame.rect = QRect(0, 0, 120, 80);
        frame.palette = palette;

        for (const bool sidePanel : {false, true}) {
            list.setProperty("_kde_side_panel_view", sidePanel);
            QImage image(frame.rect.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(QColor(80, 90, 100, 61));
            QPainter painter(&image);
            style->drawPrimitive(QStyle::PE_Frame, &frame, &painter, &list);
            painter.end();

            // Both frame variants replace the 24% window fill with the 25% view fill.
            QCOMPARE(image.pixelColor(sidePanel ? 2 : 8, 40).alpha(), 64);
            QCOMPARE(image.pixelColor(60, 40).alpha(), 64);
        }

        QTableView table(&dialog);
        table.viewport()->setBackgroundRole(QPalette::Base);
        palette.setColor(QPalette::AlternateBase, QColor(22, 38, 50));
        palette.setColor(QPalette::Button, QColor(34, 52, 68));
        QStyleOptionViewItem row;
        row.state = QStyle::State_Enabled | QStyle::State_Active;
        row.rect = frame.rect;
        row.palette = palette;
        row.features = QStyleOptionViewItem::Alternate;
        const auto gridHint = QStyle::SH_Table_GridLineColor;
        const int gridColor = style->styleHint(gridHint, &row, &table);
        QCOMPARE(qAlpha(QRgb(gridColor)), 64);
        QStyleOptionHeader header;
        header.state = row.state;
        header.rect = row.rect;
        header.palette = palette;
        for (const bool isHeader : {false, true}) {
            QImage image(row.rect.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(isHeader ? QColor(34, 52, 68) : QColor(Qt::transparent));
            QPainter painter(&image);
            if (isHeader)
                style->drawControl(QStyle::CE_HeaderSection, &header, &painter, table.horizontalHeader());
            else {
                style->drawPrimitive(QStyle::PE_PanelItemViewRow, &row, &painter, &table);
                style->drawPrimitive(QStyle::PE_PanelItemViewItem, &row, &painter, &table);
            }
            painter.end();
            QCOMPARE(image.pixelColor(60, 40).alpha(), 64);
        }
    }

    void headerSectionsRoundFrameCorners()
    {
        // The first and last header sections (and the empty area past them)
        // must not paint a square dark corner over the rounded frame corner
        // of the scroll area they sit in.
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        // Dolphin-style: a horizontal header flush with the top/left of a
        // framed scroll area (no corner button offsetting it).
        QScrollArea scrollArea;
        scrollArea.setStyle(style.get());
        scrollArea.setFrameShape(QFrame::StyledPanel);
        scrollArea.setFrameShadow(QFrame::Sunken);
        scrollArea.resize(400, 300);
        scrollArea.show();
        QCoreApplication::processEvents();
        auto *header = new QHeaderView(Qt::Horizontal, &scrollArea);
        header->setGeometry(scrollArea.contentsRect().x(), scrollArea.contentsRect().y(),
                            scrollArea.contentsRect().width(), 32);
        QVERIFY(header->geometry().height() > 0);
        QVERIFY(header->geometry().top() == scrollArea.contentsRect().top());
        QVERIFY(header->geometry().left() == scrollArea.contentsRect().left());

        QPalette palette;
        palette.setColor(QPalette::Button, QColor(34, 52, 68));
        const auto renderSection = [&](const QRect &rect, QStyleOptionHeader::SectionPosition position) {
            QImage image(rect.right() + 1, 32, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QStyleOptionHeader option;
            option.state = QStyle::State_Enabled | QStyle::State_Active;
            option.orientation = Qt::Horizontal;
            option.position = position;
            option.rect = rect;
            option.palette = palette;
            QPainter painter(&image);
            style->drawControl(QStyle::CE_HeaderSection, &option, &painter, header);
            painter.end();
            return image;
        };

        const QImage first = renderSection(QRect(0, 0, 80, 32), QStyleOptionHeader::Beginning);
        QCOMPARE(first.pixelColor(0, 0).alpha(), 0);
        QVERIFY(first.pixelColor(40, 16) == QColor(34, 52, 68));

        const int headerWidth = header->width();
        const QImage last = renderSection(QRect(headerWidth - 80, 0, 80, 32), QStyleOptionHeader::End);
        QCOMPARE(last.pixelColor(headerWidth - 1, 0).alpha(), 0);
        QVERIFY(last.pixelColor(headerWidth - 40, 16) == QColor(34, 52, 68));

        QImage empty(headerWidth, 32, QImage::Format_ARGB32_Premultiplied);
        empty.fill(Qt::transparent);
        QStyleOption option;
        option.state = QStyle::State_Enabled | QStyle::State_Horizontal;
        option.rect = QRect(headerWidth - 80, 0, 80, 32);
        option.palette = palette;
        QPainter painter(&empty);
        style->drawControl(QStyle::CE_HeaderEmptyArea, &option, &painter, header);
        painter.end();
        QCOMPARE(empty.pixelColor(headerWidth - 1, 0).alpha(), 0);
        QVERIFY(empty.pixelColor(headerWidth - 40, 16) == QColor(34, 52, 68));
    }

    void connectedTabShapePaintsOnlySelectedTabWithOpenSeam()
    {
        // Connected: inactive tabs paint nothing (text only, label control),
        // the selected tab fills with the panel color and its pane-side
        // (bottom, for north) edge is repainted in that color, opening the
        // outline toward the pane instead of drawing a seam line.
        KConfig config(QStringLiteral("dmtrc"));
        KConfigGroup styleGroup(&config, QStringLiteral("Style"));
        const bool original = styleGroup.readEntry(QStringLiteral("TabBarConnectedStyle"), false);
        const auto restoreConfig = qScopeGuard([&] {
            styleGroup.writeEntry(QStringLiteral("TabBarConnectedStyle"), original);
            config.sync();
        });
        styleGroup.writeEntry(QStringLiteral("TabBarConnectedStyle"), true);
        config.sync();

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        const auto renderTab = [&](QStyle::State state) {
            QStyleOptionTab tab;
            tab.rect = QRect(0, 0, 120, 28);
            tab.shape = QTabBar::RoundedNorth;
            tab.position = QStyleOptionTab::OnlyOneTab;
            tab.state = state | QStyle::State_Enabled | QStyle::State_Active;
            tab.palette.setColor(QPalette::Window, QColor("#1c2733"));
            tab.palette.setColor(QPalette::Base, QColor("#2a3a4d"));
            tab.palette.setColor(QPalette::WindowText, QColor("#eef0fa"));
            QImage image(tab.rect.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            style->drawControl(QStyle::CE_TabBarTabShape, &tab, &painter);
            painter.end();
            return image;
        };

        const QImage inactive = renderTab(QStyle::State_None);
        QCOMPARE(inactive.pixelColor(60, 14).alpha(), 0);
        QCOMPARE(inactive.pixelColor(60, 1).alpha(), 0);

        const QImage selected = renderTab(QStyle::State_Selected);
        QVERIFY(selected.pixelColor(60, 14).alpha() > 200);
        // Bottom (pane-side) edge: same color as the fill, no outline seam.
        QCOMPARE(selected.pixelColor(60, 27), selected.pixelColor(60, 14));
        // Top edge keeps the outline.
        QVERIFY(selected.pixelColor(60, 1) != selected.pixelColor(60, 14));
    }

    void dolphinDocumentContentsStartAtTabBarEnd()
    {
        // Dolphin (document mode, north tabs): the pane already overlaps the
        // tab bar by TabBar_BaseOverlap - 1, so contents must start only
        // that overlap below the pane top, flush with the bar's end. The
        // general TabWidget_MarginWidth would leave a 3 px uncovered strip.
        // A plain QTabWidget keeps the general margin.
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        const auto contentsTop = [&](const QWidget &widget) {
            QStyleOptionTabWidgetFrame frameOpt;
            frameOpt.rect = QRect(0, 0, 400, 300);
            frameOpt.tabBarSize = QSize(400, 42);
            frameOpt.shape = QTabBar::RoundedNorth;
            frameOpt.lineWidth = 0; // document mode
            return style->subElementRect(QStyle::SE_TabWidgetTabContents, &frameOpt, &widget).top();
        };

        QTabWidget plain;
        // pane top is rect.top() + (42 - 1); general margin adds 4.
        QCOMPARE(contentsTop(plain), 42 - 1 + 4);

        DolphinTabWidget dolphin;
        // Only the 1 px overlap below the pane top: flush with the bar end.
        QCOMPARE(contentsTop(dolphin), 42 - 1 + 1);
    }

    void dolphinDocumentTabBarSpansFullWidth()
    {
        // Dolphin (document mode, north tabs) has no corner widgets, so
        // the tab bar must span the whole widget width. The right corner
        // bound is exclusive, but the generic width computation loses the
        // last pixel. A plain QTabWidget keeps the generic margin.
        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        const auto tabBarRect = [&](const QWidget &widget, Qt::LayoutDirection direction,
                                    QSize leftCorner, QSize rightCorner) {
            QStyleOptionTabWidgetFrame frameOpt;
            frameOpt.rect = QRect(0, 0, 400, 300);
            frameOpt.tabBarSize = QSize(400, 42);
            frameOpt.shape = QTabBar::RoundedNorth;
            frameOpt.lineWidth = 0; // document mode
            frameOpt.direction = direction;
            frameOpt.leftCornerWidgetSize = leftCorner;
            frameOpt.rightCornerWidgetSize = rightCorner;
            return style->subElementRect(QStyle::SE_TabWidgetTabBar, &frameOpt, &widget);
        };

        QTabWidget plain;
        QCOMPARE(tabBarRect(plain, Qt::LeftToRight, QSize(0, 0), QSize(0, 0)), QRect(0, 0, 399, 42));

        DolphinTabWidget dolphin;
        QCOMPARE(tabBarRect(dolphin, Qt::LeftToRight, QSize(0, 0), QSize(0, 0)), QRect(0, 0, 400, 42));
        QCOMPARE(tabBarRect(dolphin, Qt::LeftToRight, QSize(30, 20), QSize(10, 20)), QRect(30, 0, 360, 42));
        QCOMPARE(tabBarRect(dolphin, Qt::RightToLeft, QSize(0, 0), QSize(0, 0)), QRect(0, 0, 400, 42));
        // RTL mirrors the corners: the 10 px logical right corner is on
        // the physical left, the 30 px logical left corner on the right.
        QCOMPARE(tabBarRect(dolphin, Qt::RightToLeft, QSize(30, 20), QSize(10, 20)), QRect(10, 0, 360, 42));
    }

    void connectedFramePaintsUnifiedSilhouette()
    {
        // Integrated: paint a real QTabWidget frame through PE_FrameTabWidget.
        // The selected tab's flanks and the frame outline must form one
        // continuous trace: no gap between tab side and frame top edge, for
        // the first tab and for an intermediate tab.
        KConfig config(QStringLiteral("dmtrc"));
        KConfigGroup styleGroup(&config, QStringLiteral("Style"));
        const bool original = styleGroup.readEntry(QStringLiteral("TabBarConnectedStyle"), false);
        const auto restoreConfig = qScopeGuard([&] {
            styleGroup.writeEntry(QStringLiteral("TabBarConnectedStyle"), original);
            config.sync();
        });
        styleGroup.writeEntry(QStringLiteral("TabBarConnectedStyle"), true);
        config.sync();

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        QTabWidget tabWidget;
        tabWidget.addTab(new QWidget(&tabWidget), QStringLiteral("First"));
        tabWidget.addTab(new QWidget(&tabWidget), QStringLiteral("Second"));
        tabWidget.addTab(new QWidget(&tabWidget), QStringLiteral("Third"));
        tabWidget.setDocumentMode(false);
        tabWidget.resize(420, 320);
        tabWidget.show();
        QVERIFY(tabWidget.tabBar()->count() == 3);

        QRect paneRect;
        const auto renderFrame = [&](int index) {
            tabWidget.setCurrentIndex(index);
            QImage image(tabWidget.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QStyleOptionTabWidgetFrame frameOpt;
            frameOpt.rect = tabWidget.rect();
            frameOpt.tabBarSize = tabWidget.tabBar()->size();
            frameOpt.shape = tabWidget.tabBar()->shape();
            frameOpt.lineWidth = 1;
            frameOpt.palette.setColor(QPalette::Window, QColor("#1c2733"));
            frameOpt.palette.setColor(QPalette::WindowText, QColor("#eef0fa"));
            // QTabWidget::paintEvent passes the pane rect, not the whole
            // widget: resolve it first, then draw with it.
            paneRect = style->subElementRect(QStyle::SE_TabWidgetTabPane, &frameOpt, &tabWidget);
            frameOpt.rect = paneRect;
            QPainter painter(&image);
            style->drawPrimitive(QStyle::PE_FrameTabWidget, &frameOpt, &painter, &tabWidget);
            painter.end();
            return image;
        };

        for (const int index : {0, 1}) {
            const QImage image = renderFrame(index);
            const QRect tabRect = tabWidget.tabBar()->tabRect(index).translated(tabWidget.tabBar()->pos());
            const QColor interior = image.pixelColor(tabRect.left() + 10, tabRect.top() + 8);
            QVERIFY2(interior.alpha() > 200, qPrintable(QStringLiteral("tab %1 interior not filled").arg(index)));
            // Frame interior (below the tab bar) shares the panel fill.
            QVERIFY(image.pixelColor(210, 200) == interior);
            const int frameTop = paneRect.top() + 2; // Frame_FrameWidth inset
            // No line under the active tab: just below the tab's bottom,
            // inside its x range, is plain fill.
            QVERIFY2(image.pixelColor(tabRect.left() + 10, tabRect.bottom() + 2) == interior,
                     qPrintable(QStringLiteral("line under tab %1").arg(index)));
            // Frame top edge away from the tab keeps its outline.
            QVERIFY(image.pixelColor(410, frameTop) != interior);
            // Vertical flanks: outline at the tab side from just below the
            // tab top to above the shoulder (radius <= cornerRadius).
            for (int y = tabRect.top() + 4; y <= frameTop - 12; ++y) {
                QVERIFY2(image.pixelColor(tabRect.left() + 1, y) != interior,
                         qPrintable(QStringLiteral("gap in left flank of tab %1 at y=%2").arg(index).arg(y)));
                QVERIFY2(image.pixelColor(tabRect.right() - 1, y) != interior,
                         qPrintable(QStringLiteral("gap in right flank of tab %1 at y=%2").arg(index).arg(y)));
            }
            if (index == 0) {
                // First tab is flush with the frame's left edge: the left
                // outline runs uninterrupted down to the frame's bottom.
                const int x = paneRect.left() + 2;
                for (int y = tabRect.top() + 4; y < paneRect.bottom() - 14; ++y) {
                    QVERIFY2(image.pixelColor(x, y) != interior,
                             qPrintable(QStringLiteral("gap in flush left edge at y=%2").arg(y)));
                }
            } else {
                // Intermediate tab: each shoulder must reach the frame's
                // top edge. Two rows above it, the trace is either the
                // vertical flank or the shoulder arc (up to the corner
                // radius away from the flank), never a gap.
                const auto outlineNear = [&](int x0, int x1) {
                    for (int x = x0; x <= x1; ++x) {
                        const QColor px = image.pixelColor(x, frameTop - 2);
                        if (px.alpha() > 0 && px != interior)
                            return true;
                    }
                    return false;
                };
                // Left shoulder is the mirror of the right one: the arc
                // stays west of the flank, so the trace two rows above the
                // frame top appears at or west of the flank, never east of
                // it inside the tab.
                QVERIFY2(outlineNear(tabRect.left() - 12, tabRect.left() + 1),
                         "left shoulder does not reach the frame top edge");
                QVERIFY2(image.pixelColor(tabRect.left() + 10, frameTop - 2) == interior,
                         "left shoulder arc intrudes into the tab interior");
                QVERIFY2(outlineNear(tabRect.right() - 1, tabRect.right() + 12),
                         "right shoulder does not reach the frame top edge");
            }
        }

        QObject quickFrame;
        const QRectF quickPane(0, 40, 320, 160);
        const QRectF quickTab(80, 0, 80, 40);
        quickFrame.setProperty("dmtConnectedPaneRect", quickPane);
        quickFrame.setProperty("dmtConnectedTabRect", quickTab);
        QStyleOptionTabWidgetFrame quickOption;
        quickOption.rect = QRect(0, 0, 320, 200);
        quickOption.styleObject = &quickFrame;
        QImage quickImage(quickOption.rect.size(), QImage::Format_ARGB32_Premultiplied);
        quickImage.fill(Qt::transparent);
        QPainter quickPainter(&quickImage);
        style->drawPrimitive(QStyle::PE_FrameTabWidget, &quickOption, &quickPainter);
        quickPainter.end();
        QCOMPARE(quickImage.pixelColor(120, 40), quickImage.pixelColor(120, 80));
        QVERIFY(quickImage.pixelColor(120, 8).alpha() > 0);
        QCOMPARE(quickImage.pixelColor(40, 8).alpha(), 0);
        QVERIFY(quickImage.pixelColor(280, 40) != quickImage.pixelColor(280, 80));
    }

    void dolphinConnectedOutlineOverlayDrawsUnionOnly()
    {
        // Connected + document mode + DolphinTabWidget: polish creates a
        // mouse-transparent overlay that paints only the soft union stroke.
        // Non-document mode and plain QTabWidget get no visible overlay,
        // and unpolish removes it. The tab shape then omits its own
        // fallback outline (top edge is plain fill).
        KConfig config(QStringLiteral("dmtrc"));
        KConfigGroup styleGroup(&config, QStringLiteral("Style"));
        const bool original = styleGroup.readEntry(QStringLiteral("TabBarConnectedStyle"), false);
        const auto restoreConfig = qScopeGuard([&] {
            styleGroup.writeEntry(QStringLiteral("TabBarConnectedStyle"), original);
            config.sync();
        });
        styleGroup.writeEntry(QStringLiteral("TabBarConnectedStyle"), true);
        config.sync();

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        DolphinTabWidget dolphin;
        dolphin.addTab(new QWidget(&dolphin), QStringLiteral("First"));
        dolphin.addTab(new QWidget(&dolphin), QStringLiteral("Second"));
        dolphin.setDocumentMode(true);
        dolphin.resize(420, 320);
        dolphin.show();
        QCoreApplication::processEvents();
        style->polish(&dolphin);
        auto *overlay = dolphin.findChild<QWidget *>(QStringLiteral("_darkly_dolphin_connected_outline"));
        QVERIFY(overlay != nullptr);
        QVERIFY(overlay->testAttribute(Qt::WA_TransparentForMouseEvents));
        QCOMPARE(overlay->geometry(), dolphin.rect());
        QVERIFY(overlay->isVisible());

        const QImage shot = overlay->grab().toImage();
        QVERIFY(!shot.isNull());
        int stroked = 0;
        for (int y = 0; y < shot.height(); ++y)
            for (int x = 0; x < shot.width(); ++x) {
                const int alpha = shot.pixelColor(x, y).alpha();
                if (alpha > 0) {
                    ++stroked;
                    QVERIFY2(alpha <= 40, "overlay fills, not stroke-only");
                }
            }
        QVERIFY(stroked > 0);
        QVERIFY(stroked < shot.width() * shot.height() / 4);

        QTabWidget plain;
        plain.addTab(new QWidget(&plain), QStringLiteral("Only"));
        style->polish(&plain);
        QVERIFY(plain.findChild<QWidget *>(QStringLiteral("_darkly_dolphin_connected_outline")) == nullptr);

        DolphinTabWidget nonDocument;
        nonDocument.addTab(new QWidget(&nonDocument), QStringLiteral("Only"));
        nonDocument.setDocumentMode(false);
        nonDocument.resize(420, 320);
        nonDocument.show();
        QCoreApplication::processEvents();
        style->polish(&nonDocument);
        auto *hiddenOverlay = nonDocument.findChild<QWidget *>(QStringLiteral("_darkly_dolphin_connected_outline"));
        QVERIFY(hiddenOverlay != nullptr);
        QVERIFY(!hiddenOverlay->isVisible());

        // The visible overlay above proves dolphinConnectedOutlinePath is
        // non-empty here, which is what makes drawTabBarTabShapeControl
        // suppress its fallback outline in a real (non-drag) paint; a
        // QImage render counts as a drag, so it keeps the fallback.
        style->unpolish(&dolphin);
        QVERIFY(dolphin.findChild<QWidget *>(QStringLiteral("_darkly_dolphin_connected_outline")) == nullptr);
    }

    void dolphinDockSeparatorPaintsTranslucentSidebar()
    {
        // The 1 px vertical dock separator next to a translucent Dolphin
        // sidebar must be repainted with the sidebar's Window color at
        // DolphinSidebarOpacity, not left as an opaque parent pixel. The
        // handle spans stacked docks, so each dock's Y segment is painted
        // with that dock's own color.
        KConfig config(QStringLiteral("dmtrc"));
        KConfigGroup styleGroup(&config, QStringLiteral("Style"));
        const int originalOpacity = styleGroup.readEntry(QStringLiteral("DolphinSidebarOpacity"), 100);
        const auto restoreConfig = qScopeGuard([&] {
            styleGroup.writeEntry(QStringLiteral("DolphinSidebarOpacity"), originalOpacity);
            config.sync();
        });
        styleGroup.writeEntry(QStringLiteral("DolphinSidebarOpacity"), 50);
        config.sync();

        const QString originalAppName = qApp->applicationName();
        const auto restoreAppName = qScopeGuard([&] { qApp->setApplicationName(originalAppName); });

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
        QVERIFY(style != nullptr);

        qApp->setApplicationName(QStringLiteral("dolphin"));
        style->polish(qApp);

        QMainWindow mainWindow;
        // Request translucency before the docks can cause platform window creation.
        style->polish(&mainWindow);
        QVERIFY(mainWindow.testAttribute(Qt::WA_TranslucentBackground));
        mainWindow.setCentralWidget(new QWidget(&mainWindow));
        // Two stacked sidebar docks share one vertical handle spanning the
        // combined height, as in real Dolphin with Lugares and Carpetas.
        DolphinDockWidget places(QStringLiteral("Lugares"), &mainWindow);
        places.setWidget(new QWidget(&places));
        QPalette placesPalette = places.palette();
        placesPalette.setColor(QPalette::Window, QColor("#1c2733"));
        places.setPalette(placesPalette);
        DolphinDockWidget folders(QStringLiteral("Carpetas"), &mainWindow);
        folders.setWidget(new QWidget(&folders));
        QPalette foldersPalette = folders.palette();
        foldersPalette.setColor(QPalette::Window, QColor("#3d5a73"));
        folders.setPalette(foldersPalette);
        mainWindow.addDockWidget(Qt::LeftDockWidgetArea, &places);
        mainWindow.splitDockWidget(&places, &folders, Qt::Vertical);
        mainWindow.resize(600, 400);
        mainWindow.show();
        QCoreApplication::processEvents();
        if (!Darkly::windowHasAlphaChannel(mainWindow.windowHandle())) {
            QSKIP("This platform surface did not provide an alpha channel for the dock window.");
        }
        QVERIFY(mainWindow.testAttribute(Qt::WA_TranslucentBackground));
        QVERIFY(places.isVisible() && folders.isVisible());
        QVERIFY(places.geometry().width() > 0 && folders.geometry().width() > 0);
        QVERIFY(places.geometry().right() == folders.geometry().right());
        QVERIFY(places.geometry().top() != folders.geometry().top());

        const int separatorX = places.geometry().right() + 1;
        const int top = qMin(places.geometry().top(), folders.geometry().top());
        const int bottom = qMax(places.geometry().bottom(), folders.geometry().bottom());
        const QRect separator(separatorX, top, 1, bottom - top + 1);
        // The shared handle is taller than either dock alone.
        QVERIFY(separator.height() > places.geometry().height());
        QVERIFY(separator.height() > folders.geometry().height());
        QImage image(mainWindow.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QStyleOption option;
        option.initFrom(&mainWindow);
        option.rect = separator;
        option.state = QStyle::State_Enabled | QStyle::State_Active;
        option.palette = places.palette();
        QPainter painter(&image);
        style->drawPrimitive(QStyle::PE_IndicatorDockWidgetResizeHandle, &option, &painter, &mainWindow);
        painter.end();

        const auto checkSegment = [&](int y, const QColor &expected) {
            const QColor pixel = image.pixelColor(separator.left(), y);
            // Premultiplied storage may round each channel by up to 2.
            return pixel.alpha() > 120 && pixel.alpha() < 135
                && qAbs(pixel.red() - expected.red()) <= 2 && qAbs(pixel.green() - expected.green()) <= 2
                && qAbs(pixel.blue() - expected.blue()) <= 2;
        };
        QVERIFY2(checkSegment(places.geometry().top() + 10, QColor("#1c2733")),
                 qPrintable(QStringLiteral("Lugares segment not repainted with translucent sidebar color")));
        QVERIFY2(checkSegment(folders.geometry().top() + 10, QColor("#3d5a73")),
                 qPrintable(QStringLiteral("Carpetas segment not repainted with translucent sidebar color")));
    }

};

QTEST_MAIN(DmtStyleTest)
#include "dmtstyle_test.moc"
