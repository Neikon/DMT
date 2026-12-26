#include <QApplication>
#include <QDebug>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QStyle>
#include <QTimer>

#include <cstdio>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    const auto arguments = app.arguments();
    const bool kirigami = arguments.contains("--kirigami");
    app.setApplicationName(kirigami ? "DMT Gallery · Kirigami" : "DMT Gallery · Qt Quick");
    const QString flatpakId = qEnvironmentVariable("FLATPAK_ID");
    app.setDesktopFileName(flatpakId.isEmpty()
        ? (kirigami ? "io.github.Neikon.DMT.Gallery.Kirigami" : "io.github.Neikon.DMT.Gallery.Quick")
        : flatpakId);
    if (!flatpakId.isEmpty())
        app.setApplicationName(app.applicationName() + " (Flatpak)");
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle("org.kde.desktop");
        QQuickStyle::setFallbackStyle("Fusion");
    }

    QQmlApplicationEngine engine;
    engine.load(QUrl(kirigami ? "qrc:/dmt/gallery/KirigamiGallery.qml" : "qrc:/dmt/gallery/Quick.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    qInfo() << "Qt Quick Controls style:" << QQuickStyle::name() << "QStyle:" << app.style()->name();
    if (arguments.contains("--smoke")) {
        std::fprintf(stderr, "Display backend: %s · QStyle: %s · Controls: %s\n",
                     qPrintable(app.platformName()), qPrintable(app.style()->name()), qPrintable(QQuickStyle::name()));
        if (auto *dialog = engine.rootObjects().constFirst()->findChild<QObject *>("confirmationDialog"))
            QMetaObject::invokeMethod(dialog, "open");
        QTimer::singleShot(450, &app, &QCoreApplication::quit);
    }
    return app.exec();
}
