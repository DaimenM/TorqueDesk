/**
 * @file AuthService.h
 * @brief Authentication service for registration, login, and password security.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
#pragma once

#include "DatabaseManager.h"
#include "Records.h"
#include <string>
#include <optional>
#include <DTO.h>

/**
 * @brief Handles account registration and credential verification.
 *
 * @details AuthService is the boundary between transport/database layers and
 * credential security concerns. It hashes plaintext passwords with libsodium's
 * Argon2id API before persistence and verifies login attempts against stored
 * hashes. The service also performs input validation and duplicate-email checks
 * so endpoint handlers can rely on consistent authentication behavior.
 *
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
class AuthService
{
public:
    /**
     * @brief Constructs AuthService and initializes libsodium.
     *
     * @details libsodium requires one-time process initialization before any
     * password hashing APIs can be used safely. The constructor fails fast if
     * that initialization cannot be completed.
     *
     * @param db Reference to the shared DatabaseManager instance.
     * @return None.
     * @throws std::runtime_error If libsodium initialization fails.
     */
    explicit AuthService(DatabaseManager &db);

    /**
     * @brief Hashes a plaintext password using Argon2id.
     *
     * @details Uses libsodium's encoded string format, which embeds algorithm,
     * cost parameters, and salt together with the hash. This allows future
     * verification without storing those values in separate columns.
     *
     * @param plaintext The raw password string supplied by the user.
     * @return Encoded password hash suitable for database storage.
     * @throws std::runtime_error If hashing fails (for example, memory pressure).
     */
    std::string hashPassword(const std::string &plaintext);

    /**
     * @brief Verifies a plaintext password against a stored hash.
     *
     * @details Delegates to libsodium verification so comparisons are handled
     * through hardened primitives instead of ad-hoc string matching logic.
     *
     * @param plaintext The raw password candidate from the login attempt.
     * @param hash The encoded hash retrieved from persistent storage.
     * @return True when the candidate password matches the stored hash; false otherwise.
     */
    bool verifyPassword(const std::string &plaintext, const std::string &hash);

    /**
     * @brief Registers a new user account.
     *
     * @details Performs basic input validation, rejects duplicate emails,
     * hashes the password with Argon2id, and persists the new user record.
     * On success, returns a DTO shaped for immediate session initialization.
     *
     * @param fullName Display name for the user profile.
     * @param email Unique email address used for authentication.
     * @param phone Contact phone number associated with the account.
     * @param plaintextPassword Raw password that will be hashed before storage.
     * @param role Role to assign to the newly created user.
     * @return AuthenticatedUserDTO containing identity metadata for the new user.
     * @throws std::invalid_argument On validation failure or duplicate email.
     * @throws std::runtime_error On hashing failure or database write failure.
     */
    AuthenticatedUserDTO registerUser(const std::string &fullName,
                                      const std::string &email,
                                      const std::string &phone,
                                      const std::string &plaintextPassword,
                                      UserRole role);

    /**
     * @brief Attempts login with email and plaintext password.
     *
     * @details Looks up the user by email and verifies the submitted password
     * against the stored hash. Credential mismatches return std::nullopt so
     * callers can emit a single generic authentication failure response.
     *
     * @param email Email address provided by the caller.
     * @param plaintextPassword Raw password candidate for verification.
     * @return AuthenticatedUserDTO on success; std::nullopt on failed authentication.
     */
    std::optional<AuthenticatedUserDTO> loginUser(const std::string &email,
                                                  const std::string &plaintextPassword);

private:
    DatabaseManager &db_; /**< Shared database instance used by all auth operations. */
};
