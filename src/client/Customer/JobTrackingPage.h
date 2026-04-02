#pragma once

#include <QWidget>
#include <QString>
#include <QVector>
#include <QJsonObject>

#include "torquedesk/Types.h"

class TorqueNetworkManager;
class CustomerService;
class QStackedWidget;
class QTabWidget;
class QListWidget;
class QListWidgetItem;
class QLabel;
class QPushButton;
class QFrame;
class QByteArray;
class QJsonArray;

class JobTrackingPage : public QWidget
{
	Q_OBJECT

public:
	explicit JobTrackingPage(TorqueNetworkManager *networkManager, CustomerService *customerService, QWidget *parent = nullptr);
	~JobTrackingPage() override;

	void setUserId(UserId userId);
	void loadPage();

signals:
	void backRequested();

private:
	void buildUi();
	QWidget *buildTabsView();
	QWidget *buildDetailView();
	QWidget *buildProgressTracker();

	void loadJobs();
	void loadSymptomForms();
	void populateJobsList(const QJsonArray &jobs);
	void populateFormsList(const QJsonArray &forms, const QJsonArray &appointments);

	void loadJobDetail(JobId jobId, AppointmentId appointmentId);
	void renderJobDetail();
	void updateProgressTracker(int currentStageInt);
	int stageToIndex(const QString &stage) const;
	QString stageToDisplay(const QString &stage) const;

	void setRescheduleSectionVisible(bool visible);
	void submitAppointmentStatus(const QString &nextStatus);
	void submitAppointmentStatusPayload(const QJsonObject &appointment,
																			const QString &nextStatus,
																			bool fromForms,
																			AppointmentId sourceAppointmentId);
	void submitRescheduleProposal(const QJsonObject &appointment,
																bool fromForms,
																AppointmentId sourceAppointmentId);
	bool promptRescheduleProposal(const QString &currentScheduledAt,
																QString *scheduledAtOut,
																QString *noteOut);
	void handleFormItemClicked(QListWidgetItem *item);
	void tryOpenAcceptedAppointmentDetail(AppointmentId appointmentId);
	void showStatus(const QString &message);
	void refreshReviewSection();
	void setSelectedReviewRating(double rating);
	void setReviewControlsEnabled(bool enabled);
	void setReviewMessage(const QString &message, bool isError = false);
	void submitReview();

	void showError(const QString &message);
	QString extractErrorMessage(const QByteArray &body, const QString &fallback) const;

	TorqueNetworkManager *networkManager_ = nullptr;
	CustomerService *customerService_ = nullptr;
	UserId userId_ = -1;

	QStackedWidget *stack_ = nullptr;

	QListWidget *jobsList_ = nullptr;
	QLabel *jobsEmptyLabel_ = nullptr;
	QListWidget *formsList_ = nullptr;
	QLabel *formsEmptyLabel_ = nullptr;
	QLabel *errorLabel_ = nullptr;
	QLabel *statusLabel_ = nullptr;

	QLabel *detailErrorLabel_ = nullptr;
	QLabel *detailStatusLabel_ = nullptr;
	QLabel *vehicleValueLabel_ = nullptr;
	QLabel *mechanicValueLabel_ = nullptr;
	QLabel *scheduledValueLabel_ = nullptr;
	QLabel *startedValueLabel_ = nullptr;
	QLabel *progressValueLabel_ = nullptr;
	QWidget *rescheduleSection_ = nullptr;
	QLabel *rescheduleTimeLabel_ = nullptr;
	QLabel *rescheduleNoteLabel_ = nullptr;
	QPushButton *acceptRescheduleButton_ = nullptr;
	QPushButton *declineRescheduleButton_ = nullptr;
	QPushButton *rescheduleButton_ = nullptr;
	QListWidget *activityLogList_ = nullptr;
	QLabel *costTotalLabel_ = nullptr;
	QListWidget *labourItemsList_ = nullptr;
	QWidget *reviewSection_ = nullptr;
	QLabel *reviewMessageLabel_ = nullptr;
	QLabel *reviewValueLabel_ = nullptr;
	QPushButton *submitReviewButton_ = nullptr;
	QVector<QPushButton *> reviewStarButtons_;

	QVector<QLabel *> stageCircles_;
	QVector<QFrame *> stageLines_;

	JobId currentJobId_ = -1;
	AppointmentId currentAppointmentId_ = -1;
	QJsonObject currentJob_;
	QJsonObject currentAppointment_;
	int pendingDetailReplies_ = 0;
	double selectedReviewRating_ = 5.0;
	bool reviewRequestInFlight_ = false;

	bool pendingStatusFromForms_ = false;
	AppointmentId pendingStatusAppointmentId_ = -1;
	QString pendingStatusTarget_;
};
