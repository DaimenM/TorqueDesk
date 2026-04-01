#include "MainWindow.h"

#include <QStackedWidget>
#include <QDebug>
#include <iostream>

#include "../api/TorqueNetworkManager.h"
#include "../services/AuthService.h"
#include "../services/ChatService.h"
#include "../services/CustomerService.h"
#include "../services/MechanicService.h"
#include "HomePage.h"
#include "LandingPage.h"
#include "LoginPage.h"
#include "../Mechanic/MechanicDashboardPage.h"
#include "MessagesPage.h"
#include "PasswordResetPage.h"
#include "ProfilePage.h"
#include "SignUpPage.h"
#include "../Customer/SymptomFormPage.h"
#include "../Customer/MechanicSearchPage.h"
#include "../Customer/BookAppointmentPage.h"
#include "../Customer/MyVehiclesPage.h"
#include "../Customer/JobTrackingPage.h"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    networkManager = new TorqueNetworkManager(this);
    authService = new AuthService(networkManager, this);
    chatService = new ChatService(networkManager, this);
    customerService = new CustomerService(networkManager, this);
    mechanicService = new MechanicService(networkManager, this);

    stack = new QStackedWidget(this);
    setCentralWidget(stack);

    landingPage = new LandingPage(this);
    signUpPage = new SignUpPage(this);
    loginPage = new LoginPage(this);
    passwordResetPage = new PasswordResetPage(this);
    homePage = new HomePage(this);
    messagesPage = new MessagesPage(chatService, this);
    profilePage = new ProfilePage(networkManager, this);
    mechanicDashboardPage = new MechanicDashboardPage(mechanicService, this);
    symptomFormPage = new SymptomFormPage(customerService, this);
    mechanicSearchPage = new MechanicSearchPage(customerService, this);
    bookAppointmentPage = new BookAppointmentPage(customerService, this);
    myVehiclesPage = new MyVehiclesPage(customerService, this);
    jobTrackingPage = new JobTrackingPage(networkManager, customerService, this);

    stack->addWidget(landingPage);           // 0 – LandingIndex
    stack->addWidget(signUpPage);            // 1 – SignUpIndex
    stack->addWidget(loginPage);             // 2 – LoginIndex
    stack->addWidget(passwordResetPage);     // 3 – PasswordReset
    stack->addWidget(homePage);              // 4 – HomeIndex
    stack->addWidget(messagesPage);          // 5 – MessagesIndex
    stack->addWidget(profilePage);           // 6 – ProfileIndex
    stack->addWidget(mechanicDashboardPage); // 7 – MechanicDashboardIndex
    stack->addWidget(symptomFormPage);       // 8 – SymptomFormIndex
    stack->addWidget(mechanicSearchPage);    // 9 – MechanicSearchIndex
    stack->addWidget(bookAppointmentPage);   // 10 – BookAppointmentIndex
    stack->addWidget(myVehiclesPage);        // 11 – VehiclesIndex
    stack->addWidget(jobTrackingPage);       // 12 – JobTrackingIndex

    stack->setCurrentIndex(LandingIndex);

    // ── Landing ───────────────────────────────────────────────────────────
    connect(landingPage, &LandingPage::loginRequested, this, &MainWindow::showLoginPage);
    connect(landingPage, &LandingPage::signUpRequested, this, &MainWindow::showSignUpPage);

    // ── Sign-up ───────────────────────────────────────────────────────────
    connect(signUpPage, &SignUpPage::backRequested, this, &MainWindow::showLandingPage);
    connect(signUpPage, &SignUpPage::signUpSubmitted, this, &MainWindow::handleSignUpSubmitted);

    // ── Login ─────────────────────────────────────────────────────────────
    connect(loginPage, &LoginPage::loginSubmitted, this, &MainWindow::handleLoginSubmitted);
    connect(loginPage, &LoginPage::passwordResetRequested, this, &MainWindow::showPasswordResetPage);
    connect(loginPage, &LoginPage::backRequested, this, &MainWindow::showLandingPage);

    // ── Password reset ────────────────────────────────────────────────────
    connect(passwordResetPage, &PasswordResetPage::passwordResetSubmitted,
            this, &MainWindow::resetPasswordSubmitted);
    connect(passwordResetPage, &PasswordResetPage::backRequested,
            this, &MainWindow::showLoginPage);

    // ── Home (customer only) ──────────────────────────────────────────────
    connect(homePage, &HomePage::logoutRequested,
            this, &MainWindow::handleLogoutRequested);
    connect(homePage, &HomePage::messagesRequested,
            this, &MainWindow::showMessagesPage);
    connect(homePage, &HomePage::profileViewRequested,
            this, &MainWindow::showEditProfilePage);
    connect(homePage, &HomePage::findMechanicRequested,
            this, &MainWindow::showSymptomFormPage);
    connect(homePage, &HomePage::vehiclesRequested,
            this, &MainWindow::showVehiclesPage);
        connect(homePage, &HomePage::jobDoneRequested,
            this, &MainWindow::showJobTrackingPage);

    // ── Booking flow ─────────────────────────────────────────────────────
    connect(symptomFormPage, &SymptomFormPage::backRequested,
            this, &MainWindow::showPostLoginPage);
    connect(symptomFormPage, &SymptomFormPage::formReady,
            this, &MainWindow::showMechanicSearchPage);
    connect(symptomFormPage, &SymptomFormPage::addVehicleRequested,
            this, &MainWindow::showVehiclesPage);

    connect(mechanicSearchPage, &MechanicSearchPage::backRequested,
            this, [this]()
            { showSymptomFormPage(); });
    connect(mechanicSearchPage, &MechanicSearchPage::mechanicSelected,
            this, &MainWindow::showBookAppointmentPage);

    connect(bookAppointmentPage, &BookAppointmentPage::backRequested,
            this, [this]()
            { showMechanicSearchPage(pendingFormId_, pendingVehicleId_); });
    connect(bookAppointmentPage, &BookAppointmentPage::appointmentBooked,
            this, &MainWindow::showPostLoginPage);

    // ── Messages — back goes to the right home per role ───────────────────
    connect(messagesPage, &MessagesPage::backRequested,
            this, [this]() {
                messagesPage->stopPolling();
                showPostLoginPage();
            });

    // ── Profile — back goes to the right home per role ────────────────────
    connect(profilePage, &ProfilePage::backRequested,
            this, &MainWindow::showPostLoginPage);
    connect(myVehiclesPage, &MyVehiclesPage::backRequested,
            this, [this]() {
                stack->setCurrentIndex(HomeIndex);
            });
    connect(jobTrackingPage, &JobTrackingPage::backRequested,
            this, &MainWindow::showPostLoginPage);

    // ── Mechanic dashboard ────────────────────────────────────────────────
    connect(mechanicDashboardPage, &MechanicDashboardPage::backRequested,
            this, &MainWindow::handleLogoutRequested);
    connect(mechanicDashboardPage, &MechanicDashboardPage::profileRequested,
            this, &MainWindow::showEditProfilePage);
    connect(mechanicDashboardPage, &MechanicDashboardPage::messagesRequested,
            this, &MainWindow::showMessagesPage);

    // ── Auth service ──────────────────────────────────────────────────────
    connect(authService, &AuthService::registerSuccessful, this, &MainWindow::handleRegisterSuccess);
    connect(authService, &AuthService::registerFailed, signUpPage, &SignUpPage::setErrorMessage);
    connect(authService, &AuthService::loginSuccessful, this, &MainWindow::handleLoginSuccess);
    connect(authService, &AuthService::loginFailed, loginPage, &LoginPage::showErrorMessages);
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

void MainWindow::showPostLoginPage()
{
    if (currentUserRole_ == UserRole::MECHANIC)
    {
        showMechanicDashboard();
    }
    else
    {
        stack->setCurrentIndex(HomeIndex);
    }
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

void MainWindow::showMechanicDashboard()
{
    mechanicDashboardPage->setMechanicId(currentUserId_);
    mechanicDashboardPage->loadDashboard();
    stack->setCurrentIndex(MechanicDashboardIndex);
}

// ── slots ─────────────────────────────────────────────────────────────────

void MainWindow::handleSignUpSubmitted(const SignUpData &data)
{
    signUpPage->setErrorMessage(QString());

    if (data.password != data.confirmPassword)
    {
        signUpPage->setErrorMessage(tr("Passwords do not match."));
        return;
    }

    const QString fullName =
        QString("%1 %2").arg(data.fname.trimmed(), data.lname.trimmed()).trimmed();
    if (fullName.isEmpty() || data.email.trimmed().isEmpty() || data.password.isEmpty())
    {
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
                                 data.specialties.trimmed().toStdString());
}

void MainWindow::handleLoginSubmitted(const QString &email, const QString &password)
{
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
    if (result.session.has_value())
    {
        currentUserId_ = result.session->userId;
        currentUserRole_ = result.session->role;
        profilePage->setCurrentUser(currentUserId_, currentUserRole_);
    }
    showPostLoginPage();
}

void MainWindow::handleLoginSuccess(const AuthResult &result)
{
    loginPage->showErrorMessages(QString());
    if (result.session.has_value())
    {
        currentUserId_ = result.session->userId;
        currentUserRole_ = result.session->role;
        profilePage->setCurrentUser(currentUserId_, currentUserRole_);
    }
    showPostLoginPage();
}

void MainWindow::handleLogoutRequested()
{
    networkManager->clearAuthToken();
    currentUserId_ = -1;
    currentUserRole_ = UserRole::CUSTOMER;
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

void MainWindow::resetPasswordSubmitted(const QString oldPassword,
                                        const QString newPassword)
{
    qDebug() << "Password reset requested. Old:" << oldPassword
             << "New:" << newPassword;
    showLoginPage();
}

// ── Booking flow navigation ──────────────────────────────────────────────

void MainWindow::showSymptomFormPage()
{
    symptomFormPage->setUserId(currentUserId_);
    symptomFormPage->loadPage();
    stack->setCurrentIndex(SymptomFormIndex);
}

void MainWindow::showMechanicSearchPage(SymptomFormId formId, VehicleId vehicleId)
{
    pendingFormId_ = formId;
    pendingVehicleId_ = vehicleId;
    mechanicSearchPage->setContext(currentUserId_, formId, vehicleId);
    mechanicSearchPage->loadPage();
    stack->setCurrentIndex(MechanicSearchIndex);
}

void MainWindow::showBookAppointmentPage(const MechanicDTO &mechanic)
{
    bookAppointmentPage->setContext(currentUserId_, pendingVehicleId_,
                                    pendingFormId_, mechanic);
    stack->setCurrentIndex(BookAppointmentIndex);
}

void MainWindow::showVehiclesPage()
{
    myVehiclesPage->setUserId(currentUserId_);
    myVehiclesPage->loadPage();
    stack->setCurrentIndex(VehiclesIndex);
}

void MainWindow::showJobTrackingPage()
{
    jobTrackingPage->setUserId(currentUserId_);
    jobTrackingPage->loadPage();
    stack->setCurrentIndex(JobTrackingIndex);
}
