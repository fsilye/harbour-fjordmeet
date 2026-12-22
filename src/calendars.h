// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_CALENDARS_H
#define FJORDMEET_CALENDARS_H

#include <QObject>
#include <QVariantList>

// The user's calendars in Nextcloud that a meeting can go in (0.16, CalDAV
// PROPFIND on the calendar home; see calendarformat). QML type FjordMeet
// 1.0 Calendars; it reads them when created. Log category
// fjordmeet.calendar.
class Calendars : public QObject
{
    Q_OBJECT
    // [{uri, name, color}], "personal" first
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    // The HTTP status or network error of a failed read, else ""
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit Calendars(QObject *parent = nullptr);

    QVariantList list() const { return m_list; }
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }

    Q_INVOKABLE void refresh();

signals:
    void changed();

private:
    QVariantList m_list;
    bool m_loading = false;
    QString m_error;
};

#endif
