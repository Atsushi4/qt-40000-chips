// Copyright (C) 2021 The Qt Company Ltd.
// SPDX-License-Identifier: (LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only) AND BSD-3-Clause
// Contains code adapted from Qt's QGraphicsScene and QGraphicsItem
// (LGPL/GPL) and from the 40000 Chips example (BSD-3-Clause).

#ifndef CHIPSCENE_H
#define CHIPSCENE_H

#include <QColor>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QPolygonF>
#include <QQmlEngine>
#include <QRectF>

#include <vector>

// The scene shared by all views: the chips as plain values plus what
// QGraphicsScene kept for them (spatial index, selection, hover item and
// mouse grabber). Input arrives in scene coordinates and follows the rules
// QGraphicsScene and QGraphicsItem apply to movable, selectable items.
class ChipScene : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    struct Chip
    {
        QPointF pos;
        QColor color;
        QList<QPointF> ink; // red line drawn with Shift held, in chip coordinates
        int column = 0;
        int row = 0;
        bool selected = false;
    };

    static constexpr QRectF BoundingRect{0, 0, 110, 70};
    static constexpr QRectF ShapeRect{14, 14, 82, 42};

    explicit ChipScene(QObject *parent = nullptr);

    int count() const { return int(m_chips.size()); }
    const Chip &chip(int index) const { return m_chips[index]; }
    QRectF sceneRect() const { return m_sceneRect; }
    int hoverItem() const { return m_hoverItem; }
    int mouseGrabberItem() const { return m_grabberItem; }
    bool overlapsAnotherChip(int index) const { return m_overlapCount[index] > 0; }

    // Chips whose painted area intersects rect, in paint order (z, then insertion).
    void itemsInRect(const QRectF &rect, QList<int> *result) const;
    int topmostItemAt(const QPointF &scenePos) const;

    // Returns whether a chip took the press (and with it the mouse grab).
    bool mousePress(const QPointF &scenePos, Qt::MouseButton button,
                    Qt::KeyboardModifiers modifiers);
    void mouseMove(const QPointF &scenePos, Qt::MouseButtons buttons,
                   Qt::KeyboardModifiers modifiers);
    void mouseRelease(const QPointF &scenePos, Qt::MouseButton button, Qt::MouseButtons buttons,
                      Qt::KeyboardModifiers modifiers);
    void leave();

    void clearSelection();
    // QGraphicsScene::setSelectionArea() with IntersectsItemShape; area must be convex.
    void setSelectionArea(const QPolygonF &area, Qt::ItemSelectionOperation operation);

signals:
    // Emitted once per operation with the union of everything that changed.
    void changed(const QRectF &dirtySceneRect);
    void sceneRectChanged();

private:
    void populate();
    QRectF paintedBounds(int index) const;
    int paintRank(int index) const;

    void setHoverItem(int index);
    void setGrabberItem(int index);
    void setSelected(int index, bool selected);
    void setPos(int index, const QPointF &pos);
    void addInk(int index, const QPointF &point);
    void markDirty(const QRectF &rect);
    void flushDirty();

    template <typename F>
    void forEachCandidate(const QRectF &rect, F &&f) const;
    void indexInsert(int index);
    void indexRemove(int index);
    void updateOverlaps(int index, int delta);
    void ensureGridCovers(const QRectF &rect);
    void cellRange(const QRectF &rect, int *x0, int *y0, int *x1, int *y1) const;
    bool gridContains(int x0, int y0, int x1, int y1) const;

    std::vector<Chip> m_chips;
    std::vector<int> m_overlapCount;
    std::vector<int> m_selectedPosition; // index into m_selectedItems, or -1
    std::vector<int> m_selectedItems;
    QRectF m_sceneRect;
    bool m_sceneRectGrew = false;

    int m_hoverItem = -1;
    int m_grabberItem = -1;
    QPointF m_buttonDownScenePos;
    Qt::MouseButton m_buttonDownButton = Qt::NoButton;
    QHash<int, QPointF> m_movingItemsInitialPositions;

    // Uniform grid, one cell per chip of the initial layout. Chips dragged
    // beyond the largest allowed grid go to m_outsideGrid and are tested one
    // by one.
    int m_gridX0 = 0;
    int m_gridY0 = 0;
    int m_gridColumns = 0;
    int m_gridRows = 0;
    std::vector<QList<int>> m_cells;
    QList<int> m_outsideGrid;
    std::vector<QRectF> m_indexedBounds;
    mutable std::vector<quint64> m_rankBits;
    mutable std::vector<quint32> m_visitStamp;
    mutable quint32 m_visitGeneration = 0;

    QRectF m_dirty;
};

#endif // CHIPSCENE_H
