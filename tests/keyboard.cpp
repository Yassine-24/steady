// The keyboard test links this in-memory device instead of a platform adapter.
// Even when the real controller enables assistance it cannot touch system input.
#include "controller.h"
#include "rendering.h"
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QQuickItem>
#include <QtTest>

namespace {
Input::Access authorization = Input::Access::ready;
class TestInput final : public Input {
    int state = 0;

  public:
    bool start(steady::Settings, bool) override {
        state = 1;
        return true;
    }
    void configure(steady::Settings) override {}
    void stop() override { state = 0; }
    void arm() override { state = 2; }
    Metrics metrics() override { return {state}; }
    bool shortcuts(char, char, std::function<void(bool)>) override { return true; }
};
} // namespace
std::unique_ptr<Input> Input::create() { return std::make_unique<TestInput>(); }
Input::Access Input::access() { return authorization; }
void Input::revealApplication() {}
bool Input::reducedMotion() { return true; }
void Input::request() { QFAIL("No permission prompt should be needed"); }
void Input::appearance(void *) {}

class Keyboard : public QObject {
    Q_OBJECT
    QQuickWindow *window = nullptr;
    bool press(const QString &label) {
        QTest::qWait(65);
        for (int i = 0; i < 65; i++) {
            auto item = window->activeFocusItem();
            if (item && item->isVisible() && item->isEnabled() &&
                item->property("text").toString() == label) {
                QTest::keyClick(window, Qt::Key_Space);
                QTest::qWait(65);
                return true;
            }
            QTest::keyClick(window, Qt::Key_Tab);
        }
        qWarning() << "Unable to reach" << label << "on page" << window->property("page");
        return false;
    }
    void round(int expected) {
        auto cal = window->findChild<QQuickItem *>("calibration");
        QVERIFY(cal);
        auto field = cal->findChild<QQuickItem *>("arena");
        QVERIFY(field);
        QTRY_VERIFY(field->hasActiveFocus() && field->width() > 400 && field->height() > 200);
        QTest::qWait(100);
        for (int i = 0; i < 6; i++) {
            QCOMPARE(cal->property("stage").toInt(), expected);
            auto value = field->property("goal");
            auto goal = value.canConvert<QJSValue>() ? value.value<QJSValue>().toVariant().toList()
                                                     : value.toList();
            QCOMPARE(goal.size(), 3);
            const double x = field->width() * goal[0].toDouble(),
                         y = field->height() * goal[1].toDouble();
            auto move = [&](const char *axis, double target, Qt::Key less, Qt::Key more) {
                const double delta = target - field->property(axis).toDouble();
                for (int j = 0; j < qRound(std::abs(delta) / 15); j++)
                    QTest::keyClick(window, delta < 0 ? less : more);
            };
            move("rawX", x, Qt::Key_Left, Qt::Key_Right);
            move("rawY", y, Qt::Key_Up, Qt::Key_Down);
            QTRY_VERIFY_WITH_TIMEOUT(std::hypot(field->property("px").toDouble() - x,
                                                field->property("py").toDouble() - y) < 15,
                                     1500);
            QTest::keyClick(window, Qt::Key_Space);
            if (i < 5)
                QCOMPARE(field->property("hits").toInt(), i + 1);
        }
    }
  private slots:
    void cleanup() { authorization = Input::Access::ready; }
    void permissions() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        authorization = Input::Access::needsAccessibility;
        Controller c(false, dir.filePath("permissions.json"));
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("bridge", &c);
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        auto dialog = window->findChild<QObject *>("accessPopup");
        QVERIFY(dialog);
        QVERIFY(!c.permission() && !c.needsPosting());
        QVERIFY(press("Try for 30s"));
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(c.state(), 0);
        authorization = Input::Access::needsPosting;
        QTRY_VERIFY(c.needsPosting());
        QVERIFY(!c.permission());
        QCOMPARE(c.state(), 0);
        authorization = Input::Access::ready;
        c.checkAccess();
        QVERIFY(c.permission());
        QCOMPARE(c.state(), 0);
        QVERIFY(press("Start trial"));
        QCOMPARE(c.state(), 1);
        QVERIFY(c.remaining() > 0);
        c.arm();
        QTest::qWait(310);
        QCOMPARE(c.state(), 1);
        authorization = Input::Access::needsAccessibility;
        QTRY_COMPARE(c.state(), 0);
        QCOMPARE(c.remaining(), 0);
        authorization = Input::Access::ready;
        QTRY_VERIFY(c.permission());
        QCOMPARE(c.state(), 0);
    }
    void chooseBAndResume() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto path = dir.filePath("keyboard.json");
        {
            Controller c(false, path);
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("bridge", &c);
            engine.load(QUrl("qrc:/ui/Main.qml"));
            QVERIFY(!engine.rootObjects().isEmpty());
            window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(window && QTest::qWaitForWindowExposed(window));
            QVERIFY(press("Enable assistance"));
            QCOMPARE(c.state(), 1);
            QVERIFY(press("Calibrate"));
            QVERIFY(press("Start quick"));
            QCOMPARE(c.state(), 0);
            QVERIFY(press("Skip hold"));
            round(2);
            if (QTest::currentTestFailed())
                return;
            round(6);
            if (QTest::currentTestFailed())
                return;
            round(7);
            if (QTest::currentTestFailed())
                return;
            QVERIFY(press("Save B"));
            QCOMPARE(c.history().size(), 1);
            QCOMPARE(c.cfg()["strength"].toInt(), 32);
            QVERIFY(press("Overview"));
            QVERIFY(press("Enable assistance"));
            QCOMPARE(c.state(), 1);
            QVERIFY(press("Pause"));
            QCOMPARE(c.state(), 0);
            QVERIFY(press("Enable assistance"));
            QCOMPARE(c.state(), 1);
            QVERIFY(press("Pause"));
        }
        Controller reopened(true, path);
        QCOMPARE(reopened.cfg()["strength"].toInt(), 32);
        QCOMPARE(reopened.history().size(), 1);
        QCOMPARE(reopened.state(), 0);
    }
};
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    configureRendering();
    QQuickStyle::setStyle("Basic");
    Keyboard tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "keyboard.moc"
