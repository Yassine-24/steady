#pragma once

#include <QQuickWindow>

inline void configureRendering() {
#ifdef Q_OS_MACOS
    // This 2D interface is small enough to paint directly. Keep both Qt
    // overrides available for developers evaluating other rendering paths.
    if (qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND") &&
        qEnvironmentVariableIsEmpty("QSG_RHI_BACKEND"))
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
#endif
}
