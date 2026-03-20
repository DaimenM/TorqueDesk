#include "MainWindow.h"

#include <QStackedWidget>
#include <QDebug>

#include "../api/TorqueNetworkManager.h"
#include "../services/AuthService.h"
#include "HomePage.h"
#include "LandingPage.h"
#include "LoginPage.h"
#include "MessagesPage.h"
#include "PasswordResetPage.h"
#include "ProfilePage.h"
#include "SignUpPage.h"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    networkManager = new TorqueNetworkManager(this);
    authService    = new AuthService(networkManager, this);

    stack = new QStackedWidget(this);
    setCentralWidget(stack);

    landingPage       = new LandingPage(this);
    signUpPage        = new SignUpPage(this);
    loginPage         = new LoginPage(this);
    passwordResetPage = new PasswordResetPage(this);
    homePage          = new HomePage(this);
    messagesPage      = new MessagesPage(networkManager, this);
    profilePage       = new ProfilePage(networkManager, this);

    stack->addWidget(landingPage);        // 0 – LandingIndex
    stack->addWidget(signUpPage);         // 1 – SignUpIndex
    stack->addWidget(loginPage);          // 2 – LoginIndex
    stack->addWidget(passwordResetPage);  // 3 – PasswordReset
    stack->addWidget(homePage);           // 4 – HomeIndex
    stack->addWidget(messagesPage);       // 5 – MessagesIndex
    stack->addWidget(profilePage);        // 6 – ProfileIndex

    stack->setCurrentIndex(LandingIndex);

    // ── Landing ───────────────────────────────────────────────────────────
    connect(landingPage, &LandingPage::loginRequested,  this, &MainWindow::showLoginPage);
    connect(landingPage, &LandingPage::signUpRequested, this, &MainWindow::showSignUpPage);

    // ── Sign-up ───────────────────────────────────────────────────────────
    connect(signUpPage, &SignUpPage::backRequested,    this, &MainWindow::showLandingPage);
    connect(signUpPage, &SignUpPage::signUpSubmitted,  this, &MainWindow::handleSignUpSubmitted);

    // ── Login ─────────────────────────────────────────────────────────────
    connect(loginPage, &LoginPage::loginSubmitted,         this, &MainWindow::handleLoginSubmitted);
    connect(loginPage, &LoginPage::passwordResetRequested, this, &MainWindow::showPasswordResetPage);
    connect(loginPage, &LoginPage::backRequested,          this, &MainWindow::showLandingPage);

    // ── Password reset ────────────────────────────────────────────────────
    connect(passwordResetPage, &PasswordResetPage::passwordResetSubmitted,
            this, &MainWindow::resetPasswordSubmitted);
    connect(passwordResetPage, &PasswordResetPage::backRequested,
            this, &MainWindow::showLoginPage);

    // ── Home ──────────────────────────────────────────────────────────────
    connect(homePage, &HomePage::logoutRequested,    this, &MainWindow::handleLogoutRequested);
    connect(homePage, &HomePage::messagesRequested,  this, &MainWindow::showMessagesPage);
    connect(homePage, &HomePage::profileViewRequested, this, &MainWindow::showEditProfilePage);

    // ── Messages ──────────────────────────────────────────────────────────
    connect(messagesPage, &MessagesPage::backRequested,
            this, [this]() { showAuthenticatedHome(); });

    // ── Profile ───────────────────────────────────────────────────────────
    connect(profilePage, &ProfilePage::backRequested,
            this, [this]() { stack->setCurrentIndex(HomeIndex); });

    // ── Auth service ──────────────────────────────────────────────────────
    connect(authService, &AuthService::registerSuccessful, this, &MainWindow::handleRegisterSuccess);
    connect(authService, &AuthService::registerFailed,     signUpPage, &SignUpPage::setErrorMessage);
    connect(authService, &AuthService::loginSuccessful,    this, &MainWindow::handleLoginSuccess);
    connect(authService, &AuthService::loginFailed,        loginPage, &LoginPage::showErrorMessages);
    connect(networkManager, &TorqueNetworkManager::globalErrorOccurred,
            this, &MainWindow::handleGlobalError);
}

MainWindow::~MainWindow() = default;

// ── navigation ────────────────────────────────────────────────────────────

void MainWindow::showLandingPage()
{
    signUpPage->setErrorMessage(QString());
    loginPage->showErrorMessages(QString());
    stack->setCurrentIndex(LandingIndex);
}

void MainWindow::showSignUpPage()
{
    signUpPage->setErrorMessage(QString());
    stack->setCurrentIndex(SignUpIndex);
}

void MainWindow::showLoginPage()
{
    loginPage->showErrorMessages(QString());
    stack->setCurrentIndex(LoginIndex);
}

void MainWindow::showPasswordResetPage()
{
    stack->setCurrentIndex(PasswordReset);
}

void MainWindow::showAuthenticatedHome(const AuthResult &result)
{
    QString homeTitle = tr("Home");
    if (result.session.has_value()) {
        homeTitle = (result.session->role == UserRole::MECHANIC)
                        ? tr("Mechanic Home")
                        : tr("Customer Home");
    }
    homePage->setTitle(homeTitle);
    stack->setCurrentIndex(HomeIndex);
}

void MainWindow::showAuthenticatedHome()
{
    stack->setCurrentIndex(HomeIndex);
}

void MainWindow::showMessagesPage()
{
    messagesPage->loadConversations();
    stack->setCurrentIndex(MessagesIndex);
}

void MainWindow::showEditProfilePage()
{
    profilePage->setCurrentUser(currentUserId_, currentUserRole_);
    profilePage->loadProfile();
    stack->setCurrentIndex(ProfileIndex);
}

// ── slots ─────────────────────────────────────────────────────────────────

void MainWindow::handleSignUpSubmitted(const SignUpData &data)
{
    signUpPage->setErrorMessage(QString());

    if (data.password != data.confirmPassword) {
        signUpPage->setErrorMessage(tr("Passwords do not match."));
        return;
    }

    const QString fullName =
        QString("%1 %2").arg(data.fname.trimmed(), data.lname.trimmed()).trimmed();
    if (fullName.isEmpty() || data.email.trimmed().isEmpty() || data.password.isEmpty()) {
        signUpPage->setErrorMessage(tr("Name, email, and password are required."));
        return;
    }

    const bool isMechanic = (data.userType == "mechanic");

    authService->registerAccount(fullName.toStdString(),
                                 data.email.trimmed().toStdString(),
                                 data.phone.trimmed().toStdString(),
                                 data.password.toStdString(),
                                 isMechanic,
                                 data.shopName.trimmed().toStdString(),
                                 data.hourlyRate.trimmed().toStdString(),
                                 data.specialties.trimmed().toStdString(),
                                 // Vehicle fields (empty strings for mechanics)
                                 data.vin.trimmed().toStdString(),
                                 data.make.trimmed().toStdString(),
                                 data.model.trimmed().toStdString(),
                                 data.year,
                                 data.mileage);
}

void MainWindow::handleLoginSubmitted(const QString &email, const QString &password)
{
    loginPage->showErrorMessages(QString());
    if (email.trimmed().isEmpty() || password.isEmpty()) {
        loginPage->showErrorMessages(tr("Email and password are required."));
        return;
    }
    authService->login(email.trimmed().toStdString(), password.toStdString());
}

void MainWindow::handleRegisterSuccess(const AuthResult &result)
{
    signUpPage->setErrorMessage(QString());
    if (result.session.has_value()) {
        currentUserId_   = result.session->userId;
        currentUserRole_ = result.session->role;
        profilePage->setCurrentUser(currentUserId_, currentUserRole_);
    }
    showAuthenticatedHome(result);
}

void MainWindow::handleLoginSuccess(const AuthResult &result)
{
    loginPage->showErrorMessages(QString());
    if (result.session.has_value()) {
        currentUserId_   = result.session->userId;
        currentUserRole_ = result.session->role;
        profilePage->setCurrentUser(currentUserId_, currentUserRole_);
    }
    showAuthenticatedHome(result);
}

void MainWindow::handleLogoutRequested()
{
    networkManager->clearAuthToken();
    currentUserId_   = -1;
    currentUserRole_ = UserRole::CUSTOMER;
    showLandingPage();
}

void MainWindow::handleGlobalError(int statusCode, const QString &message)
{
    if (statusCode == 401) {
        showLoginPage();
        loginPage->showErrorMessages(message);
        return;
    }
    if (stack->currentIndex() == SignUpIndex) {
        signUpPage->setErrorMessage(message);
        return;
    }
    loginPage->showErrorMessages(message);
}

void MainWindow::resetPasswordSubmitted(const QString oldPassword,
                                        const QString newPassword)
{
    qDebug() << "Password reset requested. Old:" << oldPassword
             << "New:" << newPassword;
    // TODO: call authService->resetPassword(...) when endpoint is available
    showLoginPage();
}