/**
 * @file DateTimeUtils.h
 * @brief Utility functions for parsing and formatting date/time strings.
 * @author Aaron Serro, Daimen Miller, Kalan Roye, Sviatoslav Kolodii, Shane Edelstein
 */

#pragma once

#include <QtCore/QDateTime>
#include <QtCore/QLocale>
#include <QtCore/QString>

namespace DateTimeUtils
{
    inline QString formatIsoDateTime(const QString &value,
                                     const QString &emptyFallback = QStringLiteral("N/A"))
    {
        const QString trimmed = value.trimmed();
        if (trimmed.isEmpty())
        {
            return emptyFallback;
        }

        QDateTime parsed = QDateTime::fromString(trimmed, Qt::ISODateWithMs);
        if (!parsed.isValid())
        {
            parsed = QDateTime::fromString(trimmed, Qt::ISODate);
        }

        if (!parsed.isValid())
        {
            return trimmed;
        }

        const QDateTime local = parsed.toLocalTime();

        // Force 12-hour output with AM/PM suffix across the client UI.
        QString formatted = QLocale::system().toString(local, QStringLiteral("MMM d, yyyy h:mm AP"));
        if (formatted.isEmpty())
        {
            formatted = local.toString(QStringLiteral("MMM d, yyyy h:mm AP"));
        }
        return formatted;
    }
} // namespace DateTimeUtils
