// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef FJORDMEET_FILENAMES_H
#define FJORDMEET_FILENAMES_H

#include <QString>

// File names for downloads and uploads, kept apart for the tests
namespace FileNames {
// A name that is safe on the phone and on the server: no folders, no
// characters Windows clients refuse, no leading dot, at most 200 characters
QString safe(const QString &name);
// "name.jpg", 2 -> "name (2).jpg"; n <= 1 keeps the name
QString numbered(const QString &name, int n);
}

#endif
