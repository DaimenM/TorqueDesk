/**
* @file HomePage.h
 * @brief Post-login home screen with navigation buttons.
 */

#ifndef HOMEPAGE_H
#define HOMEPAGE_H

#include <QWidget>
#include <QString>

class QPushButton;
class QLabel;

class HomePage : public QWidget {
    Q_OBJECT
public:
    explicit HomePage(QWidget *parent = nullptr);
    ~HomePage() override;

    void setTitle(const QString &title);

    signals:
        void findMechanicRequested();
    void jobDoneRequested();
    void messagesRequested();
    void vehiclesRequested();
    void logoutRequested();
    void profileViewRequested();

private:
    QLabel      *titleLabel             = nullptr;
    QPushButton *findMechanicButton      = nullptr;
    QPushButton *jobDoneButton          = nullptr;
    QPushButton *messagesButton         = nullptr;
    QPushButton *vehiclesButton         = nullptr;
    QPushButton *logoutButton           = nullptr;
    QPushButton *profileButton          = nullptr;
};

#endif // HOMEPAGE_H