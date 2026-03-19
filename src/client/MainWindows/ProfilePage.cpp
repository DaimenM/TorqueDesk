#include "ProfilePage.h"

#include "EditProfilePage.h"
#include "../api/TorqueNetworkManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFont>

// ── helpers ───────────────────────────────────────────────────────────────

static void setField(QLabel *label, const QString &value)
{
    const QString v = value.trimmed();
    label->setText(v.isEmpty() ? QStringLiteral("—") : v);
}

// ── constructor ───────────────────────────────────────────────────────────

ProfilePage::ProfilePage(TorqueNetworkManager *network, QWidget *parent)
    : QWidget(parent), m_network(network)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_stack = new QStackedWidget(this);
    rootLayout->addWidget(m_stack);

    // ── overview page ─────────────────────────────────────────────────────
    m_overviewPage = new QWidget(this);
    auto *ol = new QVBoxLayout(m_overviewPage);
    ol->setContentsMargins(40, 40, 40, 40);
    ol->setSpacing(16);

    auto *title = new QLabel(tr("Profile"), m_overviewPage);
    QFont tf = title->font();
    tf.setPointSize(tf.pointSize() + 6);
    tf.setBold(true);
    title->setFont(tf);
    ol->addWidget(title);

    // error label
    m_errorLabel = new QLabel(m_overviewPage);
    m_errorLabel->setStyleSheet("color: red;");
    m_errorLabel->setVisible(false);
    ol->addWidget(m_errorLabel);

    // read-only form
    auto *form = new QFormLayout();
    form->setSpacing(10);

    m_fullNameValue   = new QLabel(tr("Loading…"), m_overviewPage);
    m_emailValue      = new QLabel(tr("Loading…"), m_overviewPage);
    m_phoneValue      = new QLabel(tr("Loading…"), m_overviewPage);
    m_bioValue        = new QLabel(tr("Loading…"), m_overviewPage);
    m_bioValue->setWordWrap(true);

    form->addRow(tr("Name"),  m_fullNameValue);
    form->addRow(tr("Email"), m_emailValue);
    form->addRow(tr("Phone"), m_phoneValue);
    form->addRow(tr("Bio"),   m_bioValue);
    ol->addLayout(form);

    // mechanic-only section
    m_mechanicSection = new QWidget(m_overviewPage);
    auto *mf = new QFormLayout(m_mechanicSection);
    mf->setContentsMargins(0, 0, 0, 0);
    mf->setSpacing(10);
    m_tradeValue      = new QLabel(m_mechanicSection);
    m_hourlyRateValue = new QLabel(m_mechanicSection);
    mf->addRow(tr("Trade"),       m_tradeValue);
    mf->addRow(tr("Hourly rate"), m_hourlyRateValue);
    m_mechanicSection->setVisible(false);
    ol->addWidget(m_mechanicSection);

    ol->addSpacing(8);

    // edit button
    m_editButton = new QPushButton(tr("Edit Profile"), m_overviewPage);
    m_editButton->setMinimumHeight(40);
    ol->addWidget(m_editButton);

    ol->addStretch(1);

    // back button
    auto *bottomRow = new QHBoxLayout();
    m_backButton = new QPushButton(tr("Back"), m_overviewPage);
    bottomRow->addWidget(m_backButton);
    bottomRow->addStretch(1);
    ol->addLayout(bottomRow);

    // ── edit page ─────────────────────────────────────────────────────────
    m_editProfilePage = new EditProfilePage(network, this);

    m_stack->addWidget(m_overviewPage);    // index 0
    m_stack->addWidget(m_editProfilePage); // index 1

    // ── connections ───────────────────────────────────────────────────────
    connect(m_editButton, &QPushButton::clicked,
            this, &ProfilePage::showEditProfile);
    connect(m_backButton, &QPushButton::clicked,
            this, &ProfilePage::backRequested);
    // After a successful save, return to overview and refresh the data
    connect(m_editProfilePage, &EditProfilePage::saveSucceeded,
            this, &ProfilePage::loadProfile);
    connect(m_editProfilePage, &EditProfilePage::backRequested,
            this, &ProfilePage::showOverview);

    showOverview();
}

ProfilePage::~ProfilePage() = default;

// ── public ────────────────────────────────────────────────────────────────

void ProfilePage::setCurrentUser(UserId userId, UserRole role)
{
    m_userId   = userId;
    m_userRole = role;
    if (m_editProfilePage)
        m_editProfilePage->setCurrentUser(userId, role);
}

void ProfilePage::loadProfile()
{
    showOverview();
    fetchOverviewData();
}

// ── private ───────────────────────────────────────────────────────────────

void ProfilePage::showOverview()
{
    m_stack->setCurrentWidget(m_overviewPage);
}

void ProfilePage::showEditProfile()
{
    m_editProfilePage->loadProfile();
    m_stack->setCurrentWidget(m_editProfilePage);
}

void ProfilePage::fetchOverviewData()
{
    if (!m_network) return;

    if (m_userId <= 0) {
        m_errorLabel->setText(tr("No authenticated user."));
        m_errorLabel->setVisible(true);
        return;
    }

    m_errorLabel->setVisible(false);
    m_fullNameValue->setText(tr("Loading…"));
    m_emailValue->setText(tr("Loading…"));
    m_phoneValue->setText(tr("Loading…"));
    m_bioValue->setText(tr("Loading…"));
    m_mechanicSection->setVisible(false);

    QNetworkReply *reply = m_network->get(QString("/users/%1").arg(m_userId));
    connect(reply, &QNetworkReply::finished, this, &ProfilePage::onProfileLoaded);
}

void ProfilePage::onProfileLoaded()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        m_errorLabel->setText(tr("Failed to load profile."));
        m_errorLabel->setVisible(true);
        // Reset loading placeholders
        m_fullNameValue->setText(tr("—"));
        m_emailValue->setText(tr("—"));
        m_phoneValue->setText(tr("—"));
        m_bioValue->setText(tr("—"));
        return;
    }

    const QJsonObject p = QJsonDocument::fromJson(reply->readAll()).object();

    populateFields(p["fullName"].toString(),
                   p["email"].toString(),
                   p["phone"].toString(),
                   p["bio"].toString(),
                   p["trade"].toString(),
                   p["hourlyRate"].toString());
}

void ProfilePage::populateFields(const QString &fullName, const QString &email,
                                 const QString &phone,    const QString &bio,
                                 const QString &trade,    const QString &hourlyRate)
{
    setField(m_fullNameValue, fullName);
    setField(m_emailValue,    email);
    setField(m_phoneValue,    phone);
    setField(m_bioValue,      bio);

    const bool isMechanic = (m_userRole == UserRole::MECHANIC);
    m_mechanicSection->setVisible(isMechanic);
    if (isMechanic) {
        setField(m_tradeValue,      trade);
        setField(m_hourlyRateValue, hourlyRate);
    }
}