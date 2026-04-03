/**
 * @file AuthService.cpp
 * @brief Implementation of AuthService — password hashing (Argon2id via
 *        libsodium), user registration, and login verification.
 */
#include "AuthService.h"
#include <sodium.h>
#include <stdexcept>

AuthService::AuthService(DatabaseManager &db) : db_(db)
{
    // libsodium keeps global crypto state; if init fails, any downstream
    // hashing/verification call is unsafe. We fail service construction early
    // so startup catches the problem before handling real user traffic.
    if (sodium_init() < 0)
        throw std::runtime_error("AuthService: failed to initialize libsodium");
}

std::string AuthService::hashPassword(const std::string &plaintext)
{
    char hash[crypto_pwhash_STRBYTES];
    // crypto_pwhash_str outputs an encoded hash string that includes algorithm,
    // work factors, and salt. Storing this single value keeps schema simpler
    // and allows cost tuning in future hashes without breaking old accounts.
    if (crypto_pwhash_str(hash,
                          plaintext.c_str(), plaintext.size(),
                          crypto_pwhash_OPSLIMIT_INTERACTIVE,
                          crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0)
    {
        throw std::runtime_error("hashPassword: out of memory");
    }
    return std::string(hash);
}

bool AuthService::verifyPassword(const std::string &plaintext, const std::string &hash)
{
    // libsodium handles secure comparison semantics internally; a return value
    // of 0 means success and non-zero means mismatch or invalid hash format.
    return crypto_pwhash_str_verify(hash.c_str(),
                                    plaintext.c_str(), plaintext.size()) == 0;
}

AuthenticatedUserDTO AuthService::registerUser(const std::string &fullName,
                                               const std::string &email,
                                               const std::string &phone,
                                               const std::string &plaintextPassword,
                                               UserRole role)
{
    // Validate first so we reject malformed requests before any expensive work.
    if (fullName.empty())
        throw std::invalid_argument("Name is required");
    if (email.empty())
        throw std::invalid_argument("Email is required");
    if (plaintextPassword.size() < 8)
        throw std::invalid_argument("Password must be at least 8 characters");

    // Duplicate-email checks happen before Argon2id hashing to avoid spending
    // CPU/memory on credentials that can never be persisted.
    if (db_.emailExists(email))
        throw std::invalid_argument("Email is already registered");

    std::string hash = hashPassword(plaintextPassword);

    // Keep record creation explicit so field-to-column mapping remains obvious
    // when schema or DTO fields evolve.
    UserRecord rec{};
    rec.name = fullName;
    rec.email = email;
    rec.phone = phone;
    rec.passwordHash = hash;
    rec.role = role;

    // DatabaseManager returns a positive identifier on success. Zero/negative
    // indicates the create failed and getLastError() carries persistence detail.
    UserId userId = db_.createUser(rec);
    if (userId <= 0)
        throw std::runtime_error("registerUser: failed to create user: " + db_.getLastError());

    return AuthenticatedUserDTO{userId, role, fullName, email};
}

std::optional<AuthenticatedUserDTO> AuthService::loginUser(const std::string &email,
                                                           const std::string &plaintextPassword)
{
    // Lookup and verify are intentionally split: missing user and bad password
    // must produce the same outward behavior to avoid account enumeration.
    auto user = db_.getUserRecordByEmail(email);
    // Returning nullopt lets callers map all credential failures to one generic
    // response body/message rather than revealing which check failed.
    if (!user.has_value())
        return std::nullopt;

    // Keep failure semantics identical for unknown email and wrong password.
    if (!verifyPassword(plaintextPassword, user->passwordHash))
        return std::nullopt;

    return AuthenticatedUserDTO{user->id, user->role, user->name, user->email};
}
