#include "MechanicSearchPage.h"
#include "../services/CustomerService.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QJsonArray>
#include <QJsonObject>

MechanicSearchPage::MechanicSearchPage(CustomerService *service, QWidget *parent)
    : QWidget(parent), service_(service)
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(40, 40, 40, 40);
    mainLayout->setSpacing(15);

    auto *title = new QLabel(tr("Find a Mechanic"), this);
    QFont f = title->font();
    f.setPointSize(f.pointSize() + 6);
    f.setBold(true);
    title->setFont(f);
    title->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(title);

    // Filter bar
    auto *filterLayout = new QHBoxLayout();

    specialtyEdit_ = new QLineEdit(this);
    specialtyEdit_->setPlaceholderText(tr("Specialty..."));
    filterLayout->addWidget(specialtyEdit_);

    filterLayout->addWidget(new QLabel(tr("Max $/hr:"), this));
    maxRateSpin_ = new QDoubleSpinBox(this);
    maxRateSpin_->setRange(0, 999);
    maxRateSpin_->setValue(0);
    maxRateSpin_->setSpecialValueText(tr("Any"));
    filterLayout->addWidget(maxRateSpin_);

    filterLayout->addWidget(new QLabel(tr("Min Rating:"), this));
    minRatingSpin_ = new QDoubleSpinBox(this);
    minRatingSpin_->setRange(0, 5);
    minRatingSpin_->setValue(0);
    minRatingSpin_->setSingleStep(0.5);
    minRatingSpin_->setSpecialValueText(tr("Any"));
    filterLayout->addWidget(minRatingSpin_);

    searchBtn_ = new QPushButton(tr("Search"), this);
    filterLayout->addWidget(searchBtn_);

    mainLayout->addLayout(filterLayout);

    // Results list
    mechanicList_ = new QListWidget(this);
    mainLayout->addWidget(mechanicList_, 1);

    errorLabel_ = new QLabel(this);
    errorLabel_->setStyleSheet("color: red;");
    errorLabel_->hide();
    mainLayout->addWidget(errorLabel_);

    // Bottom buttons
    selectBtn_ = new QPushButton(tr("Select Mechanic"), this);
    selectBtn_->setMinimumHeight(40);
    mainLayout->addWidget(selectBtn_);

    backBtn_ = new QPushButton(tr("Back"), this);
    mainLayout->addWidget(backBtn_);

    connect(searchBtn_, &QPushButton::clicked, this, &MechanicSearchPage::onSearch);
    connect(selectBtn_, &QPushButton::clicked, this, [this]() {
        int row = mechanicList_->currentRow();
        if (row >= 0 && row < static_cast<int>(results_.size()))
            emit mechanicSelected(results_[row]);
    });
    connect(mechanicList_, &QListWidget::itemDoubleClicked, this, [this]() {
        int row = mechanicList_->currentRow();
        if (row >= 0 && row < static_cast<int>(results_.size()))
            emit mechanicSelected(results_[row]);
    });
    connect(backBtn_, &QPushButton::clicked, this, &MechanicSearchPage::backRequested);
}

MechanicSearchPage::~MechanicSearchPage() = default;

void MechanicSearchPage::setContext(UserId userId, SymptomFormId formId, VehicleId vehicleId)
{
    userId_ = userId;
    formId_ = formId;
    vehicleId_ = vehicleId;
}

void MechanicSearchPage::loadPage()
{
    mechanicList_->clear();
    results_.clear();
    errorLabel_->hide();
    onSearch();
}

void MechanicSearchPage::onSearch()
{
    errorLabel_->hide();
    mechanicList_->clear();
    results_.clear();

    QString specialty = specialtyEdit_->text().trimmed();

    auto conn = std::make_shared<QMetaObject::Connection>();
    *conn = connect(service_, &CustomerService::mechanicsLoaded, this,
        [this, conn](const QJsonArray &arr) {
            QObject::disconnect(*conn);

            double maxRate  = maxRateSpin_->value();
            double minRating = minRatingSpin_->value();

            for (const auto &item : arr) {
                auto obj = item.toObject();
                MechanicDTO dto;
                dto.mechanicId    = obj["mechanicId"].toVariant().toLongLong();
                dto.userId        = obj["userId"].toVariant().toLongLong();
                dto.displayName   = obj["displayName"].toString().toStdString();
                dto.shopName      = obj["shopName"].toString().toStdString();
                dto.hourlyRate    = obj["hourlyRate"].toDouble();
                dto.averageRating = obj["averageRating"].toDouble();
                dto.reviewCount   = obj["reviewCount"].toInt();

                // Parse specialties (could be array or comma-separated string)
                if (obj["specialties"].isArray()) {
                    for (const auto &s : obj["specialties"].toArray())
                        dto.specialties.push_back(s.toString().toStdString());
                } else if (obj["specialties"].isString()) {
                    auto parts = obj["specialties"].toString().split(",");
                    for (const auto &p : parts)
                        dto.specialties.push_back(p.trimmed().toStdString());
                }

                // Client-side filters
                if (maxRate > 0 && dto.hourlyRate > maxRate) continue;
                if (minRating > 0 && dto.averageRating < minRating) continue;

                results_.push_back(dto);

                // Build display string
                QString specialtiesStr;
                for (size_t i = 0; i < dto.specialties.size(); ++i) {
                    if (i > 0) specialtiesStr += ", ";
                    specialtiesStr += QString::fromStdString(dto.specialties[i]);
                }

                QString display = QString("%1 — %2\n$%3/hr | Rating: %4 | %5")
                    .arg(QString::fromStdString(dto.displayName))
                    .arg(QString::fromStdString(dto.shopName))
                    .arg(dto.hourlyRate, 0, 'f', 2)
                    .arg(dto.averageRating, 0, 'f', 1)
                    .arg(specialtiesStr);

                auto *listItem = new QListWidgetItem(display, mechanicList_);
                listItem->setSizeHint(QSize(0, 50));
            }

            if (results_.empty()) {
                errorLabel_->setText(tr("No mechanics found matching your criteria."));
                errorLabel_->show();
            }
        });

    auto errConn = std::make_shared<QMetaObject::Connection>();
    *errConn = connect(service_, &CustomerService::errorOccurred, this,
        [this, errConn](const QString &msg) {
            QObject::disconnect(*errConn);
            errorLabel_->setText(msg);
            errorLabel_->show();
        });

    service_->searchMechanics(specialty);
}

void MechanicSearchPage::onMechanicClicked(int row)
{
    if (row >= 0 && row < static_cast<int>(results_.size()))
        emit mechanicSelected(results_[row]);
}
