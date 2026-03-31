#include "MyVehiclesPage.h"

#include "../api/TorqueNetworkManager.h"

#include <algorithm>

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

MyVehiclesPage::MyVehiclesPage(TorqueNetworkManager *networkManager, QWidget *parent)
	: QWidget(parent), networkManager_(networkManager)
{
	auto *mainLayout = new QVBoxLayout(this);
	mainLayout->setContentsMargins(40, 40, 40, 40);
	mainLayout->setSpacing(15);

	auto *titleRow = new QHBoxLayout();

	titleLabel_ = new QLabel(tr("My Vehicles"), this);
	QFont titleFont = titleLabel_->font();
	titleFont.setPointSize(titleFont.pointSize() + 6);
	titleFont.setBold(true);
	titleLabel_->setFont(titleFont);

	addVehicleButton_ = new QPushButton(tr("+ Add Vehicle"), this);
	addVehicleButton_->setMinimumHeight(36);

	titleRow->addWidget(titleLabel_);
	titleRow->addStretch();
	titleRow->addWidget(addVehicleButton_);
	mainLayout->addLayout(titleRow);

	vehicleTable_ = new QTableWidget(this);
	vehicleTable_->setColumnCount(7);
	vehicleTable_->setHorizontalHeaderLabels(
		QStringList{tr("VIN"), tr("Make"), tr("Model"), tr("Year"), tr("Mileage"), tr("Edit"), tr("Delete")});
	for (int i = 0; i < 5; ++i)
		vehicleTable_->horizontalHeader()->setSectionResizeMode(i, QHeaderView::Stretch);
	vehicleTable_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
	vehicleTable_->horizontalHeader()->setSectionResizeMode(6, QHeaderView::ResizeToContents);
	vehicleTable_->verticalHeader()->setVisible(false);
	vehicleTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
	vehicleTable_->setSelectionMode(QAbstractItemView::SingleSelection);
	vehicleTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
	vehicleTable_->setAlternatingRowColors(true);
	mainLayout->addWidget(vehicleTable_, 1);

	errorLabel_ = new QLabel(this);
	errorLabel_->setStyleSheet("color: red;");
	errorLabel_->setVisible(false);
	mainLayout->addWidget(errorLabel_);

	backButton_ = new QPushButton(tr("Back"), this);
	mainLayout->addWidget(backButton_);

	connect(addVehicleButton_, &QPushButton::clicked,
			this, &MyVehiclesPage::onAddVehicleClicked);
	connect(backButton_, &QPushButton::clicked,
			this, &MyVehiclesPage::backRequested);
}

MyVehiclesPage::~MyVehiclesPage() = default;

void MyVehiclesPage::setUserId(UserId userId)
{
	userId_ = userId;
}

void MyVehiclesPage::loadPage()
{
	showError(QString());
	vehicleTable_->clearContents();
	vehicleTable_->setRowCount(0);
	vehicleTable_->clearSpans();

	if (userId_ <= 0)
	{
		showError(tr("Unable to load vehicles. Please log in again."));
		populateTable(QJsonArray{});
		return;
	}

	auto *reply = networkManager_->get(QString("/users/%1/vehicles").arg(userId_));
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		reply->deleteLater();

		const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray body = reply->readAll();
		if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
		{
			showError(extractErrorMessage(body, tr("Failed to load vehicles.")));
			populateTable(QJsonArray{});
			return;
		}

		const QJsonDocument doc = QJsonDocument::fromJson(body);
		if (!doc.isArray())
		{
			showError(tr("Failed to load vehicles."));
			populateTable(QJsonArray{});
			return;
		}

		populateTable(doc.array());
	});
}

void MyVehiclesPage::onAddVehicleClicked()
{
	if (userId_ <= 0)
	{
		showError(tr("Unable to add vehicle right now. Please log in again."));
		return;
	}

	auto *dialog = new QDialog(this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	dialog->setModal(true);
	dialog->setWindowTitle(tr("Add Vehicle"));

	auto *rootLayout = new QVBoxLayout(dialog);
	auto *formLayout = new QFormLayout();

	auto *vinEdit = new QLineEdit(dialog);
	vinEdit->setPlaceholderText(tr("17-character VIN"));
	vinEdit->setMaxLength(17);

	auto *makeEdit = new QLineEdit(dialog);
	makeEdit->setPlaceholderText(tr("e.g. Toyota"));

	auto *modelEdit = new QLineEdit(dialog);
	modelEdit->setPlaceholderText(tr("e.g. Camry"));

	auto *yearSpin = new QSpinBox(dialog);
	yearSpin->setRange(1900, 2100);
	yearSpin->setValue(2020);

	auto *mileageSpin = new QSpinBox(dialog);
	mileageSpin->setRange(0, 9999999);
	mileageSpin->setSuffix(tr(" km"));

	formLayout->addRow(tr("VIN"), vinEdit);
	formLayout->addRow(tr("Make"), makeEdit);
	formLayout->addRow(tr("Model"), modelEdit);
	formLayout->addRow(tr("Year"), yearSpin);
	formLayout->addRow(tr("Mileage"), mileageSpin);

	rootLayout->addLayout(formLayout);

	auto *dialogErrorLabel = new QLabel(dialog);
	dialogErrorLabel->setStyleSheet("color: red;");
	dialogErrorLabel->setVisible(false);
	rootLayout->addWidget(dialogErrorLabel);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, dialog);
	auto *addButton = buttons->addButton(tr("Add Vehicle"), QDialogButtonBox::AcceptRole);
	rootLayout->addWidget(buttons);

	connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
	connect(addButton, &QPushButton::clicked, this,
			[this, dialog, vinEdit, makeEdit, modelEdit, yearSpin, mileageSpin, dialogErrorLabel, addButton]() {
				const QString vin = vinEdit->text().trimmed().toUpper();
				const QString make = makeEdit->text().trimmed();
				const QString model = modelEdit->text().trimmed();

				if (vin.size() != 17)
				{
					dialogErrorLabel->setText(tr("VIN must be exactly 17 characters."));
					dialogErrorLabel->setVisible(true);
					return;
				}
				if (make.isEmpty())
				{
					dialogErrorLabel->setText(tr("Make is required."));
					dialogErrorLabel->setVisible(true);
					return;
				}
				if (model.isEmpty())
				{
					dialogErrorLabel->setText(tr("Model is required."));
					dialogErrorLabel->setVisible(true);
					return;
				}

				dialogErrorLabel->setVisible(false);
				addButton->setEnabled(false);

				QJsonObject body;
				body["vin"] = vin;
				body["make"] = make;
				body["model"] = model;
				body["year"] = yearSpin->value();
				body["mileage"] = mileageSpin->value();

				auto *reply = networkManager_->post(
					QString("/users/%1/vehicles").arg(userId_),
					QJsonDocument(body).toJson(QJsonDocument::Compact));

				connect(reply, &QNetworkReply::finished, this,
						[this, reply, dialog, dialogErrorLabel, addButton]() {
							reply->deleteLater();

							const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
							const QByteArray responseBody = reply->readAll();
							if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
							{
								addButton->setEnabled(true);
								dialogErrorLabel->setText(
									extractErrorMessage(responseBody, tr("Failed to add vehicle.")));
								dialogErrorLabel->setVisible(true);
								return;
							}

							dialog->accept();
							loadPage();
						});
			});

	dialog->open();
}

void MyVehiclesPage::onEditVehicleClicked(VehicleId vehicleId,
											  const QString &vin,
											  const QString &make,
											  const QString &model,
											  int year,
											  int mileage)
{
	if (userId_ <= 0 || vehicleId <= 0)
	{
		showError(tr("Unable to edit this vehicle right now."));
		return;
	}

	auto *dialog = new QDialog(this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	dialog->setModal(true);
	dialog->setWindowTitle(tr("Edit Vehicle"));

	auto *rootLayout = new QVBoxLayout(dialog);
	auto *formLayout = new QFormLayout();

	auto *vinEdit = new QLineEdit(dialog);
	vinEdit->setPlaceholderText(tr("17-character VIN"));
	vinEdit->setMaxLength(17);
	vinEdit->setText(vin);

	auto *makeEdit = new QLineEdit(dialog);
	makeEdit->setPlaceholderText(tr("e.g. Toyota"));
	makeEdit->setText(make);

	auto *modelEdit = new QLineEdit(dialog);
	modelEdit->setPlaceholderText(tr("e.g. Camry"));
	modelEdit->setText(model);

	auto *yearSpin = new QSpinBox(dialog);
	yearSpin->setRange(1900, 2100);
	yearSpin->setValue(year > 0 ? year : 2020);

	auto *mileageSpin = new QSpinBox(dialog);
	mileageSpin->setRange(0, 9999999);
	mileageSpin->setSuffix(tr(" km"));
	mileageSpin->setValue(std::max(0, mileage));

	formLayout->addRow(tr("VIN"), vinEdit);
	formLayout->addRow(tr("Make"), makeEdit);
	formLayout->addRow(tr("Model"), modelEdit);
	formLayout->addRow(tr("Year"), yearSpin);
	formLayout->addRow(tr("Mileage"), mileageSpin);

	rootLayout->addLayout(formLayout);

	auto *dialogErrorLabel = new QLabel(dialog);
	dialogErrorLabel->setStyleSheet("color: red;");
	dialogErrorLabel->setVisible(false);
	rootLayout->addWidget(dialogErrorLabel);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, dialog);
	auto *saveButton = buttons->addButton(tr("Save Changes"), QDialogButtonBox::AcceptRole);
	rootLayout->addWidget(buttons);

	connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
	connect(saveButton, &QPushButton::clicked, this,
			[this, dialog, vehicleId, vinEdit, makeEdit, modelEdit, yearSpin, mileageSpin, dialogErrorLabel, saveButton]() {
				const QString nextVin = vinEdit->text().trimmed().toUpper();
				const QString nextMake = makeEdit->text().trimmed();
				const QString nextModel = modelEdit->text().trimmed();

				if (nextVin.size() != 17)
				{
					dialogErrorLabel->setText(tr("VIN must be exactly 17 characters."));
					dialogErrorLabel->setVisible(true);
					return;
				}
				if (nextMake.isEmpty())
				{
					dialogErrorLabel->setText(tr("Make is required."));
					dialogErrorLabel->setVisible(true);
					return;
				}
				if (nextModel.isEmpty())
				{
					dialogErrorLabel->setText(tr("Model is required."));
					dialogErrorLabel->setVisible(true);
					return;
				}

				dialogErrorLabel->setVisible(false);
				saveButton->setEnabled(false);

				QJsonObject body;
				body["vin"] = nextVin;
				body["make"] = nextMake;
				body["model"] = nextModel;
				body["year"] = yearSpin->value();
				body["mileage"] = mileageSpin->value();
				body["customerId"] = static_cast<qint64>(userId_);

				auto *reply = networkManager_->patch(
					QString("/vehicles/%1").arg(vehicleId),
					QJsonDocument(body).toJson(QJsonDocument::Compact));

				connect(reply, &QNetworkReply::finished, this,
						[this, reply, dialog, dialogErrorLabel, saveButton]() {
							reply->deleteLater();

							const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
							const QByteArray responseBody = reply->readAll();
							if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
							{
								saveButton->setEnabled(true);
								dialogErrorLabel->setText(
									extractErrorMessage(responseBody, tr("Failed to update vehicle.")));
								dialogErrorLabel->setVisible(true);
								return;
							}

							dialog->accept();
							loadPage();
						});
			});

	dialog->open();
}

void MyVehiclesPage::onDeleteVehicleClicked(VehicleId vehicleId)
{
	if (vehicleId <= 0)
		return;

	const auto answer = QMessageBox::question(
		this,
		tr("Delete Vehicle"),
		tr("Are you sure you want to delete this vehicle?"),
		QMessageBox::Yes | QMessageBox::No,
		QMessageBox::No);

	if (answer != QMessageBox::Yes)
		return;

	auto *reply = networkManager_->deleteResource(QString("/vehicles/%1").arg(vehicleId));
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		reply->deleteLater();

		const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray responseBody = reply->readAll();
		if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
		{
			showError(extractErrorMessage(responseBody, tr("Failed to delete vehicle.")));
			return;
		}

		showError(QString());
		loadPage();
	});
}

void MyVehiclesPage::populateTable(const QJsonArray &vehicles)
{
	vehicleTable_->clearContents();
	vehicleTable_->setRowCount(0);
	vehicleTable_->clearSpans();

	if (vehicles.isEmpty())
	{
		vehicleTable_->setRowCount(1);
		auto *emptyItem = new QTableWidgetItem(
			tr("No vehicles saved yet. Use + Add Vehicle to add your first vehicle."));
		emptyItem->setFlags((emptyItem->flags() | Qt::ItemIsEnabled) & ~Qt::ItemIsSelectable);
		emptyItem->setTextAlignment(Qt::AlignCenter);
		vehicleTable_->setItem(0, 0, emptyItem);
		vehicleTable_->setSpan(0, 0, 1, vehicleTable_->columnCount());
		return;
	}

	vehicleTable_->setRowCount(vehicles.size());
	for (int row = 0; row < vehicles.size(); ++row)
	{
		const QJsonObject v = vehicles.at(row).toObject();
		const VehicleId vehicleId = static_cast<VehicleId>(v.value("vehicleId").toVariant().toLongLong());
		const QString vin = v.value("vin").toString();
		const QString make = v.value("make").toString();
		const QString model = v.value("model").toString();
		const int year = v.value("year").toInt();
		const int mileage = v.value("mileage").toInt();

		auto *vinItem = new QTableWidgetItem(vin);
		auto *makeItem = new QTableWidgetItem(make);
		auto *modelItem = new QTableWidgetItem(model);
		auto *yearItem = new QTableWidgetItem(QString::number(year));
		auto *mileageItem = new QTableWidgetItem(
			QString("%1 km").arg(mileage));
		auto *editButton = new QPushButton(tr("Edit"), vehicleTable_);
		auto *deleteButton = new QPushButton(tr("Delete"), vehicleTable_);
		deleteButton->setStyleSheet("color: #b00020;");

		vinItem->setTextAlignment(Qt::AlignCenter);
		makeItem->setTextAlignment(Qt::AlignCenter);
		modelItem->setTextAlignment(Qt::AlignCenter);
		yearItem->setTextAlignment(Qt::AlignCenter);
		mileageItem->setTextAlignment(Qt::AlignCenter);

		vehicleTable_->setItem(row, 0, vinItem);
		vehicleTable_->setItem(row, 1, makeItem);
		vehicleTable_->setItem(row, 2, modelItem);
		vehicleTable_->setItem(row, 3, yearItem);
		vehicleTable_->setItem(row, 4, mileageItem);
		vehicleTable_->setCellWidget(row, 5, editButton);
		vehicleTable_->setCellWidget(row, 6, deleteButton);

		connect(editButton, &QPushButton::clicked, this,
				[this, vehicleId, vin, make, model, year, mileage]() {
					onEditVehicleClicked(vehicleId, vin, make, model, year, mileage);
				});
		connect(deleteButton, &QPushButton::clicked, this,
				[this, vehicleId]() {
					onDeleteVehicleClicked(vehicleId);
				});
	}
}

void MyVehiclesPage::showError(const QString &message)
{
	if (message.isEmpty())
	{
		errorLabel_->clear();
		errorLabel_->setVisible(false);
	}
	else
	{
		errorLabel_->setText(message);
		errorLabel_->setVisible(true);
	}
}

QString MyVehiclesPage::extractErrorMessage(const QByteArray &body, const QString &fallback) const
{
	if (body.isEmpty())
	{
		return fallback;
	}

	const QJsonDocument doc = QJsonDocument::fromJson(body);
	if (doc.isObject())
	{
		const QJsonObject obj = doc.object();
		const QString message = obj.value("error").toString(
			obj.value("message").toString(
				obj.value("detail").toString()));
		if (!message.trimmed().isEmpty())
		{
			return message;
		}
	}

	const QString plain = QString::fromUtf8(body).trimmed();
	if (!plain.isEmpty() && !plain.startsWith('<'))
	{
		return plain;
	}

	return fallback;
}
