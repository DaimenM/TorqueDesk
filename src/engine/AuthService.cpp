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
    // libsodium must init before any crypto ops
    if (sodium_init() < 0)
        throw std::runtime_error("AuthService: failed to initialize libsodium");
}

std::string AuthService::hashPassword(const std::string &plaintext)
{
    char hash[crypto_pwhash_STRBYTES];
    // Argon2id with interactive cost params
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
    return crypto_pwhash_str_verify(hash.c_str(),
                                    plaintext.c_str(), plaintext.size()) == 0;
}

AuthenticatedUserDTO AuthService::registerUser(const std::string &fullName,
                                               const std::string &email,
                                               const std::string &phone,
                                               const std::string &plaintextPassword,
                                               UserRole role)
{
    // fail fast on obvious input issues
    if (fullName.empty())
        throw std::invalid_argument("Name is required");
    if (email.empty())
        throw std::invalid_argument("Email is required");
    if (plaintextPassword.size() < 8)
        throw std::invalid_argument("Password must be at least 8 characters");
    // prevent duplicate identities before doing expensive hash work
    if (db_.emailExists(email))
        throw std::invalid_argument("Email is already registered");

    std::string hash = hashPassword(plaintextPassword);

    // build user record and persist
    UserRecord rec{};
    rec.name = fullName;
    rec.email = email;
    rec.phone = phone;
    rec.passwordHash = hash;
    rec.role = role;

    UserId userId = db_.createUser(rec);
    if (userId <= 0)
        throw std::runtime_error("registerUser: failed to create user: " + db_.getLastError());

    return AuthenticatedUserDTO{userId, role, fullName, email};
}

std::optional<AuthenticatedUserDTO> AuthService::loginUser(const std::string &email,
                                                           const std::string &plaintextPassword)
{
    // look up user by email, verify hash
    auto user = db_.getUserRecordByEmail(email);
    // return nullopt so caller can map this to a generic auth failure
    if (!user.has_value())
        return std::nullopt;

    // avoid leaking whether email exists or password failed
    if (!verifyPassword(plaintextPassword, user->passwordHash))
        return std::nullopt;

    return AuthenticatedUserDTO{user->id, user->role, user->name, user->email};
}
