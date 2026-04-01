#pragma once

#include <QMainWindow>
#include "torquedesk/DTO.h"
#include "SignUpPage.h"

class QStackedWidget;
class LandingPage;
class LoginPage;
class PasswordResetPage;
class HomePage;
class MessagesPage;
class ProfilePage;
class MechanicDashboardPage;
class SymptomFormPage;
class MechanicSearchPage;
class BookAppointmentPage;
class MyVehiclesPage;
class JobTrackingPage;
class TorqueNetworkManager;
class AuthService;
class ChatService;
class CustomerService;
class MechanicService;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    QStackedWidget        *stack                  = nullptr;
    LandingPage           *landingPage            = nullptr;
    SignUpPage            *signUpPage              = nullptr;
    LoginPage             *loginPage               = nullptr;
    PasswordResetPage     *passwordResetPage       = nullptr;
    HomePage              *homePage                = nullptr;
    MessagesPage          *messagesPage            = nullptr;
    ProfilePage           *profilePage             = nullptr;
    MechanicDashboardPage *mechanicDashboardPage   = nullptr;
    SymptomFormPage       *symptomFormPage          = nullptr;
    MechanicSearchPage    *mechanicSearchPage       = nullptr;
    BookAppointmentPage   *bookAppointmentPage      = nullptr;
    MyVehiclesPage        *myVehiclesPage            = nullptr;
    JobTrackingPage       *jobTrackingPage           = nullptr;

    TorqueNetworkManager *networkManager    = nullptr;
    AuthService          *authService       = nullptr;
    ChatService          *chatService       = nullptr;
    CustomerService      *customerService   = nullptr;
    MechanicService      *mechanicService   = nullptr;
    UserId    currentUserId_   = -1;
    UserRole  currentUserRole_ = UserRole::CUSTOMER;

    // Transient state for the booking flow
    SymptomFormId pendingFormId_    = -1;
    VehicleId     pendingVehicleId_ = -1;

    enum PageIndex {
        LandingIndex           = 0,
        SignUpIndex             = 1,
        LoginIndex              = 2,
        PasswordReset           = 3,
        HomeIndex               = 4,
        MessagesIndex           = 5,
        ProfileIndex            = 6,
        MechanicDashboardIndex  = 7,
        SymptomFormIndex        = 8,
        MechanicSearchIndex     = 9,
        BookAppointmentIndex    = 10,
        VehiclesIndex           = 11,
        JobTrackingIndex        = 12,
    };

    void showLandingPage();
    void showSignUpPage();
    void showLoginPage();
    void showPasswordResetPage();
    void showPostLoginPage();   ///< routes to HomePage or MechanicDashboardPage by role
    void showMessagesPage();
    void showEditProfilePage();
    void showMechanicDashboard();
    void showSymptomFormPage();
    void showMechanicSearchPage(SymptomFormId formId, VehicleId vehicleId);
    void showBookAppointmentPage(const MechanicDTO &mechanic);
    void showVehiclesPage();
    void showJobTrackingPage();

private slots:
    void handleSignUpSubmitted(const SignUpData &data);
    void handleLoginSubmitted(const QString &email, const QString &password);
    void handleRegisterSuccess(const AuthResult &result);
    void handleLoginSuccess(const AuthResult &result);
    void handleLogoutRequested();
    void handleGlobalError(int statusCode, const QString &message);
    void resetPasswordSubmitted(const QString oldPassword, const QString newPassword);
};