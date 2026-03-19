/**
 * @file SignUpPage.h
 * @brief Registration form — name, email, role selector, password fields.
 */

#ifndef SIGNUPPAGE_H
#define SIGNUPPAGE_H

#pragma once
#include <QWidget>
#include <QCheckBox>
#include <QPushButton>
#include <QComboBox>
class QLineEdit;
class QLabel;


class SignUpPage : public QWidget{

    Q_OBJECT

public:
    explicit SignUpPage(QWidget *parent = nullptr);
    ~SignUpPage();

    void setErrorMessage(const QString &message);
    void clearForm();

signals:
    void signUpSubmitted(const QString &fname,
        const QString &lname,
        const QString &mail,
        const QString &userType,
        const QString &password,
        const QString &confirmPassword);

    void backRequested();

private:
    QLabel *m_titleLabel ,*m_errorLabel;
    QLineEdit *m_fnameEdit, *m_lnameEdit, *m_emailEdit, *m_passwordEdit, *m_confirmPasswordEdit;
    QCheckBox *m_privacyAgreement;
    QComboBox *m_userType;
    QPushButton *signUpButton, *backButton;
};



#endif //SIGNUPPAGE_H
