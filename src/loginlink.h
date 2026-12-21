// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_LOGINLINK_H
#define FJORDMEET_LOGINLINK_H

#include <QString>

// The login link in the QR code Nextcloud shows for a new app password
// (Settings > Security > Devices & sessions > "Show QR code for mobile
// apps"), 0.14:
//   nc://login/user:LOGIN&password:APP-PASSWORD&server:https://cloud.example.org
namespace LoginLink {

// The parts of a login link; false if the text is not one
bool parse(const QString &text, QString *server, QString *user, QString *password);

}

#endif
