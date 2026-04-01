/**
 * @file DatabaseManager.cpp
 * @brief SQLite database implementation — schema creation, CRUD for all
 *        entities (users, vehicles, symptom forms, mechanics, appointments,
 *        jobs, job notes, reviews).
 */
#include "DatabaseManager.h"
#include <nlohmann/json.hpp>
#include <sodium.h>
#include <iostream>
#include <chrono>
#include <ctime>
#include <stdexcept>
#include <algorithm>

using json = nlohmann::json;

// generates current UTC timestamp as ISO string
static std::string nowISO()
{
    std::time_t t = std::time(nullptr);
    std::tm tm = *std::gmtime(&t);
    char buffer[30];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return std::string(buffer);
}

// ---- Schema helpers — each creates one table + indexes if missing ----
static void ensureCustomersSchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS customers ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "name TEXT, "
        "email TEXT NOT NULL UNIQUE, "
        "phone TEXT, "
        "password TEXT NOT NULL, "
        "role INTEGER NOT NULL CHECK(role IN (0, 1)), "
        "createdAt TEXT NOT NULL DEFAULT (datetime('now')))");

    // If the DB already exists from an older schema version, SQLite will not
    // add new columns automatically because this is `CREATE TABLE IF NOT EXISTS`.
    // Add any missing columns that current code expects.
    auto tryAddColumn = [&](const std::string &sql)
    {
        try
        {
            db.exec(sql);
        }
        catch (...)
        {
            // Ignore failures (e.g. duplicate column name, unsupported ALTER, etc.).
            // If a required column is still missing, the signup endpoint will surface it.
        }
    };

    tryAddColumn("ALTER TABLE customers ADD COLUMN name TEXT DEFAULT ''");
    tryAddColumn("ALTER TABLE customers ADD COLUMN phone TEXT DEFAULT ''");
    tryAddColumn("ALTER TABLE customers ADD COLUMN password TEXT");
    tryAddColumn("ALTER TABLE customers ADD COLUMN role INTEGER DEFAULT 0");
    tryAddColumn(
        "ALTER TABLE customers ADD COLUMN createdAt TEXT DEFAULT (datetime('now'))");
    tryAddColumn("ALTER TABLE customers ADD COLUMN email TEXT");
}

static void ensureVehiclesSchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS vehicles ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "ownerUserId INTEGER NOT NULL, "
        "vin TEXT NOT NULL UNIQUE, "
        "make TEXT, "
        "model TEXT NOT NULL, "
        "year INTEGER, "
        "mileage INTEGER NOT NULL DEFAULT 0 CHECK(mileage >= 0), "
        "createdAt TEXT NOT NULL DEFAULT (datetime('now')), "
        "FOREIGN KEY(ownerUserId) REFERENCES customers(id) ON DELETE CASCADE ON UPDATE CASCADE)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_vehicles_owner ON vehicles(ownerUserId)");
}

static void ensureSymptomFormsSchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS symptom_forms ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "customerId INTEGER NOT NULL, "
        "vehicleId INTEGER NOT NULL, "
        "description TEXT NOT NULL, "
        "severity INTEGER NOT NULL CHECK(severity BETWEEN 1 AND 5), "
        "createdAt TEXT NOT NULL DEFAULT (datetime('now')), "
        "FOREIGN KEY(customerId) REFERENCES customers(id) ON DELETE CASCADE ON UPDATE CASCADE, "
        "FOREIGN KEY(vehicleId) REFERENCES vehicles(id) ON DELETE CASCADE ON UPDATE CASCADE)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_symptom_forms_customer ON symptom_forms(customerId)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_symptom_forms_vehicle ON symptom_forms(vehicleId)");
}

static void ensureMechanicsSchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS mechanics ("
        "id INTEGER PRIMARY KEY, "
        "userId INTEGER NOT NULL UNIQUE, "
        "displayName TEXT, "
        "shopName TEXT, "
        "hourlyRate REAL NOT NULL DEFAULT 0 CHECK(hourlyRate >= 0), "
        "specialties TEXT, "
        "FOREIGN KEY(userId) REFERENCES customers(id) ON DELETE CASCADE ON UPDATE CASCADE)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_mechanics_user ON mechanics(userId)");
}

static void ensureMechanicAvailabilitySchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS mechanic_availability ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "mechanicId INTEGER NOT NULL, "
        "start TEXT NOT NULL, "
        "end TEXT NOT NULL, "
        "FOREIGN KEY(mechanicId) REFERENCES mechanics(id) ON DELETE CASCADE ON UPDATE CASCADE, "
        "UNIQUE(mechanicId, start, end))");
    db.exec("CREATE INDEX IF NOT EXISTS idx_mech_avail_mechanic_start_end ON mechanic_availability(mechanicId, start, end)");
}

static void ensureJobsSchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS jobs ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "appointmentId INTEGER NOT NULL UNIQUE, "
        "mechanicId INTEGER NOT NULL, "
        "customerId INTEGER NOT NULL, "
        "vehicleId INTEGER NOT NULL, "
        "stage INTEGER NOT NULL DEFAULT 0 CHECK(stage BETWEEN 0 AND 5), "
        "percentComplete INTEGER NOT NULL DEFAULT 0 CHECK(percentComplete BETWEEN -1 AND 100), "
        "updatedAt TEXT NOT NULL DEFAULT (datetime('now')), "
        "startedAt TEXT, "
        "completedAt TEXT, "
        "FOREIGN KEY(appointmentId) REFERENCES appointments(id) ON DELETE CASCADE ON UPDATE CASCADE, "
        "FOREIGN KEY(mechanicId) REFERENCES mechanics(id) ON DELETE RESTRICT ON UPDATE CASCADE, "
        "FOREIGN KEY(customerId) REFERENCES customers(id) ON DELETE RESTRICT ON UPDATE CASCADE, "
        "FOREIGN KEY(vehicleId) REFERENCES vehicles(id) ON DELETE RESTRICT ON UPDATE CASCADE)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_jobs_mechanic ON jobs(mechanicId)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_jobs_customer ON jobs(customerId)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_jobs_vehicle ON jobs(vehicleId)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_jobs_stage ON jobs(stage)");
}

static void ensureJobNotesSchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS job_notes ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "jobId INTEGER NOT NULL, "
        "type TEXT NOT NULL DEFAULT 'update', "
        "text TEXT NOT NULL, "
        "createdAt TEXT NOT NULL DEFAULT (datetime('now')), "
        "FOREIGN KEY(jobId) REFERENCES jobs(id) ON DELETE CASCADE ON UPDATE CASCADE)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_job_notes_job ON job_notes(jobId)");
}

static bool appointmentsSchemaSupportsRescheduleProposed(SQLite::Database &db)
{
    SQLite::Statement stmt(
        db,
        "SELECT sql FROM sqlite_master WHERE type = 'table' AND name = 'appointments'");
    if (!stmt.executeStep() || stmt.getColumn(0).isNull())
    {
        return true;
    }

    const std::string schemaSql = stmt.getColumn(0).getText();
    return schemaSql.find("CHECK(status BETWEEN 0 AND 6)") != std::string::npos;
}

static void migrateAppointmentsSchemaForRescheduleProposed(SQLite::Database &db)
{
    if (appointmentsSchemaSupportsRescheduleProposed(db))
    {
        return;
    }

    db.exec("PRAGMA foreign_keys = OFF");
    db.exec("BEGIN TRANSACTION");
    try
    {
        db.exec("ALTER TABLE appointments RENAME TO appointments_old");
        db.exec(
            "CREATE TABLE appointments ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "customerId INTEGER NOT NULL, "
            "mechanicId INTEGER NOT NULL, "
            "vehicleId INTEGER NOT NULL, "
            "symptomFormId INTEGER, "
            "scheduledAt TEXT NOT NULL, "
            "status INTEGER NOT NULL DEFAULT 0 CHECK(status BETWEEN 0 AND 6), "
            "note TEXT, "
            "createdAt TEXT NOT NULL DEFAULT (datetime('now')), "
            "FOREIGN KEY(customerId) REFERENCES customers(id) ON DELETE RESTRICT ON UPDATE CASCADE, "
            "FOREIGN KEY(mechanicId) REFERENCES mechanics(id) ON DELETE RESTRICT ON UPDATE CASCADE, "
            "FOREIGN KEY(vehicleId) REFERENCES vehicles(id) ON DELETE RESTRICT ON UPDATE CASCADE, "
            "FOREIGN KEY(symptomFormId) REFERENCES symptom_forms(id) ON DELETE SET NULL ON UPDATE CASCADE)");

        db.exec(
            "INSERT INTO appointments (id, customerId, mechanicId, vehicleId, symptomFormId, scheduledAt, status, note, createdAt) "
            "SELECT id, customerId, mechanicId, vehicleId, symptomFormId, scheduledAt, status, note, createdAt "
            "FROM appointments_old");

        db.exec("DROP TABLE appointments_old");

        db.exec("CREATE INDEX IF NOT EXISTS idx_appointments_customer ON appointments(customerId)");
        db.exec("CREATE INDEX IF NOT EXISTS idx_appointments_mechanic ON appointments(mechanicId)");
        db.exec("CREATE INDEX IF NOT EXISTS idx_appointments_vehicle ON appointments(vehicleId)");
        db.exec("CREATE INDEX IF NOT EXISTS idx_appointments_symptom_form ON appointments(symptomFormId)");
        db.exec("CREATE INDEX IF NOT EXISTS idx_appointments_scheduled_at ON appointments(scheduledAt)");

        db.exec("COMMIT");
    }
    catch (...)
    {
        try
        {
            db.exec("ROLLBACK");
        }
        catch (...)
        {
        }
        db.exec("PRAGMA foreign_keys = ON");
        throw;
    }

    db.exec("PRAGMA foreign_keys = ON");
}

static void ensureAppointmentsSchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS appointments ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "customerId INTEGER NOT NULL, "
        "mechanicId INTEGER NOT NULL, "
        "vehicleId INTEGER NOT NULL, "
        "symptomFormId INTEGER, "
        "scheduledAt TEXT NOT NULL, "
        "status INTEGER NOT NULL DEFAULT 0 CHECK(status BETWEEN 0 AND 6), "
        "note TEXT, "
        "createdAt TEXT NOT NULL DEFAULT (datetime('now')), "
        "FOREIGN KEY(customerId) REFERENCES customers(id) ON DELETE RESTRICT ON UPDATE CASCADE, "
        "FOREIGN KEY(mechanicId) REFERENCES mechanics(id) ON DELETE RESTRICT ON UPDATE CASCADE, "
        "FOREIGN KEY(vehicleId) REFERENCES vehicles(id) ON DELETE RESTRICT ON UPDATE CASCADE, "
        "FOREIGN KEY(symptomFormId) REFERENCES symptom_forms(id) ON DELETE SET NULL ON UPDATE CASCADE)");

    migrateAppointmentsSchemaForRescheduleProposed(db);

    db.exec("CREATE INDEX IF NOT EXISTS idx_appointments_customer ON appointments(customerId)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_appointments_mechanic ON appointments(mechanicId)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_appointments_vehicle ON appointments(vehicleId)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_appointments_symptom_form ON appointments(symptomFormId)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_appointments_scheduled_at ON appointments(scheduledAt)");
}

static void ensureReviewsSchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS reviews ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "jobId INTEGER NOT NULL UNIQUE, "
        "customerId INTEGER NOT NULL, "
        "mechanicId INTEGER NOT NULL, "
        "rating INTEGER NOT NULL CHECK(rating BETWEEN 1 AND 5), "
        "comment TEXT, "
        "createdAt TEXT NOT NULL DEFAULT (datetime('now')), "
        "FOREIGN KEY(jobId) REFERENCES jobs(id) ON DELETE CASCADE ON UPDATE CASCADE, "
        "FOREIGN KEY(customerId) REFERENCES customers(id) ON DELETE RESTRICT ON UPDATE CASCADE, "
        "FOREIGN KEY(mechanicId) REFERENCES mechanics(id) ON DELETE RESTRICT ON UPDATE CASCADE)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_reviews_mechanic ON reviews(mechanicId)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_reviews_customer ON reviews(customerId)");
}

static void ensureConversationsSchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS conversations ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "participantA INTEGER NOT NULL, "
        "participantB INTEGER NOT NULL, "
        "createdAt TEXT NOT NULL DEFAULT (datetime('now')), "
        "FOREIGN KEY(participantA) REFERENCES customers(id), "
        "FOREIGN KEY(participantB) REFERENCES customers(id), "
        "UNIQUE(participantA, participantB))");
    db.exec("CREATE INDEX IF NOT EXISTS idx_conversations_participantA ON conversations(participantA)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_conversations_participantB ON conversations(participantB)");
}

static void ensureMessagesSchema(SQLite::Database &db)
{
    db.exec(
        "CREATE TABLE IF NOT EXISTS messages ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "conversationId INTEGER NOT NULL, "
        "senderId INTEGER NOT NULL, "
        "content TEXT NOT NULL, "
        "createdAt TEXT NOT NULL DEFAULT (datetime('now')), "
        "FOREIGN KEY(conversationId) REFERENCES conversations(id), "
        "FOREIGN KEY(senderId) REFERENCES customers(id))");
    db.exec("CREATE INDEX IF NOT EXISTS idx_messages_conversation ON messages(conversationId)");
    db.exec("CREATE INDEX IF NOT EXISTS idx_messages_created ON messages(conversationId, createdAt)");
}

// enable FK enforcement then create all tables
static void ensureAllSchemas(SQLite::Database &db)
{
    db.exec("PRAGMA foreign_keys = ON");
    ensureCustomersSchema(db);
    ensureVehiclesSchema(db);
    ensureSymptomFormsSchema(db);
    ensureMechanicsSchema(db);
    ensureMechanicAvailabilitySchema(db);
    ensureAppointmentsSchema(db);
    ensureJobsSchema(db);
    ensureJobNotesSchema(db);
    ensureReviewsSchema(db);
    ensureConversationsSchema(db);
    ensureMessagesSchema(db);
}

// ---- Seed default mechanic accounts (runs once on fresh DB) ----
static void seedDefaultMechanics(SQLite::Database &db)
{
    SQLite::Statement countQ(db, "SELECT COUNT(*) FROM mechanics");
    if (countQ.executeStep() && countQ.getColumn(0).getInt() > 0)
        return; // already seeded

    if (sodium_init() < 0)
    {
        std::cerr << "seedDefaultMechanics: sodium_init failed\n";
        return;
    }

    char hash[crypto_pwhash_STRBYTES];
    const std::string password = "mechanic123";
    if (crypto_pwhash_str(hash, password.c_str(), password.size(),
                          crypto_pwhash_OPSLIMIT_INTERACTIVE,
                          crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0)
    {
        std::cerr << "seedDefaultMechanics: password hashing failed\n";
        return;
    }
    const std::string pwHash(hash);

    struct Seed { std::string name; std::string email; std::string phone;
                  std::string displayName; std::string shop; double rate; std::string specialties; };

    std::vector<Seed> seeds = {
        {"Mike Johnson",     "seed.mike@torquedesk.dev",    "555-0101",
         "Mike Johnson",     "Mike's Auto Repair",           85.0, "[\"Engine\",\"Transmission\"]"},
        {"Sarah Chen",       "seed.sarah@torquedesk.dev",   "555-0102",
         "Sarah Chen",       "Quick Fix Garage",             75.0, "[\"Brakes\",\"Suspension\",\"Tires\"]"},
        {"David Williams",   "seed.david@torquedesk.dev",   "555-0103",
         "David Williams",   "Elite Motors",                110.0, "[\"Electrical\",\"Diagnostics\",\"Performance\"]"},
        {"Jessica Martinez", "seed.jessica@torquedesk.dev", "555-0104",
         "Jessica Martinez", "Budget Auto Care",             60.0, "[\"Oil Change\",\"Maintenance\",\"Brakes\"]"},
    };

    for (const auto &s : seeds)
    {
        try
        {
            SQLite::Statement ins(db,
                "INSERT INTO customers (name, email, phone, password, role) "
                "VALUES (?, ?, ?, ?, 1)");
            ins.bind(1, s.name);
            ins.bind(2, s.email);
            ins.bind(3, s.phone);
            ins.bind(4, pwHash);
            ins.exec();

            int64_t userId = db.getLastInsertRowid();

            SQLite::Statement mech(db,
                "INSERT INTO mechanics (userId, displayName, shopName, hourlyRate, specialties) "
                "VALUES (?, ?, ?, ?, ?)");
            mech.bind(1, userId);
            mech.bind(2, s.displayName);
            mech.bind(3, s.shop);
            mech.bind(4, s.rate);
            mech.bind(5, s.specialties);
            mech.exec();
        }
        catch (std::exception &e)
        {
            std::cerr << "seedDefaultMechanics: " << s.email << " — " << e.what() << "\n";
        }
    }
    std::cout << "Seeded " << seeds.size() << " default mechanic accounts.\n";
}

// ==================== Constructor / Destructor ====================
DatabaseManager::DatabaseManager() : db("torquedesk.db", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE)
{
    try
    {
        ensureAllSchemas(db);
    }
    catch (std::exception &e)
    {
        std::cerr << "DB initializing Error: " << e.what() << std::endl;
    }
}

DatabaseManager::~DatabaseManager() {}

std::string DatabaseManager::getLastError() const
{
    return lastError_;
}

void DatabaseManager::seedIfEmpty()
{
    seedDefaultMechanics(db);
}

// ==================== Utility methods ====================

bool DatabaseManager::deleteUser(UserId userId)
{
    try
    {
        SQLite::Statement query(db, "DELETE FROM customers WHERE id = ?");
        query.bind(1, static_cast<int64_t>(userId));
        query.exec();
        return true;
    }
    catch (std::exception &e)
    {
        std::cerr << "Delete User Error: " << e.what() << std::endl;
        return false;
    }
}

int DatabaseManager::getUserCount()
{
    try
    {
        SQLite::Statement query(db, "SELECT COUNT(*) FROM customers");
        if (query.executeStep())
        {
            return query.getColumn(0).getInt();
        }
    }
    catch (std::exception &e)
    {
        std::cerr << "Get User Count Error: " << e.what() << std::endl;
    }
    return 0;
}

// ==================== Record-oriented User CRUD ====================

UserId DatabaseManager::createUser(const UserRecord &user)
{
    try
    {
        lastError_.clear();
        SQLite::Statement query(db,
                                "INSERT INTO customers (name, phone, email, password, role, createdAt) VALUES (?, ?, ?, ?, ?, ?)");

        query.bind(1, user.name);
        query.bind(2, user.phone);
        query.bind(3, user.email);
        query.bind(4, user.passwordHash);
        query.bind(5, static_cast<int>(user.role));
        query.bind(6, user.createdAt);

        query.exec();
        return static_cast<UserId>(db.getLastInsertRowid());
    }
    catch (std::exception &e)
    {
        std::cerr << "Create User Error: " << e.what() << std::endl;
        lastError_ = e.what();
        return -1;
    }
}

std::optional<UserRecord> DatabaseManager::getUserRecordById(UserId id)
{
    try
    {
        SQLite::Statement query(db, "SELECT id, name, phone, email, password, role, createdAt FROM customers WHERE id = ?");
        query.bind(1, id);

        if (query.executeStep())
        {
            UserRecord u;
            u.id = query.getColumn(0).getInt64();
            u.name = query.getColumn(1).isNull() ? "" : query.getColumn(1).getText();
            u.phone = query.getColumn(2).isNull() ? "" : query.getColumn(2).getText();
            u.email = query.getColumn(3).getText();
            u.passwordHash = query.getColumn(4).getText();
            u.role = static_cast<UserRole>(query.getColumn(5).getInt());
            u.createdAt = query.getColumn(6).getText();
            return u;
        }
        return std::nullopt;
    }
    catch (std::exception &e)
    {
        std::cerr << "Get User Record Error: " << e.what() << std::endl;
        return std::nullopt;
    }
}

std::optional<UserRecord> DatabaseManager::getUserRecordByEmail(const std::string &email)
{
    try
    {
        SQLite::Statement query(db, "SELECT id, name, phone, email, password, role, createdAt FROM customers WHERE email = ?");
        query.bind(1, email);

        if (query.executeStep())
        {
            UserRecord u;
            u.id = query.getColumn(0).getInt64();
            u.name = query.getColumn(1).isNull() ? "" : query.getColumn(1).getText();
            u.phone = query.getColumn(2).isNull() ? "" : query.getColumn(2).getText();
            u.email = query.getColumn(3).getText();
            u.passwordHash = query.getColumn(4).getText();
            u.role = static_cast<UserRole>(query.getColumn(5).getInt());
            u.createdAt = query.getColumn(6).getText();
            return u;
        }
        return std::nullopt;
    }
    catch (std::exception &e)
    {
        std::cerr << "Get User Record by Email Error: " << e.what() << std::endl;
        return std::nullopt;
    }
}

bool DatabaseManager::updateUserRecord(UserId id, const UserUpdate &update)
{
    try
    {
        std::string sql = "UPDATE customers SET ";
        bool first = true;
        if (update.email.has_value())
        {
            sql += "email = ?";
            first = false;
        }
        if (update.role.has_value())
        {
            if (!first)
                sql += ", ";
            sql += "role = ?";
            first = false;
        }
        if (update.fullname.has_value())
        {
            if (!first)
                sql += ", ";
            sql += "name = ?";
            first = false;
        }
        if (update.phone.has_value())
        {
            if (!first)
                sql += ", ";
            sql += "phone = ?";
            first = false;
        }
        sql += " WHERE id = ?";

        SQLite::Statement query(db, sql);

        int idx = 1;
        if (update.email.has_value())
            query.bind(idx++, *update.email);
        if (update.role.has_value())
            query.bind(idx++, static_cast<int>(*update.role));
        if (update.fullname.has_value())
        {
            query.bind(idx++, *update.fullname);
        }
        if (update.phone.has_value())
        {
            query.bind(idx++, *update.phone);
        }
        query.bind(idx, id);

        query.exec();
        return true;
    }
    catch (std::exception &e)
    {
        std::cerr << "Update User Record Error: " << e.what() << std::endl;
        return false;
    }
}

// ==================== Vehicle CRUD ====================

VehicleId DatabaseManager::createVehicle(UserId ownerUserId, const VehicleRecord &vehicle)
{
    if (ownerUserId <= 0)
    {
        throw std::invalid_argument("createVehicle: invalid ownerUserId");
    }
    if (vehicle.vin.empty())
    {
        throw std::invalid_argument("createVehicle: VIN is required");
    }
    if (vehicle.model.empty())
    {
        throw std::invalid_argument("createVehicle: model is required");
    }

    try
    {
        SQLite::Statement stmt(
            db,
            "INSERT INTO vehicles (ownerUserId, vin, make, model, year, mileage, createdAt) "
            "VALUES (?, ?, ?, ?, ?, ?, datetime('now'))");

        stmt.bind(1, static_cast<int64_t>(ownerUserId));
        stmt.bind(2, vehicle.vin);
        stmt.bind(3, vehicle.make);
        stmt.bind(4, vehicle.model);

        if (vehicle.year <= 0)
            stmt.bind(5);
        else
            stmt.bind(5, vehicle.year);
        stmt.bind(6, std::max(0, vehicle.mileage));

        stmt.exec();
        return static_cast<VehicleId>(db.getLastInsertRowid());
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("createVehicle failed: ") + e.what());
    }
}

std::optional<VehicleRecord> DatabaseManager::getVehicleById(VehicleId vehicleId)
{
    if (vehicleId <= 0)
        return std::nullopt;

    try
    {
        SQLite::Statement stmt(
            db,
            "SELECT id, ownerUserId, vin, make, model, year, mileage "
            "FROM vehicles WHERE id = ?");

        stmt.bind(1, static_cast<int64_t>(vehicleId));

        if (!stmt.executeStep())
        {
            return std::nullopt;
        }

        VehicleRecord rec{};
        rec.id = static_cast<VehicleId>(stmt.getColumn(0).getInt64());
        rec.ownerUserId = static_cast<UserId>(stmt.getColumn(1).getInt64());
        rec.vin = stmt.getColumn(2).getText();
        rec.make = stmt.getColumn(3).getText();
        rec.model = stmt.getColumn(4).getText();
        rec.year = stmt.getColumn(5).isNull() ? 0 : stmt.getColumn(5).getInt();
        rec.mileage = stmt.getColumn(6).isNull() ? 0 : stmt.getColumn(6).getInt();

        return rec;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("getVehicleById failed: ") + e.what());
    }
}

std::vector<VehicleRecord> DatabaseManager::listVehiclesForUser(UserId ownerUserId)
{
    std::vector<VehicleRecord> results;

    if (ownerUserId <= 0)
        return results;

    try
    {
        SQLite::Statement stmt(
            db,
            "SELECT id, ownerUserId, vin, make, model, year, mileage "
            "FROM vehicles WHERE ownerUserId = ?");

        stmt.bind(1, static_cast<int64_t>(ownerUserId));

        while (stmt.executeStep())
        {
            VehicleRecord rec{};
            rec.id = static_cast<VehicleId>(stmt.getColumn(0).getInt64());
            rec.ownerUserId = static_cast<UserId>(stmt.getColumn(1).getInt64());
            rec.vin = stmt.getColumn(2).getText();
            rec.make = stmt.getColumn(3).getText();
            rec.model = stmt.getColumn(4).getText();
            rec.year = stmt.getColumn(5).isNull() ? 0 : stmt.getColumn(5).getInt();
            rec.mileage = stmt.getColumn(6).isNull() ? 0 : stmt.getColumn(6).getInt();

            results.push_back(std::move(rec));
        }

        return results;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("listVehiclesForUser failed: ") + e.what());
    }
}

bool DatabaseManager::updateVehicle(VehicleId vehicleId, const VehicleUpdate &updates)
{
    if (vehicleId <= 0)
        return false;

    std::vector<std::string> sets;
    if (updates.vin.has_value())
        sets.emplace_back("vin = ?");
    if (updates.make.has_value())
        sets.emplace_back("make = ?");
    if (updates.model.has_value())
        sets.emplace_back("model = ?");
    if (updates.year.has_value())
        sets.emplace_back("year = ?");
    if (updates.mileage.has_value())
        sets.emplace_back("mileage = ?");

    if (sets.empty())
        return true; // nothing to update

    std::string sql = "UPDATE vehicles SET ";
    for (size_t i = 0; i < sets.size(); ++i)
    {
        sql += sets[i];
        if (i + 1 < sets.size())
            sql += ", ";
    }
    sql += " WHERE id = ?";

    try
    {
        SQLite::Statement stmt(db, sql);

        int idx = 1;
        if (updates.vin.has_value())
            stmt.bind(idx++, updates.vin.value());
        if (updates.make.has_value())
            stmt.bind(idx++, updates.make.value());
        if (updates.model.has_value())
            stmt.bind(idx++, updates.model.value());
        if (updates.year.has_value())
            stmt.bind(idx++, updates.year.value());
        if (updates.mileage.has_value())
            stmt.bind(idx++, updates.mileage.value());

        stmt.bind(idx, static_cast<int64_t>(vehicleId));

        return stmt.exec() > 0;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("updateVehicle failed: ") + e.what());
    }
}
bool DatabaseManager::validateVehicleOwnership(UserId customerId, VehicleId vehicleId){
    try{
        SQLite::Statement stmt(db,
        "SELECT * FROM vehicles WHERE id = ? AND ownerUserId = ?");
        stmt.bind(1, static_cast<int64_t>(vehicleId));
        stmt.bind(2, static_cast<int64_t>(customerId));
        return stmt.executeStep();
    }
    catch(const SQLite::Exception &e){
        throw std::runtime_error(std::string("validateVehicleOwnership failed: ") + e.what());
    }
}

bool DatabaseManager::deleteVehicle(VehicleId vehicleId)
{
    if (vehicleId <= 0)
        return false;

    try
    {
        SQLite::Statement stmt(
            db,
            "DELETE FROM vehicles WHERE id = ?");

        stmt.bind(1, static_cast<int64_t>(vehicleId));
        return stmt.exec() > 0;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("deleteVehicle failed: ") + e.what());
    }
}

// ==================== Jobs CRUD ====================

JobId DatabaseManager::createJobFromAppointment(AppointmentId appointmentId)
{
    if (appointmentId <= 0)
        return -1;

    try
    {
        ensureAppointmentsSchema(db);
        ensureJobsSchema(db);

        SQLite::Statement apptStmt(
            db,
            "SELECT customerId, mechanicId, vehicleId FROM appointments WHERE id = ?");
        apptStmt.bind(1, static_cast<int64_t>(appointmentId));
        if (!apptStmt.executeStep())
        {
            return -1;
        }

        const auto customerId = static_cast<UserId>(apptStmt.getColumn(0).getInt64());
        const auto mechanicId = static_cast<MechanicId>(apptStmt.getColumn(1).getInt64());
        const auto vehicleId = static_cast<VehicleId>(apptStmt.getColumn(2).getInt64());

        SQLite::Statement stmt(
            db,
            "INSERT INTO jobs (appointmentId, mechanicId, customerId, vehicleId, stage, percentComplete, updatedAt, startedAt) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?)");

        stmt.bind(1, static_cast<int64_t>(appointmentId));
        stmt.bind(2, static_cast<int64_t>(mechanicId));
        stmt.bind(3, static_cast<int64_t>(customerId));
        stmt.bind(4, static_cast<int64_t>(vehicleId));
        stmt.bind(5, static_cast<int>(JobStage::RECEIVED));
        stmt.bind(6, 0);
        stmt.bind(7, nowISO());
        stmt.bind(8, nowISO());

        stmt.exec();
        auto jobId = static_cast<JobId>(db.getLastInsertRowid());

        // Seed the notes log
        addJobNote(jobId, "update", "Job created");

        return jobId;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("createJobFromAppointment failed: ") + e.what());
    }
}

std::optional<JobRecord> DatabaseManager::getJobById(JobId jobId)
{
    if (jobId <= 0)
        return std::nullopt;

    try
    {
        ensureJobsSchema(db);

        SQLite::Statement stmt(
            db,
            "SELECT id, appointmentId, mechanicId, customerId, vehicleId, stage, percentComplete, updatedAt, startedAt, completedAt "
            "FROM jobs WHERE id = ?");

        stmt.bind(1, static_cast<int64_t>(jobId));

        if (!stmt.executeStep())
        {
            return std::nullopt;
        }

        JobRecord rec{};
        rec.id = static_cast<JobId>(stmt.getColumn(0).getInt64());
        rec.appointmentId = static_cast<AppointmentId>(stmt.getColumn(1).getInt64());
        rec.mechanicId = static_cast<MechanicId>(stmt.getColumn(2).getInt64());
        rec.customerId = static_cast<UserId>(stmt.getColumn(3).getInt64());
        rec.vehicleId = static_cast<VehicleId>(stmt.getColumn(4).getInt64());
        rec.stage = static_cast<JobStage>(stmt.getColumn(5).getInt());
        rec.percentComplete = stmt.getColumn(6).getInt();
        rec.updatedAt = stmt.getColumn(7).isNull() ? "" : stmt.getColumn(7).getText();
        rec.startedAt = stmt.getColumn(8).isNull() ? "" : stmt.getColumn(8).getText();
        rec.completedAt = stmt.getColumn(9).isNull() ? "" : stmt.getColumn(9).getText();

        return rec;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("getJobById failed: ") + e.what());
    }
}

std::vector<JobRecord> DatabaseManager::listOpenJobsForMechanic(MechanicId mechanicId)
{
    std::vector<JobRecord> results;
    if (mechanicId <= 0)
        return results;

    try
    {
        ensureJobsSchema(db);

        SQLite::Statement stmt(
            db,
            "SELECT id, appointmentId, mechanicId, customerId, vehicleId, stage, percentComplete, updatedAt, startedAt, completedAt "
            "FROM jobs WHERE mechanicId = ? AND stage != ?");

        stmt.bind(1, static_cast<int64_t>(mechanicId));
        stmt.bind(2, static_cast<int>(JobStage::DONE));

        while (stmt.executeStep())
        {
            JobRecord rec{};
            rec.id = static_cast<JobId>(stmt.getColumn(0).getInt64());
            rec.appointmentId = static_cast<AppointmentId>(stmt.getColumn(1).getInt64());
            rec.mechanicId = static_cast<MechanicId>(stmt.getColumn(2).getInt64());
            rec.customerId = static_cast<UserId>(stmt.getColumn(3).getInt64());
            rec.vehicleId = static_cast<VehicleId>(stmt.getColumn(4).getInt64());
            rec.stage = static_cast<JobStage>(stmt.getColumn(5).getInt());
            rec.percentComplete = stmt.getColumn(6).getInt();
            rec.updatedAt = stmt.getColumn(7).isNull() ? "" : stmt.getColumn(7).getText();
            rec.startedAt = stmt.getColumn(8).isNull() ? "" : stmt.getColumn(8).getText();
            rec.completedAt = stmt.getColumn(9).isNull() ? "" : stmt.getColumn(9).getText();

            results.push_back(std::move(rec));
        }

        return results;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("listOpenJobsForMechanic failed: ") + e.what());
    }
}

std::vector<JobRecord> DatabaseManager::listJobsForCustomer(UserId customerId)
{
    std::vector<JobRecord> results;
    if (customerId <= 0)
        return results;

    try
    {
        ensureJobsSchema(db);

        SQLite::Statement stmt(
            db,
            "SELECT id, appointmentId, mechanicId, customerId, vehicleId, stage, percentComplete, updatedAt, startedAt, completedAt "
            "FROM jobs WHERE customerId = ?");

        stmt.bind(1, static_cast<int64_t>(customerId));

        while (stmt.executeStep())
        {
            JobRecord rec{};
            rec.id = static_cast<JobId>(stmt.getColumn(0).getInt64());
            rec.appointmentId = static_cast<AppointmentId>(stmt.getColumn(1).getInt64());
            rec.mechanicId = static_cast<MechanicId>(stmt.getColumn(2).getInt64());
            rec.customerId = static_cast<UserId>(stmt.getColumn(3).getInt64());
            rec.vehicleId = static_cast<VehicleId>(stmt.getColumn(4).getInt64());
            rec.stage = static_cast<JobStage>(stmt.getColumn(5).getInt());
            rec.percentComplete = stmt.getColumn(6).getInt();
            rec.updatedAt = stmt.getColumn(7).isNull() ? "" : stmt.getColumn(7).getText();
            rec.startedAt = stmt.getColumn(8).isNull() ? "" : stmt.getColumn(8).getText();
            rec.completedAt = stmt.getColumn(9).isNull() ? "" : stmt.getColumn(9).getText();

            results.push_back(std::move(rec));
        }

        return results;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("listJobsForCustomer failed: ") + e.what());
    }
}

bool DatabaseManager::updateJobStage(JobId jobId, JobStage stage, int percentComplete)
{
    if (jobId <= 0)
        return false;

    try
    {
        ensureJobsSchema(db);

        SQLite::Statement stmt(
            db,
            "UPDATE jobs SET stage = ?, percentComplete = ?, updatedAt = ? WHERE id = ?");

        stmt.bind(1, static_cast<int>(stage));
        stmt.bind(2, percentComplete);
        stmt.bind(3, nowISO());
        stmt.bind(4, static_cast<int64_t>(jobId));

        return stmt.exec() > 0;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("updateJobStage failed: ") + e.what());
    }
}

bool DatabaseManager::markJobComplete(JobId jobId)
{
    if (jobId <= 0)
        return false;

    try
    {
        ensureJobsSchema(db);

        SQLite::Statement stmt(
            db,
            "UPDATE jobs SET stage = ?, percentComplete = ?, completedAt = ?, updatedAt = ? WHERE id = ?");

        stmt.bind(1, static_cast<int>(JobStage::DONE));
        stmt.bind(2, 100);
        stmt.bind(3, nowISO());
        stmt.bind(4, nowISO());
        stmt.bind(5, static_cast<int64_t>(jobId));

        return stmt.exec() > 0;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("markJobComplete failed: ") + e.what());
    }
}

// ==================== Job Notes CRUD ====================

JobNoteId DatabaseManager::addJobNote(JobId jobId, const std::string &type, const std::string &text)
{
    if (jobId <= 0)
        return -1;

    try
    {
        ensureJobNotesSchema(db);

        SQLite::Statement stmt(
            db,
            "INSERT INTO job_notes (jobId, type, text, createdAt) VALUES (?, ?, ?, ?)");

        stmt.bind(1, static_cast<int64_t>(jobId));
        stmt.bind(2, type);
        stmt.bind(3, text);
        stmt.bind(4, nowISO());

        stmt.exec();
        return static_cast<JobNoteId>(db.getLastInsertRowid());
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("addJobNote failed: ") + e.what());
    }
}

std::vector<JobNoteRecord> DatabaseManager::listJobNotes(JobId jobId)
{
    std::vector<JobNoteRecord> results;
    if (jobId <= 0)
        return results;

    try
    {
        ensureJobNotesSchema(db);

        SQLite::Statement stmt(
            db,
            "SELECT id, jobId, type, text, createdAt FROM job_notes WHERE jobId = ? ORDER BY createdAt ASC, id ASC");

        stmt.bind(1, static_cast<int64_t>(jobId));

        while (stmt.executeStep())
        {
            JobNoteRecord rec{};
            rec.id = static_cast<JobNoteId>(stmt.getColumn(0).getInt64());
            rec.jobId = static_cast<JobId>(stmt.getColumn(1).getInt64());
            rec.type = stmt.getColumn(2).isNull() ? "update" : stmt.getColumn(2).getText();
            rec.text = stmt.getColumn(3).isNull() ? "" : stmt.getColumn(3).getText();
            rec.createdAt = stmt.getColumn(4).isNull() ? "" : stmt.getColumn(4).getText();
            results.push_back(std::move(rec));
        }

        return results;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("listJobNotes failed: ") + e.what());
    }
}

// ==================== Mechanics CRUD ====================

std::optional<MechanicRecord> DatabaseManager::getMechanicByUserId(UserId userId)
{
    if (userId <= 0)
        return std::nullopt;

    try
    {
        ensureMechanicsSchema(db);

        SQLite::Statement stmt(
            db,
            "SELECT id, userId, displayName, shopName, hourlyRate, specialties "
            "FROM mechanics WHERE userId = ?");

        stmt.bind(1, static_cast<int64_t>(userId));

        if (!stmt.executeStep())
        {
            return std::nullopt;
        }

        MechanicRecord rec{};
        rec.id = static_cast<MechanicId>(stmt.getColumn(0).getInt64());
        rec.userId = static_cast<UserId>(stmt.getColumn(1).getInt64());
        rec.displayName = stmt.getColumn(2).isNull() ? "" : stmt.getColumn(2).getText();
        rec.shopName = stmt.getColumn(3).isNull() ? "" : stmt.getColumn(3).getText();
        rec.hourlyRate = stmt.getColumn(4).isNull() ? 0.0 : stmt.getColumn(4).getDouble();

        if (!stmt.getColumn(5).isNull())
        {
            try
            {
                auto parsed = json::parse(stmt.getColumn(5).getText());
                rec.specialties = parsed.get<std::vector<std::string>>();
            }
            catch (...)
            {
                rec.specialties.clear();
            }
        }

        return rec;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("getMechanicByUserId failed: ") + e.what());
    }
}

std::vector<MechanicRecord> DatabaseManager::searchMechanics(const MechanicSearchFilter &filters)
{
    std::vector<MechanicRecord> results;

    try
    {
        ensureMechanicsSchema(db);

        std::string sql =
            "SELECT id, userId, displayName, shopName, hourlyRate, specialties FROM mechanics";

        bool hasWhere = false;
        if (filters.specialty.has_value())
        {
            sql += " WHERE specialties LIKE ?";
            hasWhere = true;
        }

        SQLite::Statement stmt(db, sql);

        if (filters.specialty.has_value())
        {
            std::string pattern = "%" + filters.specialty.value() + "%";
            stmt.bind(1, pattern);
        }

        while (stmt.executeStep())
        {
            MechanicRecord rec{};
            rec.id = static_cast<MechanicId>(stmt.getColumn(0).getInt64());
            rec.userId = static_cast<UserId>(stmt.getColumn(1).getInt64());
            rec.displayName = stmt.getColumn(2).isNull() ? "" : stmt.getColumn(2).getText();
            rec.shopName = stmt.getColumn(3).isNull() ? "" : stmt.getColumn(3).getText();
            rec.hourlyRate = stmt.getColumn(4).isNull() ? 0.0 : stmt.getColumn(4).getDouble();

            if (!stmt.getColumn(5).isNull())
            {
                try
                {
                    auto parsed = json::parse(stmt.getColumn(5).getText());
                    rec.specialties = parsed.get<std::vector<std::string>>();
                }
                catch (...)
                {
                    rec.specialties.clear();
                }
            }

            results.push_back(std::move(rec));
        }

        return results;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("searchMechanics failed: ") + e.what());
    }
}

bool DatabaseManager::updateMechanicProfile(MechanicId mechanicId, const MechanicUpdate &updates)
{
    if (mechanicId <= 0)
        return false;

    try
    {
        ensureMechanicsSchema(db);

        std::string sql = "UPDATE mechanics SET ";
        bool first = true;

        if (updates.displayName.has_value())
        {
            sql += "displayName = ?";
            first = false;
        }
        if (updates.shopName.has_value())
        {
            if (!first)
                sql += ", ";
            sql += "shopName = ?";
            first = false;
        }
        if (updates.hourlyRate.has_value())
        {
            if (!first)
                sql += ", ";
            sql += "hourlyRate = ?";
            first = false;
        }
        if (updates.specialties.has_value())
        {
            if (!first)
                sql += ", ";
            sql += "specialties = ?";
        }

        if (first)
        {
            return true; // nothing to update
        }

        sql += " WHERE userId = ?";

        SQLite::Statement stmt(db, sql);

        int idx = 1;
        if (updates.displayName.has_value())
            stmt.bind(idx++, updates.displayName.value());
        if (updates.shopName.has_value())
            stmt.bind(idx++, updates.shopName.value());
        if (updates.hourlyRate.has_value())
            stmt.bind(idx++, updates.hourlyRate.value());
        if (updates.specialties.has_value())
        {
            stmt.bind(idx++, json(*updates.specialties).dump());
        }
        stmt.bind(idx, static_cast<int64_t>(mechanicId));

        int changed = stmt.exec();
        if (changed > 0)
            return true;

        // No row updated; insert a new row for this mechanicId/userId
        SQLite::Statement insert(
            db,
            "INSERT OR REPLACE INTO mechanics (id, userId, displayName, shopName, hourlyRate, specialties) "
            "VALUES (?, ?, ?, ?, ?, ?)");

        insert.bind(1, static_cast<int64_t>(mechanicId));
        insert.bind(2, static_cast<int64_t>(mechanicId));
        insert.bind(3, updates.displayName.value_or(""));
        insert.bind(4, updates.shopName.value_or(""));
        insert.bind(5, updates.hourlyRate.value_or(0.0));
        if (updates.specialties.has_value())
        {
            insert.bind(6, json(*updates.specialties).dump());
        }
        else
        {
            insert.bind(6);
        }

        return insert.exec() > 0;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("updateMechanicProfile failed: ") + e.what());
    }
}

bool DatabaseManager::setMechanicAvailability(MechanicId mechanicId, const std::vector<TimeSlot> &slots)
{
    if (mechanicId <= 0)
        return false;

    try
    {
        ensureMechanicAvailabilitySchema(db);

        db.exec("BEGIN TRANSACTION");

        SQLite::Statement clear(db, "DELETE FROM mechanic_availability WHERE mechanicId = ?");
        clear.bind(1, static_cast<int64_t>(mechanicId));
        clear.exec();

        SQLite::Statement insert(
            db,
            "INSERT INTO mechanic_availability (mechanicId, start, end) VALUES (?, ?, ?)");

        for (const auto &slot : slots)
        {
            insert.bind(1, static_cast<int64_t>(mechanicId));
            insert.bind(2, slot.start);
            insert.bind(3, slot.end);
            insert.exec();
            insert.reset();
        }

        db.exec("COMMIT");
        return true;
    }
    catch (const SQLite::Exception &e)
    {
        try
        {
            db.exec("ROLLBACK");
        }
        catch (...)
        {
        }
        throw std::runtime_error(std::string("setMechanicAvailability failed: ") + e.what());
    }
}

std::vector<TimeSlot> DatabaseManager::getMechanicAvailability(MechanicId mechanicId, const DateRange &range)
{
    std::vector<TimeSlot> results;
    if (mechanicId <= 0)
        return results;

    try
    {
        ensureMechanicAvailabilitySchema(db);

        std::string sql = "SELECT start, end FROM mechanic_availability WHERE mechanicId = ?";
        bool filter = !range.start.empty() && !range.end.empty();
        if (filter)
        {
            sql += " AND start >= ? AND end <= ?";
        }

        SQLite::Statement stmt(db, sql);
        stmt.bind(1, static_cast<int64_t>(mechanicId));
        if (filter)
        {
            stmt.bind(2, range.start);
            stmt.bind(3, range.end);
        }

        while (stmt.executeStep())
        {
            TimeSlot slot;
            slot.start = stmt.getColumn(0).getText();
            slot.end = stmt.getColumn(1).getText();
            results.push_back(std::move(slot));
        }

        return results;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("getMechanicAvailability failed: ") + e.what());
    }
}

// ==================== Transactions ====================

void DatabaseManager::beginTransaction()
{
    if (inTx_)
        return;
    db.exec("BEGIN TRANSACTION");
    inTx_ = true;
}

void DatabaseManager::commit()
{
    if (!inTx_)
        return;
    db.exec("COMMIT");
    inTx_ = false;
}

void DatabaseManager::rollback()
{
    if (!inTx_)
        return;
    try
    {
        db.exec("ROLLBACK");
    }
    catch (...)
    {
    }
    inTx_ = false;
}

// ==================== Appointments ====================

std::optional<AppointmentRecord> DatabaseManager::getAppointmentById(AppointmentId appointmentId)
{
    if (appointmentId <= 0)
        return std::nullopt;
    try
    {
        ensureAppointmentsSchema(db);
        SQLite::Statement stmt(db,
                               "SELECT id, customerId, mechanicId, vehicleId, symptomFormId, "
                               "scheduledAt, status, note, createdAt FROM appointments WHERE id = ?");
        stmt.bind(1, static_cast<int64_t>(appointmentId));
        if (stmt.executeStep())
        {
            AppointmentRecord r;
            r.appointmentId = stmt.getColumn(0).getInt64();
            r.appointmentId = r.appointmentId;
            r.customerId = stmt.getColumn(1).getInt64();
            r.mechanicId = stmt.getColumn(2).getInt64();
            r.vehicleId = stmt.getColumn(3).getInt64();
            r.symptomFormId = stmt.getColumn(4).getInt64();
            r.scheduledAt = stmt.getColumn(5).getText();
            r.status = static_cast<AppointmentStatus>(stmt.getColumn(6).getInt());
            r.note = stmt.getColumn(7).getText();
            r.createdAt = stmt.getColumn(8).getText();
            return r;
        }
        return std::nullopt;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("getAppointmentById failed: ") + e.what());
    }
}

std::vector<AppointmentRecord> DatabaseManager::listAppointmentsForMechanic(MechanicId mechanicId)
{
    std::vector<AppointmentRecord> results;
    if (mechanicId <= 0)
        return results;
    try
    {
        ensureAppointmentsSchema(db);
        SQLite::Statement stmt(db,
                               "SELECT id, customerId, mechanicId, vehicleId, symptomFormId, "
                               "scheduledAt, status, note, createdAt FROM appointments WHERE mechanicId = ?");
        stmt.bind(1, static_cast<int64_t>(mechanicId));
        while (stmt.executeStep())
        {
            AppointmentRecord r;
            r.appointmentId = stmt.getColumn(0).getInt64();
            r.appointmentId = r.appointmentId;
            r.customerId = stmt.getColumn(1).getInt64();
            r.mechanicId = stmt.getColumn(2).getInt64();
            r.vehicleId = stmt.getColumn(3).getInt64();
            r.symptomFormId = stmt.getColumn(4).getInt64();
            r.scheduledAt = stmt.getColumn(5).getText();
            r.status = static_cast<AppointmentStatus>(stmt.getColumn(6).getInt());
            r.note = stmt.getColumn(7).getText();
            r.createdAt = stmt.getColumn(8).getText();
            results.push_back(std::move(r));
        }
        return results;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("listAppointmentsForMechanic failed: ") + e.what());
    }
}

std::vector<AppointmentRecord> DatabaseManager::listAppointmentsForCustomer(UserId customerId)
{
    std::vector<AppointmentRecord> results;
    if (customerId <= 0)
        return results;
    try
    {
        ensureAppointmentsSchema(db);
        SQLite::Statement stmt(db,
                               "SELECT id, customerId, mechanicId, vehicleId, symptomFormId, "
                               "scheduledAt, status, note, createdAt FROM appointments WHERE customerId = ?");
        stmt.bind(1, static_cast<int64_t>(customerId));
        while (stmt.executeStep())
        {
            AppointmentRecord r;
            r.appointmentId = stmt.getColumn(0).getInt64();
            r.customerId = stmt.getColumn(1).getInt64();
            r.mechanicId = stmt.getColumn(2).getInt64();
            r.vehicleId = stmt.getColumn(3).getInt64();
            r.symptomFormId = stmt.getColumn(4).getInt64();
            r.scheduledAt = stmt.getColumn(5).getText();
            r.status = static_cast<AppointmentStatus>(stmt.getColumn(6).getInt());
            r.note = stmt.getColumn(7).getText();
            r.createdAt = stmt.getColumn(8).getText();
            results.push_back(std::move(r));
        }
        return results;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("listAppointmentsForCustomer failed: ") + e.what());
    }
}

bool DatabaseManager::updateAppointmentStatus(AppointmentId appointmentId, AppointmentStatus status)
{
    if (appointmentId <= 0)
        return false;
    try
    {
        ensureAppointmentsSchema(db);
        SQLite::Statement stmt(db,
                               "UPDATE appointments SET status = ? WHERE id = ?");
        stmt.bind(1, static_cast<int>(status));
        stmt.bind(2, static_cast<int64_t>(appointmentId));
        return stmt.exec() > 0;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("updateAppointmentStatus failed: ") + e.what());
    }
}

bool DatabaseManager::updateAppointmentScheduledAt(AppointmentId appointmentId, const std::string &newScheduledAt)
{
    if (appointmentId <= 0)
        return false;
    try
    {
        ensureAppointmentsSchema(db);
        SQLite::Statement stmt(db,
                               "UPDATE appointments SET scheduledAt = ? WHERE id = ?");
        stmt.bind(1, newScheduledAt);
        stmt.bind(2, static_cast<int64_t>(appointmentId));
        return stmt.exec() > 0;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("updateAppointmentScheduledAt failed: ") + e.what());
    }
}

bool DatabaseManager::rescheduleAppointment(AppointmentId appointmentId, const std::string &newScheduledAt, const std::string &note)
{
    if (appointmentId <= 0)
        return false;
    try
    {
        ensureAppointmentsSchema(db);
        SQLite::Statement stmt(db,
                               "UPDATE appointments SET scheduledAt = ?, note = ?, status = ? WHERE id = ?");
        stmt.bind(1, newScheduledAt);
        stmt.bind(2, note);
        stmt.bind(3, static_cast<int>(AppointmentStatus::RESCHEDULE_PROPOSED));
        stmt.bind(4, static_cast<int64_t>(appointmentId));
        return stmt.exec() > 0;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("rescheduleAppointment failed: ") + e.what());
    }
}

bool DatabaseManager::cancelAppointment(AppointmentId appointmentId, const std::string &reason)
{
    if (appointmentId <= 0)
        return false;
    try
    {
        SQLite::Statement stmt(db,
                               "UPDATE appointments SET status = ?, note = ? WHERE id = ?");
        stmt.bind(1, static_cast<int>(AppointmentStatus::CANCELLED));
        stmt.bind(2, reason);
        stmt.bind(3, static_cast<int64_t>(appointmentId));
        return stmt.exec() > 0;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("cancelAppointment failed: ") + e.what());
    }
}

// ==================== Symptom Forms (lookup) ====================

std::optional<SymptomFormRecord> DatabaseManager::getSymptomFormById(SymptomFormId formId)
{
    if (formId <= 0)
        throw std::invalid_argument("getSymptomFormById: invalid formId");

    try
    {
        ensureSymptomFormsSchema(db);
        SQLite::Statement stmt(db,
                               "SELECT * FROM symptom_forms WHERE id = ?");
        stmt.bind(1, static_cast<int64_t>(formId));
        if (stmt.executeStep())
        {
            SymptomFormRecord r;
            r.id = stmt.getColumn(0).getInt64();
            r.customerId = stmt.getColumn(1).getInt64();
            r.vehicleId = stmt.getColumn(2).getInt64();
            r.description = stmt.getColumn(3).getText();
            r.severity = stmt.getColumn(4).getInt();
            r.createdAt = stmt.getColumn(5).getText();
            return r;
        }
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("getSymptomFormById failed: ") + e.what());
    }
    throw std::runtime_error("getSymptomFormById: form not found");
}

SymptomFormId DatabaseManager::createSymptomForm(const SymptomFormRecord &form)
{
    ensureSymptomFormsSchema(db);
    SQLite::Statement stmt(
        db,
        "INSERT INTO symptom_forms (customerId, vehicleId, description, severity, createdAt) VALUES (?, ?, ?, ?, ?)");
    stmt.bind(1, form.customerId);
    stmt.bind(2, form.vehicleId);
    stmt.bind(3, form.description);
    stmt.bind(4, form.severity);
    stmt.bind(5, nowISO());
    stmt.exec();
    return db.getLastInsertRowid();
}
std::vector<SymptomFormRecord> DatabaseManager::listSymptomFormsForCustomer(UserId customerId)
{
    std::vector<SymptomFormRecord> result;
    SQLite::Statement stmt(db,
                           "SELECT * FROM symptom_forms WHERE customerId = ?");
    stmt.bind(1, static_cast<int64_t>(customerId));
    while (stmt.executeStep())
    {
        SymptomFormRecord r;
        r.id = stmt.getColumn(0).getInt64();
        r.customerId = stmt.getColumn(1).getInt64();
        r.vehicleId = stmt.getColumn(2).getInt64();
        r.description = stmt.getColumn(3).getText();
        r.severity = stmt.getColumn(4).getInt();
        r.createdAt = stmt.getColumn(5).getText();
        result.push_back(std::move(r));
    }
    return result;
}
bool DatabaseManager::updateSymptomForm(SymptomFormId formId, const SymptomFormUpdate &updates)
{
    std::string sql = "UPDATE symptom_forms SET";
    bool first = true;
    if (updates.description.has_value())
    {
        sql += " description = ?";
        first = false;
    }
    if (updates.severity.has_value())
    {
        if (!first)
            sql += ",";
        sql += " severity = ?";
    }
    sql += " WHERE id = ?";
    SQLite::Statement stmt(db, sql);
    int idx = 1;
    if (updates.description.has_value())
        stmt.bind(idx++, updates.description.value());
    if (updates.severity.has_value())
        stmt.bind(idx++, updates.severity.value());
    stmt.bind(idx, static_cast<int64_t>(formId));
    return stmt.exec() > 0;
}
bool DatabaseManager::deleteSymptomForm(SymptomFormId formId)
{
    SQLite::Statement stmt(db,
                           "DELETE FROM symptom_forms WHERE id = ?");
    stmt.bind(1, static_cast<int64_t>(formId));
    return stmt.exec() > 0;
}

bool DatabaseManager::validateFormOwnership(SymptomFormId formId, UserId customerId){
    SQLite::Statement stmt(db,
    "SELECT COUNT(*) FROM symptom_froms WHERE id = ? AND customerId = ?");
    stmt.bind(1, static_cast<int64_t>(formId));
    stmt.bind(2, static_cast<int64_t>(customerId));
    if(stmt.executeStep()){
        return stmt.getColumn(0).getInt() > 0;
    }
    return false;
}

// ==================== Reviews ====================

ReviewId DatabaseManager::createReview(const ReviewRecord &review)
{
    SQLite::Statement stmt{db,
                           "INSERT INTO reviews(jobId, customerId, mechanicId, rating, comment, createdAt) VALUES (?, ?, ?, ?, ?, ?)"};
    stmt.bind(1, static_cast<int64_t>(review.jobId));
    stmt.bind(2, static_cast<int64_t>(review.customerId));
    stmt.bind(3, static_cast<int64_t>(review.mechanicId));
    stmt.bind(4, review.rating);
    stmt.bind(5, review.comment);
    stmt.bind(6, nowISO());
    stmt.exec();
    return static_cast<ReviewId>(db.getLastInsertRowid());
}
std::vector<ReviewRecord> DatabaseManager::listReviewsForCustomer(UserId id)
{
    std::vector<ReviewRecord> results;
    try
    {
        SQLite::Statement stmt(db,
                               "SELECT * FROM reviews WHERE customerId = ?");
        stmt.bind(1, static_cast<int64_t>(id));
        while (stmt.executeStep())
        {
            ReviewRecord r;
            r.id = stmt.getColumn(0).getInt64();
            r.jobId = stmt.getColumn(1).getInt64();
            r.customerId = stmt.getColumn(2).getInt64();
            r.mechanicId = stmt.getColumn(3).getInt64();
            r.rating = stmt.getColumn(4).getInt();
            r.comment = stmt.getColumn(5).getText();
            r.createdAt = stmt.getColumn(6).getText();
            results.push_back(std::move(r));
        }
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("listReviewsForCustomer failed: ") + e.what());
    }
    return results;
}
std::vector<ReviewRecord> DatabaseManager::listReviewsForMechanic(MechanicId mechanicId)
{
    std::vector<ReviewRecord> results;
    if (mechanicId <= 0)
        return results;
    try
    {
        ensureReviewsSchema(db);
        SQLite::Statement stmt(db,
                               "SELECT id, jobId, customerId, mechanicId, rating, comment, createdAt "
                               "FROM reviews WHERE mechanicId = ?");
        stmt.bind(1, static_cast<int64_t>(mechanicId));
        while (stmt.executeStep())
        {
            ReviewRecord r;
            r.id = stmt.getColumn(0).getInt64();
            r.jobId = stmt.getColumn(1).getInt64();
            r.customerId = stmt.getColumn(2).getInt64();
            r.mechanicId = stmt.getColumn(3).getInt64();
            r.rating = stmt.getColumn(4).getInt();
            r.comment = stmt.getColumn(5).getText();
            r.createdAt = stmt.getColumn(6).getText();
            results.push_back(std::move(r));
        }
        return results;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("listReviewsForMechanic failed: ") + e.what());
    }
}
bool DatabaseManager::deleteReview(ReviewId reviewId)
{
    SQLite::Statement stmt(db,
                           "DELETE FROM reviews WHERE id=?");
    stmt.bind(1, static_cast<int64_t>(reviewId));
    return stmt.exec() > 0;
}

// DEPRECATED: plaintext comparison – use AuthService::loginUser() instead.
bool DatabaseManager::verifyLogin(const std::string &email, const std::string & /*password*/)
{
    (void)email;
    return false;
}

bool DatabaseManager::emailExists(const std::string &email)
{
    return getUserRecordByEmail(email).has_value();
}

void DatabaseManager::resetDatabase()
{
    try
    {
        db.exec("PRAGMA foreign_keys = OFF");
        db.exec("DROP TABLE IF EXISTS reviews");
        db.exec("DROP TABLE IF EXISTS job_notes");
        db.exec("DROP TABLE IF EXISTS jobs");
        db.exec("DROP TABLE IF EXISTS appointments");
        db.exec("DROP TABLE IF EXISTS mechanic_availability");
        db.exec("DROP TABLE IF EXISTS mechanics");
        db.exec("DROP TABLE IF EXISTS symptom_forms");
        db.exec("DROP TABLE IF EXISTS vehicles");
        db.exec("DROP TABLE IF EXISTS customers");
        db.exec("PRAGMA foreign_keys = ON");

        ensureAllSchemas(db);
    }
    catch (std::exception &e)
    {
        std::cerr << "Reset Database Error: " << e.what() << std::endl;
    }
}

bool DatabaseManager::updatePasswordHash(UserId userId, const std::string &newHash)
{
    try
    {
        SQLite::Statement query(db, "UPDATE customers SET password = ? WHERE id = ?");
        query.bind(1, newHash);
        query.bind(2, static_cast<int64_t>(userId));
        return query.exec() > 0;
    }
    catch (std::exception &e)
    {
        std::cerr << "Update Password Error: " << e.what() << std::endl;
        return false;
    }
}

std::vector<UserRecord> DatabaseManager::listAllUsers()
{
    std::vector<UserRecord> result;
    try
    {
        SQLite::Statement query(db, "SELECT id, name, phone, email, password, role, createdAt FROM customers");
        while (query.executeStep())
        {
            UserRecord u;
            u.id = query.getColumn(0).getInt64();
            u.name = query.getColumn(1).isNull() ? "" : query.getColumn(1).getText();
            u.phone = query.getColumn(2).isNull() ? "" : query.getColumn(2).getText();
            u.email = query.getColumn(3).getText();
            u.passwordHash = query.getColumn(4).getText();
            u.role = static_cast<UserRole>(query.getColumn(5).getInt());
            u.createdAt = query.getColumn(6).getText();
            result.push_back(std::move(u));
        }
    }
    catch (std::exception &e)
    {
        std::cerr << "List All Users Error: " << e.what() << std::endl;
    }
    return result;
}

std::vector<UserRecord> DatabaseManager::listUsersByRole(UserRole role)
{
    std::vector<UserRecord> result;
    try
    {
        SQLite::Statement query(db, "SELECT id, name, phone, email, password, role, createdAt FROM customers WHERE role = ?");
        query.bind(1, static_cast<int>(role));
        while (query.executeStep())
        {
            UserRecord u;
            u.id = query.getColumn(0).getInt64();
            u.name = query.getColumn(1).isNull() ? "" : query.getColumn(1).getText();
            u.phone = query.getColumn(2).isNull() ? "" : query.getColumn(2).getText();
            u.email = query.getColumn(3).getText();
            u.passwordHash = query.getColumn(4).getText();
            u.role = static_cast<UserRole>(query.getColumn(5).getInt());
            u.createdAt = query.getColumn(6).getText();
            result.push_back(std::move(u));
        }
    }
    catch (std::exception &e)
    {
        std::cerr << "List Users By Role Error: " << e.what() << std::endl;
    }
    return result;
}

std::vector<MechanicRecord> DatabaseManager::listAllMechanics()
{
    return searchMechanics(MechanicSearchFilter{});
}

std::optional<MechanicRecord> DatabaseManager::getMechanicByEmail(const std::string &email)
{
    auto userOpt = getUserRecordByEmail(email);
    if (!userOpt.has_value() || userOpt->role != UserRole::MECHANIC)
        return std::nullopt;
    return getMechanicByUserId(userOpt->id);
}
AppointmentId DatabaseManager::createAppointment(const AppointmentRecord &req)
{
    try
    {
        ensureAppointmentsSchema(db);
        SQLite::Statement stmt(db,
                               "INSERT INTO appointments (customerId, mechanicId, vehicleId, symptomFormId, scheduledAt, status, note, createdAt) "
                               "VALUES (?, ?, ?, ?, ?, ?, ?, datetime('now'))");
        stmt.bind(1, static_cast<int64_t>(req.customerId));
        stmt.bind(2, static_cast<int64_t>(req.mechanicId));
        stmt.bind(3, static_cast<int64_t>(req.vehicleId));
        stmt.bind(4, static_cast<int64_t>(req.symptomFormId));
        stmt.bind(5, req.scheduledAt);
        stmt.bind(6, static_cast<int>(req.status));
        stmt.bind(7, req.note);
        stmt.exec();
        return static_cast<AppointmentId>(db.getLastInsertRowid());
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("createAppointment failed: ") + e.what());
    }
}

// ==================== Conversations & Messages ====================

ConversationId DatabaseManager::createConversation(UserId participantA, UserId participantB)
{
    // Normalize ordering so the UNIQUE constraint works consistently
    UserId a = std::min(participantA, participantB);
    UserId b = std::max(participantA, participantB);
    try
    {
        SQLite::Statement stmt(db,
            "INSERT INTO conversations (participantA, participantB) VALUES (?, ?)");
        stmt.bind(1, static_cast<int64_t>(a));
        stmt.bind(2, static_cast<int64_t>(b));
        stmt.exec();
        return static_cast<ConversationId>(db.getLastInsertRowid());
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("createConversation failed: ") + e.what());
    }
}

std::optional<ConversationRecord> DatabaseManager::findConversation(UserId userA, UserId userB)
{
    UserId a = std::min(userA, userB);
    UserId b = std::max(userA, userB);
    try
    {
        SQLite::Statement stmt(db,
            "SELECT id, participantA, participantB, createdAt "
            "FROM conversations WHERE participantA = ? AND participantB = ?");
        stmt.bind(1, static_cast<int64_t>(a));
        stmt.bind(2, static_cast<int64_t>(b));
        if (stmt.executeStep())
        {
            ConversationRecord rec;
            rec.id = stmt.getColumn(0).getInt64();
            rec.participantA = stmt.getColumn(1).getInt64();
            rec.participantB = stmt.getColumn(2).getInt64();
            rec.createdAt = stmt.getColumn(3).getString();
            return rec;
        }
        return std::nullopt;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("findConversation failed: ") + e.what());
    }
}

std::optional<ConversationRecord> DatabaseManager::getConversationById(ConversationId id)
{
    try
    {
        SQLite::Statement stmt(db,
            "SELECT id, participantA, participantB, createdAt "
            "FROM conversations WHERE id = ?");
        stmt.bind(1, static_cast<int64_t>(id));
        if (stmt.executeStep())
        {
            ConversationRecord rec;
            rec.id = stmt.getColumn(0).getInt64();
            rec.participantA = stmt.getColumn(1).getInt64();
            rec.participantB = stmt.getColumn(2).getInt64();
            rec.createdAt = stmt.getColumn(3).getString();
            return rec;
        }
        return std::nullopt;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("getConversationById failed: ") + e.what());
    }
}

std::vector<ConversationRecord> DatabaseManager::listConversationsForUser(UserId userId)
{
    std::vector<ConversationRecord> result;
    try
    {
        SQLite::Statement stmt(db,
            "SELECT id, participantA, participantB, createdAt "
            "FROM conversations WHERE participantA = ? OR participantB = ? "
            "ORDER BY createdAt DESC");
        stmt.bind(1, static_cast<int64_t>(userId));
        stmt.bind(2, static_cast<int64_t>(userId));
        while (stmt.executeStep())
        {
            ConversationRecord rec;
            rec.id = stmt.getColumn(0).getInt64();
            rec.participantA = stmt.getColumn(1).getInt64();
            rec.participantB = stmt.getColumn(2).getInt64();
            rec.createdAt = stmt.getColumn(3).getString();
            result.push_back(rec);
        }
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("listConversationsForUser failed: ") + e.what());
    }
    return result;
}

MessageId DatabaseManager::createMessage(ConversationId conversationId, UserId senderId, const std::string &content)
{
    try
    {
        SQLite::Statement stmt(db,
            "INSERT INTO messages (conversationId, senderId, content) VALUES (?, ?, ?)");
        stmt.bind(1, static_cast<int64_t>(conversationId));
        stmt.bind(2, static_cast<int64_t>(senderId));
        stmt.bind(3, content);
        stmt.exec();
        return static_cast<MessageId>(db.getLastInsertRowid());
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("createMessage failed: ") + e.what());
    }
}

std::vector<MessageRecord> DatabaseManager::listMessagesForConversation(ConversationId conversationId)
{
    std::vector<MessageRecord> result;
    try
    {
        SQLite::Statement stmt(db,
            "SELECT id, conversationId, senderId, content, createdAt "
            "FROM messages WHERE conversationId = ? ORDER BY createdAt ASC");
        stmt.bind(1, static_cast<int64_t>(conversationId));
        while (stmt.executeStep())
        {
            MessageRecord rec;
            rec.id = stmt.getColumn(0).getInt64();
            rec.conversationId = stmt.getColumn(1).getInt64();
            rec.senderId = stmt.getColumn(2).getInt64();
            rec.content = stmt.getColumn(3).getString();
            rec.createdAt = stmt.getColumn(4).getString();
            result.push_back(rec);
        }
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("listMessagesForConversation failed: ") + e.what());
    }
    return result;
}

std::optional<MessageRecord> DatabaseManager::getLastMessage(ConversationId conversationId)
{
    try
    {
        SQLite::Statement stmt(db,
            "SELECT id, conversationId, senderId, content, createdAt "
            "FROM messages WHERE conversationId = ? ORDER BY createdAt DESC LIMIT 1");
        stmt.bind(1, static_cast<int64_t>(conversationId));
        if (stmt.executeStep())
        {
            MessageRecord rec;
            rec.id = stmt.getColumn(0).getInt64();
            rec.conversationId = stmt.getColumn(1).getInt64();
            rec.senderId = stmt.getColumn(2).getInt64();
            rec.content = stmt.getColumn(3).getString();
            rec.createdAt = stmt.getColumn(4).getString();
            return rec;
        }
        return std::nullopt;
    }
    catch (const SQLite::Exception &e)
    {
        throw std::runtime_error(std::string("getLastMessage failed: ") + e.what());
    }
}
