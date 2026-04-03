#pragma once

#include <QWidget>
#include "torquedesk/Types.h"

class TorqueNetworkManager;
class EditProfilePage;
class QStackedWidget;
class QPushButton;
class QLabel;
class QWidget;

class ProfilePage : public QWidget
{
    Q_OBJECT

public:
    explicit ProfilePage(TorqueNetworkManager *network, QWidget *parent = nullptr);
    ~ProfilePage() override;

    void setCurrentUser(UserId userId, UserRole role);
    void loadProfile();

    signals:
        void backRequested();

private slots:
    void onProfileLoaded();
    void onMechanicLoaded();
    void onMonthlyEarningsLoaded();

private:
    void showOverview();
    void showEditProfile();
    void fetchOverviewData();

    TorqueNetworkManager *m_network  = nullptr;
    UserId                m_userId   = -1;
    UserRole              m_userRole = UserRole::CUSTOMER;

    QStackedWidget  *m_stack           = nullptr;
    QWidget         *m_overviewPage    = nullptr;
    EditProfilePage *m_editProfilePage = nullptr;

    // Common
    QLabel *m_errorLabel    = nullptr;
    QLabel *m_fullNameValue = nullptr;
    QLabel *m_emailValue    = nullptr;
    QLabel *m_phoneValue    = nullptr;

    // Mechanic-only
    QWidget *m_mechanicSection   = nullptr;
    QLabel  *m_shopNameValue     = nullptr;
    QLabel  *m_hourlyRateValue   = nullptr;
    QLabel  *m_specialtiesValue  = nullptr;
    QLabel  *m_monthlyEarningsValue = nullptr;

    QPushButton *m_editButton = nullptr;
    QPushButton *m_backButton = nullptr;
};