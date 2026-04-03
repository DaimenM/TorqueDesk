/**
 * @file TorqueNetworkManager.h
 * @brief Qt-based network manager for handling API requests to the Torque backend.
 * @author Shane Edelstein
 */

#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QString>
#include <QByteArray>

/**
 * @brief Centralized network manager for API communication with the Torque backend.
 *
 * TorqueNetworkManager encapsulates all HTTP interactions with the backend API, providing a clean interface for the service layer to perform GET, POST, PUT, PATCH, and DELETE requests. It also manages the authentication token (JWT) and ensures that all requests include necessary headers. The manager emits global error signals for any network issues, allowing the UI layer to respond to problems like authentication failures or server errors in a consistent way.
 */
class TorqueNetworkManager : public QObject
{

Q_OBJECT // requried for signals/slots

    public :
    // We pass a parent pointer here (standard Qt memory management),
    // but we will also pass this manager's pointer to our service classes (Dependency Injection)
    /**
     * @brief Constructs the TorqueNetworkManager with an optional parent for Qt's memory management.
     *
     * @details Initializes the QNetworkAccessManager and sets up a connection to handle all finished network replies through the onReplyFinished slot. The base URL for API calls is currently hardcoded to http://localhost:6967, but this could be made configurable in a real application.
     *
     * @param parent Optional QObject parent for memory management; defaults to nullptr.
     * @return None.
     */
    explicit TorqueNetworkManager(QObject *parent = nullptr);

  // Methods to manage the JWT token for authenticated requests
  /**
   * @brief Sets the JWT authentication token to be included in all subsequent API requests.
   *
   * @details This method should be called after a successful login to store the token. The token will be automatically attached to the Authorization header of all outgoing requests. To clear the token (for example, on logout), call clearAuthToken().
   *
   * @param token The JWT token string to be used for authentication.
   * @return None.
   */
  void setAuthToken(const QString &token);

  /**
   * @brief Clears the stored JWT authentication token, effectively logging the user out for future API requests.
   *
   * @details After calling this method, subsequent API requests will no longer include the Authorization header, and the backend will treat them as unauthenticated. This should be called when the user logs out or when an authentication failure is detected.
   *
   * @return None.
   */
  void clearAuthToken();

  // Core HTTP actions. They return QNetworkReply pointer so the
  // service layer can read the specific JSON response when it's ready.

  /**
   * @brief Performs an HTTP GET request to the specified API endpoint.
   *
   * @details Constructs a QNetworkRequest with the full URL (baseUrl + endpoint), attaches necessary headers including the JWT token if set, and initiates an asynchronous GET request. The caller can connect to the returned QNetworkReply's finished signal to handle the response when it arrives.
   *
   * @param endpoint The API endpoint path (e.g., "/mechanics/5/jobs").
   * @return A pointer to the QNetworkReply object representing the ongoing request.
   */
  QNetworkReply *get(const QString &endpoint);

  /**
   * @brief Performs an HTTP POST request to the specified API endpoint with the given JSON body.
   *
   * @details Similar to the GET method, but initiates a POST request and includes the provided body as the request payload. The body should be a JSON-formatted QByteArray. Headers are set appropriately for JSON content and authentication.
   *
   * @param endpoint The API endpoint path (e.g., "/appointments").
   * @param body The JSON payload to be sent in the POST request.
   * @return A pointer to the QNetworkReply object representing the ongoing request.
   */
  QNetworkReply *post(const QString &endpoint, const QByteArray &body);

  /**
   * @brief Performs an HTTP PUT request to the specified API endpoint with the given JSON body.
   *
   * @details Similar to the POST method, but initiates a PUT request. This is typically used for full updates of a resource. The body should be a JSON-formatted QByteArray, and headers are set for JSON content and authentication.
   *
   * @param endpoint The API endpoint path (e.g., "/mechanics/5/profile").
   * @param body The JSON payload to be sent in the PUT request.
   * @return A pointer to the QNetworkReply object representing the ongoing request.
   */
  QNetworkReply *put(const QString &endpoint, const QByteArray &body);

  /**
   * @brief Performs an HTTP PATCH request to the specified API endpoint with the given JSON body.
   *
   * @details Similar to the POST and PUT methods, but initiates a PATCH request, which is typically used for partial updates of a resource. The body should be a JSON-formatted QByteArray, and headers are set for JSON content and authentication.
   *
   * @param endpoint The API endpoint path (e.g., "/mechanics/5/profile").
   * @param body The JSON payload to be sent in the PATCH request.
   * @return A pointer to the QNetworkReply object representing the ongoing request.
   */
  QNetworkReply *patch(const QString &endpoint, const QByteArray &body);

  /**
   * @brief Performs an HTTP DELETE request to the specified API endpoint.
   *
   * @details Constructs a QNetworkRequest with the full URL (baseUrl + endpoint), attaches necessary headers including the JWT token if set, and initiates an asynchronous DELETE request. The caller can connect to the returned QNetworkReply's finished signal to handle the response when it arrives.
   *
   * @param endpoint The API endpoint path (e.g., "/vehicles/3").
   * @return A pointer to the QNetworkReply object representing the ongoing request.
   */
  QNetworkReply *deleteResource(const QString &endpoint); // 'delete' is a keyword

signals:
  // broadcasts major issues to the UI layer, like auth failures or server errors
  /**
   * @brief Signal emitted when a global error occurs during a network request.
   *
   * @details This signal is emitted from the onReplyFinished slot whenever a network reply indicates a significant error, such as an authentication failure (401) or a server error (5xx). The UI layer can connect to this signal to display appropriate error messages or trigger actions like redirecting to the login screen.
   *
   * @param statusCode The HTTP status code associated with the error (e.g., 401, 500).
   * @param message A user-friendly error message describing the issue.
   * @return None.
   */
  void globalErrorOccurred(int statusCode, const QString &message);

private slots:
  // Internal slot to handle all network replies and emit global errors if needed
  /**
   * @brief Slot that is called whenever a network reply finishes, used to check for global errors.
   *
   * @details This slot is connected to the QNetworkAccessManager's finished signal. It checks the HTTP status code of the reply and emits a globalErrorOccurred signal if it detects an authentication failure (401) or a server error (5xx). If the status code is 401, it also clears the stored authentication token, effectively logging the user out. For other status codes, it does not emit an error, allowing the service layer to handle specific cases as needed.
   *
   * @param reply The QNetworkReply object that has finished processing a network request.
   * @return None.
   */
  void onReplyFinished(QNetworkReply *reply);

private:
  QNetworkAccessManager *manager; /**< The Qt network access manager responsible for sending HTTP requests. */
  QString baseUrl;                /**< The base URL for all API requests (e.g., "http://localhost:6967"). */
  QString authToken;              /**< The JWT authentication token to be included in the Authorization header of all requests. */

  /**
   * @brief Helper function to create a QNetworkRequest with the full URL, JSON headers, and JWT token.
   *
   * @details This function is used internally by the get/post/put/patch/deleteResource methods to ensure that every request includes the correct URL (baseUrl + endpoint), sets the Content-Type header to application/json, and includes the Authorization header with the JWT token if it is set. This centralizes the request configuration logic and ensures consistency across all API calls.
   *
   * @param endpoint The API endpoint path to be appended to the base URL (e.g., "/mechanics/5/profile").
   * @return A configured QNetworkRequest object ready to be used for sending an HTTP request
   */
  QNetworkRequest createRequest(const QString &endpoint);
};
