// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// What the app is, its licence, where the source is, and that it is not
// made by Nextcloud
Page {
    id: page

    readonly property string sourceUrl: "https://github.com/fsilye/harbour-fjordmeet"

    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                //: A test page: a chat with 5000 made-up messages and a frame meter, to see how smoothly it scrolls
                text: qsTr("Scroll test: 5000 messages")
                onClicked: pageStack.push(Qt.resolvedUrl("ChatPage.qml"),
                                          //: Title of the scroll test page
                                          { displayName: qsTr("Scroll test"), testMessages: 5000 })
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                //: Header of the About page
                title: qsTr("About")
            }

            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                source: "/usr/share/icons/hicolor/172x172/apps/harbour-fjordmeet.png"
                width: Theme.iconSizeExtraLarge
                height: width
                sourceSize.width: width
                sourceSize.height: height
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "FjordMeet"
                font.pixelSize: Theme.fontSizeExtraLarge
                color: Theme.highlightColor
            }

            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                //: %1 is the version number
                text: qsTr("Version %1").arg(appVersion)
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                //: What the app is
                text: qsTr("A client for the Talk app on Nextcloud servers: conversations, chat, files, notifications, and audio and video calls.")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
                //: The app is not official
                text: qsTr("FjordMeet is not made by or affiliated with Nextcloud GmbH. Nextcloud and Nextcloud Talk are trademarks of Nextcloud GmbH.")
            }

            SectionHeader {
                //: Heading on the About page
                text: qsTr("Licence")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                //: The app's licence
                text: qsTr("FjordMeet is free software: you can redistribute it and change it under the terms of the GNU General Public License, version 3 or any later version. It comes with no warranty.")
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                //: Opens the full licence text
                text: qsTr("GNU General Public License")
                onClicked: pageStack.push(Qt.resolvedUrl("TextFilePage.qml"), {
                                              "title": qsTr("Licence"),
                                              "path": "/usr/share/harbour-fjordmeet/LICENSE"
                                          })
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                //: Opens the notices for the app and the code it uses
                text: qsTr("Notices")
                onClicked: pageStack.push(Qt.resolvedUrl("TextFilePage.qml"), {
                                              "title": qsTr("Notices"),
                                              "path": "/usr/share/harbour-fjordmeet/NOTICE"
                                          })
            }

            // Credit for what was downloaded when emoji were turned on (0.12.1):
            // CC-BY 4.0 asks for it
            SectionHeader {
                visible: twemoji.installed
                //: Heading on the About page
                text: qsTr("Emoji")
            }

            Label {
                visible: twemoji.installed
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                //: About page, when emoji are on: credit for the downloaded emoji pictures and names
                text: qsTr("Emoji are shown with Twemoji, downloaded to the phone when you turned them on in Settings. The graphics are by Twitter, Inc and other contributors, kept up by the jdecked/twemoji project, and licensed under CC-BY 4.0. The emoji picker's names and search words are Unicode data (emoji-test.txt and CLDR), © Unicode, Inc., under the Unicode License v3. None of this is part of FjordMeet itself.")
            }

            Button {
                visible: twemoji.installed
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                text: "Twemoji"
                onClicked: Qt.openUrlExternally("https://github.com/jdecked/twemoji")
            }

            Button {
                visible: twemoji.installed
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                //: About page: opens the Unicode licence on the web
                text: qsTr("Unicode License")
                onClicked: Qt.openUrlExternally("https://www.unicode.org/license.txt")
            }

            SectionHeader {
                //: Heading on the About page
                text: qsTr("Source code")
            }

            BackgroundItem {
                width: parent.width
                height: Theme.itemSizeSmall
                onClicked: Qt.openUrlExternally(page.sourceUrl)
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    text: page.sourceUrl.replace("https://", "")
                    font.pixelSize: Theme.fontSizeSmall
                    color: parent.down ? Theme.highlightColor : Theme.primaryColor
                    truncationMode: TruncationMode.Fade
                }
            }
        }

        VerticalScrollDecorator {}
    }
}
