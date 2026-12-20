// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
.pragma library

// The user's status (0.12.4): its name and the colour of its dot, as
// Talk on the web shows them

function name(status) {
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
