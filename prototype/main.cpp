#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QSettings>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QDebug>
#include "DemoController.h"

int main(int argc, char *argv[])
{
    QElapsedTimer startup;
    startup.start();
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("CalendarQuickPrototype"));
    QTemporaryDir sandbox;
    if (!sandbox.isValid()) { qCritical() << "CAL01: temporary directory unavailable"; return 1; }

    // AppSettings has explicit legacy org/app names. Isolate BOTH settings scopes
    // before constructing it; no path arguments or production data access.
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, sandbox.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, sandbox.path());
#ifdef Q_OS_ANDROID
    // Desktop CTest is not available on Android. Exercise the same core
    // assertions on a separate disposable fixture, then destroy the controller
    // (including its SQL connection and injected clocks) before opening UI data.
    {
        DemoController androidProbe(sandbox.filePath(QStringLiteral("android-probe.sqlite")));
        if (!androidProbe.initialize() || !androidProbe.smoke()) {
            qCritical() << "CAL01_ANDROID_CORE_SMOKE_FAIL";
            return 5;
        }
        qInfo() << "CAL01_ANDROID_CORE_SMOKE_PASS";
    }
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &app,
                     [](Qt::ApplicationState state) {
        qInfo() << "CAL01_ANDROID_STATE" << state;
    });
    qInfo() << "CAL01_ANDROID_STATE_INITIAL" << app.applicationState();
#endif
    DemoController controller(sandbox.filePath(QStringLiteral("demo.sqlite")));
    if (!controller.initialize()) { qCritical() << "CAL01: fixture initialization failed"; return 2; }
    const bool smoke = app.arguments().contains(QStringLiteral("--smoke"));
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("demoController"), &controller);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Calendar/Prototype/Main.qml")));
    if (engine.rootObjects().isEmpty()) { qCritical() << "CAL01: QML load failed"; return 3; }
    app.processEvents();
    qInfo() << "CAL01 QML loaded; startup-to-first-events ms:" << startup.elapsed();
#ifdef Q_OS_ANDROID
    qInfo() << "CAL01_ANDROID_QML_READY";
#endif
    if (smoke) {
        if (!controller.smoke()) return 4;
        app.processEvents();
        qInfo() << "CAL01_SMOKE_PASS";
        return 0;
    }
    return app.exec();
}
