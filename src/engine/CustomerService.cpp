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
#include <sodium.h>

CustomerService::CustomerService(DatabaseManager *db, RatingEngine &ratingEngine,
																 CustomerValidator &validator)
		: db(db), ratingEngine(ratingEngine), validator(validator)
{
	// Service methods dereference db on nearly every path; fail fast at
	// construction so runtime request handling never operates with a null DB.
	if (!this->db)
	{
		throw std::invalid_argument("CustomerService: db is null");
	}
}

VehicleId CustomerService::addVehicle(UserId customerId, const VehicleCreate &vehicle)
{
	// Vehicle ownership and role checks are enforced here so callers cannot add
	// vehicles for non-customer accounts.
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

	// Validation policy is externalized through CustomerValidator so tests and
	// production can enforce different rules without changing service logic.
	if (validator.validateVehicle(vehicle) == false)
	{
		throw std::invalid_argument("addVehicle: invalid vehicle payload");
	}

	// Map API payload to storage record explicitly to keep field ownership clear.
	VehicleRecord record{};
	record.ownerUserId = customerId;
	record.vin = vehicle.vin;
	record.make = vehicle.make;
	record.model = vehicle.model;
	record.year = vehicle.year;
	record.mileage = vehicle.mileage;

	// DatabaseManager performs the insert and returns the generated key.
	return db->createVehicle(customerId, record);
}

VehicleDTO CustomerService::getVehicle(VehicleId vehicleId)
{
	// Reject invalid identifiers up front to avoid ambiguous "not found" paths.
	if (vehicleId <= 0)
	{
		throw std::invalid_argument("getVehicle: invalid vehicleId");
	}

	auto vehicle = db->getVehicleById(vehicleId);
	if (!vehicle.has_value())
	{
		throw std::runtime_error("getVehicle: vehicle not found");
	}

	// Translate DB record fields into the API DTO contract.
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
	// Caller must be a real customer account before vehicle enumeration is allowed.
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

	// Keep mapping explicit so DTO evolution does not silently change behavior.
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
	// Ownership check returns false for invalid/missing ownership so callers can
	// treat unauthorized updates as a non-throwing denial path.
	if (!validateVehicleOwnership(updates.customerId, vehicleId))
	{
		return false;
	}

	// Perform an explicit ownership re-check against the loaded record before the
	// write to keep behavior defensive if database state changed between checks.
	auto vehicle = db->getVehicleById(vehicleId);
	if (!vehicle.has_value())
	{
		throw std::runtime_error("updateVehicle: vehicle not found");
	}
	if (vehicle->ownerUserId != updates.customerId)
	{
		throw std::runtime_error("updateVehicle: user does not own vehicle");
	}

	// DatabaseManager applies only optional fields present in the update object.
	return db->updateVehicle(vehicleId, updates);
}

bool CustomerService::removeVehicle(VehicleId vehicleId)
{
	// Deleting a non-existent vehicle returns false to preserve idempotent delete
	// semantics at API call sites.
	if (!vehicleExists(vehicleId))
	{
		return false;
	}
	return db->deleteVehicle(vehicleId);
}

std::vector<MechanicMatch> CustomerService::findMatchingMechanics(UserId customerId, SymptomFormId formId)
{
	// Require a valid symptom form and customer role before ranking mechanics.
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

	// Current implementation uses a default filter and ranks every candidate.
	MechanicSearchFilter filters{};
	auto candidates = db->searchMechanics(filters);

	std::vector<MechanicMatch> matches;
	matches.reserve(candidates.size());

	// Ranking is currently score-only with a placeholder reason list.
	for (const auto &m : candidates)
	{
		MechanicMatch match{};
		match.mechanicId = m.userId;
		match.matchScore = ratingEngine.getechanicScore(m.userId);
		// Reason text keeps the DTO shape populated until richer explainability lands.
		match.reasons.push_back("default match");
		matches.push_back(std::move(match));
	}

	// Higher score means better rank for UI ordering.
	std::sort(matches.begin(), matches.end(),
						[](const MechanicMatch &a, const MechanicMatch &b)
						{
							return a.matchScore > b.matchScore;
						});

	return matches;
}

MechanicDTO CustomerService::viewMechanicProfile(MechanicId mechanicId)
{
	// Guard invalid IDs before DB access so failures map to clear input errors.
	if (mechanicId <= 0)
	{
		throw std::invalid_argument("viewMechanicProfile: invalid mechanicId");
	}

	auto mechanic = db->getMechanicByUserId(mechanicId);
	if (!mechanic.has_value())
	{
		throw std::runtime_error("viewMechanicProfile: mechanic not found");
	}

	// Compose public profile fields from mechanic record plus rating engine score.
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

bool CustomerService::addFavoriteMechanic(UserId customerId, MechanicId mechanicId)
{
	if (customerId <= 0)
	{
		throw std::invalid_argument("addFavoriteMechanic: invalid customerId");
	}
	if (mechanicId <= 0)
	{
		throw std::invalid_argument("addFavoriteMechanic: invalid mechanicId");
	}

	auto customer = db->getUserRecordById(customerId);
	if (!customer.has_value())
	{
		throw std::invalid_argument("addFavoriteMechanic: customer not found");
	}
	if (customer->role != UserRole::CUSTOMER)
	{
		throw std::invalid_argument("addFavoriteMechanic: user is not a customer");
	}

	auto mechanic = db->getMechanicByUserId(mechanicId);
	if (!mechanic.has_value())
	{
		throw std::invalid_argument("addFavoriteMechanic: mechanic not found");
	}

	return db->addFavoriteMechanic(customerId, mechanicId);
}

bool CustomerService::removeFavoriteMechanic(UserId customerId, MechanicId mechanicId)
{
	if (customerId <= 0)
	{
		throw std::invalid_argument("removeFavoriteMechanic: invalid customerId");
	}
	if (mechanicId <= 0)
	{
		throw std::invalid_argument("removeFavoriteMechanic: invalid mechanicId");
	}

	auto customer = db->getUserRecordById(customerId);
	if (!customer.has_value())
	{
		throw std::invalid_argument("removeFavoriteMechanic: customer not found");
	}
	if (customer->role != UserRole::CUSTOMER)
	{
		throw std::invalid_argument("removeFavoriteMechanic: user is not a customer");
	}

	auto mechanic = db->getMechanicByUserId(mechanicId);
	if (!mechanic.has_value())
	{
		throw std::invalid_argument("removeFavoriteMechanic: mechanic not found");
	}

	return db->removeFavoriteMechanic(customerId, mechanicId);
}

std::vector<MechanicId> CustomerService::listFavoriteMechanics(UserId customerId)
{
	// Favourites are customer-only; validate identity and role before loading IDs.
	if (customerId <= 0)
	{
		throw std::invalid_argument("listFavoriteMechanics: invalid customerId");
	}

	auto customer = db->getUserRecordById(customerId);
	if (!customer.has_value())
	{
		throw std::invalid_argument("listFavoriteMechanics: customer not found");
	}
	if (customer->role != UserRole::CUSTOMER)
	{
		throw std::invalid_argument("listFavoriteMechanics: user is not a customer");
	}

	return db->listFavoriteMechanics(customerId);
}

JobDTO CustomerService::getJobStatus(JobId jobId)
{
	// Job status views require a valid persisted job row.
	if (jobId <= 0)
	{
		throw std::invalid_argument("getJobStatus: invalid jobId");
	}

	auto job = db->getJobById(jobId);
	if (!job.has_value())
	{
		throw std::runtime_error("getJobStatus: job not found");
	}

	// Build DTO from the canonical job record first.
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

	// Notes are loaded separately and appended in DB order.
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
	// Keep invalid IDs as hard failures instead of returning empty lists.
	if (customerId <= 0)
	{
		throw std::invalid_argument("listJobs: invalid customerId");
	}

	auto jobs = db->listJobsForCustomer(customerId);
	std::vector<JobDTO> dtos;
	dtos.reserve(jobs.size());

	// Reuse getJobStatus for core mapping, then add display-only vehicle label.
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
// private helpers

bool CustomerService::userExists(UserId userId)
{
	return db->getUserRecordById(userId).has_value();
}

bool CustomerService::vehicleExists(VehicleId vehicleId)
{
	return db->getVehicleById(vehicleId).has_value();
}

bool CustomerService::validateVehicleOwnership(UserId customerId, VehicleId vehicleId)
{
	// Missing prerequisites are treated as non-ownership without throwing.
	if (!userExists(customerId) || !vehicleExists(vehicleId))
		return false;
	try
	{
		return db->validateVehicleOwnership(customerId, vehicleId);
	}
	catch (const std::exception &e)
	{
		// Convert lookup errors into a safe denial result for callers.
		return false;
	}
}

bool CustomerService::validateFormOwnership(UserId customerId, SymptomFormId formId)
{
	return db->validateFormOwnership(formId, customerId);
}

bool CustomerService::formExists(SymptomFormId formId)
{
	return db->getSymptomFormById(formId).has_value();
}

bool CustomerService::canReviewJob(UserId customerId, JobId jobId)
{
	// Review eligibility is intentionally strict to prevent premature or duplicate
	// ratings and to guarantee customer/job ownership consistency.
	if (customerId <= 0 || jobId <= 0)
	{
		return false;
	}

	auto job = db->getJobById(jobId);
	if (!job.has_value())
	{
		return false;
	}
	if (job->customerId != customerId)
	{
		return false;
	}
	if (job->stage != JobStage::DONE)
	{
		return false;
	}
	if (job->completedAt.empty())
	{
		return false;
	}

	// Enforce one review per job.
	return !db->hasReviewForJob(jobId);
}

// Placeholder helper kept for future split between candidate retrieval and ranking.
std::vector<MechanicRecord> CustomerService::loadCandidateMechanics(const SymptomFormDTO &form, const MechanicSearchFilter &filters)
{
	// Current matching path queries mechanics directly in findMatchingMechanics.
	// Keep parameters referenced to document intended future usage.
	(void)form;
	(void)filters;
	return {};
}

// customer profile

std::string CustomerService::hashPassword(const std::string &plaintext)
{
	char hash[crypto_pwhash_STRBYTES];
	// libsodium returns an encoded hash string containing algorithm parameters and
	// salt, so verification can be performed later without storing extra columns.
	if (crypto_pwhash_str(hash,
												plaintext.c_str(), plaintext.size(),
												crypto_pwhash_OPSLIMIT_INTERACTIVE,
												crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0)
	{
		throw std::runtime_error("hashPassword: out of memory");
	}
	return std::string(hash);
}

AuthenticatedUserDTO CustomerService::createCustomerProfile(const CustomerCreate &profile)
{
	// Validation runs before hashing/inserts so bad payloads fail fast.
	if (!validator.validateCustomerProfile(profile))
		throw std::invalid_argument("createCustomerProfile: invalid profile");

	// Persisted user record is assembled explicitly from the incoming DTO.
	UserRecord rec{};
	rec.name = profile.fullName;
	rec.email = profile.email;
	rec.passwordHash = hashPassword(profile.passwordHash);
	rec.role = profile.role;
	rec.createdAt = profile.createdAt;
	rec.phone = profile.phone;

	UserId userId = db->createUser(rec);

	// createUser is expected to return a positive generated identifier.
	if (userId <= 0)
	{
		throw std::invalid_argument("createCustomerProfile: failed to create user");
	}

	// Return only fields needed for immediate authentication/session setup.
	AuthenticatedUserDTO authUser{};
	authUser.userId = userId;
	authUser.email = profile.email;
	authUser.fullName = profile.fullName;
	authUser.role = profile.role;

	return authUser;
}

CustomerDTO CustomerService::getCustomerProfile(UserId customerId)
{
	// Keep invalid IDs and missing users as separate error classes.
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

bool CustomerService::updateCustomerProfile(UserId id, CustomerProfileUpdate &update)
{
	// Customer must exist before partial updates are applied.
	if (!userExists(id))
		throw std::invalid_argument("updateCustomerProfile: invalid customerId");

	// Map only supplied optional fields into the DB update payload.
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
	// Hash generation is handled by caller; this method only persists the value.
	if (!userExists(customerId))
		throw std::invalid_argument("updateCustomerPasswordHash: invalid customerId");
	return db->updatePasswordHash(customerId, newHash);
}

// symptom forms

SymptomFormId CustomerService::createSymptomForm(const SymptomFormCreate &form)
{
	// Require valid ownership context and payload before writing form data.
	if (!userExists(form.customerId))
		throw std::invalid_argument("Invalid customerId.");
	else if (!vehicleExists(form.vehicleId))
		throw std::invalid_argument("Invalid vehicleId.");
	else if (!validator.validateSymptomForm(form))
		throw std::invalid_argument("Invalid symptom form.");

	// Persist only the fields represented by SymptomFormRecord.
	SymptomFormRecord rec{};
	rec.customerId = form.customerId;
	rec.vehicleId = form.vehicleId;
	rec.description = form.description;
	rec.severity = form.severity;
	return db->createSymptomForm(rec);
}

SymptomFormDTO CustomerService::getSymptomForm(SymptomFormId formId)
{
	if (!formExists(formId))
	{
		throw std::invalid_argument("getSymptomForm: invalid formId");
	}

	// Secondary lookup is defensive; normal flow should find the same record.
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

std::vector<SymptomFormDTO> CustomerService::listSymptomForms(UserId customerId)
{
	if (!userExists(customerId))
		throw std::invalid_argument("listSymptomForms: invalid customerId");

	// Explicit mapping keeps DTO output stable even if record fields evolve.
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

bool CustomerService::updateSymptomForm(SymptomFormId formId, const SymptomFormUpdate &updates)
{
	if (!formExists(formId))
		throw std::invalid_argument("updatteSymptomForm: invalid formid");

	// Local mapped copy is currently unused by persistence but keeps optional
	// field extraction explicit for future rule/audit expansion.
	SymptomFormRecord recUpdate{};
	if (updates.description.has_value())
		recUpdate.description = updates.description.value();
	if (updates.severity.has_value())
		recUpdate.severity = updates.severity.value();
	return db->updateSymptomForm(formId, updates);
}

bool CustomerService::deleteSymptomForm(SymptomFormId formId)
{
	// Invalid ids are rejected to avoid silent deletes on bad caller input.
	if (!formExists(formId))
		throw std::invalid_argument("deleteSymptomForm: invalid formId");
	return db->deleteSymptomForm(formId);
}

// appointments

AppointmentId CustomerService::requestAppointment(AppointmentCreate appointment)
{
	// Appointment creation requires payload validity plus concrete ownership/form
	// existence checks to prevent cross-user booking writes.
	if (!validator.validateAppointment(appointment) || !validateVehicleOwnership(appointment.customerId, appointment.vehicleId) || !formExists(appointment.formId))
		throw std::invalid_argument("requestAppointment: invalid appointment");

	// Map DTO fields directly to the record consumed by DatabaseManager.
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

	// Dedicated cancel path persists the reason while setting cancelled status.
	bool result = db->cancelAppointment(appointmentId, reason);
	return result;
}

AppointmentDTO CustomerService::getAppointment(AppointmentId appointmentId)
{
	// Explicitly separate input errors from missing-record errors.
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
	// Related entities are best-effort enrichments for list/detail rendering.
	if (customer.has_value())
	{
		dto.customerName = customer->name;
		dto.customerEmail = customer->email;
		dto.customerPhone = customer->phone;
	}

	auto vehicle = db->getVehicleById(appointment->vehicleId);
	// Keep a concise display label for appointment list views.
	if (vehicle.has_value())
	{
		dto.vehicleDescription = std::to_string(vehicle->year) + " " + vehicle->make + " " + vehicle->model;
	}

	if (appointment->symptomFormId > 0)
	{
		// Symptom details are optional enrichment; failures do not block core data.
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
	// Start from raw appointment rows and enrich each row like getAppointment.
	auto appointments = db->listAppointmentsForCustomer(customerId);
	std::vector<AppointmentDTO> dtos;

	// Keep this loop parallel to getAppointment mapping semantics.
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
			// Missing symptom form should not fail the whole list response.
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
	// Transition processing is role-aware and stateful, so validate all identity
	// prerequisites before applying any status logic.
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

	// Ownership is enforced per role: customers own customerId slots, mechanics
	// own mechanicId slots.
	if (!ownsAppointment)
	{
		throw std::runtime_error("applyAppointmentTransition: forbidden");
	}

	const AppointmentStatus currentStatus = appointment->status;

	// Customer transitions are intentionally narrower than mechanic transitions.
	if (isCustomerActor)
	{
		if (currentStatus == AppointmentStatus::RESCHEDULE_PROPOSED &&
				targetStatus == AppointmentStatus::SCHEDULED)
		{
			// Accepting a proposal may optionally override scheduledAt, and both
			// writes must succeed together.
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
			// Counter-proposals require an explicit replacement timestamp.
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
			// Cancellation reason is optional; when present, use the dedicated
			// cancellation path so reason text is persisted.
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
		// Mechanic acceptance supports optional schedule replacement and requires
		// atomic update when both time and status are involved.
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
		// Use reason-aware cancel API when note text is provided.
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
		// Proposing a new time is invalid without a concrete timestamp value.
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

// reviews

ReviewId CustomerService::submitReview(UserId customerId, const ReviewCreate &review)
{
	// Validation order is important: reject malformed input before job lookup, then
	// apply eligibility checks (ownership, completion, duplicate review).
	if (customerId <= 0)
		throw std::invalid_argument("submitReview: invalid customerId");
	if (review.jobId <= 0)
		throw std::invalid_argument("submitReview: invalid jobId");
	if (!validator.validateReview(review))
		throw std::invalid_argument("submitReview: invalid review");
	if (!canReviewJob(customerId, review.jobId))
		throw std::invalid_argument("submitReview: job is not eligible for review");

	auto job = db->getJobById(review.jobId);
	if (!job.has_value())
	{
		throw std::runtime_error("submitReview: job not found");
	}

	ReviewRecord rec{};
	// Mechanic identity is derived from the job to prevent payload spoofing.
	rec.customerId = customerId;
	rec.mechanicId = job->mechanicId;
	rec.jobId = review.jobId;
	rec.rating = review.rating;

	try
	{
		return db->createReview(rec);
	}
	catch (const std::exception &e)
	{
		throw std::invalid_argument(std::string("submitReview: ") + e.what());
	}
}

std::vector<ReviewDTO> CustomerService::listMyReviews(UserId customerId)
{
	if (customerId <= 0)
		throw std::invalid_argument("listMyReviews: invalid customerId");

	// Simple record-to-DTO projection for all reviews authored by customerId.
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
		dto.createdAt = reviewRec.createdAt;
		dtos.push_back(std::move(dto));
	}
	return dtos;
}
