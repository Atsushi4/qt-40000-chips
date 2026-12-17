// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import ChipExample

// One of the four views with its tool buttons and sliders (the View QFrame of
// the original).
Frame {
    id: root

    required property string name
    required property ChipScene scene

    readonly property int iconSize: 24

    function setResetButtonEnabled() {
        resetButton.enabled = true;
    }

    function resetView() {
        zoomSlider.value = 250;
        rotateSlider.value = 0;
        view.ensureVisible(Qt.rect(0, 0, 0, 0));
        resetButton.enabled = false;
    }

    GridLayout {
        anchors.fill: parent
        columns: 2

        RowLayout {
            Layout.row: 0
            Layout.column: 0

            Label {
                text: root.name
            }
            Item {
                Layout.fillWidth: true
            }
            Label {
                text: qsTr("Pointer Mode")
            }
            ToolButton {
                id: selectModeButton

                text: qsTr("Select")
                checkable: true
                checked: true
            }
            ToolButton {
                id: dragModeButton

                text: qsTr("Drag")
                checkable: true
            }
            Item {
                Layout.fillWidth: true
            }
            ToolButton {
                id: antialiasButton

                text: qsTr("Antialiasing")
                checkable: true
            }
            ToolButton {
                icon.source: "qrc:/fileprint.png"
                icon.color: "transparent"
                onClicked: printDialog.open()
            }
        }

        // The QGraphicsView: its viewport plus the scroll bars.
        Frame {
            Layout.row: 1
            Layout.column: 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            padding: 1

            ChipView {
                id: view

                anchors.fill: parent
                scene: root.scene
                zoomLevel: Math.round(zoomSlider.value)
                rotationAngle: Math.round(rotateSlider.value)
                dragMode: selectModeButton.checked ? ChipView.RubberBandDrag : ChipView.ScrollHandDrag
                interactive: selectModeButton.checked
                antialiasedRendering: antialiasButton.checked
                fillColor: root.palette.base
                penColor: root.palette.windowText
                scrollBarExtent: verticalScrollBar.implicitWidth
                onScrolled: root.setResetButtonEnabled()
                onZoomRequested: levels => zoomSlider.value += levels

                ScrollBar {
                    id: verticalScrollBar

                    orientation: Qt.Vertical
                    policy: ScrollBar.AlwaysOn
                    x: view.viewportWidth
                    width: view.scrollBarExtent
                    height: view.viewportHeight
                    visible: view.verticalScrollBarVisible
                    size: view.verticalScrollSize
                    position: view.verticalScrollPosition
                    onPositionChanged: {
                        if (active)
                            view.verticalScrollPosition = position;
                    }
                }
                ScrollBar {
                    orientation: Qt.Horizontal
                    policy: ScrollBar.AlwaysOn
                    y: view.viewportHeight
                    width: view.viewportWidth
                    height: view.scrollBarExtent
                    visible: view.horizontalScrollBarVisible
                    size: view.horizontalScrollSize
                    position: view.horizontalScrollPosition
                    onPositionChanged: {
                        if (active)
                            view.horizontalScrollPosition = position;
                    }
                }
                Rectangle {
                    visible: view.rubberBandRect.width > 0
                    x: view.rubberBandRect.x
                    y: view.rubberBandRect.y
                    width: view.rubberBandRect.width
                    height: view.rubberBandRect.height
                    color: Qt.alpha(root.palette.highlight, 0.25)
                    border.color: root.palette.highlight
                }
            }
        }

        ColumnLayout {
            Layout.row: 1
            Layout.column: 1

            ToolButton {
                icon.source: "qrc:/zoomin.png"
                icon.color: "transparent"
                icon.width: root.iconSize
                icon.height: root.iconSize
                autoRepeat: true
                autoRepeatInterval: 33
                autoRepeatDelay: 0
                onClicked: zoomSlider.value += 1
            }
            TickedSlider {
                id: zoomSlider

                Layout.fillHeight: true
                Layout.alignment: Qt.AlignHCenter
                orientation: Qt.Vertical
                from: 0
                to: 500
                value: 250
                onValueChanged: root.setResetButtonEnabled()
            }
            ToolButton {
                icon.source: "qrc:/zoomout.png"
                icon.color: "transparent"
                icon.width: root.iconSize
                icon.height: root.iconSize
                autoRepeat: true
                autoRepeatInterval: 33
                autoRepeatDelay: 0
                onClicked: zoomSlider.value -= 1
            }
        }

        RowLayout {
            Layout.row: 2
            Layout.column: 0

            ToolButton {
                icon.source: "qrc:/rotateleft.png"
                icon.color: "transparent"
                icon.width: root.iconSize
                icon.height: root.iconSize
                onClicked: rotateSlider.value -= 10
            }
            TickedSlider {
                id: rotateSlider

                Layout.fillWidth: true
                from: -360
                to: 360
                value: 0
                onValueChanged: root.setResetButtonEnabled()
            }
            ToolButton {
                icon.source: "qrc:/rotateright.png"
                icon.color: "transparent"
                icon.width: root.iconSize
                icon.height: root.iconSize
                onClicked: rotateSlider.value += 10
            }
        }

        ToolButton {
            id: resetButton

            Layout.row: 2
            Layout.column: 1
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("0")
            onClicked: root.resetView()
        }
    }

    ButtonGroup {
        buttons: [selectModeButton, dragModeButton]
    }

    FileDialog {
        id: printDialog

        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("PDF files (*.pdf)")]
        defaultSuffix: "pdf"
        onAccepted: {
            view.grabToImage(result => {
                PdfPrinter.print(result.image, Qt.rect(0, 0, view.viewportWidth, view.viewportHeight), selectedFile);
            });
        }
    }
}
