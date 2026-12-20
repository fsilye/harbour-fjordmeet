// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import "../js/status.js" as Status

// The dot of a user's status (0.12.4), with a ring so it stands out on a
// picture
Rectangle {
    property string status
    property real size: Theme.paddingLarge
    property color ringColor: Theme.rgba(Theme.highlightDimmerColor, 1.0)

    visible: status !== ""
    width: size
    height: size
    radius: size / 2
    color: ringColor

    Rectangle {
        anchors.centerIn: parent
        width: parent.size * 0.7
        height: width
        radius: width / 2
        color: Status.color(parent.status)
    }
}
