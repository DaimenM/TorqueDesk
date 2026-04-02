#include "JobTrackingPage.h"

#include "../api/TorqueNetworkManager.h"
#include "../services/DateTimeUtils.h"
#include "../services/CustomerService.h"

#include <QByteArray>
#include <QColor>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QHash>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QSize>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTextEdit>
#include <QVBoxLayout>

namespace
{
	constexpr int kJobIdRole = Qt::UserRole + 1;
	constexpr int kAppointmentIdRole = Qt::UserRole + 2;
	constexpr int kFormStatusRole = Qt::UserRole + 3;
	constexpr int kFormAppointmentPayloadRole = Qt::UserRole + 4;
}

JobTrackingPage::JobTrackingPage(TorqueNetworkManager *networkManager, CustomerService *customerService, QWidget *parent)
		: QWidget(parent), networkManager_(networkManager), customerService_(customerService)
{
	buildUi();

	if (customerService_)
	{
		connect(customerService_, &CustomerService::appointmentStatusUpdated, this,
						[this](const QString &nextStatus)
						{
							const bool fromForms = pendingStatusFromForms_;
							const AppointmentId sourceAppointmentId = pendingStatusAppointmentId_;
							const QString targetStatus = pendingStatusTarget_;

							acceptRescheduleButton_->setEnabled(true);
							declineRescheduleButton_->setEnabled(true);
							rescheduleButton_->setEnabled(true);
							formsList_->setEnabled(true);

							pendingStatusFromForms_ = false;
							pendingStatusAppointmentId_ = -1;
							pendingStatusTarget_.clear();

							if (fromForms)
							{
								showStatus(nextStatus == QStringLiteral("SCHEDULED")
															 ? tr("Reschedule accepted.")
															 : (nextStatus == QStringLiteral("RESCHEDULE_PROPOSED")
																			? tr("New time proposed to mechanic.")
																			: tr("Appointment declined.")));

								loadSymptomForms();
								loadJobs();

								if (targetStatus == QStringLiteral("SCHEDULED") && sourceAppointmentId > 0)
								{
									tryOpenAcceptedAppointmentDetail(sourceAppointmentId);
								}
								return;
							}

							detailErrorLabel_->setVisible(false);
							detailStatusLabel_->setText(
									nextStatus == QStringLiteral("SCHEDULED")
											? tr("Reschedule accepted.")
											: (nextStatus == QStringLiteral("RESCHEDULE_PROPOSED")
														 ? tr("New time proposed to mechanic.")
														 : tr("Appointment declined.")));
							detailStatusLabel_->setVisible(true);

							loadJobDetail(currentJobId_, currentAppointmentId_);
							loadJobs();
						});

		connect(customerService_, &CustomerService::appointmentStatusUpdateFailed, this,
						[this](const QString &message)
						{
							const bool fromForms = pendingStatusFromForms_;
							pendingStatusFromForms_ = false;
							pendingStatusAppointmentId_ = -1;
							pendingStatusTarget_.clear();

							acceptRescheduleButton_->setEnabled(true);
							declineRescheduleButton_->setEnabled(true);
							rescheduleButton_->setEnabled(true);
							formsList_->setEnabled(true);

							if (fromForms)
							{
								showError(message);
								return;
							}

							detailErrorLabel_->setText(message);
							detailErrorLabel_->setVisible(true);
						});
	}
}

JobTrackingPage::~JobTrackingPage() = default;

void JobTrackingPage::setUserId(UserId userId)
{
	userId_ = userId;
}

void JobTrackingPage::loadPage()
{
	errorLabel_->clear();
	errorLabel_->setVisible(false);
	stack_->setCurrentIndex(0);

	loadJobs();
	loadSymptomForms();
}

void JobTrackingPage::buildUi()
{
	auto *root = new QVBoxLayout(this);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(0);

	stack_ = new QStackedWidget(this);
	stack_->addWidget(buildTabsView());
	stack_->addWidget(buildDetailView());
	root->addWidget(stack_);
}

QWidget *JobTrackingPage::buildTabsView()
{
	auto *page = new QWidget(this);
	auto *layout = new QVBoxLayout(page);
	layout->setContentsMargins(40, 24, 40, 24);
	layout->setSpacing(12);

	auto *titleRow = new QHBoxLayout();
	auto *backButton = new QPushButton(tr("Back"), page);
	auto *title = new QLabel(tr("View Jobs"), page);
	QFont titleFont = title->font();
	titleFont.setPointSize(titleFont.pointSize() + 6);
	titleFont.setBold(true);
	title->setFont(titleFont);

	titleRow->addWidget(backButton);
	titleRow->addStretch();
	titleRow->addWidget(title);
	titleRow->addStretch();
	layout->addLayout(titleRow);

	errorLabel_ = new QLabel(page);
	errorLabel_->setStyleSheet("color: red;");
	errorLabel_->setVisible(false);
	layout->addWidget(errorLabel_);

	statusLabel_ = new QLabel(page);
	statusLabel_->setStyleSheet("color: #1b5e20;");
	statusLabel_->setVisible(false);
	layout->addWidget(statusLabel_);

	auto *tabs = new QTabWidget(page);

	auto *jobsTab = new QWidget(tabs);
	auto *jobsLayout = new QVBoxLayout(jobsTab);
	jobsLayout->setContentsMargins(8, 8, 8, 8);
	jobsLayout->setSpacing(10);

	jobsEmptyLabel_ = new QLabel(tr("No active jobs."), jobsTab);
	jobsEmptyLabel_->setAlignment(Qt::AlignCenter);
	jobsEmptyLabel_->setStyleSheet("color: grey;");
	jobsEmptyLabel_->setVisible(false);
	jobsLayout->addWidget(jobsEmptyLabel_);

	jobsList_ = new QListWidget(jobsTab);
	jobsList_->setAlternatingRowColors(true);
	jobsLayout->addWidget(jobsList_, 1);

	auto *formsTab = new QWidget(tabs);
	auto *formsLayout = new QVBoxLayout(formsTab);
	formsLayout->setContentsMargins(8, 8, 8, 8);
	formsLayout->setSpacing(10);

	formsEmptyLabel_ = new QLabel(tr("No symptom forms."), formsTab);
	formsEmptyLabel_->setAlignment(Qt::AlignCenter);
	formsEmptyLabel_->setStyleSheet("color: grey;");
	formsEmptyLabel_->setVisible(false);
	formsLayout->addWidget(formsEmptyLabel_);

	formsList_ = new QListWidget(formsTab);
	formsList_->setAlternatingRowColors(true);
	formsLayout->addWidget(formsList_, 1);

	tabs->addTab(jobsTab, tr("Active Jobs"));
	tabs->addTab(formsTab, tr("Symptom Forms"));
	layout->addWidget(tabs, 1);

	connect(backButton, &QPushButton::clicked, this, &JobTrackingPage::backRequested);
	connect(jobsList_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item)
					{
		if (!item)
			return;

		const JobId jobId = static_cast<JobId>(item->data(kJobIdRole).toLongLong());
		const AppointmentId appointmentId = static_cast<AppointmentId>(item->data(kAppointmentIdRole).toLongLong());
		if (jobId <= 0 || appointmentId <= 0)
			return;

		loadJobDetail(jobId, appointmentId);
		stack_->setCurrentIndex(1); });
	connect(formsList_, &QListWidget::itemClicked, this, &JobTrackingPage::handleFormItemClicked);

	return page;
}

QWidget *JobTrackingPage::buildDetailView()
{
	auto *page = new QWidget(this);
	auto *layout = new QVBoxLayout(page);
	layout->setContentsMargins(40, 24, 40, 24);
	layout->setSpacing(12);

	auto *backButton = new QPushButton(tr("Back to jobs"), page);
	backButton->setMaximumWidth(130);
	layout->addWidget(backButton, 0, Qt::AlignLeft);

	detailErrorLabel_ = new QLabel(page);
	detailErrorLabel_->setStyleSheet("color: red;");
	detailErrorLabel_->setVisible(false);
	layout->addWidget(detailErrorLabel_);

	detailStatusLabel_ = new QLabel(page);
	detailStatusLabel_->setStyleSheet("color: green;");
	detailStatusLabel_->setVisible(false);
	layout->addWidget(detailStatusLabel_);

	auto *trackerTitle = new QLabel(tr("Progress"), page);
	QFont sectionFont = trackerTitle->font();
	sectionFont.setBold(true);
	trackerTitle->setFont(sectionFont);
	layout->addWidget(trackerTitle);
	layout->addWidget(buildProgressTracker());

	auto *infoTitle = new QLabel(tr("Details"), page);
	infoTitle->setFont(sectionFont);
	layout->addWidget(infoTitle);

	auto *infoForm = new QFormLayout();
	vehicleValueLabel_ = new QLabel(tr("-"), page);
	mechanicValueLabel_ = new QLabel(tr("-"), page);
	scheduledValueLabel_ = new QLabel(tr("-"), page);
	startedValueLabel_ = new QLabel(tr("-"), page);
	progressValueLabel_ = new QLabel(tr("-"), page);
	infoForm->addRow(tr("Vehicle"), vehicleValueLabel_);
	infoForm->addRow(tr("Mechanic"), mechanicValueLabel_);
	infoForm->addRow(tr("Scheduled"), scheduledValueLabel_);
	infoForm->addRow(tr("Work order opened"), startedValueLabel_);
	infoForm->addRow(tr("Progress"), progressValueLabel_);
	layout->addLayout(infoForm);

	rescheduleSection_ = new QWidget(page);
	auto *rescheduleLayout = new QVBoxLayout(rescheduleSection_);
	rescheduleLayout->setContentsMargins(0, 0, 0, 0);
	rescheduleLayout->setSpacing(8);

	auto *rescheduleTitle = new QLabel(tr("Reschedule Proposal"), rescheduleSection_);
	rescheduleTitle->setFont(sectionFont);
	rescheduleLayout->addWidget(rescheduleTitle);

	rescheduleTimeLabel_ = new QLabel(rescheduleSection_);
	rescheduleLayout->addWidget(rescheduleTimeLabel_);

	rescheduleNoteLabel_ = new QLabel(rescheduleSection_);
	rescheduleNoteLabel_->setWordWrap(true);
	rescheduleLayout->addWidget(rescheduleNoteLabel_);

	auto *actionsRow = new QHBoxLayout();
	acceptRescheduleButton_ = new QPushButton(tr("Accept"), rescheduleSection_);
	declineRescheduleButton_ = new QPushButton(tr("Decline"), rescheduleSection_);
	rescheduleButton_ = new QPushButton(tr("Reschedule"), rescheduleSection_);
	actionsRow->addWidget(acceptRescheduleButton_);
	actionsRow->addWidget(declineRescheduleButton_);
	actionsRow->addWidget(rescheduleButton_);
	actionsRow->addStretch();
	rescheduleLayout->addLayout(actionsRow);

	layout->addWidget(rescheduleSection_);
	setRescheduleSectionVisible(false);

	auto *costTitle = new QLabel(tr("Cost Breakdown"), page);
	costTitle->setFont(sectionFont);
	layout->addWidget(costTitle);

	labourItemsList_ = new QListWidget(page);
	labourItemsList_->setAlternatingRowColors(true);
	labourItemsList_->setFixedHeight(120);
	layout->addWidget(labourItemsList_);

	costTotalLabel_ = new QLabel(tr("Total: $0.00 (0.0 hours)"), page);
	layout->addWidget(costTotalLabel_);

	auto *activityTitle = new QLabel(tr("Activity log"), page);
	activityTitle->setFont(sectionFont);
	layout->addWidget(activityTitle);

	activityLogList_ = new QListWidget(page);
	activityLogList_->setAlternatingRowColors(true);
	layout->addWidget(activityLogList_, 1);

	auto *reviewTitle = new QLabel(tr("Rate This Job"), page);
	reviewTitle->setFont(sectionFont);
	layout->addWidget(reviewTitle);

	reviewSection_ = new QWidget(page);
	auto *reviewLayout = new QVBoxLayout(reviewSection_);
	reviewLayout->setContentsMargins(0, 0, 0, 0);
	reviewLayout->setSpacing(8);

	reviewMessageLabel_ = new QLabel(tr("Rate this completed job from 1 to 5 stars."), reviewSection_);
	reviewMessageLabel_->setWordWrap(true);
	reviewLayout->addWidget(reviewMessageLabel_);

	auto *starsRow = new QHBoxLayout();
	starsRow->setContentsMargins(0, 0, 0, 0);
	starsRow->setSpacing(4);
	for (int i = 0; i < 5; ++i)
	{
		auto *starButton = new QPushButton(QStringLiteral("☆"), reviewSection_);
		starButton->setFixedSize(28, 28);
		starButton->setFlat(true);
		starButton->setToolTip(tr("Set rating to %1").arg(i + 1));
		reviewStarButtons_.push_back(starButton);
		starsRow->addWidget(starButton);

		connect(starButton, &QPushButton::clicked, this, [this, i]()
						{
			setSelectedReviewRating(static_cast<double>(i + 1)); });
	}
	starsRow->addStretch();
	reviewLayout->addLayout(starsRow);

	reviewValueLabel_ = new QLabel(reviewSection_);
	reviewLayout->addWidget(reviewValueLabel_);

	submitReviewButton_ = new QPushButton(tr("Submit Rating"), reviewSection_);
	reviewLayout->addWidget(submitReviewButton_, 0, Qt::AlignLeft);

	connect(submitReviewButton_, &QPushButton::clicked, this, &JobTrackingPage::submitReview);
	layout->addWidget(reviewSection_);

	setSelectedReviewRating(5.0);
	reviewSection_->setVisible(false);

	connect(backButton, &QPushButton::clicked, this, [this]()
					{
		stack_->setCurrentIndex(0);
		loadJobs(); });
	connect(acceptRescheduleButton_, &QPushButton::clicked, this, [this]()
					{ submitAppointmentStatus(QStringLiteral("SCHEDULED")); });
	connect(declineRescheduleButton_, &QPushButton::clicked, this, [this]()
					{ submitAppointmentStatus(QStringLiteral("CANCELLED")); });
	connect(rescheduleButton_, &QPushButton::clicked, this, [this]()
					{ submitRescheduleProposal(currentAppointment_, false, currentAppointmentId_); });

	return page;
}

QWidget *JobTrackingPage::buildProgressTracker()
{
	auto *widget = new QWidget(this);
	auto *root = new QVBoxLayout(widget);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(4);

	auto *circleRow = new QHBoxLayout();
	circleRow->setContentsMargins(0, 0, 0, 0);
	circleRow->setSpacing(8);

	auto *labelRow = new QHBoxLayout();
	labelRow->setContentsMargins(0, 0, 0, 0);
	labelRow->setSpacing(8);

	const QStringList labels{
			tr("Drop-off"), tr("Diagnostics"), tr("Parts"), tr("Repair"), tr("QA"), tr("Done")};

	stageCircles_.clear();
	stageLines_.clear();

	for (int i = 0; i < labels.size(); ++i)
	{
		auto *circle = new QLabel(widget);
		circle->setFixedSize(32, 32);
		circle->setAlignment(Qt::AlignCenter);
		stageCircles_.push_back(circle);
		circleRow->addWidget(circle);

		auto *label = new QLabel(labels[i], widget);
		label->setAlignment(Qt::AlignCenter);
		label->setMinimumWidth(96);
		label->setStyleSheet("color: #666;");
		labelRow->addWidget(label);

		if (i < labels.size() - 1)
		{
			auto *line = new QFrame(widget);
			line->setFixedHeight(3);
			line->setMinimumWidth(28);
			line->setFrameShape(QFrame::NoFrame);
			stageLines_.push_back(line);
			circleRow->addWidget(line, 1);

			auto *spacer = new QWidget(widget);
			spacer->setMinimumWidth(28);
			labelRow->addWidget(spacer, 1);
		}
	}

	root->addLayout(circleRow);
	root->addLayout(labelRow);

	updateProgressTracker(0);
	return widget;
}

void JobTrackingPage::loadJobs()
{
	jobsList_->clear();
	jobsEmptyLabel_->setVisible(false);

	if (userId_ <= 0)
	{
		showError(tr("Unable to load jobs. Please log in again."));
		jobsEmptyLabel_->setVisible(true);
		return;
	}

	auto *reply = networkManager_->get(QString("/users/%1/jobs").arg(userId_));
	connect(reply, &QNetworkReply::finished, this, [this, reply]()
					{
		reply->deleteLater();

		const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray body = reply->readAll();
		if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
		{
			showError(extractErrorMessage(body, tr("Failed to load jobs.")));
			jobsEmptyLabel_->setVisible(true);
			return;
		}

		const QJsonDocument doc = QJsonDocument::fromJson(body);
		if (!doc.isArray())
		{
			showError(tr("Failed to load jobs."));
			jobsEmptyLabel_->setVisible(true);
			return;
		}

		populateJobsList(doc.array()); });
}

void JobTrackingPage::loadSymptomForms()
{
	formsList_->clear();
	formsEmptyLabel_->setVisible(false);

	if (userId_ <= 0)
	{
		showError(tr("Unable to load symptom forms. Please log in again."));
		formsEmptyLabel_->setVisible(true);
		return;
	}

	auto *remaining = new int(2);
	auto *forms = new QJsonArray();
	auto *appointments = new QJsonArray();

	auto finalize = [this, remaining, forms, appointments]()
	{
		if (*remaining > 0)
			return;

		populateFormsList(*forms, *appointments);
		delete forms;
		delete appointments;
		delete remaining;
	};

	auto *symptomsReply = networkManager_->get(QString("/users/%1/symptoms").arg(userId_));
	connect(symptomsReply, &QNetworkReply::finished, this, [this, symptomsReply, remaining, forms, finalize]()
					{
		symptomsReply->deleteLater();

		const int status = symptomsReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray body = symptomsReply->readAll();
		if (symptomsReply->error() == QNetworkReply::NoError && (status < 400 || status == 0))
		{
			const QJsonDocument doc = QJsonDocument::fromJson(body);
			if (doc.isArray())
			{
				*forms = doc.array();
			}
		}
		else
		{
			showError(extractErrorMessage(body, tr("Failed to load symptom forms.")));
		}

		--(*remaining);
		finalize(); });

	auto *appointmentsReply = networkManager_->get(QString("/users/%1/appointments").arg(userId_));
	connect(appointmentsReply, &QNetworkReply::finished, this, [this, appointmentsReply, remaining, appointments, finalize]()
					{
		appointmentsReply->deleteLater();

		const int status = appointmentsReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray body = appointmentsReply->readAll();
		if (appointmentsReply->error() == QNetworkReply::NoError && (status < 400 || status == 0))
		{
			const QJsonDocument doc = QJsonDocument::fromJson(body);
			if (doc.isArray())
			{
				*appointments = doc.array();
			}
		}
		else
		{
			showError(extractErrorMessage(body, tr("Failed to load appointments.")));
		}

		--(*remaining);
		finalize(); });
}

void JobTrackingPage::populateJobsList(const QJsonArray &jobs)
{
	jobsList_->clear();

	QJsonArray activeJobs;
	QJsonArray completedJobs;

	for (const QJsonValue &value : jobs)
	{
		const QJsonObject job = value.toObject();
		const QString stage = job.value("currentStage").toString().trimmed().toUpper();
		if (stage == QStringLiteral("DONE"))
		{
			completedJobs.push_back(job);
		}
		else
		{
			activeJobs.push_back(job);
		}
	}

	auto addJobItem = [this](const QJsonObject &job, bool muted)
	{
		const JobId jobId = static_cast<JobId>(job.value("jobId").toVariant().toLongLong());
		const AppointmentId appointmentId = static_cast<AppointmentId>(job.value("appointmentId").toVariant().toLongLong());
		const QString vehicle = job.value("vehicleDescription").toString(tr("Unknown vehicle"));
		const QString stageText = stageToDisplay(job.value("currentStage").toString());
		const int percent = job.value("percentComplete").toInt();

		auto *item = new QListWidgetItem(
				QString("%1 | Stage: %2 | %3%").arg(vehicle, stageText).arg(percent),
				jobsList_);
		item->setData(kJobIdRole, static_cast<qint64>(jobId));
		item->setData(kAppointmentIdRole, static_cast<qint64>(appointmentId));
		item->setSizeHint(QSize(0, 42));

		if (muted)
		{
			item->setForeground(QColor("#7a7a7a"));
		}
	};

	for (const QJsonValue &value : activeJobs)
	{
		addJobItem(value.toObject(), false);
	}

	if (!completedJobs.isEmpty())
	{
		auto *header = new QListWidgetItem(tr("Completed"), jobsList_);
		QFont headerFont = header->font();
		headerFont.setBold(true);
		header->setFont(headerFont);
		header->setFlags(Qt::NoItemFlags);
		header->setForeground(QColor("#666666"));

		for (const QJsonValue &value : completedJobs)
		{
			addJobItem(value.toObject(), true);
		}
	}

	jobsEmptyLabel_->setVisible(jobsList_->count() == 0);
}

void JobTrackingPage::populateFormsList(const QJsonArray &forms, const QJsonArray &appointments)
{
	formsList_->clear();
	if (statusLabel_)
	{
		statusLabel_->setVisible(false);
	}

	QHash<qint64, QJsonObject> appointmentByFormId;
	auto priorityForStatus = [](const QString &status)
	{
		const QString normalized = status.trimmed().toUpper();
		if (normalized == QStringLiteral("RESCHEDULE_PROPOSED"))
			return 3;
		if (normalized == QStringLiteral("REQUESTED") || normalized == QStringLiteral("SCHEDULED"))
			return 2;
		if (normalized == QStringLiteral("IN_PROGRESS") || normalized == QStringLiteral("COMPLETED"))
			return 1;
		return 0;
	};

	for (const QJsonValue &value : appointments)
	{
		const QJsonObject appointment = value.toObject();
		const qint64 formId = appointment.value("formId").toVariant().toLongLong();
		if (formId <= 0)
			continue;

		if (!appointmentByFormId.contains(formId))
		{
			appointmentByFormId.insert(formId, appointment);
			continue;
		}

		const QJsonObject existing = appointmentByFormId.value(formId);
		const int candidatePriority = priorityForStatus(appointment.value("status").toString());
		const int existingPriority = priorityForStatus(existing.value("status").toString());
		if (candidatePriority > existingPriority)
		{
			appointmentByFormId.insert(formId, appointment);
		}
	}

	for (const QJsonValue &value : forms)
	{
		const QJsonObject form = value.toObject();
		const qint64 formId = form.value("formId").toVariant().toLongLong();
		QString description = form.value("description").toString().simplified();
		if (description.length() > 72)
		{
			description = description.left(69) + "...";
		}

		const int severity = form.value("severity").toInt();
		const QJsonObject appointment = appointmentByFormId.value(formId);
		const QString status = appointment.value("status").toString(QStringLiteral("UNSCHEDULED"));
		const QString normalizedStatus = status.trimmed().toUpper();

		auto *item = new QListWidgetItem(
				QString("[%1] | Severity: %2 | Status: %3").arg(description).arg(severity).arg(status),
				formsList_);

		if (!appointment.isEmpty())
		{
			const AppointmentId appointmentId = static_cast<AppointmentId>(appointment.value("appointmentId").toVariant().toLongLong());
			item->setData(kAppointmentIdRole, static_cast<qint64>(appointmentId));
			item->setData(kFormStatusRole, normalizedStatus);
			item->setData(kFormAppointmentPayloadRole,
										QString::fromUtf8(QJsonDocument(appointment).toJson(QJsonDocument::Compact)));
		}

		if (normalizedStatus == QStringLiteral("RESCHEDULE_PROPOSED"))
		{
			item->setText(item->text() + tr(" | Action required"));
			item->setForeground(QColor("#0d47a1"));
			item->setBackground(QColor("#e3f2fd"));
			item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
		}
		else
		{
			item->setFlags(Qt::ItemIsEnabled);
		}

		item->setSizeHint(QSize(0, 42));
	}

	formsEmptyLabel_->setVisible(formsList_->count() == 0);
}

void JobTrackingPage::loadJobDetail(JobId jobId, AppointmentId appointmentId)
{
	currentJobId_ = jobId;
	currentAppointmentId_ = appointmentId;
	currentJob_ = QJsonObject();
	currentAppointment_ = QJsonObject();
	pendingDetailReplies_ = 2;

	detailErrorLabel_->setVisible(false);
	detailStatusLabel_->setVisible(false);
	vehicleValueLabel_->setText(tr("Loading..."));
	mechanicValueLabel_->setText(tr("Loading..."));
	scheduledValueLabel_->setText(tr("Loading..."));
	startedValueLabel_->setText(tr("Loading..."));
	progressValueLabel_->setText(tr("Loading..."));
	activityLogList_->clear();
	setRescheduleSectionVisible(false);
	updateProgressTracker(0);

	if (currentJobId_ <= 0 || currentAppointmentId_ <= 0)
	{
		detailErrorLabel_->setText(tr("Invalid job details."));
		detailErrorLabel_->setVisible(true);
		pendingDetailReplies_ = 0;
		return;
	}

	auto *jobReply = networkManager_->get(QString("/jobs/%1").arg(currentJobId_));
	connect(jobReply, &QNetworkReply::finished, this, [this, jobReply]()
					{
		jobReply->deleteLater();

		const int status = jobReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray body = jobReply->readAll();
		if (jobReply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
		{
			detailErrorLabel_->setText(extractErrorMessage(body, tr("Failed to load job details.")));
			detailErrorLabel_->setVisible(true);
		}
		else
		{
			const QJsonDocument doc = QJsonDocument::fromJson(body);
			if (doc.isObject())
			{
				currentJob_ = doc.object();
			}
		}

		--pendingDetailReplies_;
		if (pendingDetailReplies_ == 0)
		{
			renderJobDetail();
		} });

	auto *appointmentReply = networkManager_->get(QString("/appointments/%1").arg(currentAppointmentId_));
	connect(appointmentReply, &QNetworkReply::finished, this, [this, appointmentReply]()
					{
		appointmentReply->deleteLater();

		const int status = appointmentReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray body = appointmentReply->readAll();
		if (appointmentReply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
		{
			detailErrorLabel_->setText(extractErrorMessage(body, tr("Failed to load appointment details.")));
			detailErrorLabel_->setVisible(true);
		}
		else
		{
			const QJsonDocument doc = QJsonDocument::fromJson(body);
			if (doc.isObject())
			{
				currentAppointment_ = doc.object();
			}
		}

		--pendingDetailReplies_;
		if (pendingDetailReplies_ == 0)
		{
			renderJobDetail();
		} });
}

void JobTrackingPage::renderJobDetail()
{
	if (currentJob_.isEmpty() && currentAppointment_.isEmpty())
	{
		return;
	}

	const QString vehicle = currentJob_.value("vehicleDescription").toString(currentAppointment_.value("vehicleDescription").toString(tr("N/A")));
	const QString mechanic = currentAppointment_.value("mechanicName").toString(tr("N/A"));
	const QString scheduled = DateTimeUtils::formatIsoDateTime(currentAppointment_.value("scheduledAt").toString(), tr("N/A"));
	const QString started = DateTimeUtils::formatIsoDateTime(currentJob_.value("startedAt").toString(), tr("N/A"));
	const int progress = currentJob_.value("percentComplete").toInt();
	const QString stage = currentJob_.value("currentStage").toString(QStringLiteral("RECEIVED"));

	vehicleValueLabel_->setText(vehicle);
	mechanicValueLabel_->setText(mechanic);
	scheduledValueLabel_->setText(scheduled);
	startedValueLabel_->setText(started);
	progressValueLabel_->setText(QString("%1%").arg(progress));
	updateProgressTracker(stageToIndex(stage));

	// Populate cost breakdown
	labourItemsList_->clear();
	const QJsonArray labourItems = currentJob_.value("labourItems").toArray();
	for (const QJsonValue &val : labourItems)
	{
		const QJsonObject item = val.toObject();
		labourItemsList_->addItem(
				QString("%1 - %2h @ $%3/h = $%4")
						.arg(item["description"].toString())
						.arg(item["hours"].toDouble(), 0, 'f', 1)
						.arg(item["ratePerHour"].toDouble(), 0, 'f', 2)
						.arg(item["subtotal"].toDouble(), 0, 'f', 2));
	}
	const double totalCost = currentJob_.value("totalLabourCost").toDouble();
	const double totalHours = currentJob_.value("totalHours").toDouble();
	costTotalLabel_->setText(
			QString("Total: $%1 (%2 hours)")
					.arg(totalCost, 0, 'f', 2)
					.arg(totalHours, 0, 'f', 1));

	activityLogList_->clear();
	const QJsonArray notes = currentJob_.value("notes").toArray();
	for (const QJsonValue &value : notes)
	{
		const QJsonObject note = value.toObject();
		const QString createdAtDisplay = DateTimeUtils::formatIsoDateTime(note.value("createdAt").toString(), tr("N/A"));
		activityLogList_->addItem(
				QString("[%1] %2: %3")
						.arg(createdAtDisplay)
						.arg(note.value("type").toString())
						.arg(note.value("text").toString()));
	}
	if (activityLogList_->count() == 0)
	{
		activityLogList_->addItem(tr("No activity yet."));
	}

	const QString appointmentStatus = currentAppointment_.value("status").toString().trimmed().toUpper();
	if (appointmentStatus == QStringLiteral("RESCHEDULE_PROPOSED"))
	{
		const QString proposedDisplay = DateTimeUtils::formatIsoDateTime(currentAppointment_.value("scheduledAt").toString(), tr("N/A"));
		rescheduleTimeLabel_->setText(
				tr("Proposed time: %1").arg(proposedDisplay));
		rescheduleNoteLabel_->setText(tr("See Messages for mechanic note."));
		rescheduleButton_->setVisible(true);
		setRescheduleSectionVisible(true);
	}
	else
	{
		rescheduleButton_->setVisible(false);
		setRescheduleSectionVisible(false);
	}

	refreshReviewSection();
}

void JobTrackingPage::refreshReviewSection()
{
	if (!reviewSection_)
		return;

	const QString stage = currentJob_.value("currentStage").toString().trimmed().toUpper();
	const bool isDone = (stage == QStringLiteral("DONE"));
	reviewSection_->setVisible(isDone);
	if (!isDone)
		return;

	if (userId_ <= 0 || currentJobId_ <= 0)
	{
		setReviewControlsEnabled(false);
		setReviewMessage(tr("Unable to load rating controls."), true);
		return;
	}

	setReviewControlsEnabled(false);
	reviewRequestInFlight_ = true;
	setReviewMessage(tr("Checking if this job is already rated..."));

	const JobId requestedJobId = currentJobId_;
	auto *reply = networkManager_->get(QString("/users/%1/reviews").arg(userId_));
	connect(reply, &QNetworkReply::finished, this, [this, reply, requestedJobId]()
					{
		reply->deleteLater();
		reviewRequestInFlight_ = false;

		if (requestedJobId != currentJobId_)
			return;

		const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray body = reply->readAll();
		if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
		{
			setReviewControlsEnabled(true);
			setReviewMessage(extractErrorMessage(body, tr("Could not load reviews.")), true);
			return;
		}

		const QJsonDocument doc = QJsonDocument::fromJson(body);
		if (!doc.isArray())
		{
			setReviewControlsEnabled(true);
			setReviewMessage(tr("Could not load reviews."), true);
			return;
		}

		double existingRating = -1.0;
		for (const QJsonValue &value : doc.array())
		{
			const QJsonObject review = value.toObject();
			const JobId reviewJobId = static_cast<JobId>(review.value("jobId").toVariant().toLongLong());
			if (reviewJobId == currentJobId_)
			{
				existingRating = review.value("rating").toDouble(-1.0);
				break;
			}
		}

		if (existingRating > 0.0)
		{
			setSelectedReviewRating(existingRating);
			setReviewControlsEnabled(false);
			submitReviewButton_->setVisible(false);
			reviewValueLabel_->setText(tr("Submitted: %1 / 5").arg(existingRating, 0, 'f', 1));
			setReviewMessage(tr("You already submitted a rating for this job."));
			return;
		}

		submitReviewButton_->setVisible(true);
		setReviewControlsEnabled(true);
		reviewValueLabel_->setText(tr("Selected: %1 / 5").arg(selectedReviewRating_, 0, 'f', 1));
		setReviewMessage(tr("Click stars to select a rating, then submit.")); });
}

void JobTrackingPage::setSelectedReviewRating(double rating)
{
	if (rating < 1.0)
		rating = 1.0;
	if (rating > 5.0)
		rating = 5.0;

	selectedReviewRating_ = rating;
	for (int i = 0; i < reviewStarButtons_.size(); ++i)
	{
		const double threshold = static_cast<double>(i + 1);
		reviewStarButtons_[i]->setText(selectedReviewRating_ >= threshold ? QStringLiteral("★") : QStringLiteral("☆"));
	}

	if (reviewValueLabel_)
	{
		reviewValueLabel_->setText(tr("Selected: %1 / 5").arg(selectedReviewRating_, 0, 'f', 1));
	}
}

void JobTrackingPage::setReviewControlsEnabled(bool enabled)
{
	for (auto *button : reviewStarButtons_)
	{
		button->setEnabled(enabled);
	}
	if (submitReviewButton_)
	{
		submitReviewButton_->setEnabled(enabled);
	}
}

void JobTrackingPage::setReviewMessage(const QString &message, bool isError)
{
	if (!reviewMessageLabel_)
		return;

	reviewMessageLabel_->setText(message);
	reviewMessageLabel_->setStyleSheet(isError ? QStringLiteral("color: #b71c1c;") : QString());
}

void JobTrackingPage::submitReview()
{
	if (reviewRequestInFlight_)
		return;
	if (userId_ <= 0 || currentJobId_ <= 0)
	{
		setReviewMessage(tr("Unable to submit rating."), true);
		return;
	}

	QJsonObject payload;
	payload["jobId"] = static_cast<qint64>(currentJobId_);
	payload["rating"] = selectedReviewRating_;

	reviewRequestInFlight_ = true;
	setReviewControlsEnabled(false);
	setReviewMessage(tr("Submitting rating..."));

	const JobId requestedJobId = currentJobId_;
	auto *reply = networkManager_->post(
				"/reviews",
				QJsonDocument(payload).toJson(QJsonDocument::Compact));

	connect(reply, &QNetworkReply::finished, this, [this, reply, requestedJobId]()
					{
		reply->deleteLater();
		reviewRequestInFlight_ = false;

		if (requestedJobId != currentJobId_)
			return;

		const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray body = reply->readAll();
		if (reply->error() != QNetworkReply::NoError || (status >= 400 && status != 0))
		{
			setReviewControlsEnabled(true);
			setReviewMessage(extractErrorMessage(body, tr("Failed to submit rating.")), true);
			return;
		}

		detailErrorLabel_->setVisible(false);
		detailStatusLabel_->setText(tr("Rating submitted."));
		detailStatusLabel_->setVisible(true);
		refreshReviewSection();
		loadJobs(); });
}

void JobTrackingPage::updateProgressTracker(int currentStageInt)
{
	if (currentStageInt < 0)
		currentStageInt = 0;
	if (currentStageInt >= stageCircles_.size())
		currentStageInt = stageCircles_.size() - 1;

	for (int i = 0; i < stageCircles_.size(); ++i)
	{
		QLabel *circle = stageCircles_[i];

		QString bg;
		QString fg;
		QString marker;
		if (i < currentStageInt)
		{
			bg = QStringLiteral("#2e7d32");
			fg = QStringLiteral("white");
			marker = QStringLiteral("v");
		}
		else if (i == currentStageInt)
		{
			bg = QStringLiteral("#1e88e5");
			fg = QStringLiteral("white");
			marker = QStringLiteral("o");
		}
		else
		{
			bg = QStringLiteral("#d0d0d0");
			fg = QStringLiteral("#666666");
			marker.clear();
		}

		circle->setText(marker);
		circle->setStyleSheet(
				QString("background:%1; color:%2; border:1px solid #8a8a8a; border-radius:16px; font-weight:700;")
						.arg(bg, fg));
	}

	for (int i = 0; i < stageLines_.size(); ++i)
	{
		const bool done = (i < currentStageInt);
		stageLines_[i]->setStyleSheet(QString("background:%1;").arg(done ? "#2e7d32" : "#c7c7c7"));
	}
}

int JobTrackingPage::stageToIndex(const QString &stage) const
{
	const QString normalized = stage.trimmed().toUpper();
	if (normalized == QStringLiteral("RECEIVED"))
		return 0;
	if (normalized == QStringLiteral("DIAGNOSTICS"))
		return 1;
	if (normalized == QStringLiteral("PARTS"))
		return 2;
	if (normalized == QStringLiteral("REPAIR"))
		return 3;
	if (normalized == QStringLiteral("QA"))
		return 4;
	if (normalized == QStringLiteral("DONE"))
		return 5;
	return 0;
}

QString JobTrackingPage::stageToDisplay(const QString &stage) const
{
	const QString normalized = stage.trimmed().toUpper();
	if (normalized == QStringLiteral("RECEIVED"))
		return tr("Drop-off");
	if (normalized == QStringLiteral("DIAGNOSTICS"))
		return tr("Diagnostics");
	if (normalized == QStringLiteral("PARTS"))
		return tr("Parts");
	if (normalized == QStringLiteral("REPAIR"))
		return tr("Repair");
	if (normalized == QStringLiteral("QA"))
		return tr("QA");
	if (normalized == QStringLiteral("DONE"))
		return tr("Done");
	return stage;
}

void JobTrackingPage::setRescheduleSectionVisible(bool visible)
{
	rescheduleSection_->setVisible(visible);
}

void JobTrackingPage::submitAppointmentStatus(const QString &nextStatus)
{
	if (currentAppointmentId_ <= 0 || currentAppointment_.isEmpty())
	{
		detailErrorLabel_->setText(tr("Unable to update appointment status."));
		detailErrorLabel_->setVisible(true);
		return;
	}
	submitAppointmentStatusPayload(currentAppointment_, nextStatus, false, currentAppointmentId_);
}

void JobTrackingPage::submitAppointmentStatusPayload(const QJsonObject &appointment,
																										 const QString &nextStatus,
																										 bool fromForms,
																										 AppointmentId sourceAppointmentId)
{
	if (appointment.isEmpty())
	{
		if (fromForms)
		{
			showError(tr("Unable to update appointment status."));
		}
		else
		{
			detailErrorLabel_->setText(tr("Unable to update appointment status."));
			detailErrorLabel_->setVisible(true);
		}
		return;
	}

	pendingStatusFromForms_ = fromForms;
	pendingStatusAppointmentId_ = sourceAppointmentId;
	pendingStatusTarget_ = nextStatus;

	if (fromForms)
	{
		formsList_->setEnabled(false);
	}
	else
	{
		acceptRescheduleButton_->setEnabled(false);
		declineRescheduleButton_->setEnabled(false);
		rescheduleButton_->setEnabled(false);
	}

	if (!customerService_)
	{
		pendingStatusFromForms_ = false;
		pendingStatusAppointmentId_ = -1;
		pendingStatusTarget_.clear();

		formsList_->setEnabled(true);
		acceptRescheduleButton_->setEnabled(true);
		declineRescheduleButton_->setEnabled(true);
		rescheduleButton_->setEnabled(true);

		if (fromForms)
		{
			showError(tr("Unable to update appointment status."));
		}
		else
		{
			detailErrorLabel_->setText(tr("Unable to update appointment status."));
			detailErrorLabel_->setVisible(true);
		}
		return;
	}

	customerService_->updateAppointmentStatus(appointment, nextStatus);
}

void JobTrackingPage::submitRescheduleProposal(const QJsonObject &appointment,
																							 bool fromForms,
																							 AppointmentId sourceAppointmentId)
{
	if (appointment.isEmpty())
	{
		showError(tr("Unable to open reschedule window."));
		return;
	}

	QString scheduledAt;
	QString note;
	if (!promptRescheduleProposal(appointment.value("scheduledAt").toString(), &scheduledAt, &note))
	{
		return;
	}

	QJsonObject payload = appointment;
	payload["scheduledAt"] = scheduledAt;
	payload["note"] = note;

	submitAppointmentStatusPayload(payload, QStringLiteral("RESCHEDULE_PROPOSED"), fromForms, sourceAppointmentId);
}

bool JobTrackingPage::promptRescheduleProposal(const QString &currentScheduledAt,
																							 QString *scheduledAtOut,
																							 QString *noteOut)
{
	if (!scheduledAtOut || !noteOut)
	{
		return false;
	}

	QDialog dialog(this);
	dialog.setWindowTitle(tr("Propose New Time"));
	auto *layout = new QVBoxLayout(&dialog);

	auto *hint = new QLabel(tr("Choose a new appointment time and optionally add a note for the mechanic."), &dialog);
	hint->setWordWrap(true);
	layout->addWidget(hint);

	auto *grid = new QGridLayout();
	auto *timeLabel = new QLabel(tr("New time"), &dialog);
	auto *timeInput = new QDateTimeEdit(&dialog);
	timeInput->setCalendarPopup(true);
	timeInput->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm"));
	timeInput->setMinimumDateTime(QDateTime::currentDateTime().addSecs(60));

	QDateTime initial = QDateTime::fromString(currentScheduledAt, Qt::ISODate);
	if (!initial.isValid())
	{
		initial = QDateTime::currentDateTime().addSecs(3600);
	}
	timeInput->setDateTime(initial);

	auto *noteLabel = new QLabel(tr("Note"), &dialog);
	auto *noteInput = new QTextEdit(&dialog);
	noteInput->setPlaceholderText(tr("Optional note for the mechanic"));
	noteInput->setMinimumHeight(90);

	grid->addWidget(timeLabel, 0, 0);
	grid->addWidget(timeInput, 0, 1);
	grid->addWidget(noteLabel, 1, 0, Qt::AlignTop);
	grid->addWidget(noteInput, 1, 1);
	layout->addLayout(grid);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
	buttons->button(QDialogButtonBox::Ok)->setText(tr("Send Proposal"));
	connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	layout->addWidget(buttons);

	if (dialog.exec() != QDialog::Accepted)
	{
		return false;
	}

	*scheduledAtOut = timeInput->dateTime().toUTC().toString(Qt::ISODate);
	*noteOut = noteInput->toPlainText().trimmed();
	return true;
}

void JobTrackingPage::handleFormItemClicked(QListWidgetItem *item)
{
	if (!item)
		return;

	const QString status = item->data(kFormStatusRole).toString().trimmed().toUpper();
	if (status != QStringLiteral("RESCHEDULE_PROPOSED"))
		return;

	const AppointmentId appointmentId = static_cast<AppointmentId>(item->data(kAppointmentIdRole).toLongLong());
	const QString payloadText = item->data(kFormAppointmentPayloadRole).toString();
	const QJsonDocument payloadDoc = QJsonDocument::fromJson(payloadText.toUtf8());
	if (appointmentId <= 0 || !payloadDoc.isObject())
	{
		showError(tr("Unable to open this reschedule request."));
		return;
	}

	const QJsonObject appointment = payloadDoc.object();
	const QString proposedTime = DateTimeUtils::formatIsoDateTime(appointment.value("scheduledAt").toString(), tr("N/A"));

	QMessageBox prompt(this);
	prompt.setIcon(QMessageBox::Question);
	prompt.setWindowTitle(tr("Reschedule Proposal"));
	prompt.setText(tr("Mechanic proposed a new appointment time."));
	prompt.setInformativeText(tr("Proposed time: %1\n\nWould you like to accept, decline, or propose a different time?").arg(proposedTime));
	QPushButton *acceptButton = prompt.addButton(tr("Accept"), QMessageBox::AcceptRole);
	QPushButton *declineButton = prompt.addButton(tr("Decline"), QMessageBox::DestructiveRole);
	QPushButton *rescheduleActionButton = prompt.addButton(tr("Reschedule"), QMessageBox::ActionRole);
	prompt.addButton(QMessageBox::Cancel);
	prompt.exec();

	if (prompt.clickedButton() == acceptButton)
	{
		submitAppointmentStatusPayload(appointment, QStringLiteral("SCHEDULED"), true, appointmentId);
		return;
	}

	if (prompt.clickedButton() == declineButton)
	{
		submitAppointmentStatusPayload(appointment, QStringLiteral("CANCELLED"), true, appointmentId);
		return;
	}

	if (prompt.clickedButton() == rescheduleActionButton)
	{
		submitRescheduleProposal(appointment, true, appointmentId);
	}
}

void JobTrackingPage::tryOpenAcceptedAppointmentDetail(AppointmentId appointmentId)
{
	if (appointmentId <= 0 || userId_ <= 0)
		return;

	auto *reply = networkManager_->get(QString("/users/%1/jobs").arg(userId_));
	connect(reply, &QNetworkReply::finished, this, [this, reply, appointmentId]()
					{
		reply->deleteLater();

		const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray body = reply->readAll();
		if (reply->error() != QNetworkReply::NoError || (statusCode >= 400 && statusCode != 0))
		{
			return;
		}

		const QJsonDocument doc = QJsonDocument::fromJson(body);
		if (!doc.isArray())
		{
			return;
		}

		const QJsonArray jobs = doc.array();
		for (const QJsonValue &value : jobs)
		{
			const QJsonObject job = value.toObject();
			const AppointmentId jobAppointmentId = static_cast<AppointmentId>(job.value("appointmentId").toVariant().toLongLong());
			if (jobAppointmentId != appointmentId)
				continue;

			const JobId jobId = static_cast<JobId>(job.value("jobId").toVariant().toLongLong());
			if (jobId <= 0)
				continue;

			loadJobDetail(jobId, appointmentId);
			stack_->setCurrentIndex(1);
			return;
		} });
}

void JobTrackingPage::showStatus(const QString &message)
{
	if (!statusLabel_ || message.trimmed().isEmpty())
		return;

	statusLabel_->setText(message);
	statusLabel_->setVisible(true);
}

void JobTrackingPage::showError(const QString &message)
{
	if (message.trimmed().isEmpty())
		return;
	errorLabel_->setText(message);
	errorLabel_->setVisible(true);
}

QString JobTrackingPage::extractErrorMessage(const QByteArray &body, const QString &fallback) const
{
	if (body.isEmpty())
		return fallback;

	const QJsonDocument doc = QJsonDocument::fromJson(body);
	if (doc.isObject())
	{
		const QJsonObject obj = doc.object();
		const QString message = obj.value("error").toString(
				obj.value("message").toString(
						obj.value("detail").toString()));
		if (!message.trimmed().isEmpty())
			return message;
	}

	const QString plain = QString::fromUtf8(body).trimmed();
	if (!plain.isEmpty() && !plain.startsWith('<'))
		return plain;

	return fallback;
}
