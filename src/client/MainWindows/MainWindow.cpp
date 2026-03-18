/**
 * @file MainWindow.cpp
 * @brief MainWindow construction, page wiring, and slot implementations.
 */
#include "MainWindow.h"
#include <QStackedWidget>
#include <QDebug>

#include "../api/TorqueNetworkManager.h"
#include "../services/AuthService.h"
#include "HomePage.h"
#include "LandingPage.h"
#include "LoginPage.h"
#include "PasswordResetPage.h"
#include "SignUpPage.h"


MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent){
    networkManager = new TorqueNetworkManager(this);
    authService = new AuthService(networkManager, this);

    //creating a stacked widget and setting it in the center
    stack = new QStackedWidget(this);
    setCentralWidget(stack);

    //creating pages
    landingPage = new LandingPage(this);
    signUpPage = new SignUpPage(this);
    loginPage = new LoginPage(this);
    passwordResetPage = new PasswordResetPage(this);
    homePage = new HomePage(this);
    
    //creating stack in known order
    stack->addWidget(landingPage);
    stack->addWidget(signUpPage);
    stack->addWidget(loginPage);
    stack->addWidget(passwordResetPage);
    stack->addWidget(homePage);

    //starting on the landing page
    stack->setCurrentIndex(LandingIndex);

    //Creating navigations
    // From landing page to sign-up page
    connect(landingPage, &LandingPage::signUpRequested,
            this, &MainWindow::showSignUpPage);

    //Will change later, just to make sure that it goes somewhere
    connect (landingPage, &LandingPage::loginRequested, this, &MainWindow::showLoginPage);

    // From sign-up page back to landing page
    connect(signUpPage, &SignUpPage::backRequested,
            this, &MainWindow::showLandingPage);

    // Submission of sign-up
    connect(signUpPage, &SignUpPage::signUpSubmitted,
            this, &MainWindow::handleSignUpSubmitted);

    //handling the login submitted
    connect(loginPage, &LoginPage::loginSubmitted, this, &MainWindow::handleLoginSubmitted);

    connect (loginPage, &LoginPage::passwordResetRequested, this, &MainWindow::showPasswordResetPage);

    connect(loginPage, &LoginPage::backRequested, this, &MainWindow::showLandingPage);

    connect(passwordResetPage, &PasswordResetPage::passwordResetSubmitted,
            this, &MainWindow::resetPasswordSubmitted);

    connect(passwordResetPage, &PasswordResetPage::backRequested, this, &MainWindow::showLoginPage);

    connect(homePage, &HomePage::logoutRequested, this, &MainWindow::handleLogoutRequested);

    // Auth responses are handled centrally so every page shares the same session state.
    connect(authService, &AuthService::registerSuccessful, this, &MainWindow::handleRegisterSuccess);
    connect(authService, &AuthService::registerFailed, signUpPage, &SignUpPage::setErrorMessage);
    connect(authService, &AuthService::loginSuccessful, this, &MainWindow::handleLoginSuccess);
    connect(authService, &AuthService::loginFailed, loginPage, &LoginPage::showErrorMessages);
    connect(networkManager, &TorqueNetworkManager::globalErrorOccurred,
            this, &MainWindow::handleGlobalError);
}



MainWindow::~MainWindow(){
}

void MainWindow::showLandingPage(){
    signUpPage->setErrorMessage(QString());
    loginPage->showErrorMessages(QString());
    stack -> setCurrentIndex(LandingIndex);
}

void MainWindow::showSignUpPage(){
    signUpPage->setErrorMessage(QString());
    stack -> setCurrentIndex(SignUpIndex);
}

void MainWindow::showLoginPage(){
    loginPage->showErrorMessages(QString());
    stack -> setCurrentIndex(LoginIndex);
}

void MainWindow::showPasswordResetPage(){
    stack -> setCurrentIndex(PasswordReset);
}

void MainWindow::showAuthenticatedHome(const AuthResult &result)
{
    // Fall back to a generic title if the backend omits session details.
    QString homeTitle = tr("Home");
    if (result.session.has_value())
    {
        homeTitle = (result.session->role == UserRole::MECHANIC)
                        ? tr("Mechanic Home")
                        : tr("Customer Home");
    }

    homePage->setTitle(homeTitle);
    stack->setCurrentIndex(HomeIndex);
}


void MainWindow::handleSignUpSubmitted(const QString& fname, const QString& lname,
                                       const QString& email,
                                       const QString& userType,
                                       const QString& password,
                                       const QString& confirmPassword){

    qDebug() << "Sign-up submitted:"
            << "name = " << fname << " " << lname
            << ", email  = " << email
            << ", role = " << userType;

    signUpPage->setErrorMessage(QString());

    if (password != confirmPassword){
        signUpPage->setErrorMessage(tr("Passwords do not match."));
        return;
    }

    const QString fullName = QString("%1 %2").arg(fname.trimmed(), lname.trimmed()).trimmed();
    if (fullName.isEmpty() || email.trimmed().isEmpty() || password.isEmpty())
    {
        signUpPage->setErrorMessage(tr("Name, email, and password are required."));
        return;
    }

    authService->registerAccount(fullName.toStdString(),
                                 email.trimmed().toStdString(),
                                 std::string{},
                                 password.toStdString(),
                                 userType == "mechanic");
}

void MainWindow::handleLoginSubmitted(const QString& email, const QString& password){
    loginPage->showErrorMessages(QString());

    if (email.trimmed().isEmpty() || password.isEmpty())
    {
        loginPage->showErrorMessages(tr("Email and password are required."));
        return;
    }

    authService->login(email.trimmed().toStdString(), password.toStdString());
}

void MainWindow::handleRegisterSuccess(const AuthResult &result)
{
    signUpPage->setErrorMessage(QString());
    showAuthenticatedHome(result);
}

void MainWindow::handleLoginSuccess(const AuthResult &result)
{
    loginPage->showErrorMessages(QString());
    showAuthenticatedHome(result);
}

void MainWindow::handleLogoutRequested()
{
    networkManager->clearAuthToken();
    showLandingPage();
}

void MainWindow::handleGlobalError(int statusCode, const QString &message)
{
    if (statusCode == 401)
    {
        showLoginPage();
        loginPage->showErrorMessages(message);
        return;
    }

    if (stack->currentIndex() == SignUpIndex)
    {
        signUpPage->setErrorMessage(message);
        return;
    }

    loginPage->showErrorMessages(message);
}

void MainWindow::resetPasswordSubmitted(const QString oldPassword, const QString newPassword)
{
    // TODO: implement your real logic here
    qDebug() << "Password reset requested. Old password:" << oldPassword
             << "New password:" << newPassword;

    // Example: switch back to login page after reset
    showLoginPage();
}