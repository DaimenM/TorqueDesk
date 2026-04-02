/**
 * @file AuthService.h
 * @brief Authentication service — registration, login, password hashing.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */
#pragma once

#include "DatabaseManager.h"
#include "Records.h"
#include <string>
#include <optional>
#include <DTO.h>

/// @brief Handles user registration, login, and password hashing via libsodium.
/// @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
class AuthService
{
public:
    /// @brief Construct the auth service with a shared DB manager.
    /// @param db Reference to the shared DatabaseManager.
    /// @throws std::runtime_error If libsodium initialization fails.
    explicit AuthService(DatabaseManager &db);

    /// @brief Hash a plaintext password using Argon2id (libsodium).
    /// @param plaintext The raw password string.
    /// @return Hashed string suitable for storage.
    /// @throws std::runtime_error If hashing fails due to memory limits.
    std::string hashPassword(const std::string &plaintext);

    /// @brief Verify a plaintext password against a stored hash.
    /// @param plaintext The raw password string.
    /// @param hash The stored password hash.
    /// @return True if the password matches.
    bool verifyPassword(const std::string &plaintext, const std::string &hash);

    /// @brief Validate inputs, hash password, create user in DB.
    /// @param fullName User display name.
    /// @param email User email address.
    /// @param phone User phone number.
    /// @param plaintextPassword Raw password to hash and store.
    /// @param role User role to assign.
    /// @return Authenticated user DTO for immediate session creation.
    /// @throws std::invalid_argument On validation failure.
    /// @throws std::runtime_error On hashing or database failure.
    AuthenticatedUserDTO registerUser(const std::string &fullName,
                                      const std::string &email,
                                      const std::string &phone,
                                      const std::string &plaintextPassword,
                                      UserRole role);

    /// @brief Attempt login with email + password.
    /// @param email User email address.
    /// @param plaintextPassword Raw password to verify.
    /// @return Authenticated user DTO on success, std::nullopt on bad credentials.
    std::optional<AuthenticatedUserDTO> loginUser(const std::string &email,
                                                  const std::string &plaintextPassword);

private:
    DatabaseManager &db_; ///< Shared DB instance.
};
