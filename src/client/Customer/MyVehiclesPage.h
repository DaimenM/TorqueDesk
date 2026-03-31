#pragma once

#include <QWidget>
#include <QString>

#include "torquedesk/Types.h"

class TorqueNetworkManager;
class QLabel;
class QPushButton;
class QTableWidget;
class QByteArray;
class QJsonArray;

class MyVehiclesPage : public QWidget
{
	Q_OBJECT

public:
	explicit MyVehiclesPage(TorqueNetworkManager *networkManager, QWidget *parent = nullptr);
	~MyVehiclesPage() override;

	void setUserId(UserId userId);
	void loadPage();

signals:
	void backRequested();

private slots:
	void onAddVehicleClicked();
	void onEditVehicleClicked(VehicleId vehicleId,
							  const QString &vin,
							  const QString &make,
							  const QString &model,
							  int year,
							  int mileage);
	void onDeleteVehicleClicked(VehicleId vehicleId);

private:
	void populateTable(const QJsonArray &vehicles);
	void showError(const QString &message);
	QString extractErrorMessage(const QByteArray &body, const QString &fallback) const;

	TorqueNetworkManager *networkManager_ = nullptr;
	UserId userId_ = -1;

	QLabel *titleLabel_ = nullptr;
	QPushButton *addVehicleButton_ = nullptr;
	QTableWidget *vehicleTable_ = nullptr;
	QLabel *errorLabel_ = nullptr;
	QPushButton *backButton_ = nullptr;
};