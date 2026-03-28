#pragma once

#include <QWidget>
#include "torquedesk/DTO.h"
#include "torquedesk/Types.h"

class QLineEdit;
class QDoubleSpinBox;
class QListWidget;
class QPushButton;
class QLabel;
class TorqueNetworkManager;

class MechanicSearchPage : public QWidget
{
    Q_OBJECT

public:
    explicit MechanicSearchPage(TorqueNetworkManager *nm, QWidget *parent = nullptr);
    ~MechanicSearchPage() override;

    void setContext(UserId userId, SymptomFormId formId, VehicleId vehicleId);
    void loadPage();

signals:
    void backRequested();
    void mechanicSelected(MechanicDTO mechanic);

private slots:
    void onSearch();
    void onMechanicClicked(int row);

private:
    TorqueNetworkManager *networkManager_;
    UserId userId_ = -1;
    SymptomFormId formId_ = -1;
    VehicleId vehicleId_ = -1;

    QLineEdit      *specialtyEdit_ = nullptr;
    QDoubleSpinBox *maxRateSpin_   = nullptr;
    QDoubleSpinBox *minRatingSpin_ = nullptr;
    QPushButton    *searchBtn_     = nullptr;
    QListWidget    *mechanicList_  = nullptr;
    QPushButton    *selectBtn_     = nullptr;
    QPushButton    *backBtn_       = nullptr;
    QLabel         *errorLabel_    = nullptr;

    std::vector<MechanicDTO> results_;
};
