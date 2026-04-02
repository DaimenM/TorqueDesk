/**
 * @file CustomerService.cpp
 * @brief Implementation of CustomerService — customer profiles, vehicles,
 *        symptom forms, mechanic discovery, appointments, jobs, reviews.
 */
#include "DatabaseManager.h"
#include "CustomerService.h"
#include <iostream>
#include <chrono>
#include <ctime>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <sodium.h>

CustomerService::CustomerService(DatabaseManager *db, RatingEngine &ratingEngine,
																 ProfitabilityEngine &profitabilityEngine, CustomerValidator &validator)
		: db(db), ratingEngine(ratingEngine), profitabilityEngine(profitabilityEngine), validator(validator)
{
	if (!this->db)
	{
		throw std::invalid_argument("CustomerService: db is null");
	}
}

VehicleId CustomerService::addVehicle(UserId customerId, const VehicleCreate &vehicle)
{
	if (customerId <= 0)
	{
		throw std::invalid_argument("addVehicle: invalid customerId");
	}
	auto user = db->getUserRecordById(customerId);
	if (!user.has_value())
	{
		throw std::runtime_error("addVehicle: customer not found");
	}
	if (user->role != UserRole::CUSTOMER)
	{
		throw std::runtime_error("addVehicle: user is not a customer");
	}

	if (validator.validateVehicle(vehicle) == false)
	{
		throw std::invalid_argument("addVehicle: invalid vehicle payload");
	}

	VehicleRecord record{};
	record.ownerUserId = customerId;
	record.vin = vehicle.vin;
	record.make = vehicle.make;
	record.model = vehicle.model;
	record.year = vehicle.year;
	record.mileage = vehicle.mileage;

	return db->createVehicle(customerId, record);
}

VehicleDTO CustomerService::getVehicle(VehicleId vehicleId)
{
	if (vehicleId <= 0)
	{
		throw std::invalid_argument("getVehicle: invalid vehicleId");
	}

	auto vehicle = db->getVehicleById(vehicleId);
	if (!vehicle.has_value())
	{
		throw std::runtime_error("getVehicle: vehicle not found");
	}

	VehicleDTO dto{};
	dto.vehicleId = vehicle->id;
	dto.ownerId = vehicle->ownerUserId;
	dto.vin = vehicle->vin;
	dto.make = vehicle->make;
	dto.model = vehicle->model;
	dto.year = vehicle->year;
	dto.mileage = vehicle->mileage;

	return dto;
}

std::vector<VehicleDTO> CustomerService::listVehicles(UserId customerId)
{
	if (customerId <= 0)
	{
		throw std::invalid_argument("listVehicles: invalid customerId");
	}
	if (!userExists(customerId))
	{
		throw std::runtime_error("Customer not found.");
	}

	// ensure caller is a valid customer
	auto user = db->getUserRecordById(customerId);
	if (!user.has_value())
	{
		throw std::runtime_error("Customer not found.");
	}
	if (user->role != UserRole::CUSTOMER)
	{
		throw std::runtime_error("Current user is not a customer.");
	}

	std::vector<VehicleDTO> result;
	auto vehicles = db->listVehiclesForUser(customerId);
	result.reserve(vehicles.size());

	for (const auto &v : vehicles)
	{
		VehicleDTO dto{};
		dto.vehicleId = v.id;
		dto.ownerId = v.ownerUserId;
		dto.vin = v.vin;
		dto.make = v.make;
		dto.model = v.model;
		dto.year = v.year;
		dto.mileage = v.mileage;
		result.push_back(std::move(dto));
	}

	return result;
}

bool CustomerService::updateVehicle(VehicleId vehicleId, const VehicleUpdate &updates)
{
	if (!validateVehicleOwnership(updates.customerId, vehicleId))
	{
		return false;
	}
	// ensure vehicle exists and belongs to this customer
	auto vehicle = db->getVehicleById(vehicleId);
	if (!vehicle.has_value())
	{
		throw std::runtime_error("updateVehicle: vehicle not found");
	}
	if (vehicle->ownerUserId != updates.customerId)
	{
		throw std::runtime_error("updateVehicle: user does not own vehicle");
	}

	return db->updateVehicle(vehicleId, updates);
}

bool CustomerService::removeVehicle(VehicleId vehicleId)
{
	if (!vehicleExists(vehicleId))
	{
		return false;
	}
	return db->deleteVehicle(vehicleId);
}

std::vector<MechanicMatch> CustomerService::findMatchingMechanics(UserId customerId, SymptomFormId formId)
{
	if (!formExists(formId))
	{
		throw std::invalid_argument("findMatchingMechanics: invalid symptom form id");
	}

	auto user = db->getUserRecordById(customerId);
	if (!user.has_value())
	{
		throw std::runtime_error("findMatchingMechanics: customer not found");
	}
	if (user->role != UserRole::CUSTOMER)
	{
		throw std::runtime_error("findMatchingMechanics: user is not a customer");
	}

	MechanicSearchFilter filters{};
	auto candidates = db->searchMechanics(filters);

	std::vector<MechanicMatch> matches;
	matches.reserve(candidates.size());

	// score each mechanic candidate
	for (const auto &m : candidates)
	{
		MechanicMatch match{};
		match.mechanicId = m.userId;
		match.matchScore = ratingEngine.getechanicScore(m.userId);
		match.reasons.push_back("default match");
		matches.push_back(std::move(match));
	}

	// sort highest score first
	std::sort(matches.begin(), matches.end(),
						[](const MechanicMatch &a, const MechanicMatch &b)
						{
							return a.matchScore > b.matchScore;
						});

	return matches;
}

MechanicDTO CustomerService::viewMechanicProfile(MechanicId mechanicId)
{
	if (mechanicId <= 0)
	{
		throw std::invalid_argument("viewMechanicProfile: invalid mechanicId");
	}

	auto mechanic = db->getMechanicByUserId(mechanicId);
	if (!mechanic.has_value())
	{
		throw std::runtime_error("viewMechanicProfile: mechanic not found");
	}

	MechanicDTO dto{};
	dto.mechanicId = mechanic->userId;
	dto.userId = mechanic->userId;
	dto.displayName = mechanic->displayName;
	dto.shopName = mechanic->shopName;
	dto.hourlyRate = mechanic->hourlyRate;
	dto.specialties = mechanic->specialties;
	dto.averageRating = ratingEngine.getechanicScore(mechanic->userId);
	dto.reviewCount = 0;

	return dto;
}

PriceEstimate CustomerService::requestEstimate(MechanicId mechanicId, SymptomFormId formId)
{
	if (mechanicId <= 0 || formId <= 0)
	{
		throw std::invalid_argument("requestEstimate: invalid ids");
	}

	auto mechanic = db->getMechanicByUserId(mechanicId);
	if (!mechanic.has_value())
	{
		throw std::runtime_error("requestEstimate: mechanic not found");
	}

	PriceEstimate estimate{};
	// round hourly rate for labor estimate
	int labor = mechanic->hourlyRate > 0.0 ? static_cast<int>(std::lround(mechanic->hourlyRate)) : 0;
	estimate.laborCost = labor;
	estimate.partsCost = 0;
	estimate.tax = 0;
	estimate.total = estimate.laborCost + estimate.partsCost + estimate.tax;
	estimate.note = "estimate";

	return estimate;
}

JobDTO CustomerService::getJobStatus(JobId jobId)
{
	if (jobId <= 0)
	{
		throw std::invalid_argument("getJobStatus: invalid jobId");
	}

	auto job = db->getJobById(jobId);
	if (!job.has_value())
	{
		throw std::runtime_error("getJobStatus: job not found");
	}

	JobDTO dto{};
	dto.jobId = job->id;
	dto.appointmentId = job->appointmentId;
	dto.customerId = job->customerId;
	dto.mechanicId = job->mechanicId;
	dto.currentStage = job->stage;
	dto.percentComplete = job->percentComplete;
	dto.updatedAt = job->updatedAt;
	dto.startedAt = job->startedAt;
	dto.completedAt = job->completedAt;

	// load job notes
	auto noteRecords = db->listJobNotes(job->id);
	for (const auto &nr : noteRecords)
	{
		JobNoteDTO noteDto;
		noteDto.noteId = nr.id;
		noteDto.type = nr.type;
		noteDto.text = nr.text;
		noteDto.createdAt = nr.createdAt;
		dto.notes.push_back(noteDto);
	}

	return dto;
}

std::vector<JobDTO> CustomerService::listJobs(UserId customerId)
{
	if (customerId <= 0)
	{
		throw std::invalid_argument("listJobs: invalid customerId");
	}

	auto jobs = db->listJobsForCustomer(customerId);
	std::vector<JobDTO> dtos;
	dtos.reserve(jobs.size());

	for (const auto &job : jobs)
	{
		JobDTO dto = getJobStatus(job.id);

		auto vehicle = db->getVehicleById(job.vehicleId);
		if (vehicle.has_value())
		{
			dto.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
		}

		dtos.push_back(std::move(dto));
	}

	return dtos;
}

void CustomerService::unsubscribeFromJobUpdates(SubscriptionId subscriptionId)
{
	if (subscriptionId <= 0)
	{
		throw std::invalid_argument("unsubscribeFromJobUpdates: invalid subscriptionId");
	}
	// no-op subscription storage is not implemented
}

// =====================================================================
//  Private helper stubs
// =====================================================================

bool CustomerService::userExists(UserId userId)
{
	return db->getUserRecordById(userId).has_value();
}

// todo verify customer owns vehicle
bool CustomerService::vehicleExists(VehicleId vehicleId)
{
	return db->getVehicleById(vehicleId).has_value();
}
bool CustomerService::validateVehicleOwnership(UserId customerId, VehicleId vehicleId)
{
	if (!userExists(customerId) || !vehicleExists(vehicleId))
		return false;
	try
	{
		return db->validateVehicleOwnership(customerId, vehicleId);
	}
	catch (const std::exception &e)
	{
		return false;
	}
}

// todo verify customer owns symptom form
bool CustomerService::validateFormOwnership(UserId customerId, SymptomFormId formId)
{
	return db->validateFormOwnership(formId, customerId);
}

bool CustomerService::formExists(SymptomFormId formId)
{
	return db->getSymptomFormById(formId).has_value();
}

// todo implement review eligibility
bool CustomerService::canReviewJob(UserId customerId, JobId jobId)
{
	// todo return true when job is completed and not yet reviewed
	return false;
}

// todo load mechanic candidates from form and filters
std::vector<MechanicRecord> CustomerService::loadCandidateMechanics(const SymptomFormDTO &form, const MechanicSearchFilter &filters)
{
	// todo query matching mechanics
	return {};
}

// =====================================================================
//  Customer Profile Management stubs
// =====================================================================

std::string CustomerService::hashPassword(const std::string &plaintext)
{
	char hash[crypto_pwhash_STRBYTES];
	// hash with argon2id interactive settings
	if (crypto_pwhash_str(hash,
												plaintext.c_str(), plaintext.size(),
												crypto_pwhash_OPSLIMIT_INTERACTIVE,
												crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0)
	{
		throw std::runtime_error("hashPassword: out of memory");
	}
	return std::string(hash);
}

// todo refine profile creation flow
AuthenticatedUserDTO CustomerService::createCustomerProfile(const CustomerCreate &profile)
{
	if (!validator.validateCustomerProfile(profile))
		throw std::invalid_argument("createCustomerProfile: invalid profile");

	UserRecord rec{};
	rec.name = profile.fullName;
	rec.email = profile.email;
	rec.passwordHash = hashPassword(profile.passwordHash);
	rec.role = profile.role;
	rec.createdAt = profile.createdAt;
	rec.phone = profile.phone;

	UserId userId = db->createUser(rec);

	if (userId <= 0)
	{
		throw std::invalid_argument("createCustomerProfile: failed to create user");
	}

	AuthenticatedUserDTO authUser{};
	authUser.userId = userId;
	authUser.email = profile.email;
	authUser.fullName = profile.fullName;
	authUser.role = profile.role;

	return authUser;
}

// todo expand profile mapping if new fields are added
CustomerDTO CustomerService::getCustomerProfile(UserId customerId)
{
	if (customerId <= 0)
	{
		throw std::invalid_argument("getCustomerProfile: invalid customerId");
	}
	auto user = db->getUserRecordById(customerId);
	if (!user.has_value())
	{
		throw std::runtime_error("getCustomerProfile: user not found");
	}
	CustomerDTO dto;
	dto.userId = user->id;
	dto.email = user->email;
	dto.fullName = user->name;
	dto.phone = user->phone;
	dto.createdAt = user->createdAt;
	return dto;
}

// todo support more update rules when policy is finalized
bool CustomerService::updateCustomerProfile(UserId id, CustomerProfileUpdate &update)
{

	if (!userExists(id))
		throw std::invalid_argument("updateCustomerProfile: invalid customerId");
	UserUpdate recUpdate{};
	if (update.fullName.has_value())
		recUpdate.fullname = update.fullName;
	if (update.email.has_value())
		recUpdate.email = update.email;
	if (update.phone.has_value())
		recUpdate.phone = update.phone;
	return db->updateUser(id, recUpdate);
}

bool CustomerService::deleteCustomerProfile(UserId customerId)
{
	if (!userExists(customerId))
	{
		throw std::invalid_argument("deleteCustomerProfile: invalid customerId");
	}
	return db->deleteUser(customerId);
}

bool CustomerService::updateCustomerPasswordHash(UserId customerId, const std::string &newHash)
{
	if (!userExists(customerId))
		throw std::invalid_argument("updateCustomerPasswordHash: invalid customerId");
	return db->updatePasswordHash(customerId, newHash);
}
// =====================================================================
//  Symptom Form Management stubs
// =====================================================================

// todo add richer symptom form validation rules
SymptomFormId CustomerService::createSymptomForm(const SymptomFormCreate &form)
{
	if (!userExists(form.customerId))
		throw std::invalid_argument("Invalid customerId.");
	else if (!vehicleExists(form.vehicleId))
		throw std::invalid_argument("Invalid vehicleId.");
	else if (!validator.validateSymptomForm(form))
		throw std::invalid_argument("Invalid symptom form.");
	SymptomFormRecord rec{};
	rec.customerId = form.customerId;
	rec.vehicleId = form.vehicleId;
	rec.description = form.description;
	rec.severity = form.severity;
	return db->createSymptomForm(rec);
}

// todo include related entities if ui needs them
SymptomFormDTO CustomerService::getSymptomForm(SymptomFormId formId)
{
	if (!formExists(formId))
	{
		throw std::invalid_argument("getSymptomForm: invalid formId");
	}
	auto formRec = db->getSymptomFormById(formId);
	SymptomFormDTO dto{};
	if (formRec.has_value())
	{
		dto.formId = formRec->id;
		dto.customerId = formRec->customerId;
		dto.vehicleId = formRec->vehicleId;
		dto.description = formRec->description;
		dto.severity = formRec->severity;
		dto.createdAt = formRec->createdAt;
	}
	return dto;
}

// todo add filter options for symptom forms
std::vector<SymptomFormDTO> CustomerService::listSymptomForms(UserId customerId)
{
	if (!userExists(customerId))
		throw std::invalid_argument("listSymptomForms: invalid customerId");
	auto formRecs = db->listSymptomFormsForCustomer(customerId);
	std::vector<SymptomFormDTO> dtos;
	dtos.reserve(formRecs.size());
	for (const auto &formRec : formRecs)
	{
		SymptomFormDTO dto{};
		dto.formId = formRec.id;
		dto.customerId = formRec.customerId;
		dto.vehicleId = formRec.vehicleId;
		dto.description = formRec.description;
		dto.severity = formRec.severity;
		dto.createdAt = formRec.createdAt;
		dtos.push_back(std::move(dto));
	}
	return dtos;
}

// todo support partial update audit trail
bool CustomerService::updateSymptomForm(SymptomFormId formId, const SymptomFormUpdate &updates)
{
	if (!formExists(formId))
		throw std::invalid_argument("updatteSymptomForm: invalid formid");
	SymptomFormRecord recUpdate{};
	if (updates.description.has_value())
		recUpdate.description = updates.description.value();
	if (updates.severity.has_value())
		recUpdate.severity = updates.severity.value();
	return db->updateSymptomForm(formId, updates);
}

// todo add ownership enforcement before deletion
bool CustomerService::deleteSymptomForm(SymptomFormId formId)
{
	if (!formExists(formId))
		throw std::invalid_argument("deleteSymptomForm: invalid formId");
	return db->deleteSymptomForm(formId);
}

// =====================================================================
//  Appointment Management stubs
// =====================================================================

AppointmentId CustomerService::requestAppointment(AppointmentCreate appointment)
{
	if (!validator.validateAppointment(appointment) || !validateVehicleOwnership(appointment.customerId, appointment.vehicleId) || !formExists(appointment.formId))
		throw std::invalid_argument("requestAppointment: invalid appointment");
	AppointmentRecord rec{};
	rec.customerId = appointment.customerId;
	rec.mechanicId = appointment.mechanicId;
	rec.symptomFormId = appointment.formId;
	rec.vehicleId = appointment.vehicleId;
	rec.scheduledAt = appointment.scheduledAt;
	rec.note = appointment.note;
	AppointmentId id = db->createAppointment(rec);
	return id;
}
bool CustomerService::cancelAppointment(AppointmentId appointmentId, const std::string &reason)
{
	if (appointmentId <= 0)
		throw std::invalid_argument("cancelAppointment: invalid appointmentId");
	bool result = db->cancelAppointment(appointmentId, reason);
	return result;
}
AppointmentDTO CustomerService::getAppointment(AppointmentId appointmentId)
{
	if (appointmentId <= 0)
	{
		throw std::invalid_argument("getAppointment: invalid appointmentId");
	}

	auto appointment = db->getAppointmentById(appointmentId);
	if (!appointment.has_value())
	{
		throw std::runtime_error("getAppointment: appointment not found");
	}

	AppointmentDTO dto{};
	dto.appointmentId = appointment->appointmentId;
	dto.customerId = appointment->customerId;
	dto.mechanicId = appointment->mechanicId;
	dto.formId = appointment->symptomFormId;
	dto.vehicleId = appointment->vehicleId;
	dto.scheduledAt = appointment->scheduledAt;
	dto.status = appointment->status;
	dto.note = appointment->note;
	dto.createdAt = appointment->createdAt;

	auto customer = db->getUserRecordById(appointment->customerId);
	if (customer.has_value())
	{
		dto.customerName = customer->name;
		dto.customerEmail = customer->email;
		dto.customerPhone = customer->phone;
	}

	auto vehicle = db->getVehicleById(appointment->vehicleId);
	if (vehicle.has_value())
	{
		dto.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
	}

	if (appointment->symptomFormId > 0)
	{
		try
		{
			auto form = db->getSymptomFormById(appointment->symptomFormId);
			if (form.has_value())
			{
				dto.symptoms = form->description;
				dto.severity = form->severity;
			}
		}
		catch (...)
		{
		}
	}

	auto mechanic = db->getMechanicByUserId(appointment->mechanicId);
	if (mechanic.has_value())
	{
		dto.mechanicName = mechanic->displayName;
	}

	return dto;
}

bool CustomerService::confirmAppointment(AppointmentId appointmentId)
{
	if (appointmentId <= 0)
	{
		throw std::invalid_argument("confirmAppointment: invalid appointmentId");
	}
	return db->updateAppointmentStatus(appointmentId, AppointmentStatus::CONFIRMED);
}

std::vector<AppointmentDTO> CustomerService::listAppointments(UserId customerId)
{
	auto appointments = db->listAppointmentsForCustomer(customerId);
	std::vector<AppointmentDTO> dtos;
	for (const auto &appointment : appointments)
	{
		AppointmentDTO dto{};
		dto.appointmentId = appointment.appointmentId;
		dto.customerId = appointment.customerId;
		dto.mechanicId = appointment.mechanicId;
		dto.formId = appointment.symptomFormId;
		dto.vehicleId = appointment.vehicleId;
		dto.scheduledAt = appointment.scheduledAt;
		dto.status = appointment.status;
		dto.note = appointment.note;
		dto.createdAt = appointment.createdAt;

		auto customer = db->getUserRecordById(appointment.customerId);
		if (customer.has_value())
		{
			dto.customerName = customer->name;
			dto.customerEmail = customer->email;
			dto.customerPhone = customer->phone;
		}

		auto vehicle = db->getVehicleById(appointment.vehicleId);
		if (vehicle.has_value())
		{
			dto.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
		}

		if (appointment.symptomFormId > 0)
		{
			try
			{
				auto form = db->getSymptomFormById(appointment.symptomFormId);
				if (form.has_value())
				{
					dto.symptoms = form->description;
					dto.severity = form->severity;
				}
			}
			catch (...)
			{
			}
		}

		auto mechanic = db->getMechanicByUserId(appointment.mechanicId);
		if (mechanic.has_value())
		{
			dto.mechanicName = mechanic->displayName;
		}

		dtos.push_back(dto);
	}
	return dtos;
}

bool CustomerService::updateAppointmentStatus(AppointmentId appointmentId, AppointmentStatus status)
{
	if (appointmentId <= 0)
	{
		throw std::invalid_argument("updateAppointmentStatus: invalid appointmentId");
	}
	return db->updateAppointmentStatus(appointmentId, status);
}

bool CustomerService::applyAppointmentTransition(AppointmentId appointmentId,
																								 UserId actorUserId,
																								 UserRole actorRole,
																								 AppointmentStatus targetStatus,
																								 const std::optional<std::string> &scheduledAt,
																								 const std::optional<std::string> &cancellationReason)
{
	if (appointmentId <= 0)
	{
		throw std::invalid_argument("applyAppointmentTransition: invalid appointmentId");
	}
	if (actorUserId <= 0)
	{
		throw std::invalid_argument("applyAppointmentTransition: invalid actorUserId");
	}

	auto actor = db->getUserRecordById(actorUserId);
	if (!actor.has_value())
	{
		throw std::runtime_error("applyAppointmentTransition: actor not found");
	}

	auto appointment = db->getAppointmentById(appointmentId);
	if (!appointment.has_value())
	{
		throw std::runtime_error("applyAppointmentTransition: appointment not found");
	}

	const bool isCustomerActor = (actorRole == UserRole::CUSTOMER);
	const bool ownsAppointment = isCustomerActor
																	 ? (appointment->customerId == actorUserId)
																	 : (appointment->mechanicId == actorUserId);
	if (!ownsAppointment)
	{
		throw std::runtime_error("applyAppointmentTransition: forbidden");
	}

	const AppointmentStatus currentStatus = appointment->status;

	if (isCustomerActor)
	{
		if (currentStatus == AppointmentStatus::RESCHEDULE_PROPOSED &&
				targetStatus == AppointmentStatus::SCHEDULED)
		{
			db->beginTransaction();
			try
			{
				if (scheduledAt.has_value() && !scheduledAt->empty())
				{
					const bool updatedTime = db->updateAppointmentScheduledAt(appointmentId, *scheduledAt);
					if (!updatedTime)
					{
						db->rollback();
						return false;
					}
				}

				const bool updatedStatus = db->updateAppointmentStatus(appointmentId, AppointmentStatus::SCHEDULED);
				if (!updatedStatus)
				{
					db->rollback();
					return false;
				}

				db->commit();
				return true;
			}
			catch (...)
			{
				db->rollback();
				throw;
			}
		}

		if (currentStatus == AppointmentStatus::RESCHEDULE_PROPOSED &&
				targetStatus == AppointmentStatus::RESCHEDULE_PROPOSED)
		{
			if (!scheduledAt.has_value() || scheduledAt->empty())
			{
				throw std::invalid_argument("applyAppointmentTransition: scheduledAt is required");
			}

			db->beginTransaction();
			try
			{
				const bool updatedTime = db->updateAppointmentScheduledAt(appointmentId, *scheduledAt);
				if (!updatedTime)
				{
					db->rollback();
					return false;
				}

				const bool updatedStatus = db->updateAppointmentStatus(appointmentId, AppointmentStatus::RESCHEDULE_PROPOSED);
				if (!updatedStatus)
				{
					db->rollback();
					return false;
				}

				db->commit();
				return true;
			}
			catch (...)
			{
				db->rollback();
				throw;
			}
		}

		if (currentStatus == AppointmentStatus::RESCHEDULE_PROPOSED &&
				targetStatus == AppointmentStatus::CANCELLED)
		{
			if (cancellationReason.has_value() && !cancellationReason->empty())
			{
				return db->cancelAppointment(appointmentId, *cancellationReason);
			}
			return db->updateAppointmentStatus(appointmentId, AppointmentStatus::CANCELLED);
		}

		throw std::invalid_argument("applyAppointmentTransition: illegal customer transition");
	}

	if ((currentStatus == AppointmentStatus::REQUESTED || currentStatus == AppointmentStatus::RESCHEDULE_PROPOSED) &&
			targetStatus == AppointmentStatus::SCHEDULED)
	{
		db->beginTransaction();
		try
		{
			if (scheduledAt.has_value() && !scheduledAt->empty())
			{
				const bool updatedTime = db->updateAppointmentScheduledAt(appointmentId, *scheduledAt);
				if (!updatedTime)
				{
					db->rollback();
					return false;
				}
			}

			const bool updatedStatus = db->updateAppointmentStatus(appointmentId, AppointmentStatus::SCHEDULED);
			if (!updatedStatus)
			{
				db->rollback();
				return false;
			}

			db->commit();
			return true;
		}
		catch (...)
		{
			db->rollback();
			throw;
		}
	}

	if ((currentStatus == AppointmentStatus::REQUESTED ||
			 currentStatus == AppointmentStatus::SCHEDULED ||
			 currentStatus == AppointmentStatus::RESCHEDULE_PROPOSED) &&
			targetStatus == AppointmentStatus::CANCELLED)
	{
		if (cancellationReason.has_value() && !cancellationReason->empty())
		{
			return db->cancelAppointment(appointmentId, *cancellationReason);
		}
		return db->updateAppointmentStatus(appointmentId, AppointmentStatus::CANCELLED);
	}

	if ((currentStatus == AppointmentStatus::REQUESTED ||
			 currentStatus == AppointmentStatus::SCHEDULED ||
			 currentStatus == AppointmentStatus::RESCHEDULE_PROPOSED) &&
			targetStatus == AppointmentStatus::RESCHEDULE_PROPOSED)
	{
		if (!scheduledAt.has_value() || scheduledAt->empty())
		{
			throw std::invalid_argument("applyAppointmentTransition: scheduledAt is required");
		}

		db->beginTransaction();
		try
		{
			const bool updatedTime = db->updateAppointmentScheduledAt(appointmentId, *scheduledAt);
			if (!updatedTime)
			{
				db->rollback();
				return false;
			}

			const bool updatedStatus = db->updateAppointmentStatus(appointmentId, AppointmentStatus::RESCHEDULE_PROPOSED);
			if (!updatedStatus)
			{
				db->rollback();
				return false;
			}

			db->commit();
			return true;
		}
		catch (...)
		{
			db->rollback();
			throw;
		}
	}

	throw std::invalid_argument("applyAppointmentTransition: illegal mechanic transition");
}

// =====================================================================
//  Review Management stubs
// =====================================================================

// todo enforce one review per completed job
ReviewId CustomerService::submitReview(const ReviewCreate &review)
{
	if (!validator.validateReview(review))
		throw std::invalid_argument("submitReview: invalid review");
	ReviewRecord rec{};
	rec.customerId = review.customerId;
	rec.mechanicId = review.mechanicId;
	rec.jobId = review.jobId;
	rec.rating = review.rating;
	rec.comment = review.comment;
	ReviewId id = db->createReview(rec);
	return id;
}

// todo support review pagination
std::vector<ReviewDTO> CustomerService::listMyReviews(UserId customerId)
{
	if (customerId <= 0)
		throw std::invalid_argument("listMyReviews: invalid customerId");
	auto reviewRecs = db->listReviewsForCustomer(customerId);
	std::vector<ReviewDTO> dtos;
	dtos.reserve(reviewRecs.size());
	for (const auto &reviewRec : reviewRecs)
	{
		ReviewDTO dto{};
		dto.reviewId = reviewRec.id;
		dto.customerId = reviewRec.customerId;
		dto.mechanicId = reviewRec.mechanicId;
		dto.jobId = reviewRec.jobId;
		dto.rating = reviewRec.rating;
		dto.comment = reviewRec.comment;
		dto.createdAt = reviewRec.createdAt;
		dtos.push_back(std::move(dto));
	}
	return dtos;
}

// todo require ownership checks for deletion
bool CustomerService::deleteMyReview(ReviewId reviewId)
{
	if (reviewId < 0)
		throw std::invalid_argument("deleteReview: invalid customerid or review id");
	return db->deleteReview(reviewId);
}
