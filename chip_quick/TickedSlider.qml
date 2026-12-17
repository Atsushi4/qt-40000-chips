// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
// The wheel handling is adapted from Qt's QAbstractSlider.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

// An integer QSlider: arrow keys and the wheel move by singleStep, Page Up/Down
// and Ctrl/Shift+wheel by pageStep, and tick marks every pageStep sit on the
// right of a vertical slider or below a horizontal one.
Slider {
    id: control

    readonly property int singleStep: 1
    readonly property int pageStep: 10
    readonly property int tickLength: 4

    // No stepSize: FluentWinUI3 draws a tick on both sides for every step.
    onMoved: value = Math.round(value)

    Keys.onPressed: event => {
        const forward = control.mirrored ? Qt.Key_Left : Qt.Key_Right;
        const back = control.mirrored ? Qt.Key_Right : Qt.Key_Left;
        switch (event.key) {
        case Qt.Key_Up:
        case forward:
            control.value += control.singleStep;
            break;
        case Qt.Key_Down:
        case back:
            control.value -= control.singleStep;
            break;
        case Qt.Key_PageUp:
            control.value += control.pageStep;
            break;
        case Qt.Key_PageDown:
            control.value -= control.pageStep;
            break;
        case Qt.Key_Home:
            control.value = control.from;
            break;
        case Qt.Key_End:
            control.value = control.to;
            break;
        default:
            return;
        }
        event.accepted = true;
    }

    WheelHandler {
        // Steps not yet applied, carried over between wheel events (QAbstractSlider's offset_accumulated)
        property real pendingSteps: 0

        target: null
        onWheel: event => {
            const vertical = event.angleDelta.y !== 0;
            const delta = (vertical ? event.angleDelta.y : -event.angleDelta.x) * (event.inverted ? -1 : 1);
            const offset = delta / 120;
            let steps;
            if (event.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) {
                steps = Math.trunc(offset * control.pageStep);
                pendingSteps = 0;
            } else {
                if (pendingSteps !== 0 && offset / pendingSteps < 0)
                    pendingSteps = 0;
                pendingSteps += Application.styleHints.wheelScrollLines * offset * control.singleStep;
                steps = Math.trunc(pendingSteps);
                pendingSteps -= steps;
            }
            control.value += Math.max(-control.pageStep, Math.min(control.pageStep, steps));
        }
    }

    Repeater {
        model: Math.floor((control.to - control.from) / control.pageStep) + 1

        Rectangle {
            required property int index
            readonly property real fraction: index * control.pageStep / (control.to - control.from)

            color: control.palette.windowText
            width: control.horizontal ? 1 : control.tickLength
            height: control.horizontal ? control.tickLength : 1
            x: control.horizontal ? Math.round(control.leftPadding + control.handle.width / 2 + fraction * (control.availableWidth - control.handle.width)) : control.width - width
            y: control.horizontal ? control.height - height : Math.round(control.topPadding + control.handle.height / 2 + (1 - fraction) * (control.availableHeight - control.handle.height))
        }
    }
}
