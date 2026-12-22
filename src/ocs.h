// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_OCS_H
#define FJORDMEET_OCS_H

#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QString>
#include <QVariantMap>

#include <functional>

// Calls to the server's OCS API with the account's login (0.9).
namespace Ocs {

// "a=1&b=x%20y"; a QStringList value becomes key[]=… for each item
QByteArray form(const QVariantMap &params);

// The path of Talk's API: spreed("v4/room") -> "/ocs/v2.php/apps/spreed/api/v4/room"
QString spreed(const QString &path);

// A conversation token or user id, made safe for a path
QString part(const QString &text);

// verb ("GET", "POST", "PUT", "DELETE") to path with params (the query for
// GET, else a form body). done(status, data, detail): status is the HTTP
// status (0: network error), data the answer's ocs.data, detail the text
// to show when it failed (the server's message where it gives one).
// Nothing is called when context is gone.
using Done = std::function<void(int status, const QJsonValue &data, const QString &detail)>;
void send(QObject *context, const QByteArray &verb, const QString &path,
          const QVariantMap &params, Done done);

// The same with a JSON body, for parameters a form can't carry: numbers
// that must stay numbers, an empty list, null (0.16)
void sendJson(QObject *context, const QByteArray &verb, const QString &path,
              const QJsonObject &body, Done done);

inline bool ok(int status) { return status >= 200 && status < 300; }

}

#endif
