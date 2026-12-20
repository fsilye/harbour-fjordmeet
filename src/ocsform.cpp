// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// The parts of ocs.h that need no account, kept apart for the tests

#include "ocs.h"

#include <QStringList>
#include <QUrl>

namespace Ocs {

QByteArray form(const QVariantMap &params)
{
    QByteArray body;
    for (auto it = params.constBegin(); it != params.constEnd(); ++it) {
        const QByteArray key = QUrl::toPercentEncoding(it.key());
        QStringList values;
        bool list = it.value().type() == QVariant::StringList || it.value().type() == QVariant::List;
        if (list)
            values = it.value().toStringList();
        else
            values << (it.value().type() == QVariant::Bool ? QString::number(it.value().toBool() ? 1 : 0)
                                                           : it.value().toString());
        for (const QString &value : values) {
            if (!body.isEmpty())
                body += '&';
            body += key + (list ? "%5B%5D=" : "=") + QUrl::toPercentEncoding(value);
        }
    }
    return body;
}

QString spreed(const QString &path)
{
    return QStringLiteral("/ocs/v2.php/apps/spreed/api/") + path;
}

QString part(const QString &text)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(text));
}

}
