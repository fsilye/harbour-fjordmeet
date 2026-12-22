// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
.pragma library

// The user's status (0.12.4): its name and the colour of its dot, as
// Talk on the web shows them

// messageId: "meeting" (or "busy-tentative") when the status is from the
// calendar (0.15)
function name(status, messageId) {
    //: User status set from the Nextcloud calendar: a meeting is going on now
    if (messageId === "meeting") return qsTr("In a meeting")
    //: User status set from the Nextcloud calendar: a meeting marked as tentative
    if (messageId === "busy-tentative") return qsTr("Perhaps in a meeting")
    switch (status) {
    //: User status
    case "online": return qsTr("Online")
    //: User status
    case "away": return qsTr("Away")
    //: User status
    case "dnd": return qsTr("Do not disturb")
    //: User status (Nextcloud 30 and newer: in a meeting or call)
    case "busy": return qsTr("Busy")
    //: User status: looks offline to others
    case "invisible": return qsTr("Invisible")
    //: User status
    case "offline": return qsTr("Offline")
    }
    return ""
}

function color(status) {
    switch (status) {
    case "online": return "#49b382"
    case "away": return "#f4a331"
    case "dnd": return "#ed484c"
    case "busy": return "#db0606"
    }
    return "#969696"
}
