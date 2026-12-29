/*
 * Unit tests for StyleConfig UI module with DolphinViewOpacity
 *
 * Tests that the configuration UI properly handles the
 * DolphinViewOpacity slider and integrates with the config system.
 */

#include <QTest>
#include <QSlider>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QSignalSpy>

#include "darklyopacity.h"
#include "darklystyleconfigdata.h"

class StyleConfigTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_tempDir;

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();

    // UI component tests
    void testSliderRange();
    void testSliderDefaultValue();
    void testSliderSpinBoxSync();
    void testOpacityAlphaConversion();
    void testTransparencyConditionCheck();
    void testLineEditFocusAnimation();
    void testButtonCornerRadius();
    void testQtWindowOpacity();
    void testMenuOpacityTranslucentGate();
    void testPopupBackdropBlurDefault();
    void testQuickSwitchStyleDefault();
};

void StyleConfigTest::initTestCase()
{
    QVERIFY(m_tempDir.isValid());
    // Never touch the real dmtrc: XDG_CONFIG_HOME alone isolates KConfig.
    // QStandardPaths test mode would additionally redirect to shared ~/.qttest.
    qputenv("XDG_CONFIG_HOME", m_tempDir.filePath(QStringLiteral("config")).toLocal8Bit());
}

void StyleConfigTest::init()
{
    Darkly::StyleConfigData::self()->setDefaults();
}

void StyleConfigTest::cleanup()
{
}

void StyleConfigTest::testSliderRange()
{
    // Create a slider like the one in the UI
    QSlider slider;
    slider.setRange(0, 100);

    QCOMPARE(slider.minimum(), 0);
    QCOMPARE(slider.maximum(), 100);

    // Test that all valid opacity values are within range
    for (int i = 0; i <= 100; ++i) {
        slider.setValue(i);
        QCOMPARE(slider.value(), i);
    }
}

void StyleConfigTest::testSliderDefaultValue()
{
    // The default opacity should be 100 (fully opaque)
    int defaultValue = Darkly::StyleConfigData::dolphinViewOpacity();
    QCOMPARE(defaultValue, 100);

    // A slider initialized with this value should show 100
    QSlider slider;
    slider.setRange(0, 100);
    slider.setValue(defaultValue);
    QCOMPARE(slider.value(), 100);
}

void StyleConfigTest::testSliderSpinBoxSync()
{
    // Create slider and spinbox like in the UI
    QSlider slider;
    slider.setRange(0, 100);
    slider.setValue(100);

    QSpinBox spinBox;
    spinBox.setRange(0, 100);
    spinBox.setValue(100);

    // Connect them like in StyleConfig constructor
    QObject::connect(&slider, &QSlider::valueChanged,
                     &spinBox, &QSpinBox::setValue);
    QObject::connect(&spinBox, QOverload<int>::of(&QSpinBox::valueChanged),
                     &slider, &QSlider::setValue);

    // Change slider, spinbox should follow
    slider.setValue(50);
    QCOMPARE(spinBox.value(), 50);

    // Change spinbox, slider should follow
    spinBox.setValue(25);
    QCOMPARE(slider.value(), 25);

    // Test edge cases
    slider.setValue(0);
    QCOMPARE(spinBox.value(), 0);

    spinBox.setValue(100);
    QCOMPARE(slider.value(), 100);
}

void StyleConfigTest::testOpacityAlphaConversion()
{
    // Test conversion from opacity percentage to alpha float
    // This is how it's done in the style code:
    // backgroundColor.setAlphaF(StyleConfigData::dolphinViewOpacity() / 100.0);

    auto opacityToAlpha = [](int opacity) -> qreal {
        return opacity / 100.0;
    };

    // Test key values
    QCOMPARE(opacityToAlpha(0), 0.0);
    QCOMPARE(opacityToAlpha(50), 0.5);
    QCOMPARE(opacityToAlpha(100), 1.0);
    QCOMPARE(opacityToAlpha(25), 0.25);
    QCOMPARE(opacityToAlpha(75), 0.75);

    // Test that setting opacity and converting gives correct alpha
    Darkly::StyleConfigData::setDolphinViewOpacity(42);
    qreal alpha = Darkly::StyleConfigData::dolphinViewOpacity() / 100.0;
    QCOMPARE(alpha, 0.42);
}

void StyleConfigTest::testTransparencyConditionCheck()
{
    // Test the condition used throughout the code:
    // StyleConfigData::dolphinViewOpacity() < 100

    auto isTransparent = []() -> bool {
        return Darkly::StyleConfigData::dolphinViewOpacity() < 100;
    };

    // Default (100) should not be transparent
    Darkly::StyleConfigData::setDolphinViewOpacity(100);
    QVERIFY(!isTransparent());

    // 99 and below should be transparent
    Darkly::StyleConfigData::setDolphinViewOpacity(99);
    QVERIFY(isTransparent());

    Darkly::StyleConfigData::setDolphinViewOpacity(50);
    QVERIFY(isTransparent());

    Darkly::StyleConfigData::setDolphinViewOpacity(1);
    QVERIFY(isTransparent());

    Darkly::StyleConfigData::setDolphinViewOpacity(0);
    QVERIFY(isTransparent());

    // Back to 100 should not be transparent
    Darkly::StyleConfigData::setDolphinViewOpacity(100);
    QVERIFY(!isTransparent());
}

void StyleConfigTest::testLineEditFocusAnimation()
{
    // Fade is the default, wipe is available as an option
    QCOMPARE(Darkly::StyleConfigData::lineEditFocusAnimation(), int(Darkly::StyleConfigData::LFA_FADE));

    Darkly::StyleConfigData::setLineEditFocusAnimation(Darkly::StyleConfigData::LFA_WIPE);
    QCOMPARE(Darkly::StyleConfigData::lineEditFocusAnimation(), int(Darkly::StyleConfigData::LFA_WIPE));

    Darkly::StyleConfigData::setLineEditFocusAnimation(Darkly::StyleConfigData::LFA_FADE);
    QCOMPARE(Darkly::StyleConfigData::lineEditFocusAnimation(), int(Darkly::StyleConfigData::LFA_FADE));
}

void StyleConfigTest::testButtonCornerRadius()
{
    // -1 is the auto (capsule) default; 0 is square.
    QCOMPARE(Darkly::StyleConfigData::buttonCornerRadius(), -1);
    Darkly::StyleConfigData::setButtonCornerRadius(0);
    QCOMPARE(Darkly::StyleConfigData::buttonCornerRadius(), 0);
    Darkly::StyleConfigData::setButtonCornerRadius(8);
    QCOMPARE(Darkly::StyleConfigData::buttonCornerRadius(), 8);
    Darkly::StyleConfigData::setButtonCornerRadius(-1);
}

void StyleConfigTest::testQtWindowOpacity()
{
    // Default is fully opaque; boundaries are stored as-is.
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 100);
    for (int value : {0, 1, 55, 99, 100}) {
        Darkly::StyleConfigData::setQtWindowOpacity(value);
        QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), value);
    }

    // Independent from the dialog and Dolphin routes.
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    Darkly::StyleConfigData::setMenuOpacity(90);
    Darkly::StyleConfigData::setDolphinViewOpacity(30);
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 55);
    QCOMPARE(Darkly::StyleConfigData::menuOpacity(), 90);
    QCOMPARE(Darkly::StyleConfigData::dolphinViewOpacity(), 30);

    QDialog dialog;
    QVERIFY(Darkly::qtWindowOpacityApplies(&dialog, false, false));
    QVERIFY(!Darkly::qtWindowOpacityApplies(&dialog, true, false));
    QVERIFY(!Darkly::qtWindowOpacityApplies(&dialog, false, true));
    Darkly::StyleConfigData::setQtWindowOpacity(100);
    Darkly::StyleConfigData::setQtItemViewOpacity(55);
    QVERIFY(Darkly::qtSurfaceOpacityApplies(&dialog, false, false));
    QVERIFY(!Darkly::qtWindowOpacityApplies(&dialog, false, false));
    Darkly::StyleConfigData::setQtWindowOpacity(55);

    // Persists to the (temporary) config profile.
    Darkly::StyleConfigData::self()->save();
    Darkly::StyleConfigData::self()->setDefaults();
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 100);
    Darkly::StyleConfigData::self()->load();
    QCOMPARE(Darkly::StyleConfigData::qtWindowOpacity(), 55);
    QCOMPARE(Darkly::StyleConfigData::qtItemViewOpacity(), 55);
}

void StyleConfigTest::testMenuOpacityTranslucentGate()
{
    // The combo frame, dialog fallback and combo blur all key off this gate:
    // translucent only below 100, independent of QtWindowOpacity.
    Darkly::StyleConfigData::setMenuOpacity(100);
    QVERIFY(!Darkly::menuOpacityTranslucent());

    Darkly::StyleConfigData::setMenuOpacity(43);
    QVERIFY(Darkly::menuOpacityTranslucent());
    Darkly::StyleConfigData::setQtWindowOpacity(100);
    QVERIFY(Darkly::menuOpacityTranslucent());
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    QVERIFY(Darkly::menuOpacityTranslucent());

    Darkly::StyleConfigData::setMenuOpacity(99);
    QVERIFY(Darkly::menuOpacityTranslucent());
    Darkly::StyleConfigData::setMenuOpacity(100);
    QVERIFY(!Darkly::menuOpacityTranslucent());
}

void StyleConfigTest::testPopupBackdropBlurDefault()
{
    // Shared [Style] key: off by default, round-trips through save/load.
    QVERIFY(!Darkly::StyleConfigData::popupBackdropBlur());
    Darkly::StyleConfigData::setPopupBackdropBlur(true);
    QVERIFY(Darkly::StyleConfigData::popupBackdropBlur());
    Darkly::StyleConfigData::self()->save();
    Darkly::StyleConfigData::self()->setDefaults();
    QVERIFY(!Darkly::StyleConfigData::popupBackdropBlur());
    Darkly::StyleConfigData::self()->load();
    QVERIFY(Darkly::StyleConfigData::popupBackdropBlur());
    Darkly::StyleConfigData::setPopupBackdropBlur(false);
}

void StyleConfigTest::testQuickSwitchStyleDefault()
{
    // Missing [Style] entry means the wide DMT pill; round-trips through save/load.
    QVERIFY(Darkly::StyleConfigData::quickSwitchStyle());
    Darkly::StyleConfigData::setQuickSwitchStyle(false);
    QVERIFY(!Darkly::StyleConfigData::quickSwitchStyle());
    Darkly::StyleConfigData::self()->save();
    Darkly::StyleConfigData::self()->setDefaults();
    QVERIFY(Darkly::StyleConfigData::quickSwitchStyle());
    Darkly::StyleConfigData::self()->load();
    QVERIFY(!Darkly::StyleConfigData::quickSwitchStyle());
    Darkly::StyleConfigData::setQuickSwitchStyle(true);
}

QTEST_MAIN(StyleConfigTest)
#include "styleconfig_test.moc"
