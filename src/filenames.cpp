// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#include "filenames.h"

namespace FileNames {

QString safe(const QString &name)
{
    QString safe = name;
    for (const QChar c : QStringLiteral("/\\:*?\"<>|"))
        safe.replace(c, QLatin1Char('_'));
    safe = safe.simplified();
    while (safe.startsWith(QLatin1Char('.')))
        safe.remove(0, 1);
    return safe.isEmpty() ? QStringLiteral("file") : safe.left(200);
}

QString numbered(const QString &name, int n)
{
    if (n <= 1)
        return name;
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    const QString base = dot > 0 ? name.left(dot) : name;
    const QString ext = dot > 0 ? name.mid(dot) : QString();
    return QStringLiteral("%1 (%2)%3").arg(base).arg(n).arg(ext);
}

}
