/**
 * @file HomePage.h
 * @brief Post-login home screen with navigation buttons.
 */

#ifndef HOMEPAGE_H
#define HOMEPAGE_H

#include <QWidget>
#include <QString>

#include <memory>

class QVBoxLayout;
class QHBoxLayout;
class QPushButton;
class QLabel;
class QSpacerItem;


class HomePage : public QWidget{
    Q_OBJECT
public:
    /**
     * @brief Construct the post-login home screen.
     * @param parent Parent widget for Qt ownership.
     */
    HomePage(QWidget *parent = nullptr);

    /**
     * @brief Update the heading shown on the page.
     * @param title New title text for the authenticated user's landing screen.
     */
    void setTitle(const QString &title);

    ~HomePage() override;

signals:
    void findAppointmentsRequested();
    void jobDoneRequested();
    void messagesRequested();
    void logoutRequested();
    void profileViewRequested();

private:
    QLabel      *titleLabel;
    QPushButton *findAppointmentsButton, *profileButton;
    QPushButton *jobDoneButton;
    QPushButton *messagesButton;
    QPushButton *logoutButton;
};

enum PageIndex{
    homePage=0,
    appointmentsPage =1,
    jobsDonePage,
    messagesPage,
    profileViewPage,
};



#endif //HOMEPAGE_H