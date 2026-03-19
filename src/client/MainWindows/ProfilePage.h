#ifndef TORQUEDESK_PROFILEPAGE_H
#define TORQUEDESK_PROFILEPAGE_H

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

private:
    void showOverview();
    void showEditProfile();
    void fetchOverviewData();
    void populateFields(const QString &fullName, const QString &email,
                        const QString &phone,    const QString &bio,
                        const QString &trade,    const QString &hourlyRate);

    TorqueNetworkManager *m_network    = nullptr;
    UserId                m_userId     = -1;
    UserRole              m_userRole   = UserRole::CUSTOMER;

    // ── stack ────────────────────────────────────────────────────────────────
    QStackedWidget  *m_stack           = nullptr;
    QWidget         *m_overviewPage    = nullptr;
    EditProfilePage *m_editProfilePage = nullptr;

    // ── overview widgets ─────────────────────────────────────────────────────
    QLabel *m_errorLabel      = nullptr;
    QLabel *m_fullNameValue   = nullptr;
    QLabel *m_emailValue      = nullptr;
    QLabel *m_phoneValue      = nullptr;
    QLabel *m_bioValue        = nullptr;
    QWidget *m_mechanicSection = nullptr;
    QLabel  *m_tradeValue      = nullptr;
    QLabel  *m_hourlyRateValue = nullptr;

    QPushButton *m_editButton = nullptr;
    QPushButton *m_backButton = nullptr;
};

#endif // TORQUEDESK_PROFILEPAGE_H