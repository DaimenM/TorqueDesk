/**
 * @file TorqueNetworkManager.cpp
 * @brief Implementation of TorqueNetworkManager — centralized API communication,
 *        authentication token management, and global error handling.
 * @author Shane Edelstein
 */

#include "TorqueNetworkManager.h"

TorqueNetworkManager::TorqueNetworkManager(QObject *parent)
    : QObject(parent), baseUrl("http://localhost:6967") // For now, we hardcode the backend URL. In a real app, this might come from a config file or environment variable.
{

  // Initialize the Qt network engine
  manager = new QNetworkAccessManager(this);

  // Centralized Error Handling:
  // Whenever the manager finishes ANY request, route it through our custom slot first
  connect(manager, &QNetworkAccessManager::finished,
          this, &TorqueNetworkManager::onReplyFinished);
}

void TorqueNetworkManager::setAuthToken(const QString &token)
{
  authToken = token;
}

void TorqueNetworkManager::clearAuthToken()
{
  authToken.clear();
}

// Example of how the verbs are implemented
QNetworkReply *TorqueNetworkManager::get(const QString &endpoint)
{
  QNetworkRequest request = createRequest(endpoint);
  return manager->get(request); // Fires the request asynchronously
}

QNetworkReply *TorqueNetworkManager::post(const QString &endpoint, const QByteArray &body)
{
  QNetworkRequest request = createRequest(endpoint);
  return manager->post(request, body);
}

QNetworkReply *TorqueNetworkManager::put(const QString &endpoint, const QByteArray &body)
{
  QNetworkRequest request = createRequest(endpoint);
  return manager->put(request, body);
}

QNetworkReply *TorqueNetworkManager::patch(const QString &endpoint, const QByteArray &body)
{
  QNetworkRequest request = createRequest(endpoint);
  return manager->sendCustomRequest(request, "PATCH", body);
}

QNetworkReply *TorqueNetworkManager::deleteResource(const QString &endpoint)
{
  QNetworkRequest request = createRequest(endpoint);
  return manager->deleteResource(request);
}

// This runs automatically every time a network request finishes
void TorqueNetworkManager::onReplyFinished(QNetworkReply *reply)
{
  // Qt can report HTTP 4xx/5xx responses with `reply->error() == QNetworkReply::NoError`.
  // So we always look at the HTTP status code when available.
  const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

  // If we couldn't get a status code, it's likely a transport-level failure.
  // In that case, the service layer will handle it if needed.
  if (statusCode == 0)
    return;

  // Handle standard global errors that affect the whole app.
  if (statusCode == 401 && !authToken.isEmpty())
  {
    emit globalErrorOccurred(401, "Session expired. Please log in again.");
    clearAuthToken();
  }
  else if (statusCode >= 500)
  {
    emit globalErrorOccurred(statusCode, "Server error. Please try again later.");
  }

  // Note: We don't delete the reply object here using reply->deleteLater().
  // The service layer still needs to read it to handle specific errors (like a 400 Bad Request).
}

// Builds the base request so we don't have to repeat this code in get/post/patch
QNetworkRequest TorqueNetworkManager::createRequest(const QString &endpoint)
{
  QNetworkRequest request(QUrl(baseUrl + endpoint));

  // Tell the server we are sending and expecting JSON
  request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

  // If the user is logged in, attach their JWT to the Authorization header
  if (!authToken.isEmpty())
  {
    request.setRawHeader("Authorization", ("Bearer " + authToken).toUtf8());
  }

  return request;
}
