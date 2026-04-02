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
#include <algorithm>
#include <memory>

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
    auto *actionLayout = new QHBoxLayout();
    selectBtn_ = new QPushButton(tr("Select Mechanic"), this);
    selectBtn_->setMinimumHeight(40);
    actionLayout->addWidget(selectBtn_);

    favBtn_ = new QPushButton(tr("★ Add Favorite"), this);
    favBtn_->setMinimumHeight(40);
    actionLayout->addWidget(favBtn_);

    mainLayout->addLayout(actionLayout);

    backBtn_ = new QPushButton(tr("Back"), this);
    mainLayout->addWidget(backBtn_);

    selectBtn_->setEnabled(false);
    favBtn_->setEnabled(false);

    connect(searchBtn_, &QPushButton::clicked, this, &MechanicSearchPage::onSearch);
    connect(mechanicList_, &QListWidget::currentRowChanged,
            this, &MechanicSearchPage::onMechanicClicked);
    connect(selectBtn_, &QPushButton::clicked, this, [this]()
            {
        int row = mechanicList_->currentRow();
        if (row >= 0 && row < static_cast<int>(results_.size()))
            emit mechanicSelected(results_[row]); });
    connect(mechanicList_, &QListWidget::itemDoubleClicked, this, [this]()
            {
        int row = mechanicList_->currentRow();
        if (row >= 0 && row < static_cast<int>(results_.size()))
            emit mechanicSelected(results_[row]); });
    connect(favBtn_, &QPushButton::clicked,
            this, &MechanicSearchPage::onToggleFavorite);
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
    favoriteIds_.clear();
    favoritesReady_ = false;
    mechanicsReady_ = false;
    selectBtn_->setEnabled(false);
    favBtn_->setEnabled(false);
    favBtn_->setText(tr("★ Add Favorite"));
    errorLabel_->hide();

    if (userId_ <= 0)
    {
        errorLabel_->setText(tr("Missing user context for mechanic search."));
        errorLabel_->show();
        return;
    }

    auto favoritesConn = std::make_shared<QMetaObject::Connection>();
    auto favoritesErrConn = std::make_shared<QMetaObject::Connection>();

    *favoritesConn = connect(service_, &CustomerService::favoritesLoaded, this,
                             [this, favoritesConn, favoritesErrConn](const QJsonArray &arr)
                             {
                                 QObject::disconnect(*favoritesConn);
                                 QObject::disconnect(*favoritesErrConn);

                                 favoriteIds_.clear();
                                 for (const auto &item : arr)
                                 {
                                     favoriteIds_.insert(item.toVariant().toLongLong());
                                 }

                                 favoritesReady_ = true;
                                 displayResults();
                             });

    *favoritesErrConn = connect(service_, &CustomerService::errorOccurred, this,
                                [this, favoritesConn, favoritesErrConn](const QString &msg)
                                {
                                    QObject::disconnect(*favoritesConn);
                                    QObject::disconnect(*favoritesErrConn);
                                    favoriteIds_.clear();
                                    favoritesReady_ = true;
                                    errorLabel_->setText(msg);
                                    errorLabel_->show();
                                    displayResults();
                                });

    service_->loadFavorites(userId_);
    onSearch();
}

void MechanicSearchPage::onSearch()
{
    errorLabel_->hide();
    mechanicList_->clear();
    results_.clear();
    mechanicsReady_ = false;
    selectBtn_->setEnabled(false);
    favBtn_->setEnabled(false);

    QString specialty = specialtyEdit_->text().trimmed();

    auto conn = std::make_shared<QMetaObject::Connection>();
    *conn = connect(service_, &CustomerService::mechanicsLoaded, this,
                    [this, conn](const QJsonArray &arr)
                    {
                        QObject::disconnect(*conn);

                        double maxRate = maxRateSpin_->value();
                        double minRating = minRatingSpin_->value();

                        for (const auto &item : arr)
                        {
                            auto obj = item.toObject();
                            MechanicDTO dto;
                            dto.mechanicId = obj["mechanicId"].toVariant().toLongLong();
                            dto.userId = obj["userId"].toVariant().toLongLong();
                            dto.displayName = obj["displayName"].toString().toStdString();
                            dto.shopName = obj["shopName"].toString().toStdString();
                            dto.hourlyRate = obj["hourlyRate"].toDouble();
                            dto.averageRating = obj["averageRating"].toDouble();
                            dto.reviewCount = obj["reviewCount"].toInt();

                            // Parse specialties (could be array or comma-separated string)
                            if (obj["specialties"].isArray())
                            {
                                for (const auto &s : obj["specialties"].toArray())
                                    dto.specialties.push_back(s.toString().toStdString());
                            }
                            else if (obj["specialties"].isString())
                            {
                                auto parts = obj["specialties"].toString().split(",");
                                for (const auto &p : parts)
                                    dto.specialties.push_back(p.trimmed().toStdString());
                            }

                            // Client-side filters
                            if (maxRate > 0 && dto.hourlyRate > maxRate)
                                continue;
                            if (minRating > 0 && dto.averageRating < minRating)
                                continue;

                            results_.push_back(dto);
                        }

                        mechanicsReady_ = true;
                        displayResults();
                    });

    auto errConn = std::make_shared<QMetaObject::Connection>();
    *errConn = connect(service_, &CustomerService::errorOccurred, this,
                       [this, errConn](const QString &msg)
                       {
                           QObject::disconnect(*errConn);
                           mechanicsReady_ = true;
                           errorLabel_->setText(msg);
                           errorLabel_->show();
                           displayResults();
                       });

    service_->searchMechanics(specialty);
}

void MechanicSearchPage::displayResults()
{
    if (!mechanicsReady_ || !favoritesReady_)
    {
        return;
    }

    MechanicId selectedMechanicId = -1;
    const int currentRow = mechanicList_->currentRow();
    if (currentRow >= 0 && currentRow < static_cast<int>(results_.size()))
    {
        selectedMechanicId = results_[currentRow].mechanicId;
    }

    std::stable_sort(results_.begin(), results_.end(),
                     [this](const MechanicDTO &a, const MechanicDTO &b)
                     {
                         const bool aFav = favoriteIds_.count(a.mechanicId) > 0;
                         const bool bFav = favoriteIds_.count(b.mechanicId) > 0;
                         return aFav && !bFav;
                     });

    mechanicList_->clear();

    for (const auto &dto : results_)
    {
        const bool isFavorite = favoriteIds_.count(dto.mechanicId) > 0;

        QString specialtiesStr;
        for (size_t i = 0; i < dto.specialties.size(); ++i)
        {
            if (i > 0)
                specialtiesStr += ", ";
            specialtiesStr += QString::fromStdString(dto.specialties[i]);
        }

        QString displayName = QString::fromStdString(dto.displayName);
        if (isFavorite)
        {
            displayName.prepend(QStringLiteral("★ "));
        }

        QString display = QString("%1 — %2\n$%3/hr | Rating: %4 | %5")
                              .arg(displayName)
                              .arg(QString::fromStdString(dto.shopName))
                              .arg(dto.hourlyRate, 0, 'f', 2)
                              .arg(dto.averageRating, 0, 'f', 1)
                              .arg(specialtiesStr);

        auto *listItem = new QListWidgetItem(display, mechanicList_);
        listItem->setSizeHint(QSize(0, 50));
    }

    if (selectedMechanicId > 0)
    {
        for (int i = 0; i < static_cast<int>(results_.size()); ++i)
        {
            if (results_[i].mechanicId == selectedMechanicId)
            {
                mechanicList_->setCurrentRow(i);
                break;
            }
        }
    }

    if (mechanicList_->currentRow() < 0 && !results_.empty())
    {
        mechanicList_->setCurrentRow(0);
    }

    if (results_.empty())
    {
        selectBtn_->setEnabled(false);
        favBtn_->setEnabled(false);
        favBtn_->setText(tr("★ Add Favorite"));

        if (errorLabel_->isHidden())
        {
            errorLabel_->setText(tr("No mechanics found matching your criteria."));
            errorLabel_->show();
        }
        return;
    }

    errorLabel_->hide();
    onMechanicClicked(mechanicList_->currentRow());
}

void MechanicSearchPage::onMechanicClicked(int row)
{
    const bool hasSelection = (row >= 0 && row < static_cast<int>(results_.size()));
    selectBtn_->setEnabled(hasSelection);

    if (!hasSelection)
    {
        favBtn_->setEnabled(false);
        favBtn_->setText(tr("★ Add Favorite"));
        return;
    }

    const bool isFavorite = favoriteIds_.count(results_[row].mechanicId) > 0;
    favBtn_->setEnabled(true);
    favBtn_->setText(isFavorite ? tr("☆ Remove Favorite") : tr("★ Add Favorite"));
}

void MechanicSearchPage::onToggleFavorite()
{
    const int row = mechanicList_->currentRow();
    if (row < 0 || row >= static_cast<int>(results_.size()) || userId_ <= 0)
    {
        return;
    }

    const MechanicId mechanicId = results_[row].mechanicId;
    const bool isFavorite = favoriteIds_.count(mechanicId) > 0;

    auto successConn = std::make_shared<QMetaObject::Connection>();
    auto errConn = std::make_shared<QMetaObject::Connection>();

    if (isFavorite)
    {
        *successConn = connect(service_, &CustomerService::favoriteRemoved, this,
                               [this, successConn, errConn, mechanicId](MechanicId removedMechanicId)
                               {
                                   if (removedMechanicId != mechanicId)
                                   {
                                       return;
                                   }

                                   QObject::disconnect(*successConn);
                                   QObject::disconnect(*errConn);
                                   favoriteIds_.erase(mechanicId);
                                   displayResults();
                               });
    }
    else
    {
        *successConn = connect(service_, &CustomerService::favoriteAdded, this,
                               [this, successConn, errConn, mechanicId](MechanicId addedMechanicId)
                               {
                                   if (addedMechanicId != mechanicId)
                                   {
                                       return;
                                   }

                                   QObject::disconnect(*successConn);
                                   QObject::disconnect(*errConn);
                                   favoriteIds_.insert(mechanicId);
                                   displayResults();
                               });
    }

    *errConn = connect(service_, &CustomerService::errorOccurred, this,
                       [this, successConn, errConn](const QString &msg)
                       {
                           QObject::disconnect(*successConn);
                           QObject::disconnect(*errConn);
                           errorLabel_->setText(msg);
                           errorLabel_->show();
                       });

    if (isFavorite)
    {
        service_->removeFavorite(userId_, mechanicId);
    }
    else
    {
        service_->addFavorite(userId_, mechanicId);
    }
}
