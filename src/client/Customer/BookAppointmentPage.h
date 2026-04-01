#pragma once

#include <QWidget>
#include "torquedesk/DTO.h"
#include "torquedesk/Types.h"

class QDateTimeEdit;
class QTextEdit;
class QPushButton;
class QLabel;
class CustomerService;

class BookAppointmentPage : public QWidget
{
    Q_OBJECT

public:
    explicit BookAppointmentPage(CustomerService *service, QWidget *parent = nullptr);
    ~BookAppointmentPage() override;

    void setContext(UserId customerId, VehicleId vehicleId,
                    SymptomFormId formId, const MechanicDTO &mechanic);

signals:
    void backRequested();
    void appointmentBooked();

private slots:
    void onBook();

private:
    CustomerService *service_;
    UserId customerId_ = -1;
    VehicleId vehicleId_ = -1;
    SymptomFormId formId_ = -1;
    MechanicDTO mechanic_;

    QLabel         *mechanicInfoLabel_ = nullptr;
    QDateTimeEdit  *scheduledAtEdit_   = nullptr;
    QTextEdit      *noteEdit_          = nullptr;
    QPushButton    *bookBtn_           = nullptr;
    QPushButton    *backBtn_           = nullptr;
    QLabel         *errorLabel_        = nullptr;
};
