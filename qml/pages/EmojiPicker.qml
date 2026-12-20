// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later
// First written by the same author for Tooter and PixelFish (GPL-3.0-or-later);
// changed for FjordMeet: the list comes from the download (twemoji.pickerData()),
// the chosen emoji is given back with the chosen() signal.

import QtQuick 2.0
import Sailfish.Silica 1.0

// Choosing an emoji (0.12.1): search (Norwegian and English words), the
// recently used ones, then all by group. Opened from the emoji button of
// the text editor when emoji are on in Settings.
Page {
    id: page

    signal chosen(string glyph)

    // Emoji per row
    readonly property int columns: isPortrait ? 6 : 10
    property string filter: ""
    property var all: []
    // The first row of each group in the list, for the group buttons
    property var firstRows: ({})

    // The groups of emoji-test.txt, in the same order
    readonly property var groupNames: [
        //: Emoji picker group
        qsTr("Smileys & Emotion"),
        //: Emoji picker group
        qsTr("People & Body"),
        //: Emoji picker group
        qsTr("Animals & Nature"),
        //: Emoji picker group
        qsTr("Food & Drink"),
        //: Emoji picker group
        qsTr("Travel & Places"),
        //: Emoji picker group
        qsTr("Activities"),
        //: Emoji picker group
        qsTr("Objects"),
        //: Emoji picker group
        qsTr("Symbols"),
        //: Emoji picker group
        qsTr("Flags")
    ]
    readonly property var groupButtons: [
        { key: "recent", glyph: "🕘" },
        { key: 0, glyph: "😀" }, { key: 1, glyph: "👋" }, { key: 2, glyph: "🐻" },
        { key: 3, glyph: "🍔" }, { key: 4, glyph: "✈️" }, { key: 5, glyph: "⚽" },
        { key: 6, glyph: "💡" }, { key: 7, glyph: "❤️" }, { key: 8, glyph: "🏁" }
    ]

    allowedOrientations: Orientation.All

    function load() {
        var data = twemoji.pickerData()
        all = data === "" ? [] : data.split("\n").map(function(line) {
            var f = line.split("\t")
            var words = []
            var phrases = (f[2] || "").split("|")
            phrases.forEach(function(phrase) {
                phrase.split(" ").forEach(function(w) { if (w) words.push(w) })
            })
            return { glyph: f[0], group: parseInt(f[1], 10), words: words }
        })
    }

    // A word in the emoji's names that starts with the search, e.g. "katt" for 🐱
    function matches(emoji, search) {
        if (emoji.glyph === search) return true
        for (var i = 0; i < emoji.words.length; i++)
            if (emoji.words[i].indexOf(search) === 0) return true
        return false
    }

    function addRows(section, glyphs) {
        for (var i = 0; i < glyphs.length; i += columns)
            rowModel.append({ section: section, cells: glyphs.slice(i, i + columns).join(" ") })
    }

    function build() {
        var rows = {}
        rowModel.clear()
        if (filter) {
            //: Emoji picker: section with the search results
            addRows(qsTr("Results"), all.filter(function(e) { return matches(e, filter) })
                                        .map(function(e) { return e.glyph }))
        } else {
            var recent = settings.recentEmoji.slice(0, columns * 2)
            if (recent.length) {
                rows["recent"] = 0
                //: Emoji picker: section with the emoji used last
                addRows(qsTr("Recently used"), recent)
            }
            for (var g = 0; g < groupNames.length; g++) {
                rows[g] = rowModel.count
                addRows(groupNames[g], glyphsOf(g))
            }
        }
        firstRows = rows
    }

    function glyphsOf(group) {
        return all.filter(function(e) { return e.group === group }).map(function(e) { return e.glyph })
    }

    function jump(key) {
        if (typeof firstRows[key] !== "undefined")
            list.positionViewAtIndex(firstRows[key], ListView.Beginning)
    }

    function choose(glyph) {
        settings.useEmoji(glyph)
        chosen(glyph)
        pageStack.pop()
    }

    onColumnsChanged: if (all.length) build()

    Component.onCompleted: {
        load()
        build()
    }

    ListModel { id: rowModel }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: rowModel
        // The width of one emoji
        readonly property real cell: (width - 2 * Theme.horizontalPageMargin) / page.columns

        header: Column {
            width: list.width

            PageHeader {
                //: Title of the emoji picker
                title: qsTr("Emoji")
                //: Below the title of the emoji picker
                description: qsTr("Tap to insert")
            }

            SearchField {
                width: parent.width
                //: Emoji picker: placeholder of the search field
                placeholderText: qsTr("Search for emoji")
                inputMethodHints: Qt.ImhNoPredictiveText
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
                onTextChanged: {
                    page.filter = text.trim().toLowerCase()
                    page.build()
                }
            }

            // Jump to a group
            Row {
                visible: !page.filter
                x: Theme.horizontalPageMargin
                Repeater {
                    model: page.groupButtons
                    BackgroundItem {
                        width: (list.width - 2 * Theme.horizontalPageMargin) / page.groupButtons.length
                        height: width
                        enabled: typeof page.firstRows[modelData.key] !== "undefined"
                        opacity: enabled ? 1 : 0.4
                        EmojiCell {
                            glyph: modelData.glyph
                            size: parent.width * 0.75
                            anchors.centerIn: parent
                        }
                        onClicked: page.jump(modelData.key)
                    }
                }
            }
        }

        section {
            property: "section"
            delegate: SectionHeader { text: section }
        }

        delegate: Row {
            x: Theme.horizontalPageMargin
            Repeater {
                model: cells.split(" ")
                BackgroundItem {
                    width: list.cell
                    height: list.cell
                    EmojiCell {
                        glyph: modelData
                        size: list.cell * 0.7
                        anchors.centerIn: parent
                    }
                    onClicked: page.choose(modelData)
                }
            }
        }

        ViewPlaceholder {
            enabled: rowModel.count === 0
            text: page.filter !== ""
                  //: Emoji picker: nothing matches the search
                  ? qsTr("No emoji found")
                  //: Emoji picker: the emoji list is missing (emoji turned off in Settings)
                  : qsTr("Turn on emoji in Settings")
        }

        VerticalScrollDecorator {}
    }
}
