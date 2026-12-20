// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// One line under the page header: offline, updating, or when the conversations
// were last updated
Item {
    id: status

    x: Theme.horizontalPageMargin
    width: parent.width - 2 * x
    height: visible ? row.height + Theme.paddingMedium : 0
    visible: account.loggedIn && text.text !== ""

    // Ticks once a minute, so "5 minutes ago" stays true
    property int tick: 0
    Timer {
        interval: 60000
        repeat: true
        running: status.visible && Qt.application.state === Qt.ApplicationActive
        onTriggered: status.tick++
    }

    function updatedText() {
        status.tick   // re-evaluate every minute
        if (!sync.lastSync || isNaN(sync.lastSync.getTime()))
            return ""
        //: When the conversations were last fetched from the server. %1 is e.g. "5 minutes ago"
        return qsTr("Updated %1").arg(Format.formatDate(sync.lastSync, Formatter.DurationElapsed))
    }

    Row {
        id: row
        anchors.right: parent.right
        spacing: Theme.paddingSmall

        Label {
            id: text
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, status.width)
            truncationMode: TruncationMode.Fade
            color: sync.offline || sync.error !== SyncEngine.NoError ? Theme.highlightColor
                                                                     : Theme.secondaryHighlightColor
            font.pixelSize: Theme.fontSizeExtraSmall
            text: {
                var updated = status.updatedText()
                if (sync.offline) {
                    //: No network: what is shown is what was stored. %1 is "Updated 5 minutes ago"
                    return updated !== "" ? qsTr("Offline · %1").arg(updated)
                                          //: No network, nothing stored yet
                                          : qsTr("Offline")
                }
                if (sync.syncing) {
                    //: Fetching changes from the server
                    return qsTr("Updating…")
                }
                if (sync.error === SyncEngine.ServerError) {
                    //: The server answered with an error. %1 is the HTTP status
                    return qsTr("Could not update (%1)").arg(sync.errorDetail)
                }
                return updated
            }
        }
    }
}
