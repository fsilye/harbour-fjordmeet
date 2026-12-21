// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "loginlink.h"

#include <QRegularExpression>
#include <QUrl>

namespace LoginLink {

bool parse(const QString &text, QString *server, QString *user, QString *password)
{
    const QString link = text.trimmed();
    const QString prefix = QStringLiteral("nc://login/");
    if (!link.startsWith(prefix, Qt::CaseInsensitive))
        return false;
    const QString rest = link.mid(prefix.size());
    // The keys in any order; a value runs to the next "&key:" (a login
    // name may itself have an "&" in it)
    static const QRegularExpression key(QStringLiteral("(?:^|&)(user|password|server):"));
    QRegularExpressionMatchIterator it = key.globalMatch(rest);
    QString names[3], values[3];
    int count = 0;
    int lastEnd = -1;
    QString lastName;
    auto take = [&](int end) {
        if (lastEnd < 0)
            return true;
        for (int i = 0; i < count; ++i) {
            if (names[i] == lastName)
                return false;   // a key twice
        }
        if (count == 3)
            return false;
        names[count] = lastName;
        values[count] = rest.mid(lastEnd, end - lastEnd);
        ++count;
        return true;
    };
    bool first = true;
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        if (first && m.capturedStart() != 0)
            return false;
        first = false;
        if (!take(m.capturedStart()))
            return false;
        lastName = m.captured(1);
        lastEnd = m.capturedEnd();
    }
    if (first || !take(rest.size()))
        return false;

    QString s, u, p;
    for (int i = 0; i < count; ++i) {
        if (names[i] == QLatin1String("server"))
            s = values[i];
        else if (names[i] == QLatin1String("user"))
            u = values[i];
        else
            p = values[i];
    }
    // Percent-encoded parts are decoded (some servers encode the login name)
    static const QRegularExpression encoded(QStringLiteral("%[0-9A-Fa-f]{2}"));
    if (u.contains(encoded))
        u = QUrl::fromPercentEncoding(u.toUtf8());
    if (s.contains(encoded))
        s = QUrl::fromPercentEncoding(s.toUtf8());
    s = s.trimmed();
    if (s.isEmpty() || u.isEmpty() || p.isEmpty())
        return false;
    if (!s.startsWith(QLatin1String("https://"), Qt::CaseInsensitive)
            && !s.startsWith(QLatin1String("http://"), Qt::CaseInsensitive))
        return false;
    if (server)
        *server = s;
    if (user)
        *user = u;
    if (password)
        *password = p;
    return true;
}

}
