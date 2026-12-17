// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import QtQuick.Controls
import ChipExample

ApplicationWindow {
    id: window

    // The original's four QGraphicsView size hints add up to more than the
    // screen, so QWidget::adjustSize() gives it the largest size it allows:
    // two thirds of the screen in each direction.
    width: Math.floor(Screen.width * 2 / 3)
    height: Math.floor(Screen.height * 2 / 3)
    visible: true
    title: qsTr("Chip Example")

    ChipScene {
        id: chipScene
    }

    SplitView {
        id: vSplitter

        anchors.fill: parent
        anchors.margins: 9
        orientation: Qt.Vertical

        SplitView {
            id: h1Splitter

            SplitView.preferredHeight: vSplitter.height / 2
            orientation: Qt.Horizontal

            View {
                SplitView.preferredWidth: h1Splitter.width / 2
                name: qsTr("Top left view")
                scene: chipScene
            }
            View {
                SplitView.fillWidth: true
                name: qsTr("Top right view")
                scene: chipScene
            }
        }
        SplitView {
            id: h2Splitter

            SplitView.fillHeight: true
            orientation: Qt.Horizontal

            View {
                SplitView.preferredWidth: h2Splitter.width / 2
                name: qsTr("Bottom left view")
                scene: chipScene
            }
            View {
                SplitView.fillWidth: true
                name: qsTr("Bottom right view")
                scene: chipScene
            }
        }
    }
}
