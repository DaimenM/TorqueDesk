/**
 * @file main.cpp
 * @brief Entry point for the TorqueDesk Qt client.
 */
#include <QDebug>
#include <QApplication>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QFont>

#include <algorithm>
#include <cmath>

#include "client/MainWindows/LandingPage.h"
#include "client/MainWindows/HomePage.h"
#include "client/MainWindows/MainWindow.h"

namespace
{
double computeUiScaleFactor(const QScreen *screen)
{
    if (!screen)
    {
        return 1.0;
    }

    const QRect available = screen->availableGeometry();
    const double pixels = static_cast<double>(available.width()) *
                          static_cast<double>(available.height());
    const double baselinePixels = 1920.0 * 1080.0;
    const double resolutionScale = (pixels > 0.0)
                                       ? std::sqrt(pixels / baselinePixels)
                                       : 1.0;

    const double dpi = std::max(screen->logicalDotsPerInch(),
                                screen->physicalDotsPerInch());
    const double dpiScale = (dpi > 0.0) ? (dpi / 96.0) : 1.0;

    const double rawScale = std::max(resolutionScale, dpiScale);
    return std::clamp(rawScale, 1.0, 1.8);
}

void applyAdaptiveAppFontScale(QApplication &app)
{
    const double scale = computeUiScaleFactor(QGuiApplication::primaryScreen());
    if (scale <= 1.0)
    {
        return;
    }

    QFont font = app.font();
    const qreal basePointSize = font.pointSizeF() > 0.0 ? font.pointSizeF() : 9.0;
    font.setPointSizeF(basePointSize * static_cast<qreal>(scale));
    app.setFont(font);
}
} // namespace

int main(int argc, char *argv[])
{
    qDebug() << "Starting TorqueDesk client...";

#if QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif

    QApplication app(argc, argv);
    applyAdaptiveAppFontScale(app);

    MainWindow window;
    window.resize(600,700);
    window.show();

    int result = app.exec();
    qDebug() << "Event loop exited with code:" << result;
    return result;
}
