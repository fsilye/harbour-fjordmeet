// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "calendarformat.h"

#include <QUrl>
#include <QXmlStreamReader>

#include <algorithm>

namespace CalendarFormat {

namespace {
const QString DavNs = QStringLiteral("DAV:");
const QString CalNs = QStringLiteral("urn:ietf:params:xml:ns:caldav");
const QString AppleNs = QStringLiteral("http://apple.com/ns/ical/");
}

QByteArray calendarsQuery()
{
    return QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<d:propfind xmlns:d=\"DAV:\" xmlns:c=\"urn:ietf:params:xml:ns:caldav\" xmlns:a=\"http://apple.com/ns/ical/\">"
        "<d:prop><d:resourcetype/><d:displayname/><a:calendar-color/>"
        "<c:supported-calendar-component-set/><d:current-user-privilege-set/></d:prop></d:propfind>");
}

QList<Calendar> calendars(const QByteArray &xml)
{
    QList<Calendar> result;
    QXmlStreamReader r(xml);
    Calendar c;
    bool calendar = false, special = false, hasComponents = false, events = false, writable = false;
    bool inStat = false; // inside a propstat whose status is not 200 we ignore nothing: props there are empty
    QString inside;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            const QString name = r.name().toString();
            const QString ns = r.namespaceUri().toString();
            if (ns == DavNs && name == QLatin1String("response")) {
                c = Calendar();
                calendar = special = hasComponents = events = writable = false;
            } else if (ns == DavNs && name == QLatin1String("propstat")) {
                inStat = true;
            } else if (ns == DavNs && name == QLatin1String("href") && inside.isEmpty() && !inStat) {
                QString href = QUrl::fromPercentEncoding(r.readElementText().trimmed().toUtf8());
                while (href.endsWith(QLatin1Char('/')))
                    href.chop(1);
                c.uri = href.section(QLatin1Char('/'), -1);
            } else if (ns == DavNs && name == QLatin1String("displayname")) {
                c.name = r.readElementText().trimmed();
            } else if (ns == AppleNs && name == QLatin1String("calendar-color")) {
                const QString color = r.readElementText().trimmed();
                c.color = color.size() == 9 ? color.left(7) : color; // #rrggbbaa -> #rrggbb
            } else if ((ns == DavNs && (name == QLatin1String("resourcetype") || name == QLatin1String("current-user-privilege-set")))
                       || (ns == CalNs && name == QLatin1String("supported-calendar-component-set"))) {
                inside = name;
            } else if (inside == QLatin1String("resourcetype")) {
                if (ns == CalNs && name == QLatin1String("calendar"))
                    calendar = true;
                else if (name == QLatin1String("schedule-inbox") || name == QLatin1String("schedule-outbox")
                         || name == QLatin1String("subscribed") || name == QLatin1String("deleted-calendar")
                         || name == QLatin1String("trash-bin"))
                    special = true;
            } else if (inside == QLatin1String("supported-calendar-component-set") && name == QLatin1String("comp")) {
                hasComponents = true;
                if (r.attributes().value(QStringLiteral("name")).toString().compare(QStringLiteral("VEVENT"), Qt::CaseInsensitive) == 0)
                    events = true;
            } else if (inside == QLatin1String("current-user-privilege-set") && ns == DavNs
                       && (name == QLatin1String("write") || name == QLatin1String("write-content")
                           || name == QLatin1String("all"))) {
                writable = true;
            }
        } else if (r.isEndElement()) {
            const QString name = r.name().toString();
            if (name == inside) {
                inside.clear();
            } else if (r.namespaceUri() == DavNs && name == QLatin1String("propstat")) {
                inStat = false;
            } else if (r.namespaceUri() == DavNs && name == QLatin1String("response")) {
                if (calendar && !special && (events || !hasComponents) && writable && !c.uri.isEmpty()
                        && c.uri != QLatin1String("inbox") && c.uri != QLatin1String("outbox")
                        && c.uri != QLatin1String("trashbin")) {
                    if (c.name.isEmpty())
                        c.name = c.uri;
                    result << c;
                }
            }
        }
    }
    std::stable_sort(result.begin(), result.end(), [](const Calendar &a, const Calendar &b) {
        const bool pa = a.uri == QLatin1String("personal"), pb = b.uri == QLatin1String("personal");
        if (pa != pb)
            return pa;
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });
    return result;
}

}
