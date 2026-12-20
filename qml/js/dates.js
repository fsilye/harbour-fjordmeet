// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

// When something last happened, short, for the conversation list:
// the time today, "yesterday", the weekday this week, else the date.
function listTime(date) {
    if (!date || isNaN(date.getTime()))
        return ""
    var now = new Date()
    var today = new Date(now.getFullYear(), now.getMonth(), now.getDate())
    var day = new Date(date.getFullYear(), date.getMonth(), date.getDate())
    var days = Math.round((today.getTime() - day.getTime()) / 86400000)
    if (days <= 0)
        return Qt.formatTime(date, "hh:mm")
    if (days === 1) {
        //: In the conversation list: the last message came yesterday
        return qsTr("yesterday")
    }
    if (days < 7)
        return Qt.formatDate(date, "ddd")
    if (date.getFullYear() === now.getFullYear()) {
        //: Short date in the conversation list, Qt format: 20 Jan
        return Qt.formatDate(date, qsTr("d MMM"))
    }
    //: Short date in another year in the conversation list, Qt format: 20 Jan 2025
    return Qt.formatDate(date, qsTr("d MMM yyyy"))
}
