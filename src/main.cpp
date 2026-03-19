/**
 * @file main.cpp
 * @brief Entry point for the TorqueDesk Qt client.
 */
#include <QDebug>
#include <QApplication>

#include "client/MainWindows/LandingPage.h"
#include "client/MainWindows/HomePage.h"
#include "client/MainWindows/MainWindow.h"

int main(int argc, char *argv[])
{
    qDebug() << "Starting TorqueDesk client...";
    QApplication app(argc, argv);

    MainWindow window;
    window.resize(600,700);
    window.show();

    int result = app.exec();
    qDebug() << "Event loop exited with code:" << result;
    return result;
}
