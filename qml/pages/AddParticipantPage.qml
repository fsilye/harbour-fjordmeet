// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// Add a person, group or team to a conversation (0.9, mockup E).
Page {
    id: page

    property ParticipantsModel participants   // the conversation's participants
    property string searchText

    allowedOrientations: Orientation.All

    PeopleModel {
        id: people
        token: page.participants ? page.participants.token : ""
        search: page.searchText
    }

    Connections {
        target: page.participants
        onActionDone: if (action === "add") pageStack.pop()
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: people
        currentIndex: -1

        header: Column {
            width: list.width
            PageHeader {
                //: Title of the page for adding someone to a conversation
                title: qsTr("Add participant")
            }
            SearchField {
                id: searchField
                width: parent.width
                //: Search field for people, groups and teams
                placeholderText: qsTr("Search for a person or group")
                focus: true
                onTextChanged: page.searchText = text
            }
        }

        section.property: "section"
        section.delegate: SectionHeader {
            text: section === "people"
                  //: Search results: users
                  ? qsTr("People")
                  //: Search results: groups and teams
                  : qsTr("Groups and teams")
        }

        delegate: PersonItem {
            onClicked: page.participants.add(model.id, model.source)
        }

        ViewPlaceholder {
            enabled: list.count === 0 && !people.loading && page.searchText.trim() !== ""
            //: Nobody matches the search
            text: qsTr("Nobody found")
        }

        VerticalScrollDecorator {}
    }
}
