#pragma once

#include <QMainWindow>
#include "torquedesk/DTO.h"
#include "SignUpPage.h"  // for SignUpData

class QStackedWidget;
class LandingPage;
class LoginPage;
class PasswordResetPage;
class HomePage;
class MessagesPage;
class ProfilePage;
class TorqueNetworkManager;
class AuthService;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    QStackedWidget    *stack              = nullptr;
    LandingPage       *landingPage        = nullptr;
    SignUpPage        *signUpPage         = nullptr;
    LoginPage         *loginPage          = nullptr;
    PasswordResetPage *passwordResetPage  = nullptr;
    HomePage          *homePage           = nullptr;
    MessagesPage      *messagesPage       = nullptr;
    ProfilePage       *profilePage        = nullptr;

    TorqueNetworkManager *networkManager  = nullptr;
    AuthService          *authService     = nullptr;
    UserId    currentUserId_   = -1;
    UserRole  currentUserRole_ = UserRole::CUSTOMER;

    enum PageIndex {
        LandingIndex  = 0,
        SignUpIndex   = 1,
        LoginIndex    = 2,
        PasswordReset = 3,
        HomeIndex     = 4,
        MessagesIndex = 5,
        ProfileIndex  = 6,
    };

    void showLandingPage();
    void showSignUpPage();
    void showLoginPage();
    void showPasswordResetPage();
    void showAuthenticatedHome(const AuthResult &result);
    void showAuthenticatedHome();
    void showMessagesPage();
    void showEditProfilePage();

private slots:
    void handleSignUpSubmitted(const SignUpData &data);
    void handleLoginSubmitted(const QString &email, const QString &password);
    void handleRegisterSuccess(const AuthResult &result);
    void handleLoginSuccess(const AuthResult &result);
    void handleLogoutRequested();
    void handleGlobalError(int statusCode, const QString &message);
    void resetPasswordSubmitted(const QString oldPassword, const QString newPassword);
};