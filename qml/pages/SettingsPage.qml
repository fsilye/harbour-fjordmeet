// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// Notifications (0.8): on or off, running in the background, how often to
// ask the server, do not disturb; the text editor; and emoji (0.12.1).
Page {
    id: page

    allowedOrientations: Orientation.All

    function minutesIndex(minutes) {
        return minutes <= 2 ? 0 : minutes <= 5 ? 1 : minutes <= 15 ? 2 : 3
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            PageHeader {
                //: Title of the settings page
                title: qsTr("Settings")
            }

            SectionHeader {
                //: Settings section
                text: qsTr("Notifications")
            }

            TextSwitch {
                //: Settings: notifications for new messages and calls
                text: qsTr("Notifications")
                //: Settings: below the notifications switch
                description: qsTr("New messages and calls in your conversations, as Talk on the server announces them")
                checked: settings.notifications
                automaticCheck: false
                onClicked: settings.notifications = !settings.notifications
            }

            TextSwitch {
                enabled: settings.notifications
                //: Settings: keep FjordMeet running without a window
                text: qsTr("Keep running when closed")
                //: Settings: below "Keep running when closed"
                description: qsTr("Notifications come also when the app is closed, and after the phone restarts. Turn off to get them only while FjordMeet is open.")
                checked: settings.keepRunning
                automaticCheck: false
                onClicked: settings.keepRunning = !settings.keepRunning
            }

            TextSwitch {
                enabled: settings.notifications
                //: Settings: do not disturb
                text: qsTr("Do not disturb")
                description: account.hasUserStatus
                             //: Settings: below "Do not disturb" when the server has user status
                             ? qsTr("Notifications without sound or banner. Also sets your status on the server, so others see it.")
                             //: Settings: below "Do not disturb" without user status on the server
                             : qsTr("Notifications without sound or banner.")
                checked: notifier.quiet
                automaticCheck: false
                onClicked: settings.doNotDisturb = !notifier.quiet
            }

            ComboBox {
                enabled: settings.notifications && !notifier.pushConnected
                //: Settings: how often FjordMeet asks the server when it has no push
                label: qsTr("Check for new messages")
                currentIndex: page.minutesIndex(settings.checkMinutes)
                description: account.hasPush
                             //: Settings: below "Check for new messages" when the server has notify_push
                             ? qsTr("Your server sends notifications at once (push); this is used only when that connection is down.")
                             //: Settings: below "Check for new messages" without push on the server
                             : qsTr("Your server has no push (notify_push), so FjordMeet asks it. More often uses more battery.")
                menu: ContextMenu {
                    //: Settings: check every 2–3 minutes
                    MenuItem { text: qsTr("Every 2–3 minutes"); onClicked: settings.checkMinutes = 2 }
                    //: Settings: check every 5 minutes
                    MenuItem { text: qsTr("Every 5 minutes"); onClicked: settings.checkMinutes = 5 }
                    //: Settings: check every 15 minutes
                    MenuItem { text: qsTr("Every 15 minutes"); onClicked: settings.checkMinutes = 15 }
                    //: Settings: check every 30 minutes
                    MenuItem { text: qsTr("Every 30 minutes"); onClicked: settings.checkMinutes = 30 }
                }
            }

            // How notifications get here now
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: notifier.error !== "" ? Theme.errorColor : Theme.secondaryHighlightColor
                text: {
                    if (!settings.notifications)
                        return ""
                    if (!account.loggedIn)
                        //: Settings: notifications need a login
                        return qsTr("Log in to get notifications.")
                    if (!account.hasNotifications)
                        //: Settings: the server lacks the Notifications app
                        return qsTr("Your server does not have the Notifications app, so FjordMeet cannot show notifications.")
                    var how = notifier.pushConnected
                            //: Settings status: notify_push connected
                            ? qsTr("Push from the server is connected.")
                            //: Settings status: asking the server every few minutes
                            : qsTr("Asking the server every %n minute(s).", "", settings.checkMinutes)
                    if (notifier.error !== "")
                        //: Settings status: %1 is the HTTP status or the network's error
                        return how + " " + qsTr("The last check failed (%1).").arg(notifier.error)
                    if (notifier.lastCheck && !isNaN(notifier.lastCheck.getTime()))
                        //: Settings status: %1 is a time of day
                        return how + " " + qsTr("Last checked %1.").arg(Format.formatDate(notifier.lastCheck, Formatter.TimeValue))
                    return how
                }
            }

            SectionHeader {
                visible: account.hasUserStatus
                //: Settings section about the user's status
                text: qsTr("Status")
            }

            TextSwitch {
                visible: account.hasUserStatus
                //: Settings: status "In a meeting" from the Nextcloud calendar
                text: qsTr("In a meeting from the calendar")
                //: Settings: below "In a meeting from the calendar"
                description: qsTr("While your Nextcloud calendar has a meeting, your status is “In a meeting” with a calendar icon. FjordMeet asks Nextcloud every 5 minutes, also in the background, so it comes and goes on time. Nextcloud on the web can still set it when this is off.")
                checked: settings.calendarStatus
                automaticCheck: false
                onClicked: settings.calendarStatus = !settings.calendarStatus
            }

            SectionHeader {
                //: Settings section
                text: qsTr("Writing")
            }

            TextSwitch {
                //: Settings: the rich text editor (also in the chat's pulley menu)
                text: qsTr("Rich text editor")
                //: Settings: below "Rich text editor"
                description: qsTr("Buttons for headings, bold, italic, links and lists; the message is sent as Markdown.")
                checked: settings.richTextEditor
                automaticCheck: false
                onClicked: settings.richTextEditor = !settings.richTextEditor
            }

            SectionHeader {
                //: Settings section
                text: qsTr("Calls")
            }

            ComboBox {
                //: Settings: which camera a video call starts with
                label: qsTr("Camera for video calls")
                currentIndex: settings.callCamera === "rear" ? 1 : 0
                //: Settings: below "Camera for video calls"
                description: qsTr("Audio calls start without the camera; it can be turned on in the call.")
                menu: ContextMenu {
                    //: Settings: the camera on the screen side
                    MenuItem { text: qsTr("Front camera"); onClicked: settings.callCamera = "front" }
                    //: Settings: the camera on the back
                    MenuItem { text: qsTr("Rear camera"); onClicked: settings.callCamera = "rear" }
                }
            }

            SectionHeader {
                //: Settings section
                text: qsTr("Emoji")
            }

            // Nothing of Twemoji is in the package: turning this on downloads
            // it (src/twemoji.cpp), turning it off deletes it
            TextSwitch {
                //: Settings: show emoji as pictures and get an emoji button in the text editor
                text: qsTr("Emoji pictures")
                //: Settings: below "Emoji pictures"
                description: qsTr("Downloads the Twemoji pictures (about 6 MB) and the emoji names, and shows emoji with them. Adds an emoji button to the text editor. Turn off to delete them.")
                checked: twemoji.installed || twemoji.busy
                busy: twemoji.busy
                automaticCheck: false
                onClicked: {
                    if (twemoji.installed || twemoji.busy)
                        twemoji.remove()
                    else
                        twemoji.install()
                }
            }

            ProgressBar {
                visible: twemoji.busy
                width: parent.width
                minimumValue: 0
                maximumValue: 1
                value: twemoji.progress
                //: Settings, emoji: %1 is a percentage
                label: qsTr("Downloading … %1 %").arg(Math.round(twemoji.progress * 100))
            }

            Label {
                visible: !twemoji.busy && text !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: twemoji.error !== "" ? Theme.errorColor : Theme.secondaryHighlightColor
                text: twemoji.installed
                      //: Settings, emoji: %1 the versions, %2 the size in MB
                      ? qsTr("Installed · %1 · %2 MB").arg(twemoji.version)
                            .arg(Math.max(1, Math.round(twemoji.size / 1048576)))
                      : twemoji.error !== ""
                        //: Settings, emoji: %1 is what went wrong
                        ? qsTr("Could not download the emoji: %1").arg(twemoji.error)
                        : ""
            }

            Button {
                visible: !twemoji.busy && !twemoji.installed && twemoji.error !== ""
                anchors.horizontalCenter: parent.horizontalCenter
                //: Settings, emoji: download again after it failed
                text: qsTr("Try again")
                onClicked: twemoji.install()
            }
        }

        VerticalScrollDecorator {}
    }
}
