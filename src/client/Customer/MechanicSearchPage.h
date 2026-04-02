#pragma once

#include <QWidget>
#include <set>

#include "torquedesk/DTO.h"
#include "torquedesk/Types.h"

class QLineEdit;
class QDoubleSpinBox;
class QListWidget;
class QPushButton;
class QLabel;
class CustomerService;

class MechanicSearchPage : public QWidget
{
    Q_OBJECT

public:
    explicit MechanicSearchPage(CustomerService *service, QWidget *parent = nullptr);
    ~MechanicSearchPage() override;

    void setContext(UserId userId, SymptomFormId formId, VehicleId vehicleId);
    void loadPage();

signals:
    void backRequested();
    void mechanicSelected(MechanicDTO mechanic);

private slots:
    void onSearch();
    void onMechanicClicked(int row);
    void onToggleFavorite();

private:
    void displayResults();

    CustomerService *service_;
    UserId userId_ = -1;
    SymptomFormId formId_ = -1;
    VehicleId vehicleId_ = -1;

    QLineEdit      *specialtyEdit_ = nullptr;
    QDoubleSpinBox *maxRateSpin_   = nullptr;
    QDoubleSpinBox *minRatingSpin_ = nullptr;
    QPushButton    *searchBtn_     = nullptr;
    QListWidget    *mechanicList_  = nullptr;
    QPushButton    *selectBtn_     = nullptr;
    QPushButton    *favBtn_        = nullptr;
    QPushButton    *backBtn_       = nullptr;
    QLabel         *errorLabel_    = nullptr;

    bool favoritesReady_ = false;
    bool mechanicsReady_ = false;
    std::set<MechanicId> favoriteIds_;
    std::vector<MechanicDTO> results_;
};
