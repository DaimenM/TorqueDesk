#include "ProfilePage.h"
#include "EditProfilePage.h"
#include "../api/TorqueNetworkManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QFrame>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFont>
#include <QDebug>

static void setField(QLabel *label, const QString &value)
{
    label->setText(value.trimmed().isEmpty() ? QString("N/A") : value.trimmed());
}

ProfilePage::ProfilePage(TorqueNetworkManager *network, QWidget *parent)
    : QWidget(parent), m_network(network)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_stack = new QStackedWidget(this);
    rootLayout->addWidget(m_stack);

    // ── Overview page ─────────────────────────────────────────────────────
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

    m_errorLabel = new QLabel(m_overviewPage);
    m_errorLabel->setStyleSheet("color: red;");
    m_errorLabel->setVisible(false);
    ol->addWidget(m_errorLabel);

    // Common fields
    auto *form = new QFormLayout();
    form->setSpacing(10);
    m_fullNameValue = new QLabel(tr("Loading..."), m_overviewPage);
    m_emailValue    = new QLabel(tr("Loading..."), m_overviewPage);
    m_phoneValue    = new QLabel(tr("Loading..."), m_overviewPage);
    form->addRow(tr("Name"),  m_fullNameValue);
    form->addRow(tr("Email"), m_emailValue);
    form->addRow(tr("Phone"), m_phoneValue);
    ol->addLayout(form);

    // Mechanic-only section
    m_mechanicSection = new QWidget(m_overviewPage);
    auto *mechOuter   = new QVBoxLayout(m_mechanicSection);
    mechOuter->setContentsMargins(0, 0, 0, 0);
    mechOuter->setSpacing(10);

    auto *mechSep = new QFrame(m_mechanicSection);
    mechSep->setFrameShape(QFrame::HLine);
    mechSep->setFrameShadow(QFrame::Sunken);
    mechOuter->addWidget(mechSep);

    auto *mechTitle = new QLabel(tr("Mechanic Details"), m_mechanicSection);
    QFont mf = mechTitle->font();
    mf.setBold(true);
    mechTitle->setFont(mf);
    mechOuter->addWidget(mechTitle);

    auto *mechForm = new QFormLayout();
    mechForm->setContentsMargins(0, 0, 0, 0);
    mechForm->setSpacing(10);
    m_shopNameValue    = new QLabel(m_mechanicSection);
    m_hourlyRateValue  = new QLabel(m_mechanicSection);
    m_specialtiesValue = new QLabel(m_mechanicSection);
    m_specialtiesValue->setWordWrap(true);
    mechForm->addRow(tr("Shop name"),   m_shopNameValue);
    mechForm->addRow(tr("Hourly rate"), m_hourlyRateValue);
    mechForm->addRow(tr("Specialties"), m_specialtiesValue);
    mechOuter->addLayout(mechForm);
    m_mechanicSection->setVisible(false);
    ol->addWidget(m_mechanicSection);

    // Customer vehicle section
    m_vehicleSection = new QWidget(m_overviewPage);
    auto *vehOuter   = new QVBoxLayout(m_vehicleSection);
    vehOuter->setContentsMargins(0, 0, 0, 0);
    vehOuter->setSpacing(10);

    auto *vehSep = new QFrame(m_vehicleSection);
    vehSep->setFrameShape(QFrame::HLine);
    vehSep->setFrameShadow(QFrame::Sunken);
    vehOuter->addWidget(vehSep);

    auto *vehTitle = new QLabel(tr("Your Vehicle"), m_vehicleSection);
    QFont vf = vehTitle->font();
    vf.setBold(true);
    vehTitle->setFont(vf);
    vehOuter->addWidget(vehTitle);

    auto *vehForm = new QFormLayout();
    vehForm->setContentsMargins(0, 0, 0, 0);
    vehForm->setSpacing(10);
    m_vinValue     = new QLabel(m_vehicleSection);
    m_makeValue    = new QLabel(m_vehicleSection);
    m_modelValue   = new QLabel(m_vehicleSection);
    m_yearValue    = new QLabel(m_vehicleSection);
    m_mileageValue = new QLabel(m_vehicleSection);
    vehForm->addRow(tr("VIN"),     m_vinValue);
    vehForm->addRow(tr("Make"),    m_makeValue);
    vehForm->addRow(tr("Model"),   m_modelValue);
    vehForm->addRow(tr("Year"),    m_yearValue);
    vehForm->addRow(tr("Mileage"), m_mileageValue);
    vehOuter->addLayout(vehForm);
    m_vehicleSection->setVisible(false);
    ol->addWidget(m_vehicleSection);

    ol->addSpacing(8);

    m_editButton = new QPushButton(tr("Edit Profile"), m_overviewPage);
    m_editButton->setMinimumHeight(40);
    ol->addWidget(m_editButton);
    ol->addStretch(1);

    auto *bottomRow = new QHBoxLayout();
    m_backButton = new QPushButton(tr("Back"), m_overviewPage);
    bottomRow->addWidget(m_backButton);
    bottomRow->addStretch(1);
    ol->addLayout(bottomRow);

    // Edit page
    m_editProfilePage = new EditProfilePage(network, this);
    m_stack->addWidget(m_overviewPage);
    m_stack->addWidget(m_editProfilePage);

    connect(m_editButton, &QPushButton::clicked,  this, &ProfilePage::showEditProfile);
    connect(m_backButton, &QPushButton::clicked,  this, &ProfilePage::backRequested);
    connect(m_editProfilePage, &EditProfilePage::saveSucceeded, this, &ProfilePage::loadProfile);
    connect(m_editProfilePage, &EditProfilePage::backRequested, this, &ProfilePage::showOverview);

    showOverview();
}

ProfilePage::~ProfilePage() = default;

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
    m_fullNameValue->setText(tr("Loading..."));
    m_emailValue->setText(tr("Loading..."));
    m_phoneValue->setText(tr("Loading..."));
    m_mechanicSection->setVisible(false);
    m_vehicleSection->setVisible(false);

    // Always fetch common user fields
    QNetworkReply *reply = m_network->get(QString("/users/%1").arg(m_userId));
    connect(reply, &QNetworkReply::finished, this, &ProfilePage::onProfileLoaded);

    // Fetch role-specific data on separate endpoints
    if (m_userRole == UserRole::MECHANIC) {
        QNetworkReply *mReply = m_network->get(QString("/mechanics/%1").arg(m_userId));
        connect(mReply, &QNetworkReply::finished, this, &ProfilePage::onMechanicLoaded);
    } else {
        QNetworkReply *vReply = m_network->get(QString("/users/%1/vehicles").arg(m_userId));
        connect(vReply, &QNetworkReply::finished, this, &ProfilePage::onVehicleLoaded);
    }
}

void ProfilePage::onProfileLoaded()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        m_errorLabel->setText(tr("Failed to load profile."));
        m_errorLabel->setVisible(true);
        m_fullNameValue->setText("N/A");
        m_emailValue->setText("N/A");
        m_phoneValue->setText("N/A");
        return;
    }

    const QJsonObject p = QJsonDocument::fromJson(reply->readAll()).object();
    qDebug() << "Profile overview JSON:" << p;

    setField(m_fullNameValue, p["fullName"].toString());
    setField(m_emailValue,    p["email"].toString());
    setField(m_phoneValue,    p["phone"].toString());
}

void ProfilePage::onMechanicLoaded()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        qDebug() << "Mechanic overview load failed:" << reply->errorString();
        return;
    }

    const QJsonObject m = QJsonDocument::fromJson(reply->readAll()).object();
    qDebug() << "Mechanic overview JSON:" << m;

    setField(m_shopNameValue, m["shopName"].toString());
    setField(m_hourlyRateValue,
             m["hourlyRate"].toDouble() > 0
                 ? QString::number(m["hourlyRate"].toDouble(), 'f', 2) + " $/hr"
                 : QString());

    const QJsonArray specs = m["specialties"].toArray();
    QStringList specList;
    for (const QJsonValue &v : specs)
        specList << v.toString();
    setField(m_specialtiesValue, specList.join(", "));

    m_mechanicSection->setVisible(true);
}

void ProfilePage::onVehicleLoaded()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) return;

    const QJsonArray vehicles = QJsonDocument::fromJson(reply->readAll()).array();
    qDebug() << "Vehicle overview JSON:" << vehicles;
    if (vehicles.isEmpty()) return;

    const QJsonObject v = vehicles.first().toObject();
    setField(m_vinValue,     v["vin"].toString());
    setField(m_makeValue,    v["make"].toString());
    setField(m_modelValue,   v["model"].toString());
    setField(m_yearValue,    QString::number(v["year"].toInt()));
    setField(m_mileageValue, QString::number(v["mileage"].toInt()) + " km");

    m_vehicleSection->setVisible(true);
}