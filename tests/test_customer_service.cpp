/**
 * @file test_customer_service.cpp
 * @brief Unit tests for CustomerService (GoogleTest).
 *
 * Covers: customer profiles, vehicles, symptom forms,
 *         appointments, and reviews.
 */
#include <gtest/gtest.h>
#include "../src/engine/DatabaseManager.h"
#include "../src/engine/CustomerService.h"
#include "../src/engine/RatingEngine.h"
#include "../src/engine/ProfitabilityEngine.h"
#include "../src/engine/DefaultCustomerValidator.h"
#include <cstdio>

/// @name Minimal stub implementations
/// @brief Required for linking — the real engine logic is not under test here.
/// @{

RatingEngine::RatingEngine(DatabaseManager &db, int recencyHalfLifeDays)
    : db(db), recencyHalfLifeDays(recencyHalfLifeDays) {}

int RatingEngine::compute(MechanicID) { return 0; }

double RatingEngine::getechanicScore(MechanicID) { return 0.0; }

ProfitabilityEngine::ProfitabilityEngine(DatabaseManager &db, int defaiultHourlyRate, double taxRate)
    : db(db), defaultHourlyRate(defaiultHourlyRate), taxRate(taxRate) {}

void ProfitabilityEngine::seTaxRate(double newTaxRate) { taxRate = newTaxRate; }

void ProfitabilityEngine::setDefaultHourlyRate(int newRate) { defaultHourlyRate = newRate; }

/// @}

/**
 * @class TestCustomerValidator
 * @brief Permissive validator for testing — always passes except
 *        validateVehicle, which requires a non-empty VIN and model.
 */
class TestCustomerValidator : public CustomerValidator
{
public:
  bool validateCustomerProfile(const CustomerCreate &) override { return true; }
  bool validateVehicle(const VehicleCreate &v) override
  {
    return !v.vin.empty() && !v.model.empty();
  }
  bool validateSymptomForm(const SymptomFormCreate &) override { return true; }
  bool validateReview(const ReviewCreate &) override { return true; }
  bool validateAppointment(const AppointmentCreate &) override { return true; }
};

/**
 * @class CustomerServiceTests
 * @brief GoogleTest fixture for CustomerService.
 *
 * Deletes the SQLite database file before each test so every case
 * starts with a clean, empty schema.  Provides convenience helpers
 * for creating the entities that most tests need.
 */
class CustomerServiceTests : public ::testing::Test
{
protected:
  /// @brief Remove the DB file so every test begins with a blank database.
  void SetUp() override
  {
    std::remove("torquedesk.db");
  }

  /// @name Factory helpers
  /// @{

  /**
   * @brief Insert a CUSTOMER user into the database.
   * @param db    Active DatabaseManager instance.
   * @param name  Display name (default "TestCustomer").
   * @param email Email address (default "cust@test.com").
   * @return The new user's UserId.
   */
  static UserId createTestCustomer(DatabaseManager &db,
                                   const std::string &name = "TestCustomer",
                                   const std::string &email = "cust@test.com")
  {
    UserRecord uc = {};
    uc.name = name;
    uc.email = email;
    uc.passwordHash = "pw";
    uc.role = UserRole::CUSTOMER;
    return db.createUser(uc);
  }

  /**
   * @brief Insert a MECHANIC user and populate their mechanic profile.
   * @param db    Active DatabaseManager instance.
   * @param name  Display name (default "TestMechanic").
   * @param email Email address (default "mech@test.com").
   * @return The new user's UserId.
   */
  static UserId createTestMechanic(DatabaseManager &db,
                                   const std::string &name = "TestMechanic",
                                   const std::string &email = "mech@test.com")
  {
    UserRecord uc = {};
    uc.name = name;
    uc.email = email;
    uc.passwordHash = "pw";
    uc.role = UserRole::MECHANIC;

    auto uid = db.createUser(uc);
    MechanicUpdate mu;
    mu.displayName = name;
    mu.shopName = std::string("TestShop");
    mu.hourlyRate = 100.0;
    mu.specialties = std::vector<std::string>{"BRAKES"};
    db.updateMechanicProfile(uid, mu);
    return uid;
  }

  /**
   * @brief Add a default vehicle via CustomerService.
   * @param svc    CustomerService instance.
   * @param custId Owner customer's UserId.
   * @return The new VehicleId.
   */
  static VehicleId createTestVehicle(CustomerService &svc, UserId custId)
  {
    VehicleCreate v;
    v.vin = "1HGCM82633A123456";
    v.make = "Toyota";
    v.model = "Camry";
    v.year = 2022;
    v.mileage = 10000;
    return svc.addVehicle(custId, v);
  }

  /**
   * @brief Create a default symptom form via CustomerService.
   * @param svc    CustomerService instance.
   * @param custId Customer who owns the form.
   * @param vehId  Vehicle the form describes.
   * @return The new SymptomFormId.
   */
  static SymptomFormId createTestSymptomForm(CustomerService &svc,
                                             UserId custId,
                                             VehicleId vehId)
  {
    SymptomFormCreate f;
    f.customerId = custId;
    f.vehicleId = vehId;
    f.description = "Rattle under hood";
    f.severity = 3;
    return svc.createSymptomForm(f);
  }

  /// @brief Return type for createTestAppointmentAndJob.
  struct ApptJob
  {
    AppointmentId apptId;
    JobId jobId;
  };

  /**
   * @brief Create an appointment via CustomerService and immediately
   *        spawn a job from it through DatabaseManager.
   * @param db     Active DatabaseManager instance.
   * @param svc    CustomerService instance.
   * @param custId Customer requesting the appointment.
   * @param mechId Mechanic assigned to the appointment.
   * @param vehId  Vehicle for the appointment.
   * @param formId Symptom form linked to the appointment.
   * @return ApptJob containing both the AppointmentId and JobId.
   */
  static ApptJob createTestAppointmentAndJob(DatabaseManager &db,
                                             CustomerService &svc,
                                             UserId custId,
                                             UserId mechId,
                                             VehicleId vehId,
                                             SymptomFormId formId)
  {
    AppointmentCreate ac;
    ac.customerId = custId;
    ac.mechanicId = mechId;
    ac.vehicleId = vehId;
    ac.formId = formId;
    ac.scheduledAt = "2026-06-01T10:00:00Z";
    ac.note = "Test appointment";
    auto apptId = svc.requestAppointment(ac);
    auto jobId = db.createJobFromAppointment(apptId);
    return {apptId, jobId};
  }

  /// @}
};

// =====================================================================
/// @name 1. Customer Profile Tests
/// @{
// =====================================================================

/// @brief Verify that getCustomerProfile returns correct fields for an existing customer.
TEST_F(CustomerServiceTests, GetCustomerProfile_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto id = createTestCustomer(db, "Alice", "alice@test.com");
  auto dto = svc.getCustomerProfile(id);

  EXPECT_EQ(dto.userId, id);
  EXPECT_EQ(dto.fullName, "Alice");
  EXPECT_EQ(dto.email, "alice@test.com");
}

/// @brief Verify that getCustomerProfile throws invalid_argument for IDs <= 0.
TEST_F(CustomerServiceTests, GetCustomerProfile_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.getCustomerProfile(0), std::invalid_argument);
  EXPECT_THROW(svc.getCustomerProfile(-1), std::invalid_argument);
}

/// @brief Verify that getCustomerProfile throws runtime_error for a non-existent user.
TEST_F(CustomerServiceTests, GetCustomerProfile_NotFound)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.getCustomerProfile(9999), std::runtime_error);
}

/// @brief Verify that updateCustomerProfile persists name and phone changes.
TEST_F(CustomerServiceTests, UpdateCustomerProfile_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto id = createTestCustomer(db, "Bob", "bob@test.com");

  CustomerProfileUpdate upd;
  upd.fullName = std::string("Robert");
  upd.phone = std::string("555-1234");
  EXPECT_TRUE(svc.updateCustomerProfile(id, upd));

  auto dto = svc.getCustomerProfile(id);
  EXPECT_EQ(dto.fullName, "Robert");
  EXPECT_EQ(dto.phone, "555-1234");
}

/// @brief Verify that updateCustomerProfile throws invalid_argument for ID 0.
TEST_F(CustomerServiceTests, UpdateCustomerProfile_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  CustomerProfileUpdate upd;
  upd.fullName = std::string("X");
  EXPECT_THROW(svc.updateCustomerProfile(0, upd), std::invalid_argument);
}

/// @brief Verify that deleteCustomerProfile removes the user so subsequent get throws.
TEST_F(CustomerServiceTests, DeleteCustomerProfile_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto id = createTestCustomer(db);
  EXPECT_TRUE(svc.deleteCustomerProfile(id));
  EXPECT_THROW(svc.getCustomerProfile(id), std::runtime_error);
}

/// @brief Verify that deleteCustomerProfile throws invalid_argument for ID 0.
TEST_F(CustomerServiceTests, DeleteCustomerProfile_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.deleteCustomerProfile(0), std::invalid_argument);
}

/// @brief Verify that updateCustomerPasswordHash succeeds for an existing customer.
TEST_F(CustomerServiceTests, UpdateCustomerPasswordHash_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto id = createTestCustomer(db);
  EXPECT_TRUE(svc.updateCustomerPasswordHash(id, "newhash123"));
}

/// @brief Verify that updateCustomerPasswordHash throws invalid_argument for ID 0.
TEST_F(CustomerServiceTests, UpdateCustomerPasswordHash_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.updateCustomerPasswordHash(0, "h"), std::invalid_argument);
}

/// @}

// =====================================================================
/// @name 2. Vehicle Tests
/// @{
// =====================================================================

/// @brief Verify that addVehicle returns a positive VehicleId on success.
TEST_F(CustomerServiceTests, AddVehicle_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  VehicleCreate vc;
  vc.vin = "VIN100";
  vc.make = "Honda";
  vc.model = "Civic";
  vc.year = 2021;
  vc.mileage = 20000;

  auto vid = svc.addVehicle(cid, vc);
  EXPECT_GT(vid, 0);
}

/// @brief Verify that addVehicle throws invalid_argument when VIN and model are empty.
TEST_F(CustomerServiceTests, AddVehicle_ValidationFail)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  VehicleCreate vc;
  vc.vin = "";
  vc.make = "Honda";
  vc.model = "";
  EXPECT_THROW(svc.addVehicle(cid, vc), std::invalid_argument);
}

/// @brief Verify that addVehicle throws invalid_argument for customer ID 0.
TEST_F(CustomerServiceTests, AddVehicle_InvalidCustomerId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  VehicleCreate vc;
  vc.vin = "VIN";
  vc.make = "X";
  vc.model = "Y";
  EXPECT_THROW(svc.addVehicle(0, vc), std::invalid_argument);
}

/// @brief Verify that getVehicle returns all fields correctly for an existing vehicle.
TEST_F(CustomerServiceTests, GetVehicle_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto vid = createTestVehicle(svc, cid);

  auto dto = svc.getVehicle(vid);
  EXPECT_EQ(dto.vehicleId, vid);
  EXPECT_EQ(dto.vin, "1HGCM82633A123456");
  EXPECT_EQ(dto.make, "Toyota");
  EXPECT_EQ(dto.model, "Camry");
  EXPECT_EQ(dto.year, 2022);
  EXPECT_EQ(dto.mileage, 10000);
}

/// @brief Verify that getVehicle throws invalid_argument for ID 0.
TEST_F(CustomerServiceTests, GetVehicle_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.getVehicle(0), std::invalid_argument);
}

/// @brief Verify that getVehicle throws runtime_error for a non-existent vehicle.
TEST_F(CustomerServiceTests, GetVehicle_NotFound)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.getVehicle(9999), std::runtime_error);
}

/// @brief Verify that listVehicles returns all vehicles belonging to a customer.
TEST_F(CustomerServiceTests, ListVehicles_Multiple)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  createTestVehicle(svc, cid);

  VehicleCreate v2;
  v2.vin = "VIN200";
  v2.make = "Ford";
  v2.model = "Focus";
  v2.year = 2019;
  v2.mileage = 40000;
  svc.addVehicle(cid, v2);

  auto list = svc.listVehicles(cid);
  EXPECT_EQ(list.size(), 2u);
}

/// @brief Verify that listVehicles returns an empty vector when no vehicles exist.
TEST_F(CustomerServiceTests, ListVehicles_Empty)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto list = svc.listVehicles(cid);
  EXPECT_TRUE(list.empty());
}

/// @brief Verify that listVehicles throws invalid_argument for ID 0.
TEST_F(CustomerServiceTests, ListVehicles_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.listVehicles(0), std::invalid_argument);
}

/// @brief Verify that updateVehicle persists make, model, and year changes.
TEST_F(CustomerServiceTests, UpdateVehicle_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto vid = createTestVehicle(svc, cid);

  VehicleUpdate upd;
  upd.customerId = cid;
  upd.make = std::string("Lexus");
  upd.model = std::string("IS");
  upd.year = 2023;

  EXPECT_TRUE(svc.updateVehicle(vid, upd));

  auto dto = svc.getVehicle(vid);
  EXPECT_EQ(dto.make, "Lexus");
  EXPECT_EQ(dto.model, "IS");
  EXPECT_EQ(dto.year, 2023);
}

/// @brief Verify that updateVehicle returns false for vehicle ID 0.
TEST_F(CustomerServiceTests, UpdateVehicle_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  VehicleUpdate upd;
  upd.make = std::string("X");
  EXPECT_FALSE(svc.updateVehicle(0, upd));
}

/// @brief Verify that removeVehicle deletes the vehicle so subsequent get throws.
TEST_F(CustomerServiceTests, RemoveVehicle_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto vid = createTestVehicle(svc, cid);

  EXPECT_TRUE(svc.removeVehicle(vid));
  EXPECT_THROW(svc.getVehicle(vid), std::runtime_error);
}

/// @brief Verify that removeVehicle returns false for vehicle ID 0.
TEST_F(CustomerServiceTests, RemoveVehicle_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_FALSE(svc.removeVehicle(0));
}

/// @}

// =====================================================================
/// @name 3. Symptom Form Tests
/// @{
// =====================================================================

/// @brief Verify that createSymptomForm returns a positive form ID.
TEST_F(CustomerServiceTests, CreateSymptomForm_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);
  EXPECT_GT(fid, 0);
}

/// @brief Verify that createSymptomForm throws invalid_argument when customerId is 0.
TEST_F(CustomerServiceTests, CreateSymptomForm_InvalidCustomerId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  SymptomFormCreate f;
  f.customerId = 0;
  f.vehicleId = 1;
  f.description = "X";
  f.severity = 2;
  EXPECT_THROW(svc.createSymptomForm(f), std::invalid_argument);
}

/// @brief Verify that createSymptomForm throws invalid_argument when vehicleId is 0.
TEST_F(CustomerServiceTests, CreateSymptomForm_InvalidVehicleId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  SymptomFormCreate f;
  f.customerId = 1;
  f.vehicleId = 0;
  f.description = "X";
  f.severity = 2;
  EXPECT_THROW(svc.createSymptomForm(f), std::invalid_argument);
}

/// @brief Verify that getSymptomForm returns all stored fields correctly.
TEST_F(CustomerServiceTests, GetSymptomForm_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  auto dto = svc.getSymptomForm(fid);
  EXPECT_EQ(dto.formId, fid);
  EXPECT_EQ(dto.customerId, cid);
  EXPECT_EQ(dto.vehicleId, vid);
  EXPECT_EQ(dto.description, "Rattle under hood");
  EXPECT_EQ(dto.severity, 3);
}

/// @brief Verify that getSymptomForm throws invalid_argument for form ID 0.
TEST_F(CustomerServiceTests, GetSymptomForm_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.getSymptomForm(0), std::invalid_argument);
}

/// @brief Verify that listSymptomForms returns all forms belonging to a customer.
TEST_F(CustomerServiceTests, ListSymptomForms_Multiple)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto vid = createTestVehicle(svc, cid);
  createTestSymptomForm(svc, cid, vid);

  SymptomFormCreate f2;
  f2.customerId = cid;
  f2.vehicleId = vid;
  f2.description = "Steering vibration";
  f2.severity = 2;
  svc.createSymptomForm(f2);

  auto list = svc.listSymptomForms(cid);
  EXPECT_EQ(list.size(), 2u);
}

/// @brief Verify that listSymptomForms returns an empty vector when none exist.
TEST_F(CustomerServiceTests, ListSymptomForms_Empty)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto list = svc.listSymptomForms(cid);
  EXPECT_TRUE(list.empty());
}

/// @brief Verify that listSymptomForms throws invalid_argument for ID 0.
TEST_F(CustomerServiceTests, ListSymptomForms_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.listSymptomForms(0), std::invalid_argument);
}

/// @brief Verify that updateSymptomForm persists description and severity changes.
TEST_F(CustomerServiceTests, UpdateSymptomForm_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  SymptomFormUpdate upd;
  upd.description = std::string("Updated description");
  upd.severity = 5;
  EXPECT_TRUE(svc.updateSymptomForm(fid, upd));

  auto dto = svc.getSymptomForm(fid);
  EXPECT_EQ(dto.description, "Updated description");
  EXPECT_EQ(dto.severity, 5);
}

/// @brief Verify that updateSymptomForm throws invalid_argument for form ID 0.
TEST_F(CustomerServiceTests, UpdateSymptomForm_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  SymptomFormUpdate upd;
  upd.description = std::string("X");
  EXPECT_THROW(svc.updateSymptomForm(0, upd), std::invalid_argument);
}

/// @brief Verify that deleteSymptomForm removes the form so listSymptomForms is empty.
TEST_F(CustomerServiceTests, DeleteSymptomForm_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  EXPECT_TRUE(svc.deleteSymptomForm(fid));

  auto list = svc.listSymptomForms(cid);
  EXPECT_TRUE(list.empty());
}

/// @brief Verify that deleteSymptomForm throws invalid_argument for form ID 0.
TEST_F(CustomerServiceTests, DeleteSymptomForm_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.deleteSymptomForm(0), std::invalid_argument);
}

// =====================================================================
/// @name 4. Appointment Tests
/// @{
// =====================================================================

/// @brief Verify that requestAppointment returns a positive AppointmentId.
TEST_F(CustomerServiceTests, RequestAppointment_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto mid = createTestMechanic(db);
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac;
  ac.customerId = cid;
  ac.mechanicId = mid;
  ac.vehicleId = vid;
  ac.formId = fid;
  ac.scheduledAt = "2026-07-01T09:00:00Z";
  ac.note = "Oil change";

  auto aid = svc.requestAppointment(ac);
  EXPECT_GT(aid, 0);
}

/// @brief Verify that getAppointment returns correct fields including REQUESTED status.
TEST_F(CustomerServiceTests, GetAppointment_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "Cust", "c@t.com");
  auto mid = createTestMechanic(db, "Mech", "m@t.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac;
  ac.customerId = cid;
  ac.mechanicId = mid;
  ac.vehicleId = vid;
  ac.formId = fid;
  ac.scheduledAt = "2026-07-01T09:00:00Z";
  ac.note = "Brakes";
  auto aid = svc.requestAppointment(ac);

  auto dto = svc.getAppointment(aid);
  EXPECT_EQ(dto.appointmentId, aid);
  EXPECT_EQ(dto.customerId, cid);
  EXPECT_EQ(dto.mechanicId, mid);
  EXPECT_EQ(dto.note, "Brakes");
  EXPECT_EQ(dto.status, AppointmentStatus::REQUESTED);
}

/// @brief Verify that getAppointment throws invalid_argument for ID 0.
TEST_F(CustomerServiceTests, GetAppointment_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.getAppointment(0), std::invalid_argument);
}

/// @brief Verify that getAppointment throws runtime_error for a non-existent appointment.
TEST_F(CustomerServiceTests, GetAppointment_NotFound)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.getAppointment(9999), std::runtime_error);
}

/// @brief Verify that listAppointments returns all appointments for a customer.
TEST_F(CustomerServiceTests, ListAppointments_Multiple)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "C", "c@t.com");
  auto mid = createTestMechanic(db, "M", "m@t.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac1;
  ac1.customerId = cid;
  ac1.mechanicId = mid;
  ac1.vehicleId = vid;
  ac1.formId = fid;
  ac1.scheduledAt = "2026-07-01T09:00:00Z";
  ac1.note = "A";
  svc.requestAppointment(ac1);

  AppointmentCreate ac2;
  ac2.customerId = cid;
  ac2.mechanicId = mid;
  ac2.vehicleId = vid;
  ac2.formId = fid;
  ac2.scheduledAt = "2026-07-02T09:00:00Z";
  ac2.note = "B";
  svc.requestAppointment(ac2);

  auto list = svc.listAppointments(cid);
  EXPECT_EQ(list.size(), 2u);
}

/// @brief Verify that listAppointments returns an empty vector when none exist.
TEST_F(CustomerServiceTests, ListAppointments_Empty)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto list = svc.listAppointments(cid);
  EXPECT_TRUE(list.empty());
}

/// @brief Verify that updateAppointmentStatus changes status from REQUESTED to CONFIRMED.
TEST_F(CustomerServiceTests, UpdateAppointmentStatus_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "C2", "c2@t.com");
  auto mid = createTestMechanic(db, "M2", "m2@t.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac;
  ac.customerId = cid;
  ac.mechanicId = mid;
  ac.vehicleId = vid;
  ac.formId = fid;
  ac.scheduledAt = "2026-07-01T09:00:00Z";
  ac.note = "N";
  auto aid = svc.requestAppointment(ac);

  EXPECT_TRUE(svc.updateAppointmentStatus(aid, AppointmentStatus::CONFIRMED));

  auto dto = svc.getAppointment(aid);
  EXPECT_EQ(dto.status, AppointmentStatus::CONFIRMED);
}

/// @brief Verify that updateAppointmentStatus throws invalid_argument for ID 0.
TEST_F(CustomerServiceTests, UpdateAppointmentStatus_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.updateAppointmentStatus(0, AppointmentStatus::CONFIRMED),
               std::invalid_argument);
}

/// @brief Verify that a mechanic can propose a new time from SCHEDULED.
TEST_F(CustomerServiceTests, ApplyAppointmentTransition_MechanicProposesReschedule)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "TC", "tc@test.com");
  auto mid = createTestMechanic(db, "TM", "tm@test.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac;
  ac.customerId = cid;
  ac.mechanicId = mid;
  ac.vehicleId = vid;
  ac.formId = fid;
  ac.scheduledAt = "2026-07-01T09:00:00Z";
  ac.note = "N";
  auto aid = svc.requestAppointment(ac);

  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC, AppointmentStatus::SCHEDULED));

  const std::string proposed = "2026-07-03T13:30:00Z";
  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC,
      AppointmentStatus::RESCHEDULE_PROPOSED, proposed,
      std::string("Can we move this to afternoon?")));

  auto dto = svc.getAppointment(aid);
  EXPECT_EQ(dto.status, AppointmentStatus::RESCHEDULE_PROPOSED);
  EXPECT_EQ(dto.scheduledAt, proposed);
}

/// @brief Verify that a mechanic can propose a new time directly from REQUESTED.
TEST_F(CustomerServiceTests, ApplyAppointmentTransition_MechanicProposesRescheduleFromRequested)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "TR", "tr@test.com");
  auto mid = createTestMechanic(db, "MR", "mr@test.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac;
  ac.customerId = cid;
  ac.mechanicId = mid;
  ac.vehicleId = vid;
  ac.formId = fid;
  ac.scheduledAt = "2026-07-01T09:00:00Z";
  ac.note = "N";
  auto aid = svc.requestAppointment(ac);

  const std::string proposed = "2026-07-02T12:00:00Z";
  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC,
      AppointmentStatus::RESCHEDULE_PROPOSED, proposed,
      std::string("Can we move this to noon?")));

  auto dto = svc.getAppointment(aid);
  EXPECT_EQ(dto.status, AppointmentStatus::RESCHEDULE_PROPOSED);
  EXPECT_EQ(dto.scheduledAt, proposed);
}

/// @brief Verify that customer can accept a pending reschedule proposal.
TEST_F(CustomerServiceTests, ApplyAppointmentTransition_CustomerAcceptsReschedule)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "AC", "ac@test.com");
  auto mid = createTestMechanic(db, "AM", "am@test.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac;
  ac.customerId = cid;
  ac.mechanicId = mid;
  ac.vehicleId = vid;
  ac.formId = fid;
  ac.scheduledAt = "2026-07-01T09:00:00Z";
  ac.note = "N";
  auto aid = svc.requestAppointment(ac);

  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC, AppointmentStatus::SCHEDULED));
  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC,
      AppointmentStatus::RESCHEDULE_PROPOSED,
      std::string("2026-07-04T15:00:00Z")));

  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, cid, UserRole::CUSTOMER, AppointmentStatus::SCHEDULED));

  auto dto = svc.getAppointment(aid);
  EXPECT_EQ(dto.status, AppointmentStatus::SCHEDULED);
    EXPECT_EQ(dto.scheduledAt, "2026-07-04T15:00:00Z");
}

/// @brief Verify that customer can counter-propose a new time while a proposal is pending.
TEST_F(CustomerServiceTests, ApplyAppointmentTransition_CustomerCounterProposesReschedule)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "CC", "cc@test.com");
  auto mid = createTestMechanic(db, "CM", "cm@test.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac;
  ac.customerId = cid;
  ac.mechanicId = mid;
  ac.vehicleId = vid;
  ac.formId = fid;
  ac.scheduledAt = "2026-07-01T09:00:00Z";
  ac.note = "N";
  auto aid = svc.requestAppointment(ac);

  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC, AppointmentStatus::SCHEDULED));
  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC,
      AppointmentStatus::RESCHEDULE_PROPOSED,
      std::string("2026-07-04T15:00:00Z")));

  const std::string customerProposal = "2026-07-05T11:30:00Z";
  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, cid, UserRole::CUSTOMER,
      AppointmentStatus::RESCHEDULE_PROPOSED,
      customerProposal));

  auto dto = svc.getAppointment(aid);
  EXPECT_EQ(dto.status, AppointmentStatus::RESCHEDULE_PROPOSED);
  EXPECT_EQ(dto.scheduledAt, customerProposal);
}

/// @brief Verify that mechanic can accept a customer counter-proposal.
TEST_F(CustomerServiceTests, ApplyAppointmentTransition_MechanicAcceptsCustomerCounterProposal)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "MC", "mc@test.com");
  auto mid = createTestMechanic(db, "MM", "mm@test.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac;
  ac.customerId = cid;
  ac.mechanicId = mid;
  ac.vehicleId = vid;
  ac.formId = fid;
  ac.scheduledAt = "2026-07-01T09:00:00Z";
  ac.note = "N";
  auto aid = svc.requestAppointment(ac);

  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC, AppointmentStatus::SCHEDULED));
  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC,
      AppointmentStatus::RESCHEDULE_PROPOSED,
      std::string("2026-07-04T15:00:00Z")));
  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, cid, UserRole::CUSTOMER,
      AppointmentStatus::RESCHEDULE_PROPOSED,
      std::string("2026-07-05T11:30:00Z")));

  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC,
      AppointmentStatus::SCHEDULED));

  auto dto = svc.getAppointment(aid);
  EXPECT_EQ(dto.status, AppointmentStatus::SCHEDULED);
  EXPECT_EQ(dto.scheduledAt, "2026-07-05T11:30:00Z");
}

/// @brief Verify that customer cannot accept unless a proposal is pending.
TEST_F(CustomerServiceTests, ApplyAppointmentTransition_CustomerAcceptIllegalState)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "IC", "ic@test.com");
  auto mid = createTestMechanic(db, "IM", "im@test.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac;
  ac.customerId = cid;
  ac.mechanicId = mid;
  ac.vehicleId = vid;
  ac.formId = fid;
  ac.scheduledAt = "2026-07-01T09:00:00Z";
  ac.note = "N";
  auto aid = svc.requestAppointment(ac);

  EXPECT_THROW(
      svc.applyAppointmentTransition(
          aid, cid, UserRole::CUSTOMER, AppointmentStatus::SCHEDULED),
      std::invalid_argument);
}

/// @brief Verify that non-owner customer cannot accept another customer's proposal.
TEST_F(CustomerServiceTests, ApplyAppointmentTransition_CustomerForbiddenOnOthersAppointment)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "OC", "oc@test.com");
  auto otherCid = createTestCustomer(db, "OtherC", "otherc@test.com");
  auto mid = createTestMechanic(db, "OM", "om@test.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);

  AppointmentCreate ac;
  ac.customerId = cid;
  ac.mechanicId = mid;
  ac.vehicleId = vid;
  ac.formId = fid;
  ac.scheduledAt = "2026-07-01T09:00:00Z";
  ac.note = "N";
  auto aid = svc.requestAppointment(ac);

  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC, AppointmentStatus::SCHEDULED));
  ASSERT_TRUE(svc.applyAppointmentTransition(
      aid, mid, UserRole::MECHANIC,
      AppointmentStatus::RESCHEDULE_PROPOSED,
      std::string("2026-07-05T11:15:00Z")));

  EXPECT_THROW(
      svc.applyAppointmentTransition(
          aid, otherCid, UserRole::CUSTOMER, AppointmentStatus::SCHEDULED),
      std::runtime_error);
}

/// @}

// =====================================================================
/// @name 5. Job Listing Tests
/// @{
// =====================================================================

/// @brief Verify that listJobs returns jobs linked to the customer.
TEST_F(CustomerServiceTests, ListJobs_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "JC", "jc@test.com");
  auto mid = createTestMechanic(db, "JM", "jm@test.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);
  auto [apptId, jobId] = createTestAppointmentAndJob(db, svc, cid, mid, vid, fid);
  (void)apptId;

  auto jobs = svc.listJobs(cid);
  ASSERT_EQ(jobs.size(), 1u);
  EXPECT_EQ(jobs[0].jobId, jobId);
  EXPECT_EQ(jobs[0].customerId, cid);
  EXPECT_EQ(jobs[0].mechanicId, mid);
}

/// @brief Verify that listJobs returns empty when customer has no jobs.
TEST_F(CustomerServiceTests, ListJobs_Empty)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "JCE", "jce@test.com");
  auto jobs = svc.listJobs(cid);
  EXPECT_TRUE(jobs.empty());
}

/// @brief Verify that listJobs only returns jobs owned by the requested customer.
TEST_F(CustomerServiceTests, ListJobs_FilteredByCustomer)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid1 = createTestCustomer(db, "J1", "j1@test.com");
  auto cid2 = createTestCustomer(db, "J2", "j2@test.com");
  auto mid = createTestMechanic(db, "JM2", "jm2@test.com");

  auto v1 = createTestVehicle(svc, cid1);
  auto f1 = createTestSymptomForm(svc, cid1, v1);
  auto [appt1, job1] = createTestAppointmentAndJob(db, svc, cid1, mid, v1, f1);
  (void)appt1;

  VehicleCreate v2Create;
  v2Create.vin = "TESTVIN002";
  v2Create.make = "Honda";
  v2Create.model = "Accord";
  v2Create.year = 2021;
  v2Create.mileage = 22000;
  auto v2 = svc.addVehicle(cid2, v2Create);
  auto f2 = createTestSymptomForm(svc, cid2, v2);
  auto [appt2, job2] = createTestAppointmentAndJob(db, svc, cid2, mid, v2, f2);
  (void)appt2;

  auto jobsForCid1 = svc.listJobs(cid1);
  ASSERT_EQ(jobsForCid1.size(), 1u);
  EXPECT_EQ(jobsForCid1[0].jobId, job1);
  EXPECT_EQ(jobsForCid1[0].customerId, cid1);

  auto jobsForCid2 = svc.listJobs(cid2);
  ASSERT_EQ(jobsForCid2.size(), 1u);
  EXPECT_EQ(jobsForCid2[0].jobId, job2);
  EXPECT_EQ(jobsForCid2[0].customerId, cid2);
}

/// @}

// =====================================================================
/// @name 6. Review Tests
/// @{
// =====================================================================

/// @brief Verify that submitReview returns a positive ReviewId after full job setup.
TEST_F(CustomerServiceTests, SubmitReview_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "RC", "rc@t.com");
  auto mid = createTestMechanic(db, "RM", "rm@t.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);
  auto [apptId, jobId] = createTestAppointmentAndJob(db, svc, cid, mid, vid, fid);
  (void)apptId;
  EXPECT_TRUE(db.markJobComplete(jobId));

  ReviewCreate rc;
  rc.jobId = jobId;
  rc.rating = 5.0;

  auto rid = svc.submitReview(cid, rc);
  EXPECT_GT(rid, 0);
}

/// @brief Verify that listMyReviews returns a review with the correct rating.
TEST_F(CustomerServiceTests, ListMyReviews_HappyPath)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "LR", "lr@t.com");
  auto mid = createTestMechanic(db, "LM", "lm@t.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);
  auto [apptId, jobId] = createTestAppointmentAndJob(db, svc, cid, mid, vid, fid);
  (void)apptId;
  EXPECT_TRUE(db.markJobComplete(jobId));

  ReviewCreate rc;
  rc.jobId = jobId;
  rc.rating = 4.0;
  svc.submitReview(cid, rc);

  auto list = svc.listMyReviews(cid);
  ASSERT_EQ(list.size(), 1u);
  EXPECT_DOUBLE_EQ(list[0].rating, 4.0);
  EXPECT_EQ(list[0].customerId, cid);
}

/// @brief Verify that listMyReviews returns an empty vector when no reviews exist.
TEST_F(CustomerServiceTests, ListMyReviews_Empty)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db);
  auto list = svc.listMyReviews(cid);
  EXPECT_TRUE(list.empty());
}

/// @brief Verify that listMyReviews throws invalid_argument for ID 0.
TEST_F(CustomerServiceTests, ListMyReviews_InvalidId)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  EXPECT_THROW(svc.listMyReviews(0), std::invalid_argument);
}

/// @brief Verify that a job cannot be reviewed before it is completed.
TEST_F(CustomerServiceTests, SubmitReview_RejectsIncompleteJob)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "DR", "dr@t.com");
  auto mid = createTestMechanic(db, "DM", "dm@t.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);
  auto [apptId, jobId] = createTestAppointmentAndJob(db, svc, cid, mid, vid, fid);
  (void)apptId;

  ReviewCreate rc;
  rc.jobId = jobId;
  rc.rating = 3.0;

  EXPECT_THROW(svc.submitReview(cid, rc), std::invalid_argument);
}

/// @brief Verify duplicate reviews for the same job are rejected.
TEST_F(CustomerServiceTests, SubmitReview_RejectsDuplicateForSameJob)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "DR", "dr@t.com");
  auto mid = createTestMechanic(db, "DM", "dm@t.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);
  auto [apptId, jobId] = createTestAppointmentAndJob(db, svc, cid, mid, vid, fid);
  (void)apptId;
  EXPECT_TRUE(db.markJobComplete(jobId));

  ReviewCreate rc;
  rc.jobId = jobId;
  rc.rating = 3.0;

  auto rid = svc.submitReview(cid, rc);
  EXPECT_GT(rid, 0);
  EXPECT_THROW(svc.submitReview(cid, rc), std::invalid_argument);
}

/// @brief Verify a customer cannot review someone else's completed job.
TEST_F(CustomerServiceTests, SubmitReview_RejectsWrongCustomer)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  TestCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto ownerId = createTestCustomer(db, "Owner", "owner@test.com");
  auto otherCustomerId = createTestCustomer(db, "Other", "other@test.com");
  auto mid = createTestMechanic(db, "DM", "dm2@t.com");
  auto vid = createTestVehicle(svc, ownerId);
  auto fid = createTestSymptomForm(svc, ownerId, vid);
  auto [apptId, jobId] = createTestAppointmentAndJob(db, svc, ownerId, mid, vid, fid);
  (void)apptId;
  EXPECT_TRUE(db.markJobComplete(jobId));

  ReviewCreate rc;
  rc.jobId = jobId;
  rc.rating = 4.0;

  EXPECT_THROW(svc.submitReview(otherCustomerId, rc), std::invalid_argument);
}

/// @brief Verify default validator enforces whole-star rating values.
TEST_F(CustomerServiceTests, SubmitReview_RejectsNonIntegerRating)
{
  DatabaseManager db;
  RatingEngine r(db, 30);
  ProfitabilityEngine p(db, 100, 0.13);
  DefaultCustomerValidator v;
  CustomerService svc(&db, r, p, v);

  auto cid = createTestCustomer(db, "HV", "hv@t.com");
  auto mid = createTestMechanic(db, "HM", "hm@t.com");
  auto vid = createTestVehicle(svc, cid);
  auto fid = createTestSymptomForm(svc, cid, vid);
  auto [apptId, jobId] = createTestAppointmentAndJob(db, svc, cid, mid, vid, fid);
  (void)apptId;
  EXPECT_TRUE(db.markJobComplete(jobId));

  ReviewCreate rc;
  rc.jobId = jobId;
  rc.rating = 4.2;

  EXPECT_THROW(svc.submitReview(cid, rc), std::invalid_argument);

  rc.rating = 4.5;
  EXPECT_THROW(svc.submitReview(cid, rc), std::invalid_argument);

  rc.rating = 4.0;
  EXPECT_GT(svc.submitReview(cid, rc), 0);
}

/// @}
