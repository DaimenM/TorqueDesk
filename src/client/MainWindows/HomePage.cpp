/**
 * @file HomePage.cpp
 * @brief HomePage layout and button signal wiring.
 */

#include "HomePage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>

HomePage::HomePage(QWidget *parent)
    : QWidget(parent),
      titleLabel(nullptr),
      findAppointmentsButton(nullptr),
      jobDoneButton(nullptr),
      messagesButton(nullptr),
      logoutButton(nullptr),
      profileButton(nullptr)
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(40, 40, 40, 40);
    mainLayout->setSpacing(20);

    // Title
    titleLabel = new QLabel(tr("Home"), this);
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(titleFont.pointSize() + 6);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(titleLabel);

    mainLayout->addStretch(1);

    // Main action buttons
    findAppointmentsButton = new QPushButton(tr("Find Appointments"), this);
    jobDoneButton          = new QPushButton(tr("Completed Jobs"),     this);
    messagesButton         = new QPushButton(tr("Messages"),           this);
    logoutButton           = new QPushButton(tr("Log Out"),            this);
    profileButton          = new QPushButton(tr("Profile"),            this);

    findAppointmentsButton->setMinimumHeight(40);
    jobDoneButton         ->setMinimumHeight(40);
    messagesButton        ->setMinimumHeight(40);
    logoutButton          ->setMinimumHeight(30);
    profileButton         ->setMinimumHeight(40);

    mainLayout->addWidget(findAppointmentsButton);
    mainLayout->addWidget(jobDoneButton);
    mainLayout->addWidget(messagesButton);
    mainLayout->addWidget(profileButton);

    mainLayout->addStretch(1);

    mainLayout->addWidget(logoutButton, 0, Qt::AlignRight);

    // Wire clicks to signals – navigation is handled by MainWindow
    connect(findAppointmentsButton, &QPushButton::clicked,
            this, &HomePage::findAppointmentsRequested);
    connect(jobDoneButton,  &QPushButton::clicked,
            this, &HomePage::jobDoneRequested);
    connect(messagesButton, &QPushButton::clicked,
            this, &HomePage::messagesRequested);
    connect(logoutButton,   &QPushButton::clicked,
            this, &HomePage::logoutRequested);
    connect(profileButton,  &QPushButton::clicked,
            this, &HomePage::profileViewRequested);

}

void HomePage::setTitle(const QString &title)
{
    titleLabel->setText(title);
}

HomePage::~HomePage() = default;