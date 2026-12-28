#include "controller.h"
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Steady");
    app.setOrganizationName("Steady");
    app.setWindowIcon(QIcon(":/assets/logo.svg"));
    app.setQuitOnLastWindowClosed(false);
    QQuickStyle::setStyle("Basic");
    const auto args = app.arguments();
    bool test = args.contains("--check") || args.contains("--gallery");
    QTemporaryDir temp;
    auto dir =
        test ? temp.path() : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QLockFile guard(dir + "/instance.lock");
    QDir().mkpath(dir);
    if (!test && !guard.tryLock(100))
        return 0;
    Controller controller(test, dir + "/profiles.json");
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("bridge", &controller);
    bool errors = false;
    QObject::connect(&engine, &QQmlEngine::warnings, &app, [&](const auto &) { errors = true; });
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (QGuiApplication::platformName() == "cocoa")
        Input::appearance(reinterpret_cast<void *>(window->winId()));
    QObject::connect(&app, &QApplication::aboutToQuit, &controller, &Controller::pause);
    if (test) {
        const bool gallery = args.contains("--gallery");
        if (args.contains("--light"))
            controller.set("theme", 1);
        if (args.contains("--dark"))
            controller.set("theme", 2);
        if (args.contains("--large"))
            controller.set("large", true);
        if (args.contains("--small"))
            window->resize(window->minimumSize());
        auto timer = new QTimer(&app);
        QObject::connect(timer, &QTimer::timeout, &app, [&, gallery, i = 0]() mutable {
            if (gallery &&
                !window->grabWindow().save(QString("%1/view-%2.png").arg(args.last()).arg(i)))
                errors = true;
            if (++i == 8) {
                app.exit(errors ? 2 : 0);
                return;
            }
            window->setProperty("page", i);
        });
        timer->start(gallery ? 450 : 140);
    }
    return app.exec();
}
