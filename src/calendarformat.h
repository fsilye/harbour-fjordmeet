// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_CALENDARFORMAT_H
#define FJORDMEET_CALENDARFORMAT_H

#include <QByteArray>
#include <QList>
#include <QString>

// The user's Nextcloud calendars over CalDAV (0.16, scheduling a meeting),
// apart from the network so it can be tested.
namespace CalendarFormat {

struct Calendar {
    QString uri;   // the last part of its address: "personal", what Talk asks for
    QString name;  // displayname, else the uri
    QString color; // "#0082c9", or "" when it has none
};

// The PROPFIND body for calendars()
QByteArray calendarsQuery();

// The calendars in an answer to calendarsQuery() on the calendar home
// (/remote.php/dav/calendars/<user>/, Depth 1) that the user can put
// events in: calendars with VEVENT and write access. Left out: the home
// itself, the inbox, outbox and trash bin, subscriptions and calendars
// shared read-only. "personal" first, then by name.
QList<Calendar> calendars(const QByteArray &xml);

}

#endif
