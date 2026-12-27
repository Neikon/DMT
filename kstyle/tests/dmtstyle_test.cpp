// SPDX-License-Identifier: GPL-2.0-or-later

#include <QFile>
#include <QGraphicsWidget>
#include <QImage>
#include <QScrollArea>
#include <QLineEdit>
#include <QStyleOption>
#include <QPainter>
#include <QPluginLoader>
#include <QScopeGuard>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionFrame>
#include <QStyleOptionToolButton>
#include <QStyleOptionViewItem>
#include <QStylePlugin>
#include <QTemporaryDir>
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

    void dolphinItemViewSelectionUsesButtonCornerRadius()
    {
        // The plugin has its own StyleConfigData singleton, so edit dmtrc and
        // construct a fresh style per case (construction reloads the config).
        KConfig config(QStringLiteral("dmtrc"));
        KConfigGroup common(&config, QStringLiteral("Common"));
        KConfigGroup styleGroup(&config, QStringLiteral("Style"));
        const int originalCornerRadius = common.readEntry(QStringLiteral("CornerRadius"), 12);
        const int originalButtonRadius = common.readEntry(QStringLiteral("ButtonCornerRadius"), -1);
        const bool originalNewSelection = styleGroup.readEntry(QStringLiteral("NewDolphinSelectionStyle"), false);
        const auto restoreConfig = qScopeGuard([&] {
            common.writeEntry(QStringLiteral("CornerRadius"), originalCornerRadius);
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), originalButtonRadius);
            styleGroup.writeEntry(QStringLiteral("NewDolphinSelectionStyle"), originalNewSelection);
            config.sync();
        });
        common.writeEntry(QStringLiteral("CornerRadius"), 1);
        styleGroup.writeEntry(QStringLiteral("NewDolphinSelectionStyle"), false);

        QPluginLoader loader(QStringLiteral(DMT_STYLE_PLUGIN));
        auto plugin = qobject_cast<QStylePlugin *>(loader.instance());
        QVERIFY2(plugin, qPrintable(loader.errorString()));
        const auto makeStyle = [&]() -> std::unique_ptr<QStyle> {
            std::unique_ptr<QStyle> style(plugin->create(QStringLiteral("DMT")));
            if (!style)
                return {};
            return style;
        };

        // Dolphin (KItemListView) draws PE_PanelItemViewItem with the KItemListWidget
        // as styleObject and a plain viewport widget.
        KItemListWidget graphicsWidget;
        QWidget viewport;
        const auto render = [&](QStyle *style, QStyle::State state) {
            QStyleOptionViewItem option;
            option.rect = QRect(0, 0, 120, 28);
            option.state = state | QStyle::State_Enabled | QStyle::State_Active;
            option.viewItemPosition = QStyleOptionViewItem::OnlyOne;
            option.styleObject = &graphicsWidget;
            option.palette.setColor(QPalette::Highlight, QColor("#3f7fbf"));
            QImage image(option.rect.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            style->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, &painter, &viewport);
            painter.end();
            return image;
        };
        const auto renderWithRadius = [&](int buttonRadius, QStyle::State state) {
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), buttonRadius);
            config.sync();
            auto style = makeStyle();
            if (!style)
                return QImage();
            return render(style.get(), state);
        };

        QVERIFY(renderWithRadius(0, QStyle::State_Selected).pixelColor(0, 0).alpha() > 200);

        const QImage selected = renderWithRadius(8, QStyle::State_Selected);
        QCOMPARE(selected.pixelColor(1, 1).alpha(), 0);
        QVERIFY(selected.pixelColor(60, 14).alpha() > 200);
        const QImage hovered = renderWithRadius(8, QStyle::State_MouseOver);
        QCOMPARE(hovered.pixelColor(1, 1).alpha(), 0);
        QVERIFY(hovered.pixelColor(60, 14).alpha() > 0);

        // Auto keeps the generic CornerRadius (1), not the capsule.
        QVERIFY(renderWithRadius(-1, QStyle::State_Selected).pixelColor(0, 7).alpha() > 200);
    }

    void dolphinItemViewSelectionKeepsBreezeColorsWithExplicitRadius()
    {
        // With NewDolphinSelectionStyle an explicit radius bypasses Dolphin's
        // breeze self-paint, so DMT must keep its translucent fill and hover
        // (Highlight 0.32, selected+hover 0.40, hover-only Text 0.06).
        KConfig config(QStringLiteral("dmtrc"));
        KConfigGroup common(&config, QStringLiteral("Common"));
        const int originalCornerRadius = common.readEntry(QStringLiteral("CornerRadius"), 12);
        const int originalButtonRadius = common.readEntry(QStringLiteral("ButtonCornerRadius"), -1);
        KConfigGroup styleGroup(&config, QStringLiteral("Style"));
        const bool originalNewSelection = styleGroup.readEntry(QStringLiteral("NewDolphinSelectionStyle"), false);
        const auto restoreConfig = qScopeGuard([&] {
            common.writeEntry(QStringLiteral("CornerRadius"), originalCornerRadius);
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), originalButtonRadius);
            styleGroup.writeEntry(QStringLiteral("NewDolphinSelectionStyle"), originalNewSelection);
            config.sync();
        });
        common.writeEntry(QStringLiteral("CornerRadius"), 1);
        styleGroup.writeEntry(QStringLiteral("NewDolphinSelectionStyle"), true);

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
        const bool originalNewSelection = styleGroup.readEntry(QStringLiteral("NewDolphinSelectionStyle"), false);
        const auto restoreConfig = qScopeGuard([&] {
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), originalButtonRadius);
            styleGroup.writeEntry(QStringLiteral("NewDolphinSelectionStyle"), originalNewSelection);
            config.sync();
        });
        styleGroup.writeEntry(QStringLiteral("NewDolphinSelectionStyle"), true);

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
        const bool originalNewSelection = styleGroup.readEntry(QStringLiteral("NewDolphinSelectionStyle"), false);
        const bool originalFocusIndicator = styleGroup.readEntry(QStringLiteral("ViewDrawFocusIndicator"), true);
        const auto restoreConfig = qScopeGuard([&] {
            common.writeEntry(QStringLiteral("CornerRadius"), originalCornerRadius);
            common.writeEntry(QStringLiteral("ButtonCornerRadius"), originalButtonRadius);
            styleGroup.writeEntry(QStringLiteral("NewDolphinSelectionStyle"), originalNewSelection);
            styleGroup.writeEntry(QStringLiteral("ViewDrawFocusIndicator"), originalFocusIndicator);
            config.sync();
        });
        common.writeEntry(QStringLiteral("CornerRadius"), 1);
        styleGroup.writeEntry(QStringLiteral("NewDolphinSelectionStyle"), true);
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

};

QTEST_MAIN(DmtStyleTest)
#include "dmtstyle_test.moc"
