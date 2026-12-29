#include <QScopeGuard>
#include <QTest>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <KConfig>
#include <KConfigGroup>

#include "plasmapanelopacity.h"

class PlasmaPanelOpacityTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_tempDir;
    QString m_dataHome;
    QString m_configHome;
    QString m_basePanel;
    QString m_basePopup;
    QString m_baseButton;
    QString m_baseLineedit;
    QString m_baseSwitch;
    QString m_baseSlider;
    QString m_baseTooltip;

    static bool writeFile(const QString &path, const QByteArray &contents)
    {
        if (!QFile::exists(path) && !QDir().mkpath(QFileInfo(path).absoluteDir().absolutePath()))
            return false;
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
    }

    static int countOccurrences(const QByteArray &haystack, const QByteArray &needle)
    {
        int count = 0;
        int offset = 0;
        while ((offset = haystack.indexOf(needle, offset)) != -1) {
            ++count;
            offset += needle.size();
        }
        return count;
    }

    static QByteArray readFile(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }

    QString themeDir(const QString &name) const
    {
        return m_dataHome + QStringLiteral("/plasma/desktoptheme/") + name;
    }

    void setTheme(const QString &name)
    {
        KConfig config(QStringLiteral("plasmarc"), KConfig::NoGlobals);
        auto group = config.group(QStringLiteral("Theme"));
        group.writeEntry(QStringLiteral("name"), name);
        config.sync();
    }

    QString currentTheme() const
    {
        const KConfig config(QStringLiteral("plasmarc"), KConfig::NoGlobals);
        return config.group(QStringLiteral("Theme")).readEntry(QStringLiteral("name"), QString{});
    }

    QString variantDir() const
    {
        return themeDir(currentTheme());
    }

    // Generated variants carry a 12-hex content fingerprint of the base
    // assets they rewrite, so a base edit mints a new variant ID.
    void verifyHashedVariant(const QString &opacities)
    {
        const QString name = currentTheme();
        const QString prefix = QStringLiteral("dmt-panel-v11-") + opacities + QLatin1Char('-');
        QVERIFY2(name.startsWith(prefix), qPrintable(name));
        const QString hash = name.mid(prefix.size());
        QCOMPARE(hash.size(), 12);
        for (const QChar &c : hash)
            QVERIFY((c >= QLatin1Char('0') && c <= QLatin1Char('9')) || (c >= QLatin1Char('a') && c <= QLatin1Char('f')));
    }

    void appendMarkerToBase(const QString &relative, const QString &marker)
    {
        const QString path = themeDir(QStringLiteral("dmt")) + QLatin1Char('/') + relative;
        QByteArray contents = readFile(path);
        QVERIFY(contents.contains("</svg>"));
        contents.replace("</svg>", ("<!-- " + marker + " --></svg>").toLocal8Bit());
        QVERIFY(writeFile(path, contents));
    }

    void writeMetadata(const QString &name, int panel, int popup = -1, int controls = -1)
    {
        QJsonObject plugin;
        plugin.insert(QStringLiteral("Id"), name);
        plugin.insert(QStringLiteral("Name"), QStringLiteral("Test"));
        QJsonObject info;
        info.insert(QStringLiteral("KPlugin"), plugin);
        info.insert(QStringLiteral("X-DMT-Panel-Opacity"), panel);
        if (popup >= 0)
            info.insert(QStringLiteral("X-DMT-Popup-Opacity"), popup);
        if (controls >= 0)
            info.insert(QStringLiteral("X-DMT-Controls-Opacity"), controls);
        writeFile(themeDir(name) + QStringLiteral("/metadata.json"), QJsonDocument(info).toJson());
    }

    void createBaseTheme()
    {
        QByteArray popup = "<svg><mask id=\"m\"/>";
        for (int i = 0; i < 9; ++i)
            popup += "<rect class=\"ColorScheme-Background\" style=\"opacity:0.92;fill:currentColor\"/>";
        m_basePanel = "<svg><path class=\"ColorScheme-Background\" style=\"opacity:0.9;fill:currentColor\"/></svg>";
        m_basePopup = popup + "</svg>";
        m_baseButton = "<svg>";
        for (int i = 0; i < 9; ++i)
            m_baseButton += "<rect class=\"ColorScheme-ButtonBackground\" style=\"opacity:0.94;fill:currentColor\"/>";
        m_baseButton += "</svg>";
        m_baseLineedit = "<svg>";
        for (int i = 0; i < 9; ++i)
            m_baseLineedit += "<rect class=\"ColorScheme-ViewBackground\" style=\"opacity:0.92;fill:currentColor\"/>";
        m_baseLineedit += "</svg>";
        m_baseSwitch = "<svg>";
        for (int i = 0; i < 5; ++i)
            m_baseSwitch += "<rect class=\"ColorScheme-ViewBackground\" style=\"opacity:1;fill:currentColor;fill-opacity:1;stroke-width:1.5\"/>";
        for (int i = 0; i < 3; ++i)
            m_baseSwitch += "<rect class=\"ColorScheme-ViewBackground\" style=\"fill:currentColor;fill-opacity:1;stroke-width:1.5\"/>";
        for (int i = 0; i < 2; ++i)
            m_baseSwitch += "<rect class=\"ColorScheme-Highlight\" style=\"opacity:1;fill:currentColor;fill-opacity:1;stroke-width:1.5\"/>";
        m_baseSwitch += "<rect class=\"ColorScheme-Highlight\" style=\"fill:currentColor;fill-opacity:1;stroke-width:1.5\"/>";
        m_baseSwitch += "<circle class=\"ColorScheme-ButtonBackground\" style=\"fill:currentColor;fill-opacity:1;stroke:currentColor;stroke-opacity:0.50\"/>";
        m_baseSwitch += "</svg>";
        m_baseSlider = "<svg>";
        for (int i = 0; i < 2; ++i)
            m_baseSlider += "<rect class=\"ColorScheme-ButtonBackground\" style=\"fill:currentColor;fill-opacity:1;stroke-width:0.999996\"/>";
        for (int i = 0; i < 2; ++i)
            m_baseSlider += "<rect class=\"ColorScheme-Highlight\" style=\"opacity:1;fill:currentColor;fill-opacity:1;stroke-width:0.999996\"/>";
        for (int i = 0; i < 2; ++i)
            m_baseSlider += "<circle class=\"ColorScheme-ButtonBackground\" style=\"opacity:1;fill:currentColor;fill-opacity:1;stroke:currentColor;stroke-opacity:0.50\"/>";
        for (int i = 0; i < 2; ++i)
            m_baseSlider += "<circle class=\"ColorScheme-ButtonHover\" style=\"opacity:1;fill:currentColor;fill-opacity:1;stroke:currentColor;stroke-opacity:0.50\"/>";
        // Inactive groove-center rail, then the highlighted center (its
        // opacity:1 prefix keeps it out of the inactive-rail needle).
        m_baseSlider += "<rect style=\"fill:#666666;fill-opacity:1;stroke-width:0.999997\"/>";
        m_baseSlider += "<rect style=\"opacity:1;fill:#666666;fill-opacity:1;stroke-width:0.999997\"/>";
        m_baseSlider += "</svg>";
        m_baseTooltip = "<svg><mask id=\"tooltip-mask\"/><rect class=\"ColorScheme-Text\" style=\"fill:currentColor\"/>";
        for (int i = 0; i < 9; ++i)
            m_baseTooltip += "<rect class=\"ColorScheme-TooltipBackground\" style=\"opacity:0.94;fill:currentColor\"/>";
        m_baseTooltip += "</svg>";
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/panel-background.svg"), m_basePanel.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/dialogs/background.svg"), m_basePopup.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/button.svg"), m_baseButton.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/lineedit.svg"), m_baseLineedit.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/switch.svg"), m_baseSwitch.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/slider.svg"), m_baseSlider.toLocal8Bit());
        writeFile(themeDir(QStringLiteral("dmt")) + QStringLiteral("/widgets/tooltip.svg"), m_baseTooltip.toLocal8Bit());
        writeMetadata(QStringLiteral("dmt"), 90, 100);
    }

    void resetFixture()
    {
        const QDir root(themeDir(QString{}).chopped(1));
        for (const auto &name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (name != QStringLiteral("dmt"))
                QDir(root.filePath(name)).removeRecursively();
        }
        setTheme(QStringLiteral("dmt"));
        QVERIFY(currentTheme() == QStringLiteral("dmt"));
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_tempDir.isValid());
        m_dataHome = m_tempDir.filePath(QStringLiteral("data"));
        m_configHome = m_tempDir.filePath(QStringLiteral("config"));
        // KConfig and QLockFile do not create the XDG config directory;
        // without it the first setTheme/apply silently fails.
        QVERIFY(QDir().mkpath(m_dataHome));
        QVERIFY(QDir().mkpath(m_configHome));
        qputenv("XDG_DATA_HOME", m_dataHome.toLocal8Bit());
        qputenv("XDG_CONFIG_HOME", m_configHome.toLocal8Bit());
        createBaseTheme();
        setTheme(QStringLiteral("dmt"));
        QVERIFY(currentTheme() == QStringLiteral("dmt"));
    }

    void init()
    {
        // Restore pristine base assets: refresh tests edit them.
        createBaseTheme();
        resetFixture();
    }

    void testDefaultsRestoreBase()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45, 50}));
        verifyHashedVariant(QStringLiteral("40-45-50"));
        QVERIFY(QFile::exists(variantDir()));
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({}));
        QCOMPARE(currentTheme(), QStringLiteral("dmt"));
        const QDir root = QFileInfo(themeDir(QStringLiteral("dmt"))).dir();
        QCOMPARE(root.entryList(QDir::Dirs | QDir::NoDotAndDotDot), QStringList{QStringLiteral("dmt")});
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{}}));
    }

    void testPopupOnlyScalesNineFills()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 45}));
        verifyHashedVariant(QStringLiteral("90-45-100"));
        const auto popup = readFile(variantDir() + QStringLiteral("/dialogs/background.svg"));
        QCOMPARE(countOccurrences(popup, "opacity:0.414;fill:currentColor"), 9);
        QCOMPARE(countOccurrences(popup, "opacity:0.92;fill:currentColor"), 0);
        QVERIFY(popup.contains("<mask id=\"m\"/>"));
        // Panel default: asset stays byte-identical to the base theme.
        QCOMPARE(readFile(variantDir() + QStringLiteral("/widgets/panel-background.svg")), m_basePanel.toLocal8Bit());
    }

    void testTooltipSharesPopupWithMinimum()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 45}));
        verifyHashedVariant(QStringLiteral("90-45-100"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{90, 45}}));
        const auto tooltip = readFile(variantDir() + QStringLiteral("/widgets/tooltip.svg"));
        QCOMPARE(countOccurrences(tooltip, "opacity:0.423;fill:currentColor"), 9);
        QCOMPARE(countOccurrences(tooltip, "opacity:0.94;fill:currentColor"), 0);
        QVERIFY(tooltip.contains("<mask id=\"tooltip-mask\"/>"));
        QVERIFY(tooltip.contains("class=\"ColorScheme-Text\""));
    }

    void testTooltipMinimumFloor()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 10}));
        const auto tooltip = readFile(variantDir() + QStringLiteral("/widgets/tooltip.svg"));
        // Popup scales freely; the tooltip keeps its 45% minimum tint.
        QCOMPARE(countOccurrences(tooltip, "opacity:0.423;fill:currentColor"), 9);
        const auto popup = readFile(variantDir() + QStringLiteral("/dialogs/background.svg"));
        QCOMPARE(countOccurrences(popup, "opacity:0.092;fill:currentColor"), 9);
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 80}));
        const auto scaled = readFile(variantDir() + QStringLiteral("/widgets/tooltip.svg"));
        QCOMPARE(countOccurrences(scaled, "opacity:0.752;fill:currentColor"), 9);
    }

    void testTooltipDefaultUnchanged()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 100}));
        verifyHashedVariant(QStringLiteral("40-100-100"));
        QCOMPARE(readFile(variantDir() + QStringLiteral("/widgets/tooltip.svg")), m_baseTooltip.toLocal8Bit());
    }

    void testPanelOnlyKeepsPopupByteIdentical()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 100}));
        verifyHashedVariant(QStringLiteral("40-100-100"));
        const auto panel = readFile(variantDir() + QStringLiteral("/widgets/panel-background.svg"));
        QCOMPARE(countOccurrences(panel, "opacity:0.4;fill:currentColor"), 1);
        QCOMPARE(readFile(variantDir() + QStringLiteral("/dialogs/background.svg")), m_basePopup.toLocal8Bit());
    }

    void testIndependentAndInvalid()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45}}));
        QVERIFY(!Darkly::applyPlasmaBackgroundOpacities({101, 45}));
        QVERIFY(!Darkly::applyPlasmaBackgroundOpacities({40, -1}));
        QVERIFY(!Darkly::applyPlasmaBackgroundOpacities({40, 45, 101}));
        QVERIFY(!Darkly::applyPlasmaBackgroundOpacities({40, 45, -1}));
        verifyHashedVariant(QStringLiteral("40-45-100"));
    }

    void testLegacyRecognition()
    {
        writeMetadata(QStringLiteral("dmt-panel-v9-40-45-44"), 40, 45, 44);
        setTheme(QStringLiteral("dmt-panel-v9-40-45-44"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45, 44}}));

        writeMetadata(QStringLiteral("dmt-panel-v10-40-45"), 40, 45);
        setTheme(QStringLiteral("dmt-panel-v10-40-45"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45, 100}}));

        writeMetadata(QStringLiteral("dmt-panel-v7-30-60"), 30, 60);
        setTheme(QStringLiteral("dmt-panel-v7-30-60"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{30, 60}}));

        writeMetadata(QStringLiteral("dmt-panel-v6-40"), 40);
        setTheme(QStringLiteral("dmt-panel-v6-40"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 100}}));

        writeMetadata(QStringLiteral("dmt-panel-v9-10-20-30"), 10, 21, 30);
        setTheme(QStringLiteral("dmt-panel-v9-10-20-30"));
        QVERIFY(!Darkly::plasmaBackgroundOpacities().has_value());

        // A v11 name with a malformed content hash is not a managed variant.
        writeMetadata(QStringLiteral("dmt-panel-v11-40-45-44-zzzzzzzzzzzz"), 40, 45, 44);
        setTheme(QStringLiteral("dmt-panel-v11-40-45-44-zzzzzzzzzzzz"));
        QVERIFY(!Darkly::plasmaBackgroundOpacities().has_value());
        writeMetadata(QStringLiteral("dmt-panel-v11-40-45-44-abc"), 40, 45, 44);
        setTheme(QStringLiteral("dmt-panel-v11-40-45-44-abc"));
        QVERIFY(!Darkly::plasmaBackgroundOpacities().has_value());

        const QString unicodeDigits = QStringLiteral("dmt-panel-v11-40-45-44-") + QString(12, QChar(0x0661));
        writeMetadata(unicodeDigits, 40, 45, 44);
        setTheme(unicodeDigits);
        QVERIFY(!Darkly::plasmaBackgroundOpacities().has_value());

        setTheme(QStringLiteral("some-user-theme"));
        QVERIFY(!Darkly::plasmaBackgroundOpacities().has_value());
    }

    void testLegacyMigrationPreservesDirectory()
    {
        writeMetadata(QStringLiteral("dmt-panel-v9-40-45-44"), 40, 45, 44);
        setTheme(QStringLiteral("dmt-panel-v9-40-45-44"));
        // Changing a value preserves the experimental controls value.
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 50, 44}));
        verifyHashedVariant(QStringLiteral("40-50-44"));
        QVERIFY(QFile::exists(themeDir(QStringLiteral("dmt-panel-v9-40-45-44")) + QStringLiteral("/metadata.json")));

        // Palette refresh leaves experimental variants untouched.
        setTheme(QStringLiteral("dmt-panel-v9-40-45-44"));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), QStringLiteral("dmt-panel-v9-40-45-44"));
    }

    void testV10MigrationPrunesOnlyGenerated()
    {
        writeMetadata(QStringLiteral("dmt-panel-v10-40-45"), 40, 45);
        setTheme(QStringLiteral("dmt-panel-v10-40-45"));
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        verifyHashedVariant(QStringLiteral("40-45-100"));
        QVERIFY(!QFile::exists(themeDir(QStringLiteral("dmt-panel-v10-40-45"))));

        // A v10 directory whose metadata disagrees with its name is not
        // provably generated and must survive an apply from the base theme.
        writeMetadata(QStringLiteral("dmt-panel-v10-10-20"), 10, 21);
        setTheme(QStringLiteral("dmt"));
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        QVERIFY(QFile::exists(themeDir(QStringLiteral("dmt-panel-v10-10-20")) + QStringLiteral("/metadata.json")));
    }

    void testControlsOnlyScalesBackgrounds()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 100, 45}));
        verifyHashedVariant(QStringLiteral("90-100-45"));
        QVERIFY((Darkly::plasmaBackgroundOpacities() == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{90, 100, 45}}));
        // Panel and popup defaults: assets stay byte-identical.
        QCOMPARE(readFile(variantDir() + QStringLiteral("/widgets/panel-background.svg")), m_basePanel.toLocal8Bit());
        QCOMPARE(readFile(variantDir() + QStringLiteral("/dialogs/background.svg")), m_basePopup.toLocal8Bit());
        const auto button = readFile(variantDir() + QStringLiteral("/widgets/button.svg"));
        QCOMPARE(countOccurrences(button, "opacity:0.423;fill:currentColor"), 9);
        QCOMPARE(countOccurrences(button, "opacity:0.94;fill:currentColor"), 0);
        const auto lineedit = readFile(variantDir() + QStringLiteral("/widgets/lineedit.svg"));
        QCOMPARE(countOccurrences(lineedit, "opacity:0.414;fill:currentColor"), 9);
        const auto switchSvg = readFile(variantDir() + QStringLiteral("/widgets/switch.svg"));
        // Only the inactive ViewBackground track fades; active Highlight and
        // the handle keep their original fill-opacity.
        QCOMPARE(countOccurrences(switchSvg, "fill-opacity:0.45;"), 8);
        QCOMPARE(countOccurrences(switchSvg, "fill-opacity:1;"), 4);
        const auto slider = readFile(variantDir() + QStringLiteral("/widgets/slider.svg"));
        // Only the groove ends and the inactive rail center fade; Highlight,
        // thumb, hover and the highlighted rail center stay.
        QCOMPARE(countOccurrences(slider, "fill-opacity:0.45;"), 3);
        QCOMPARE(countOccurrences(slider, "fill-opacity:1;"), 7);
    }

    void testControlsZeroKeepsStateIndicators()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({90, 100, 0}));
        verifyHashedVariant(QStringLiteral("90-100-0"));
        const auto button = readFile(variantDir() + QStringLiteral("/widgets/button.svg"));
        QCOMPARE(countOccurrences(button, "opacity:0;fill:currentColor"), 9);
        const auto switchSvg = readFile(variantDir() + QStringLiteral("/widgets/switch.svg"));
        QCOMPARE(countOccurrences(switchSvg, "fill-opacity:0;"), 8);
        QCOMPARE(countOccurrences(switchSvg, "fill-opacity:1;"), 4);
        const auto slider = readFile(variantDir() + QStringLiteral("/widgets/slider.svg"));
        QCOMPARE(countOccurrences(slider, "fill-opacity:0;"), 3);
        QCOMPARE(countOccurrences(slider, "fill-opacity:1;"), 7);
    }

    void testControlsDefaultLeavesAssetsUnchanged()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 100}));
        verifyHashedVariant(QStringLiteral("40-100-100"));
        QCOMPARE(readFile(variantDir() + QStringLiteral("/widgets/button.svg")), m_baseButton.toLocal8Bit());
        QCOMPARE(readFile(variantDir() + QStringLiteral("/widgets/lineedit.svg")), m_baseLineedit.toLocal8Bit());
        QCOMPARE(readFile(variantDir() + QStringLiteral("/widgets/switch.svg")), m_baseSwitch.toLocal8Bit());
        QCOMPARE(readFile(variantDir() + QStringLiteral("/widgets/slider.svg")), m_baseSlider.toLocal8Bit());
    }

    void testRefreshCurrentVariant()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        const QString before = currentTheme();
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), before);
        setTheme(QStringLiteral("dmt"));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), QStringLiteral("dmt"));
    }

    void testRefreshMigratesV10()
    {
        writeMetadata(QStringLiteral("dmt-panel-v10-40-45"), 40, 45);
        setTheme(QStringLiteral("dmt-panel-v10-40-45"));
        Darkly::refreshPlasmaPanelStyle();
        verifyHashedVariant(QStringLiteral("40-45-100"));
        QVERIFY(!QFile::exists(themeDir(QStringLiteral("dmt-panel-v10-40-45"))));
        const auto popup = readFile(variantDir() + QStringLiteral("/dialogs/background.svg"));
        QCOMPARE(countOccurrences(popup, "opacity:0.414;fill:currentColor"), 9);
        QVERIFY((Darkly::plasmaBackgroundOpacities()
                 == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45, 100}}));
        // A migrated variant is content-aware like a fresh one.
        const QString migrated = currentTheme();
        appendMarkerToBase(QStringLiteral("dialogs/background.svg"), QStringLiteral("migrated"));
        Darkly::refreshPlasmaPanelStyle();
        QVERIFY(currentTheme() != migrated);
        verifyHashedVariant(QStringLiteral("40-45-100"));
        QVERIFY(readFile(variantDir() + QStringLiteral("/dialogs/background.svg")).contains("migrated"));
    }

    void testRefreshRegeneratesWhenPopupChanges()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        const QString before = currentTheme();
        appendMarkerToBase(QStringLiteral("dialogs/background.svg"), QStringLiteral("popup-changed"));
        Darkly::refreshPlasmaPanelStyle();
        QVERIFY(currentTheme() != before);
        verifyHashedVariant(QStringLiteral("40-45-100"));
        const auto popup = readFile(variantDir() + QStringLiteral("/dialogs/background.svg"));
        QVERIFY(popup.contains("popup-changed"));
        QCOMPARE(countOccurrences(popup, "opacity:0.414;fill:currentColor"), 9);
        QVERIFY(popup.contains("<mask id=\"m\"/>"));
        QCOMPARE(countOccurrences(readFile(variantDir() + QStringLiteral("/widgets/panel-background.svg")),
                                  "opacity:0.4;fill:currentColor"),
                 1);
        QCOMPARE(countOccurrences(readFile(variantDir() + QStringLiteral("/widgets/tooltip.svg")),
                                  "opacity:0.423;fill:currentColor"),
                 9);
        QVERIFY((Darkly::plasmaBackgroundOpacities()
                 == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45, 100}}));
        QVERIFY(!QFile::exists(themeDir(before)));
        // Unchanged inputs keep the same variant and its file.
        const QString refreshed = currentTheme();
        const QByteArray generated = readFile(variantDir() + QStringLiteral("/dialogs/background.svg"));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), refreshed);
        QCOMPARE(readFile(variantDir() + QStringLiteral("/dialogs/background.svg")), generated);
    }

    void testRefreshRegeneratesWhenPanelChanges()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        const QString before = currentTheme();
        appendMarkerToBase(QStringLiteral("widgets/panel-background.svg"), QStringLiteral("panel-changed"));
        Darkly::refreshPlasmaPanelStyle();
        QVERIFY(currentTheme() != before);
        verifyHashedVariant(QStringLiteral("40-45-100"));
        const auto panel = readFile(variantDir() + QStringLiteral("/widgets/panel-background.svg"));
        QVERIFY(panel.contains("panel-changed"));
        QCOMPARE(countOccurrences(panel, "opacity:0.4;fill:currentColor"), 1);
        QCOMPARE(countOccurrences(readFile(variantDir() + QStringLiteral("/dialogs/background.svg")),
                                  "opacity:0.414;fill:currentColor"),
                 9);
    }

    void testRefreshRegeneratesWhenTooltipOrControlsChange()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45, 40}));
        const QString before = currentTheme();
        appendMarkerToBase(QStringLiteral("widgets/tooltip.svg"), QStringLiteral("tooltip-changed"));
        Darkly::refreshPlasmaPanelStyle();
        QVERIFY(currentTheme() != before);
        verifyHashedVariant(QStringLiteral("40-45-40"));
        const auto tooltip = readFile(variantDir() + QStringLiteral("/widgets/tooltip.svg"));
        QVERIFY(tooltip.contains("tooltip-changed"));
        QCOMPARE(countOccurrences(tooltip, "opacity:0.423;fill:currentColor"), 9);
        QVERIFY(tooltip.contains("<mask id=\"tooltip-mask\"/>"));

        const QString afterTooltip = currentTheme();
        appendMarkerToBase(QStringLiteral("widgets/button.svg"), QStringLiteral("button-changed"));
        Darkly::refreshPlasmaPanelStyle();
        QVERIFY(currentTheme() != afterTooltip);
        verifyHashedVariant(QStringLiteral("40-45-40"));
        const auto button = readFile(variantDir() + QStringLiteral("/widgets/button.svg"));
        QVERIFY(button.contains("button-changed"));
        // 0.94 * 40% = 0.376
        QCOMPARE(countOccurrences(button, "opacity:0.376;fill:currentColor"), 9);
        QVERIFY((Darkly::plasmaBackgroundOpacities()
                 == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45, 40}}));
    }

    void testRefreshRetainsLastGoodWhenBaseInvalid()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        const QString before = currentTheme();
        const QByteArray generated = readFile(variantDir() + QStringLiteral("/dialogs/background.svg"));
        // Break the popup token prepareTheme requires; refresh must not
        // switch to a variant that cannot be generated.
        const QString basePath = themeDir(QStringLiteral("dmt")) + QStringLiteral("/dialogs/background.svg");
        QByteArray base = readFile(basePath);
        base.replace("opacity:0.92;fill:currentColor", "opacity:0.91;fill:currentColor");
        QVERIFY(writeFile(basePath, base));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), before);
        QCOMPARE(readFile(variantDir() + QStringLiteral("/dialogs/background.svg")), generated);
        QVERIFY((Darkly::plasmaBackgroundOpacities()
                 == std::optional<Darkly::PlasmaBackgroundOpacities>{Darkly::PlasmaBackgroundOpacities{40, 45, 100}}));

        // Preserve the replacement tokens but make the SVG malformed.
        base = m_basePopup.toLocal8Bit();
        base.chop(QByteArrayLiteral("</svg>").size());
        QVERIFY(writeFile(basePath, base));
        Darkly::refreshPlasmaPanelStyle();
        QCOMPARE(currentTheme(), before);
        QCOMPARE(readFile(variantDir() + QStringLiteral("/dialogs/background.svg")), generated);
    }

    void testRefreshRelinksWhenBaseMoves()
    {
        QVERIFY(Darkly::applyPlasmaBackgroundOpacities({40, 45}));
        const QString before = currentTheme();
        const QString alternateData = m_tempDir.filePath(QStringLiteral("alternate"));
        const QString alternateTheme = alternateData + QStringLiteral("/plasma/desktoptheme/dmt");
        const QString baseTheme = themeDir(QStringLiteral("dmt"));
        QVERIFY(QDir().mkpath(QFileInfo(alternateTheme).absolutePath()));
        QVERIFY(QDir().rename(baseTheme, alternateTheme));
        const auto restoreBase = qScopeGuard([&] { QDir().rename(alternateTheme, baseTheme); });
        const QByteArray dataDirs = qgetenv("XDG_DATA_DIRS");
        const auto restoreDirs = qScopeGuard([&] { qputenv("XDG_DATA_DIRS", dataDirs); });
        qputenv("XDG_DATA_DIRS", QFile::encodeName(alternateData));

        const QString button = QStringLiteral("/widgets/button.svg");
        const QByteArray updated = m_baseButton.toLocal8Bit() + "<!-- new linked asset -->";
        QVERIFY(writeFile(alternateTheme + button, updated));
        Darkly::refreshPlasmaPanelStyle();
        QVERIFY(currentTheme() != before);
        verifyHashedVariant(QStringLiteral("40-45-100"));
        QCOMPARE(QFileInfo(variantDir() + button).symLinkTarget(), alternateTheme + button);
        QCOMPARE(readFile(variantDir() + button), updated);
        QVERIFY(!QFile::exists(themeDir(before)));
    }
};

QTEST_MAIN(PlasmaPanelOpacityTest)
#include "plasmapanelopacity_test.moc"
