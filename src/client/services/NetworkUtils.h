/**
 * @file NetworkUtils.h
 * @brief Utility functions for handling network responses and errors.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */

#pragma once

#include <QString>
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace NetworkUtils
{

    inline QString extractErrorMessage(const QByteArray &body, const QString &fallback)
    {
        if (body.isEmpty())
            return fallback;

        const QJsonDocument doc = QJsonDocument::fromJson(body);
        if (doc.isObject())
        {
            const QJsonObject obj = doc.object();
            const QString message = obj.value("error").toString(
                obj.value("message").toString(
                    obj.value("detail").toString()));
            if (!message.trimmed().isEmpty())
                return message;
        }

        const QString plain = QString::fromUtf8(body).trimmed();
        if (!plain.isEmpty() && !plain.startsWith('<'))
            return plain;

        return fallback;
    }

} // namespace NetworkUtils
