/**
 * @file MainWindow.h
 * @brief Top-level window — owns a QStackedWidget that switches between
 *        LandingPage, SignUpPage, LoginPage, and PasswordResetPage.
 */

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#pragma once
#include <QMainWindow>
#include "torquedesk/DTO.h"

class QStackedWidget;
class LandingPage;
class SignUpPage;
class LoginPage;
class PasswordResetPage;
class HomePage;
class TorqueNetworkManager;
class AuthService;

class MainWindow : public QMainWindow{
    Q_OBJECT
public:
    /**
     * @brief Construct the main application window and wire page navigation.
     * @param parent Parent widget for Qt ownership.
     */
     MainWindow( QWidget *parent = nullptr);
    ~MainWindow();

private :
    QStackedWidget *stack = nullptr;
    LandingPage *landingPage = nullptr;
    SignUpPage *signUpPage = nullptr;
    LoginPage *loginPage = nullptr;
    PasswordResetPage *passwordResetPage =nullptr;
    HomePage *homePage = nullptr;
    TorqueNetworkManager *networkManager = nullptr;
    AuthService *authService = nullptr;


    enum PageIndex{
        LandingIndex =0,
        SignUpIndex =1,
        LoginIndex,
        PasswordReset,
        HomeIndex
    };


    /**
     * @brief Navigate to the default landing screen and clear auth form errors.
     */
    void showLandingPage();

    /**
     * @brief Navigate to the registration screen and clear stale errors.
     */
    void showSignUpPage();

    /**
     * @brief Navigate to the login screen and clear stale errors.
     */
    void showLoginPage();

    /**
     * @brief Navigate to the password reset screen.
     */
    void showPasswordResetPage();

    /**
     * @brief Show the authenticated home screen for the current session.
     * @param result Successful auth payload returned by the backend.
     */
    void showAuthenticatedHome(const AuthResult &result);

private slots:
    /**
     * @brief Handle sign-up form submission from the registration page.
     * @param fname First name entered by the user.
     * @param lname Last name entered by the user.
     * @param email Email entered by the user.
     * @param userType Selected account role.
     * @param password Password entered by the user.
     * @param confirmPassword Password confirmation entered by the user.
     */
    void handleSignUpSubmitted(const QString &fname,
                            const QString &lname,
                            const QString &email,
                            const QString &userType,
                            const QString &password,
                            const QString &confirmPassword);

    /**
     * @brief Handle login form submission from the login page.
     * @param email Email entered by the user.
     * @param password Password entered by the user.
     */
    void handleLoginSubmitted(const QString &email, const QString &password);

    /**
     * @brief Handle a successful registration response from the backend.
     * @param result Parsed auth payload containing the issued bearer token.
     */
    void handleRegisterSuccess(const AuthResult &result);

    /**
     * @brief Handle a successful login response from the backend.
     * @param result Parsed auth payload containing the issued bearer token.
     */
    void handleLoginSuccess(const AuthResult &result);

    /**
     * @brief Handle logout from the home page.
     */
    void handleLogoutRequested();

    /**
     * @brief Surface transport-level auth/server failures to the UI.
     * @param statusCode HTTP status code for the failure.
     * @param message User-facing error message.
     */
    void handleGlobalError(int statusCode, const QString &message);

    /**
     * @brief Handle local password reset form submission.
     * @param oldPassword Current password entered by the user.
     * @param newPassword Replacement password entered by the user.
     */
    void resetPasswordSubmitted(const QString oldPassword, const QString newPassword);
};


#endif //MAINWINDOW_H
