// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests for src/calendarformat.cpp. Run with tools/run-tests.sh.

#include <cstdio>
#include <QStringList>
#include "calendarformat.h"

static int fails = 0;
static void check(bool ok, const QString &got, int line) {
    if (!ok) { printf("FAIL line %d: got %s\n", line, qPrintable(got)); ++fails; } else printf("ok   line %d\n", line);
}
#define SAME(a, b) do { const QString _g = (a); check(_g == QString::fromUtf8(b), _g, __LINE__); } while (0)

static QByteArray response(const char *href, const char *props)
{
    return QByteArray("<d:response><d:href>") + href + "</d:href><d:propstat><d:prop>" + props
            + "</d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>";
}

int main() {
    using namespace CalendarFormat;
    const QByteArray rw = "<d:current-user-privilege-set><d:privilege><d:read/></d:privilege>"
                          "<d:privilege><d:write/></d:privilege></d:current-user-privilege-set>";
    const QByteArray ro = "<d:current-user-privilege-set><d:privilege><d:read/></d:privilege></d:current-user-privilege-set>";
    const QByteArray cal = "<d:resourcetype><d:collection/><cal:calendar/></d:resourcetype>";
    const QByteArray events = "<cal:supported-calendar-component-set><cal:comp name=\"VEVENT\"/></cal:supported-calendar-component-set>";
    const QByteArray tasks = "<cal:supported-calendar-component-set><cal:comp name=\"VTODO\"/></cal:supported-calendar-component-set>";
    QByteArray xml = "<?xml version=\"1.0\"?><d:multistatus xmlns:d=\"DAV:\" xmlns:cal=\"urn:ietf:params:xml:ns:caldav\""
                     " xmlns:x1=\"http://apple.com/ns/ical/\" xmlns:cs=\"http://calendarserver.org/ns/\">";
    xml += response("/remote.php/dav/calendars/ola/", "<d:resourcetype><d:collection/></d:resourcetype>");
    xml += response("/remote.php/dav/calendars/ola/work/", cal + events + rw + "<d:displayname>Work</d:displayname><x1:calendar-color>#E9322DFF</x1:calendar-color>");
    xml += response("/remote.php/dav/calendars/ola/personal/", cal + events + rw + "<d:displayname>Personal</d:displayname><x1:calendar-color>#0082c9</x1:calendar-color>");
    xml += response("/remote.php/dav/calendars/ola/tasks/", cal + tasks + rw + "<d:displayname>Tasks</d:displayname>");
    xml += response("/remote.php/dav/calendars/ola/team_shared_by_kari/", cal + events + ro + "<d:displayname>Team (Kari)</d:displayname>");
    xml += response("/remote.php/dav/calendars/ola/board_shared_by_per/", cal + events + rw + "<d:displayname>Board</d:displayname>");
    xml += response("/remote.php/dav/calendars/ola/holidays/", QByteArray("<d:resourcetype><d:collection/><cs:subscribed/></d:resourcetype>") + rw + "<d:displayname>Holidays</d:displayname>");
    xml += response("/remote.php/dav/calendars/ola/inbox/", "<d:resourcetype><d:collection/><cal:schedule-inbox/></d:resourcetype>" + rw);
    xml += response("/remote.php/dav/calendars/ola/trashbin/", "<d:resourcetype><d:collection/><x2:trash-bin xmlns:x2=\"http://nextcloud.com/ns\"/></d:resourcetype>" + rw);
    xml += response("/remote.php/dav/calendars/ola/m%C3%B8ter/", cal + rw + "<d:displayname></d:displayname>");
    xml += "</d:multistatus>";

    const QList<Calendar> list = calendars(xml);
    QStringList uris, names, colors;
    for (const Calendar &c : list) { uris << c.uri; names << c.name; colors << c.color; }
    SAME(uris.join(QLatin1Char(',')), "personal,board_shared_by_per,møter,work");
    SAME(names.join(QLatin1Char(',')), "Personal,Board,møter,Work");
    SAME(colors.join(QLatin1Char(',')), "#0082c9,,,#E9322D");
    SAME(QString::number(calendars("not xml").size()), "0");
    SAME(QString::number(calendarsQuery().contains("current-user-privilege-set") ? 1 : 0), "1");

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
