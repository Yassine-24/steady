#include "controller.h"
#include "rendering.h"
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <cstdio>
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    configureRendering();
    app.setApplicationName("Steady");
    app.setOrganizationName("Steady");
    app.setWindowIcon(QIcon(":/assets/logo.svg"));
    app.setQuitOnLastWindowClosed(!QSystemTrayIcon::isSystemTrayAvailable());
    QQuickStyle::setStyle("Basic");
    const auto args = app.arguments();
    const bool windowCheck = args.contains("--window-check");
    bool test = windowCheck || args.contains("--check") || args.contains("--gallery");
    QTemporaryDir temp;
    auto dir =
        test ? temp.path() : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QLockFile guard(dir + "/instance.lock");
    QDir().mkpath(dir);
    if (!test && !guard.tryLock(100))
        return 0;
    if (windowCheck)
        app.setQuitOnLastWindowClosed(false);
    Controller controller(test, dir + "/profiles.json");
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("bridge", &controller);
    bool errors = false;
    QObject::connect(&engine, &QQmlEngine::warnings, &app, [&](const auto &) { errors = true; });
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    // The menu bar can outlive the window for hours. Let the render loop drop
    // its scene and GPU buffers once the surface has gone away.
    window->setPersistentSceneGraph(false);
    window->setPersistentGraphics(false);
    QObject::connect(window, &QWindow::visibleChanged, window, [window](bool visible) {
        if (!visible)
            window->releaseResources();
    });
    if (QGuiApplication::platformName() == "cocoa")
        Input::appearance(reinterpret_cast<void *>(window->winId()));
    QObject::connect(&app, &QApplication::aboutToQuit, &controller, &Controller::pause);
    bool framePresented = false;
    if (windowCheck) {
        // A disposable session to check the menu bar workflow without touching system input.
        QObject::connect(
            window, &QQuickWindow::frameSwapped, &app, [&] { framePresented = true; },
            Qt::QueuedConnection);
        auto timer = new QTimer(&app);
        QObject::connect(timer, &QTimer::timeout, &app, [&, phase = 0]() mutable {
            if (phase == 0 || phase == 2 || phase == 4) {
                if (!window->isVisible() || !framePresented)
                    errors = true;
            } else if (window->isVisible()) {
                errors = true;
            }
            const char *labels[] = {"overview", "closed", "lab", "closed again", "restored"};
            std::printf("phase: %s\n", labels[phase]);
            std::fflush(stdout);
            QTimer::singleShot(800, &app, [&, step = phase] {
                if (step == 4) {
                    if (errors)
                        app.exit(2);
                    else {
                        QTimer::singleShot(600, &app, [] { QCoreApplication::exit(3); });
                        QCoreApplication::quit();
                    }
                } else if (step % 2 == 0) {
                    window->close();
                } else {
                    window->setProperty("page", step == 1 ? 4 : 0);
                    framePresented = false;
                    emit controller.showWindow();
                }
            });
            ++phase;
        });
        timer->start(2200);
    } else if (test) {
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
