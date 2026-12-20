// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0

// A person, group or team in search results (PeopleModel; mockup F)
ListItem {
    id: item
    contentHeight: Theme.itemSizeMedium

    readonly property bool isUser: model.source === "users"

    RoundAvatar {
        id: avatar
        visible: item.isUser
        x: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        uid: model.id
        name: model.label
        size: Theme.iconSizeMedium
    }
    Rectangle {
        visible: !item.isUser
        x: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.iconSizeMedium
        height: width
        radius: width / 2
        color: Theme.rgba(Theme.highlightBackgroundColor, 0.4)
        Image {
            anchors.centerIn: parent
            source: "image://theme/icon-m-users"
        }
    }
    Column {
        anchors {
            left: parent.left
            leftMargin: Theme.horizontalPageMargin + Theme.iconSizeMedium + Theme.paddingLarge
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        Label {
            width: parent.width
            text: model.label
            truncationMode: TruncationMode.Fade
            color: item.highlighted ? Theme.highlightColor : Theme.primaryColor
        }
        Label {
            visible: text !== ""
            width: parent.width
            text: model.subline !== "" ? model.subline : (item.isUser ? model.id : "")
            truncationMode: TruncationMode.Fade
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
    }
}
