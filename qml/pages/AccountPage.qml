// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0
import "../js/status.js" as Status
import "../js/twemoji.js" as Twemoji

// My account (0.12.4, mockup I): picture, name and status with the status
// message, the server, the space used, what the server's Talk allows, and
// logging out
Page {
    id: page

    allowedOrientations: Orientation.All

    readonly property bool loggedOut: account.state === Account.LoggedOut
    onLoggedOutChanged: if (loggedOut) pageStack.pop()

    readonly property string host: account.server.replace(/^https?:\/\//, "")

    // 2.1 GB, 340 MB
    function size(bytes) {
        if (bytes >= 1073741824)
            return (bytes / 1073741824).toLocaleString(Qt.locale(), "f", 1) + " GB"
        if (bytes >= 1048576)
            return Math.round(bytes / 1048576) + " MB"
        return Math.max(0, Math.round(bytes / 1024)) + " kB"
    }

    function clearText(at) {
        if (!at || isNaN(at.getTime()))
            return ""
        var today = new Date()
        var sameDay = at.toDateString() === today.toDateString()
        //: Account page: when the status message goes away. %1 a time or a day and time
        return qsTr("until %1").arg(sameDay ? Format.formatDate(at, Formatter.TimeValue)
                                            : Format.formatDate(at, Formatter.DateMediumWithoutYear) + " "
                                              + Format.formatDate(at, Formatter.TimeValue))
    }

    Component.onCompleted: myAccount.refresh(true)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            busy: myAccount.busy
            MenuItem {
                //: Account page pulley: the account's settings in Nextcloud on the web
                text: qsTr("Open the account in the browser")
                onClicked: Qt.openUrlExternally(account.server + "/index.php/settings/user")
            }
            MenuItem {
                //: Account page pulley: fetch status and details again
                text: qsTr("Update")
                onClicked: myAccount.refresh(true)
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                //: Header of the account page
                title: qsTr("My Account")
            }

            // Picture with the status dot
            Item {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Theme.itemSizeHuge
                height: width
                RoundAvatar {
                    anchors.fill: parent
                    size: parent.width
                    uid: account.userId
                    name: account.displayName
                }
                StatusDot {
                    anchors { right: parent.right; bottom: parent.bottom; margins: Theme.paddingSmall }
                    size: Theme.iconSizeSmallPlus
                    status: myAccount.status
                }
            }

            Column {
                width: parent.width
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, parent.width - 2 * Theme.horizontalPageMargin)
                    truncationMode: TruncationMode.Fade
                    text: account.displayName !== "" ? account.displayName : account.userId
                    font.pixelSize: Theme.fontSizeLarge
                    font.bold: true
                    color: Theme.highlightColor
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, parent.width - 2 * Theme.horizontalPageMargin)
                    truncationMode: TruncationMode.Fade
                    text: account.userId + " · " + page.host
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.secondaryHighlightColor
                }
                Label {
                    visible: myAccount.email !== ""
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, parent.width - 2 * Theme.horizontalPageMargin)
                    truncationMode: TruncationMode.Fade
                    text: myAccount.email
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }

            // The status card: tap to change (mockup J)
            BackgroundItem {
                visible: account.hasUserStatus
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                height: statusColumn.height + 2 * Theme.paddingLarge
                onClicked: pageStack.push(Qt.resolvedUrl("StatusPage.qml"))

                Rectangle {
                    anchors.fill: parent
                    radius: Theme.paddingMedium
                    color: Theme.rgba(Theme.primaryColor, 0.08)
                }

                Column {
                    id: statusColumn
                    x: Theme.paddingLarge
                    y: Theme.paddingLarge
                    width: parent.width - 2 * x
                    spacing: Theme.paddingSmall

                    Item {
                        width: parent.width
                        height: statusName.height
                        StatusDot {
                            id: dot
                            anchors.verticalCenter: parent.verticalCenter
                            size: Theme.paddingLarge
                            status: myAccount.status !== "" ? myAccount.status : "offline"
                            ringColor: "transparent"
                            opacity: myAccount.inMeeting ? 0 : 1
                        }
                        // In a meeting from the calendar (0.15): the calendar icon
                        Image {
                            anchors.centerIn: dot
                            visible: myAccount.inMeeting
                            width: Theme.iconSizeSmall
                            height: width
                            sourceSize { width: width; height: height }
                            source: "image://theme/icon-s-date?" + Status.color(myAccount.status)
                        }
                        Label {
                            id: statusName
                            anchors { left: dot.right; leftMargin: Theme.paddingMedium; right: change.left }
                            truncationMode: TruncationMode.Fade
                            text: myAccount.status !== "" ? Status.name(myAccount.status, myAccount.messageId)
                                                            //: Account page: the status is being fetched
                                                          : qsTr("Fetching the status …")
                            font.bold: true
                        }
                        Label {
                            id: change
                            anchors.right: parent.right
                            //: Account page: on the status card, opens the status page
                            text: qsTr("Change")
                            color: Theme.highlightColor
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }

                    Item {
                        width: parent.width
                        height: messageLabel.height
                        Label {
                            id: messageLabel
                            readonly property string plain: myAccount.message !== ""
                                    ? (myAccount.icon !== "" ? myAccount.icon + " " : "") + myAccount.message
                                      //: Account page: no status message is set
                                    : qsTr("No status message")
                            width: parent.width - (until.visible ? until.width + Theme.paddingMedium : 0)
                            truncationMode: TruncationMode.Fade
                            textFormat: twemoji.installed ? Text.StyledText : Text.PlainText
                            text: twemoji.installed ? Twemoji.emojifyText(plain, Math.round(font.pixelSize * 1.2), twemoji) : plain
                            font.pixelSize: Theme.fontSizeSmall
                            color: Theme.secondaryColor
                        }
                        Label {
                            id: until
                            anchors.right: parent.right
                            visible: text !== "" && myAccount.message !== ""
                            text: page.clearText(myAccount.clearAt)
                            font.pixelSize: Theme.fontSizeExtraSmall
                            color: Theme.secondaryColor
                        }
                    }
                }
            }

            SectionHeader {
                //: Account page section
                text: qsTr("Server")
            }
            DetailItem {
                //: The address of the user's server
                label: qsTr("Address")
                value: page.host
            }
            DetailItem {
                visible: account.serverVersion !== ""
                label: "Nextcloud"
                value: account.serverVersion
            }
            DetailItem {
                label: "Talk"
                value: account.talkVersion !== "" ? account.talkVersion : "–"
            }
            DetailItem {
                //: Account page: how notifications get to the phone
                label: qsTr("Notifications")
                value: notifier.pushConnected
                       //: Account page: notifications come by push (notify_push)
                       ? qsTr("Push (notify_push)")
                       : account.hasPush
                         //: Account page: the server has push, but it is not connected now
                         ? qsTr("Push, not connected")
                         //: Account page: FjordMeet asks the server every few minutes
                         : qsTr("Checked every %n minute(s)", "", settings.checkMinutes)
            }

            SectionHeader {
                visible: myAccount.used >= 0
                //: Account page section: space used on the server
                text: qsTr("Storage")
            }
            Column {
                visible: myAccount.used >= 0
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                spacing: Theme.paddingSmall

                Rectangle {
                    visible: myAccount.total > 0
                    width: parent.width
                    height: Theme.paddingSmall
                    radius: height / 2
                    color: Theme.rgba(Theme.primaryColor, 0.15)
                    Rectangle {
                        width: Math.max(height, parent.width * Math.min(1, myAccount.used / Math.max(1, myAccount.total)))
                        height: parent.height
                        radius: height / 2
                        color: myAccount.used > 0.9 * myAccount.total ? Theme.errorColor : Theme.highlightColor
                    }
                }
                Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.secondaryHighlightColor
                    text: myAccount.total > 0
                          //: Account page: %1 used, %2 the user's quota
                          ? qsTr("%1 of %2 used").arg(page.size(myAccount.used)).arg(page.size(myAccount.total))
                          //: Account page: %1 used, no quota
                          : qsTr("%1 used, no limit").arg(page.size(myAccount.used))
                }
                Label {
                    visible: myAccount.talkFolderSize >= 0
                    width: parent.width
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.secondaryColor
                    //: Account page: %1 the size of the folder Talk keeps shared files in, %2 its name
                    text: qsTr("The Talk folder (%2): %1").arg(page.size(myAccount.talkFolderSize))
                                                          .arg(account.attachmentsFolder.replace(/^\//, ""))
                }
            }

            SectionHeader {
                //: Account page section
                text: qsTr("Allowed on this server")
            }
            Repeater {
                model: [
                    //: Account page: can the user make calls
                    { text: qsTr("Calls"), on: account.callsEnabled },
                    //: Account page: can the user start conversations
                    { text: qsTr("New conversations"), on: account.canCreateConversations },
                    //: Account page: can the user share files in chats
                    { text: qsTr("Sharing files"), on: account.attachmentsAllowed },
                    //: Account page: the server sends notifications at once (notify_push)
                    { text: qsTr("Notifications by push"), on: account.hasPush },
                    //: Account page: the server has the user status app
                    { text: qsTr("User status"), on: account.hasUserStatus }
                ]
                Item {
                    width: column.width
                    height: Theme.itemSizeExtraSmall
                    Label {
                        x: Theme.horizontalPageMargin
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - 2 * x - mark.width
                        truncationMode: TruncationMode.Fade
                        text: modelData.text
                    }
                    Label {
                        id: mark
                        anchors { right: parent.right; rightMargin: Theme.horizontalPageMargin; verticalCenter: parent.verticalCenter }
                        text: modelData.on ? "✓" : "✕"
                        font.pixelSize: Theme.fontSizeLarge
                        color: modelData.on ? "#49b382" : Theme.secondaryColor
                    }
                }
            }
            DetailItem {
                //: Account page: the longest message the server takes
                label: qsTr("Longest message")
                value: qsTr("%n character(s)", "", account.maxMessageLength)
            }
            BackgroundItem {
                width: parent.width
                height: Theme.itemSizeExtraSmall
                onClicked: pageStack.push(Qt.resolvedUrl("TalkFeaturesPage.qml"))
                Label {
                    anchors { right: parent.right; rightMargin: Theme.horizontalPageMargin; verticalCenter: parent.verticalCenter }
                    //: Account page: opens the list of the server's Talk features. %1 how many
                    text: qsTr("All Talk features (%1)").arg(account.talkFeatures.length) + " ›"
                    font.pixelSize: Theme.fontSizeSmall
                    color: parent.highlighted ? Theme.primaryColor : Theme.highlightColor
                }
            }

            ErrorText {}

            Label {
                visible: myAccount.error !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
                //: Account page: status or details could not be fetched. %1 the reason
                text: qsTr("Could not fetch everything (%1)").arg(myAccount.error)
            }

            Item { width: 1; height: Theme.paddingLarge }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                enabled: account.loggedIn
                //: Button on the account page
                text: qsTr("Log out")
                //: Remorse timer text before logging out
                onClicked: remorse.execute(qsTr("Logging out"), function() { account.logout() })
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                color: Theme.secondaryHighlightColor
                font.pixelSize: Theme.fontSizeSmall
                //: Below the log out button
                text: qsTr("Logging out also deletes FjordMeet's app password on the server.")
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: visible
                visible: account.state === Account.LoggingOut
            }
        }

        VerticalScrollDecorator {}
    }

    RemorsePopup { id: remorse }
}
