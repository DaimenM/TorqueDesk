/**
 * @file AuthService.h
 * @brief Service for user registration and login, handling communication with the backend API.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */

#pragma once

#include <QObject>
#include <QString>

#include "../api/TorqueNetworkManager.h"
#include "torquedesk/DTO.h"

class AuthService : public QObject
{
  Q_OBJECT

public:
  /**
   * @brief Constructs the AuthService with a reference to the TorqueNetworkManager.
   *
   * @details The AuthService uses the TorqueNetworkManager to perform API requests for user registration and login. The network manager is injected into the service, allowing it to manage authentication tokens and handle responses centrally. The service also defines signals for successful and failed registration/login attempts, which can be connected to the UI layer for appropriate feedback.
   *
   * @param networkManager Pointer to the TorqueNetworkManager instance used for API communication.
   * @param parent Optional QObject parent for memory management; defaults to nullptr.
   * @return None.
   */
  explicit AuthService(TorqueNetworkManager *networkManager, QObject *parent = nullptr);

  /**
   * @brief Registers a new user account with the provided details.
   *
   * @details This method constructs a registration payload based on the provided parameters and sends it to the backend API using the TorqueNetworkManager. It handles both customer and mechanic registrations, including optional fields for mechanics. The service listens for the response and emits signals indicating success or failure, allowing the UI to react accordingly.
   *
   * @param fullName The full name of the user.
   * @param email The email address of the user, which will be used for login.
   * @param phone The phone number of the user.
   * @param password The plaintext password for the account, which will be securely hashed by the backend.
   * @param isMechanic A boolean flag indicating whether the account is for a mechanic or a customer.
   * @param shopName (Optional) The name of the mechanic's shop, required if isMechanic is true.
   * @param hourlyRate (Optional) The hourly rate for the mechanic, required if isMechanic is true.
   * @param specialties (Optional) The specialties of the mechanic, required if isMechanic is true.
   * @return None
   */
  void registerAccount(const std::string &fullName,
                       const std::string &email,
                       const std::string &phone,
                       const std::string &password,
                       bool isMechanic,
                       const std::string &shopName = {},
                       const std::string &hourlyRate = {},
                       const std::string &specialties = {});

  /**
   * @brief Logs in a user with the provided email and password.
   *
   * @details This method sends a login request to the backend API with the user's email and password. It listens for the response and emits signals indicating whether the login was successful or if it failed, allowing the UI to provide feedback to the user. On successful login, it also handles storing the authentication token for future requests.
   *
   * @param email The email address of the user attempting to log in.
   * @param password The plaintext password provided by the user for authentication.
   * @return None
   */
  void login(const std::string &email, const std::string &password);

signals:
  void registerSuccessful(const AuthResult &result);
  void registerFailed(const QString &errorMessage);

  // Emitted back to the UI when the network request finishes
  void loginSuccessful(const AuthResult &result); // pass the parsed DTO back to the UI
  void loginFailed(const QString &errorMessage);

private slots:
  void onRegisterFinished(); // Intercepts the specific reply for the registration request
  void onLoginFinished();    // Intercepts the specific reply for the login request

private:
  TorqueNetworkManager *network; /**< Pointer to the network manager for making API requests and managing auth tokens */
};
