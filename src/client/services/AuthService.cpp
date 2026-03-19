// --------------------------------------------------------------------------
// This file is responsible for handling all user authentication.
// It acts as a middleman between the User Interface (the screens) and
// the server (the backend). It takes the user's typed information, packages
// it up, sends it over the internet, and tells the UI if it worked or failed.
// --------------------------------------------------------------------------

#include "AuthService.h"
#include <QNetworkReply> // Let's us receive responses from our web requests
#include <nlohmann/json.hpp>
#include "torquedesk/Json.h" // DTOs (Data Transfer Objects) define the shapes of our data

// This creates a shortcut so we can just type 'json' instead of 'nlohmann::json' every time
using json = nlohmann::json;

// --------------------------------------------------------------------------
// Constructor: This runs exactly once when an AuthService is created.
// --------------------------------------------------------------------------
AuthService::AuthService(TorqueNetworkManager *networkManager, QObject *parent)
    // We pass 'parent' to QObject so Qt automatically cleans up memory when we close the app.
    // We also save the 'networkManager' so this service can make internet requests later.
    : QObject(parent), network(networkManager)
{
}

// --------------------------------------------------------------------------
// registerAccount: Takes the information the user typed into the sign-up screen
// and sends it to the server to create a new account.
// --------------------------------------------------------------------------
void AuthService::registerAccount(const std::string &fullName, const std::string &email,
                                  const std::string &phone, const std::string &password,
                                  bool isMechanic)
{
  // 1. Build a JSON object. JSON is just a text format that web servers easily understand.
  json j;
  j["fullName"] = fullName;
  j["email"] = email;
  j["phone"] = phone;
  j["password"] = password;
  j["role"] = isMechanic ? "mechanic" : "customer";

  // 2. Convert that JSON object into plain text, and then into "Bytes" (raw data)
  // because that is what the network manager needs to send it over the internet.
  std::string jsonString = j.dump();
  QByteArray body = QByteArray::fromStdString(jsonString);

  // 3. Send the request! We tell our network manager to POST (send new data) to the "/auth/register" URL.
  // It gives us back a "reply" object which we can monitor to see when the server eventually responds.
  QNetworkReply *reply = network->post("/auth/register", body);

  // 4. Set an alarm (Connection). We tell Qt: "When this 'reply' announces it is completely finished downloading,
  // please run my 'onRegisterFinished' function."
  connect(reply, &QNetworkReply::finished, this, &AuthService::onRegisterFinished);
}

// --------------------------------------------------------------------------
// onRegisterFinished: This function wakes up automatically the moment the
// server answers our registration request.
// --------------------------------------------------------------------------
void AuthService::onRegisterFinished()
{
  // 1. Figure out which network request just finished. (sender() gets the object that woke us up)
  QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());

  // If it's empty (something went terribly wrong inside Qt), just stop here.
  if (!reply)
    return;

  // Tell Qt to delete this reply object from memory later when it's safe to do so.
  reply->deleteLater();

  // 2. Interpret by HTTP status code first.
  // Note: QNetworkReply::error() can still be NoError for HTTP 4xx/5xx,
  // so we must use the HTTP status code attribute instead of relying only on reply->error().
  const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

  // Read the response once; we use it for both success/failure handling.
  std::string responseData = reply->readAll().toStdString();

  auto tryParseAuthResult = [&]() -> std::optional<AuthResult>
  {
    try
    {
      json j = json::parse(responseData);
      return j.get<AuthResult>();
    }
    catch (...)
    {
      return std::nullopt;
    }
  };

  // Successful response: parse JSON and emit success.
  const bool is2xx = statusCode >= 200 && statusCode < 300;
  const bool looksLikeTransportOk = reply->error() == QNetworkReply::NoError;

  if ((is2xx || statusCode == 0) && looksLikeTransportOk)
  {
    if (auto resultOpt = tryParseAuthResult())
    {
      const AuthResult &result = *resultOpt;
      if (!result.token.empty())
        network->setAuthToken(QString::fromStdString(result.token));
      emit registerSuccessful(result);
      return;
    }
    // If statusCode is 0 we might have received an error JSON, so we fall
    // through to error extraction below.
  }

  // Non-2xx response: map common codes to friendly messages and/or show the
  // backend's JSON error payload.
  std::string serverError;
  try
  {
    // Server errors are in the form: {"error":"..."}
    json j = json::parse(responseData);
    serverError = j.value("error", std::string{});
  }
  catch (...)
  {
    // Ignore parse errors; we'll fallback to statusCode-based messaging.
  }

  if (!serverError.empty())
  {
    emit registerFailed(QString::fromStdString(serverError));
    return;
  }

  if (statusCode == 0 && reply->error() != QNetworkReply::NoError)
  {
    emit registerFailed(QString("Registration failed: %1").arg(reply->errorString()));
    return;
  }

  if (statusCode == 400)
    emit registerFailed("Invalid data provided.");
  else if (statusCode == 401)
    emit registerFailed("Unauthorized. Please check your registration details.");
  else
    emit registerFailed("Registration failed. Please try again.");
}

// --------------------------------------------------------------------------
// login: Takes an email and password from the login screen, packs it up,
// and asks the server if it matches a valid user.
// --------------------------------------------------------------------------
void AuthService::login(const std::string &email, const std::string &password)
{
  // 1. Build a JSON object containing just the login credentials
  json j;
  j["email"] = email;
  j["password"] = password;

  // 2. Convert to raw bytes so it can be sent over the internet
  std::string jsonString = j.dump();
  QByteArray body = QByteArray::fromStdString(jsonString);

  // 3. Send a POST request to the "/auth/login" URL.
  QNetworkReply *reply = network->post("/auth/login", body);

  // 4. Set our alarm. When the server replies, run 'onLoginFinished'.
  connect(reply, &QNetworkReply::finished, this, &AuthService::onLoginFinished);
}

// --------------------------------------------------------------------------
// onLoginFinished: Wakes up when the server replies to our login attempt.
// --------------------------------------------------------------------------
void AuthService::onLoginFinished()
{
  // 1. Grab the reply object that triggered this function
  QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
  if (!reply)
    return;

  // Mark it for deletion so we don't leak memory
  reply->deleteLater();

  // 2. Interpret by HTTP status code first.
  // QNetworkReply::error() may remain NoError for HTTP 4xx/5xx, so use statusCode.
  const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

  // Success: parse JSON, set token, navigate.
  if (statusCode >= 200 && statusCode < 300 && reply->error() == QNetworkReply::NoError)
  {
    try
    {
      std::string responseData = reply->readAll().toStdString();
      qDebug() << "Login response:" << QString::fromStdString(responseData);
      json j = json::parse(responseData);
      AuthResult result = j.get<AuthResult>();
      qDebug() << "Token:" << QString::fromStdString(result.token);
      network->setAuthToken(QString::fromStdString(result.token));
      emit loginSuccessful(result);
    }
    catch (const json::exception &e)
    {
      qDebug() << "JSON parse error:" << e.what();
      emit loginFailed("Data mismatch error: Could not read server response.");
    }
    return;
  }

  // Failure: map status codes to friendly messages.
  qDebug() << "Login failed, http status:" << statusCode << reply->errorString();
  if (statusCode == 401)
    emit loginFailed("Invalid email or password.");
  else
    emit loginFailed("Login failed. Please try again.");
}
