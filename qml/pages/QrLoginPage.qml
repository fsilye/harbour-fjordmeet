// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick 2.0
import QtMultimedia 5.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import FjordMeet 1.0

// Logging in with the QR code Nextcloud shows for a new app password
// (0.14): the camera looks for the code; what it holds is shown before
// logging in. A screenshot of the code can be read too.
Page {
    id: page

    allowedOrientations: Orientation.Portrait

    // The login link found, and who and where it logs in
    property string link
    property var details: ({})
    readonly property bool haveLink: link !== ""
    // Why the last code or picture could not be used, shown for a moment
    property string notice

    function use(text) {
        if (haveLink)
            return
        var d = account.describeLink(text)
        if (d.server === undefined) {
            //: The camera read a QR code that is not Nextcloud's login code
            notice = qsTr("That QR code is not a login code from Nextcloud.")
            noticeTimer.restart()
            return
        }
        details = d
        link = text
    }

    function scanAgain() {
        link = ""
        details = ({})
    }

    Camera {
        id: camera
        position: Camera.BackFace
        captureMode: Camera.CaptureStillImage
        cameraState: page.status === PageStatus.Active && Qt.application.state === Qt.ApplicationActive
                     && !page.haveLink ? Camera.ActiveState : Camera.UnloadedState
        focus.focusMode: Camera.FocusContinuous
        flash.mode: Camera.FlashOff
    }

    QrScanner {
        id: scanner
        camera: camera
        running: camera.cameraStatus === Camera.ActiveStatus && !page.haveLink
        onFound: page.use(text)
        onFileDone: {
            if (text === "") {
                //: Reading a picture: no QR code was found in it
                page.notice = qsTr("No QR code found in the picture.")
                noticeTimer.restart()
            } else {
                page.use(text)
            }
        }
    }

    // Where the camera's frames cannot be read directly: grabs of the viewfinder
    Timer {
        interval: 500
        repeat: true
        running: scanner.running && !scanner.probing && !scanner.busy
        onTriggered: viewfinder.grabToImage(function(result) { scanner.scanGrab(result) },
                                            Qt.size(viewfinder.width, viewfinder.height))
    }

    Timer {
        id: noticeTimer
        interval: 3500
        onTriggered: page.notice = ""
    }

    Component {
        id: picturePicker
        ImagePickerPage {
            //: Header of the picture picker: choose a screenshot of the QR code
            title: qsTr("Picture of the QR code")
            onSelectedContentPropertiesChanged: scanner.scanFile(selectedContentProperties.filePath)
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: height

        PullDownMenu {
            MenuItem {
                //: Pulley: read the QR code from a picture, e.g. a screenshot
                text: qsTr("Read from a picture")
                onClicked: pageStack.push(picturePicker)
            }
        }

        Rectangle {
            anchors.fill: parent
            color: "black"
        }

        VideoOutput {
            id: viewfinder
            anchors.fill: parent
            source: camera
            fillMode: VideoOutput.PreserveAspectCrop
            autoOrientation: true
            visible: !page.haveLink
        }

        // Where to hold the code
        Item {
            id: aim
            visible: !page.haveLink
            width: Math.min(parent.width, parent.height) * 0.7
            height: width
            anchors.centerIn: parent

            Repeater {
                model: 4
                Item {
                    id: corner
                    readonly property bool onRight: index % 2 === 1
                    readonly property bool onBottom: index > 1
                    x: onRight ? aim.width - width : 0
                    y: onBottom ? aim.height - height : 0
                    width: Theme.itemSizeSmall
                    height: width
                    Rectangle {
                        width: parent.width
                        height: Theme.paddingSmall
                        y: corner.onBottom ? parent.height - height : 0
                        color: Theme.highlightColor
                    }
                    Rectangle {
                        width: Theme.paddingSmall
                        height: parent.height
                        x: corner.onRight ? parent.width - width : 0
                        color: Theme.highlightColor
                    }
                }
            }
        }

        Rectangle {
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: header.height + Theme.paddingMedium
            color: Theme.rgba("black", 0.55)
            PageHeader {
                id: header
                //: Header of the page that scans Nextcloud's login QR code
                title: qsTr("Scan the QR code")
            }
        }

        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            visible: !page.haveLink
            height: hint.height + 2 * Theme.paddingLarge
            color: Theme.rgba("black", 0.55)
            Label {
                id: hint
                anchors.centerIn: parent
                width: parent.width - 2 * Theme.horizontalPageMargin
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: Theme.fontSizeSmall
                color: page.notice !== "" ? Theme.highlightColor : Theme.primaryColor
                text: page.notice !== "" ? page.notice
                        //: Where the user finds the login QR code on the server
                      : qsTr("On your server, open Settings > Security > Devices & sessions, create a new app password and tap \"Show QR code for mobile apps\". Hold the code inside the frame.")
            }
        }

        // What the code holds, before logging in
        Column {
            visible: page.haveLink
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.horizontalPageMargin
            spacing: Theme.paddingLarge

            Icon {
                anchors.horizontalCenter: parent.horizontalCenter
                source: "image://theme/icon-l-acknowledge"
            }
            Label {
                width: parent.width
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: Theme.fontSizeLarge
                color: Theme.highlightColor
                //: After scanning: %1 is the login name, %2 the server's name
                text: qsTr("Log in as %1 on %2?").arg(page.details.user || "").arg(page.details.host || "")
            }
            Label {
                width: parent.width
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: page.details.server || ""
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                //: Logs in with the scanned QR code
                text: qsTr("Log in")
                onClicked: {
                    account.loginWithLink(page.link)
                    pageStack.pop()
                }
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                //: Throws away the scanned code and starts the camera again
                text: qsTr("Scan again")
                onClicked: page.scanAgain()
            }
        }
    }
}
