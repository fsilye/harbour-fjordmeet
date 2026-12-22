// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// Schedule a meeting for the conversation (0.16; Talk 21, moderators):
// title, day, start, length, calendar, who is invited and a description.
// Talk makes the event in the chosen calendar with the call link as its
// place and invites by email (Room.scheduleMeeting). The page stays until
// the server answers, so a refusal can be fixed here.
Page {
    id: page

    property string token
    property string conversationName
    property string actionError
    property bool sending: false

    // The next whole hour; tomorrow at 9 when that is late in the evening
    function firstStart() {
        var d = new Date()
        d.setMinutes(0, 0, 0)
        d.setHours(d.getHours() + 1)
        if (d.getHours() >= 22 || d.getHours() < 7) {
            if (d.getHours() >= 22)
                d.setDate(d.getDate() + 1)
            d.setHours(9)
        }
        return d
    }

    property date start: firstStart()
    readonly property var minutesChoices: [15, 30, 45, 60, 90, 120, 180]
    property int minutes: 60
    property var chosen: [] // attendee ids when not everyone is invited

    function isChosen(id) { return chosen.indexOf(id) >= 0 }
    function toggle(id) {
        var list = chosen.slice()
        var at = list.indexOf(id)
        if (at >= 0)
            list.splice(at, 1)
        else
            list.push(id)
        chosen = list
    }

    function lengthText(m) {
        //: Meeting length in minutes; %1 is the number
        if (m < 60) return qsTr("%1 min").arg(m)
        //: Meeting length: one hour
        if (m === 60) return qsTr("1 hour")
        //: Meeting length: one and a half hours
        if (m === 90) return qsTr("1½ hours")
        //: Meeting length in whole hours; %1 is the number
        return qsTr("%1 hours").arg(m / 60)
    }

    function errorText(detail) {
        //: Scheduling a meeting failed: the calendar can't take it
        if (detail.indexOf("calendar") >= 0) return qsTr("The meeting could not be put in this calendar. Choose another one.")
        //: Scheduling a meeting failed: the user has no email address in Nextcloud
        if (detail.indexOf("email") >= 0) return qsTr("Your Nextcloud account has no email address, which the invitation needs. Add one in Nextcloud's personal settings.")
        //: Scheduling a meeting failed: the start is in the past
        if (detail.indexOf("start") >= 0) return qsTr("The start has already passed. Choose a later time.")
        //: Scheduling a meeting failed: the end is before the start
        if (detail.indexOf("end") >= 0) return qsTr("The meeting must end after it starts.")
        //: Scheduling a meeting failed: not possible in this conversation
        if (detail.indexOf("conversation") >= 0) return qsTr("A meeting can't be scheduled in this conversation.")
        //: Scheduling a meeting failed; %1 is the server's error
        return qsTr("Could not schedule the meeting (%1)").arg(detail)
    }

    readonly property bool inviteAll: inviteBox.currentIndex === 0
    readonly property bool canSend: !sending && calendars.list.length > 0 && calendarBox.currentIndex >= 0
                                    && start.getTime() > Date.now() && (inviteAll || chosen.length > 0)

    function send() {
        actionError = ""
        sending = true
        var end = new Date(start.getTime() + minutes * 60000)
        room.scheduleMeeting(calendars.list[calendarBox.currentIndex].uri, start, end,
                             titleField.text, descriptionArea.text, inviteAll, chosen)
    }

    allowedOrientations: Orientation.All

    Room {
        id: room
        token: page.token
        onActionDone: {
            if (action !== "meeting")
                return
            page.sending = false
            //: Notice after a meeting was put in the calendar and the invitations sent
            Notices.show(qsTr("Meeting scheduled"), Notice.Short)
            pageStack.pop()
        }
        onActionFailed: {
            if (action !== "meeting")
                return
            page.sending = false
            page.actionError = page.errorText(detail)
        }
    }

    Calendars {
        id: calendars
    }

    ParticipantsModel {
        id: participants
        token: page.token
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            PageHeader {
                //: Title of the page for scheduling a meeting from a conversation
                title: qsTr("Schedule a meeting")
                description: page.conversationName
            }

            TextField {
                id: titleField
                width: parent.width
                //: Schedule a meeting: the meeting's title
                label: qsTr("Title")
                placeholderText: page.conversationName
                text: page.conversationName
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
            }

            ValueButton {
                //: Schedule a meeting: the day
                label: qsTr("Day")
                value: Format.formatDate(page.start, Formatter.DateFull)
                onClicked: {
                    var dialog = pageStack.push("Sailfish.Silica.DatePickerDialog", { date: page.start })
                    dialog.accepted.connect(function() {
                        var d = new Date(page.start)
                        d.setFullYear(dialog.year, dialog.month - 1, dialog.day)
                        page.start = d
                    })
                }
            }

            ValueButton {
                //: Schedule a meeting: when it starts
                label: qsTr("Start")
                value: Format.formatDate(page.start, Formatter.TimeValue)
                onClicked: {
                    var dialog = pageStack.push("Sailfish.Silica.TimePickerDialog",
                                                { hour: page.start.getHours(), minute: page.start.getMinutes() })
                    dialog.accepted.connect(function() {
                        var d = new Date(page.start)
                        d.setHours(dialog.hour, dialog.minute, 0, 0)
                        page.start = d
                    })
                }
            }

            ComboBox {
                //: Schedule a meeting: how long it lasts
                label: qsTr("Length")
                currentIndex: page.minutesChoices.indexOf(page.minutes)
                menu: ContextMenu {
                    Repeater {
                        model: page.minutesChoices
                        MenuItem {
                            text: page.lengthText(modelData)
                            onClicked: page.minutes = modelData
                        }
                    }
                }
            }

            ComboBox {
                id: calendarBox
                //: Schedule a meeting: the user's calendar the meeting goes in
                label: qsTr("Calendar")
                enabled: calendars.list.length > 0
                currentIndex: calendars.list.length > 0 ? 0 : -1
                menu: ContextMenu {
                    Repeater {
                        model: calendars.list
                        MenuItem { text: modelData.name }
                    }
                }
            }

            Label {
                visible: text !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: calendars.error !== "" ? Theme.errorColor : Theme.secondaryHighlightColor
                text: calendars.loading
                      //: Schedule a meeting: the calendars are being read
                      ? qsTr("Fetching the calendars …")
                      : calendars.error !== ""
                        //: Schedule a meeting: reading the calendars failed; %1 is the error
                        ? qsTr("Could not read the calendars (%1)").arg(calendars.error)
                        : calendars.list.length === 0
                          //: Schedule a meeting: the user has no calendar to put the meeting in
                          ? qsTr("You have no calendar in Nextcloud that you can write in.")
                          : ""
            }

            ComboBox {
                id: inviteBox
                //: Schedule a meeting: who gets an invitation
                label: qsTr("Invite")
                //: Schedule a meeting: footnote about invitations
                description: qsTr("Invitations go by email to participants with an email address in Nextcloud.")
                menu: ContextMenu {
                    //: Schedule a meeting: invite everyone in the conversation
                    MenuItem { text: qsTr("Everyone in the conversation") }
                    //: Schedule a meeting: choose who is invited
                    MenuItem { text: qsTr("Chosen participants") }
                }
            }

            Repeater {
                model: page.inviteAll ? null : participants
                TextSwitch {
                    visible: !model.isMe && (model.actorType === "users" || model.actorType === "emails")
                    height: visible ? implicitHeight : 0
                    text: model.displayName
                    checked: page.isChosen(model.attendeeId)
                    automaticCheck: false
                    onClicked: page.toggle(model.attendeeId)
                }
            }

            TextArea {
                id: descriptionArea
                width: parent.width
                //: Schedule a meeting: optional text for the invitation
                label: qsTr("Description")
                //: Schedule a meeting: placeholder of the description
                placeholderText: qsTr("Description (optional)")
            }

            Label {
                visible: page.actionError !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                text: page.actionError
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
            }

            Item { width: 1; height: Theme.paddingLarge }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                enabled: page.canSend
                //: Schedule a meeting: put it in the calendar and send the invitations
                text: page.sending ? qsTr("Scheduling …") : qsTr("Schedule")
                onClicked: page.send()
            }

            Label {
                visible: page.start.getTime() <= Date.now()
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                //: Schedule a meeting: the chosen start has passed
                text: qsTr("The start has already passed.")
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryHighlightColor
            }
        }

        VerticalScrollDecorator {}
    }
}
