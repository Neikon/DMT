/*
 * Unit tests for Darkly::qtWindowOpacityApplies
 *
 * Main Qt::Window windows and standard (non-fullscreen) QDialogs follow
 * QtWindowOpacity below 100; at 100 dialogs fall back to the MenuOpacity
 * route. Dolphin and Konsole keep their own routes.
 */

#include <QDialog>
#include <QStandardPaths>
#include <QTest>
#include <QWidget>

#include "darklyopacity.h"

class QtWindowOpacityTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();

    void testMainWindowAppliesBelow100();
    void testMainWindowNotAt100();
    void testDialogAppliesBelow100();
    void testDialogNotAt100();
    void testDialogExcludedForDolphinAndKonsole();
    void testMainWindowExcludedForDolphinAndKonsole();
    void testFullscreenDialogExcluded();
    void testChildWidgetDoesNotApply();
    void testNullDoesNotApply();
};

void QtWindowOpacityTest::init()
{
    Darkly::StyleConfigData::self()->setDefaults();
}

void QtWindowOpacityTest::testMainWindowAppliesBelow100()
{
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    QWidget window;
    QVERIFY(Darkly::qtWindowOpacityApplies(&window, false, false));
}

void QtWindowOpacityTest::testMainWindowNotAt100()
{
    QWidget window;
    QVERIFY(!Darkly::qtWindowOpacityApplies(&window, false, false));
}

void QtWindowOpacityTest::testDialogAppliesBelow100()
{
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    QDialog dialog;
    QVERIFY(Darkly::qtWindowOpacityApplies(&dialog, false, false));
}

void QtWindowOpacityTest::testDialogNotAt100()
{
    QDialog dialog;
    QVERIFY(!Darkly::qtWindowOpacityApplies(&dialog, false, false));
}

void QtWindowOpacityTest::testDialogExcludedForDolphinAndKonsole()
{
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    QDialog dialog;
    QVERIFY(!Darkly::qtWindowOpacityApplies(&dialog, true, false));
    QVERIFY(!Darkly::qtWindowOpacityApplies(&dialog, false, true));
}

void QtWindowOpacityTest::testMainWindowExcludedForDolphinAndKonsole()
{
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    QWidget window;
    QVERIFY(!Darkly::qtWindowOpacityApplies(&window, true, false));
    QVERIFY(!Darkly::qtWindowOpacityApplies(&window, false, true));
}

void QtWindowOpacityTest::testFullscreenDialogExcluded()
{
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    QDialog dialog;
    dialog.setWindowState(Qt::WindowFullScreen);
    QVERIFY(dialog.isFullScreen());
    QVERIFY(!Darkly::qtWindowOpacityApplies(&dialog, false, false));
}

void QtWindowOpacityTest::testChildWidgetDoesNotApply()
{
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    QDialog dialog;
    QWidget child(&dialog);
    QVERIFY(!Darkly::qtWindowOpacityApplies(&child, false, false));
}

void QtWindowOpacityTest::testNullDoesNotApply()
{
    Darkly::StyleConfigData::setQtWindowOpacity(55);
    QVERIFY(!Darkly::qtWindowOpacityApplies(nullptr, false, false));
}

QTEST_MAIN(QtWindowOpacityTest)
#include "qtwindowopacity_test.moc"
