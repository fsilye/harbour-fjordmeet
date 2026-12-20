// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import Sailfish.Silica 1.0
import FjordMeet 1.0

// A poll (0.10, mockup D): choose and vote, or see the results. The one
// who made it, and moderators, can close it.
Page {
    id: page

    property string token
    property int pollId
    property bool moderator: false
    property bool canVote: true
    // Indexes chosen before voting
    property var chosen: []
    property string actionError

    function isChosen(index) { return chosen.indexOf(index) >= 0 }
    function toggle(index) {
        var list = chosen.slice()
        var at = list.indexOf(index)
        if (at >= 0) {
            list.splice(at, 1)
        } else if (poll.maxVotes === 1) {
            list = [index]
        } else {
            if (poll.maxVotes > 0 && list.length >= poll.maxVotes)
                return
            list.push(index)
        }
        chosen = list
    }

    readonly property bool voting: poll.loaded && !poll.closed && !poll.voted && canVote

    allowedOrientations: Orientation.All

    Poll {
        id: poll
        token: page.token
        pollId: page.pollId
        moderator: page.moderator
        onFailed: page.actionError = detail
        onChanged: page.actionError = ""
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            visible: poll.canClose || poll.loaded
            MenuItem {
                visible: poll.canClose
                //: Poll pulley: end the poll, after which nobody can vote
                text: qsTr("Close the poll")
                onClicked: {
                    //: Remorse before closing a poll
                    remorse.execute(qsTr("Closing the poll"), function() { poll.close() })
                }
            }
            MenuItem {
                //: Fetch the poll again
                text: qsTr("Update")
                onClicked: poll.refresh()
            }
        }

        RemorsePopup { id: remorse }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                //: Poll page title
                title: qsTr("Poll")
                description: {
                    if (!poll.loaded)
                        return ""
                    //: Below the poll title: who made it
                    var by = poll.author !== "" ? qsTr("By %1").arg(poll.author) : ""
                    //: Below the poll title
                    var state = poll.closed ? qsTr("Closed") : ""
                    return [by, state].filter(function(s) { return s !== "" }).join(" · ")
                }
            }

            BusyIndicator {
                visible: running
                running: poll.loading && !poll.loaded
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Large
            }

            Label {
                visible: poll.loaded
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                text: poll.question
                font.pixelSize: Theme.fontSizeLarge
                color: Theme.highlightColor
            }

            Label {
                visible: text !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: {
                    if (!poll.loaded)
                        return ""
                    if (page.voting) {
                        if (poll.maxVotes === 1)
                            //: Poll: how to vote
                            return qsTr("Choose one answer")
                        if (poll.maxVotes > 1)
                            //: Poll: how to vote; %n is the most answers allowed
                            return qsTr("Choose up to %n answer(s)", "", poll.maxVotes)
                        //: Poll: how to vote
                        return qsTr("Choose one or more answers")
                    }
                    if (!poll.resultsVisible && poll.hiddenResults)
                        //: Poll with hidden results, after voting
                        return qsTr("You have voted. The results are shown when the poll is closed.")
                    return ""
                }
            }

            Repeater {
                model: poll.options
                delegate: BackgroundItem {
                    id: option
                    width: column.width
                    height: optionColumn.height + 2 * Theme.paddingMedium
                    enabled: page.voting
                    readonly property bool picked: page.voting ? page.isChosen(modelData.index) : modelData.self
                    onClicked: page.toggle(modelData.index)

                    Column {
                        id: optionColumn
                        x: Theme.horizontalPageMargin
                        y: Theme.paddingMedium
                        width: parent.width - 2 * x
                        spacing: Theme.paddingSmall

                        Row {
                            width: parent.width
                            spacing: Theme.paddingMedium
                            Label {
                                id: mark
                                text: option.picked ? (poll.maxVotes === 1 ? "◉" : "☑") : (poll.maxVotes === 1 ? "○" : "☐")
                                color: option.picked ? Theme.highlightColor : Theme.secondaryColor
                                visible: page.voting || modelData.self
                            }
                            Label {
                                width: parent.width - (mark.visible ? mark.width + parent.spacing : 0)
                                       - (votes.visible ? votes.width + parent.spacing : 0)
                                wrapMode: Text.Wrap
                                text: modelData.text
                                color: option.picked || option.highlighted ? Theme.highlightColor : Theme.primaryColor
                            }
                            Label {
                                id: votes
                                visible: poll.resultsVisible
                                text: Math.round(modelData.share * 100) + " %"
                                color: Theme.secondaryColor
                            }
                        }
                        Rectangle {
                            visible: poll.resultsVisible
                            height: Theme.paddingSmall
                            radius: height / 2
                            width: Math.max(height, parent.width * modelData.share)
                            color: modelData.self ? Theme.highlightColor : Theme.secondaryColor
                            opacity: modelData.votes > 0 ? 1 : 0.3
                        }
                    }
                }
            }

            Label {
                visible: poll.loaded && (poll.resultsVisible || poll.closed)
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                //: Poll: how many have voted
                text: qsTr("%n vote(s)", "", poll.numVoters)
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Button {
                visible: page.voting
                anchors.horizontalCenter: parent.horizontalCenter
                enabled: page.chosen.length > 0 && !poll.loading
                //: Poll: send the chosen answers
                text: qsTr("Vote")
                onClicked: poll.vote(page.chosen)
            }

            Label {
                visible: page.actionError !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                //: %1 is the HTTP status or the server's error
                text: qsTr("That did not work (%1)").arg(page.actionError)
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
            }
        }

        VerticalScrollDecorator {}
    }
}
