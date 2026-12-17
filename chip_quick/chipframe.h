// SPDX-License-Identifier: BSD-3-Clause

#ifndef CHIPFRAME_H
#define CHIPFRAME_H

#include <QColor>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QTransform>

// A visible chip with the colours its states resolve to.
struct ChipDraw
{
    QPointF pos;
    QList<QPointF> ink;
    QRgb fill; // selected and hover applied
    QRgb body; // fill, darker while the chip is the mouse grabber
    int column;
    int row;
    bool overlapsAnotherChip;
};

// Everything the renderer needs for one frame, recorded on the GUI thread.
struct ChipFrame
{
    QList<ChipDraw> chips; // paint order
    QTransform transform;  // scene to item
    qreal levelOfDetail = 1;
    QRectF viewport;
    QColor penColor;
    bool antialiased = false;
};

#endif // CHIPFRAME_H
