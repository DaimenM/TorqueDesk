#pragma once

#include <QWidget>
#include "torquedesk/DTO.h"
#include "torquedesk/Types.h"

class QComboBox;
class QTextEdit;
class QSpinBox;
class QPushButton;
class QLabel;
class CustomerService;

class SymptomFormPage : public QWidget
{
    Q_OBJECT

public:
    explicit SymptomFormPage(CustomerService *service, QWidget *parent = nullptr);
    ~SymptomFormPage() override;

    void setUserId(UserId userId);
    void loadPage();

signals:
    void backRequested();
    void addVehicleRequested();
    void formReady(SymptomFormId formId, VehicleId vehicleId);

private slots:
    void onSubmit();

private:
    void loadVehicles();
    void checkExistingForms();

    CustomerService *service_;
    UserId userId_ = -1;
    SymptomFormId existingFormId_ = -1;

    QComboBox  *vehicleCombo_    = nullptr;
    QTextEdit  *descriptionEdit_ = nullptr;
    QSpinBox   *severitySpinner_ = nullptr;
    QPushButton *submitBtn_      = nullptr;
    QPushButton *backBtn_        = nullptr;
    QLabel     *errorLabel_      = nullptr;

    std::vector<VehicleDTO> vehicles_;
};
