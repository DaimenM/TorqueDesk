//
// Created by Sviatoslav Kolodii on 2026-03-18.
//

#ifndef TORQUEDESK_EDITPROFILEPAGE_H
#define TORQUEDESK_EDITPROFILEPAGE_H

#include <QWidget>
#include <QString>
#include "torquedesk/Types.h"

class QLineEdit;
class QTextEdit;
class QComboBox;
class QLabel;
class QPushButton;
class TorqueNetworkManager;


class EditProfilePage : public QWidget {

    Q_OBJECT

public:
    explicit EditProfilePage(TorqueNetworkManager *network, QWidget *parent = nullptr);
    ~EditProfilePage() override;
    void setCurrentUser(UserId userId, UserRole role);
    void loadProfile();
    void clearForm();

signals:
    void saveSucceeded();
    void backRequested();

private slots:
    void onLoadReply();
    void onSaveReply();
    void onSaveClicked();

private:
    void buildUI();
    void setFormEnabled(bool enabled);
    void showError(const QString &message);


    TorqueNetworkManager *m_network = nullptr;


    QLineEdit *m_firstNameEdit = nullptr;
    QLineEdit *m_lastNameEdit = nullptr;
    QLineEdit *m_emailEdit = nullptr, *m_phoneEdit = nullptr;
    QTextEdit *m_bioEdit = nullptr;

    QWidget *m_mechanicSection = nullptr;
    QLineEdit  *m_tradeEdit       = nullptr;
    QLineEdit  *m_hourlyRateEdit  = nullptr;

    QLabel      *m_errorLabel  = nullptr;
    QLabel      *m_statusLabel = nullptr;
    QPushButton *m_saveButton  = nullptr;
    QPushButton *m_backButton  = nullptr;

    UserId m_userId = -1;
    QString m_role;
};


#endif //TORQUEDESK_EDITPROFILEPAGE_H