// Copyright (C) 2021 The Qt Company Ltd.
// SPDX-License-Identifier: (LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only) AND BSD-3-Clause
// Contains code adapted from Qt's QGraphicsScene and QGraphicsItem
// (LGPL/GPL) and from the 40000 Chips example (BSD-3-Clause).

#include "chipscene.h"

#include <QImage>
#include <QtAlgorithms>

#include <algorithm>
#include <cmath>

namespace {

constexpr qreal CellWidth = 110;
constexpr qreal CellHeight = 70;
// Keeps the grid below 4096 x 4096 cells however far a chip is dragged.
constexpr int GridLimit = 2048;

// Separating axis test of a convex polygon against an axis-aligned rectangle;
// touching counts as intersecting.
bool intersects(const QPolygonF &polygon, const QRectF &rect)
{
    const QRectF bounds = polygon.boundingRect();
    if (bounds.right() < rect.left() || bounds.left() > rect.right()
        || bounds.bottom() < rect.top() || bounds.top() > rect.bottom()) {
        return false;
    }
    const QPointF corners[4] = { rect.topLeft(), rect.topRight(), rect.bottomRight(),
                                 rect.bottomLeft() };
    const qsizetype n = polygon.size();
    for (qsizetype i = 0; i < n; ++i) {
        const QPointF edge = polygon.at((i + 1) % n) - polygon.at(i);
        const QPointF axis(-edge.y(), edge.x());
        if (axis.isNull())
            continue;
        qreal polyMin = qInf(), polyMax = -qInf();
        for (const QPointF &p : polygon) {
            const qreal d = QPointF::dotProduct(p, axis);
            polyMin = qMin(polyMin, d);
            polyMax = qMax(polyMax, d);
        }
        qreal rectMin = qInf(), rectMax = -qInf();
        for (const QPointF &p : corners) {
            const qreal d = QPointF::dotProduct(p, axis);
            rectMin = qMin(rectMin, d);
            rectMax = qMax(rectMax, d);
        }
        if (polyMax < rectMin || rectMax < polyMin)
            return false;
    }
    return true;
}

} // namespace

ChipScene::ChipScene(QObject *parent)
    : QObject(parent)
{
    populate();
}

void ChipScene::populate()
{
    QImage image(":/qt4logo.png");

    // Populate scene
    int xx = 0;
    for (int i = -11000; i < 11000; i += 110) {
        ++xx;
        int yy = 0;
        for (int j = -7000; j < 7000; j += 70) {
            ++yy;
            qreal x = (i + 11000) / 22000.0;
            qreal y = (j + 7000) / 14000.0;

            Chip chip;
            chip.color = QColor(image.pixel(int(image.width() * x), int(image.height() * y)));
            chip.column = xx;
            chip.row = yy;
            chip.pos = QPointF(i, j);
            m_chips.push_back(chip);
        }
    }

    const size_t n = m_chips.size();
    m_overlapCount.assign(n, 0);
    m_selectedPosition.assign(n, -1);
    m_indexedBounds.resize(n);
    m_visitStamp.assign(n, 0);
    m_rankBits.assign((2 * n + 63) / 64, 0);
    for (const Chip &chip : m_chips)
        m_sceneRect |= BoundingRect.translated(chip.pos);
    ensureGridCovers(m_sceneRect);
    for (int i = 0; i < int(n); ++i)
        indexInsert(i);
}

// The original paints the ink path beyond the chip's bounding rect without
// telling the scene; here the index knows about it, so it is culled and
// repainted like the rest of the chip.
QRectF ChipScene::paintedBounds(int index) const
{
    const Chip &chip = m_chips[index];
    QRectF bounds = BoundingRect;
    if (chip.ink.size() > 1)
        bounds |= QPolygonF(chip.ink).boundingRect().adjusted(-1, -1, 1, 1);
    return bounds.translated(chip.pos);
}

// QGraphicsItem paint order: z value ((x + y) % 2 in the original), then insertion.
int ChipScene::paintRank(int index) const
{
    const Chip &chip = m_chips[index];
    return ((chip.column + chip.row) % 2) * count() + index;
}

void ChipScene::cellRange(const QRectF &rect, int *x0, int *y0, int *x1, int *y1) const
{
    auto clampCell = [](qreal v) { return int(qBound<qreal>(-1e9, std::floor(v), 1e9)); };
    *x0 = clampCell(rect.left() / CellWidth);
    *y0 = clampCell(rect.top() / CellHeight);
    // A rect ending exactly on a cell border does not reach into the next cell.
    *x1 = qMax(*x0, clampCell(std::ceil(rect.right() / CellWidth) - 1));
    *y1 = qMax(*y0, clampCell(std::ceil(rect.bottom() / CellHeight) - 1));
}

bool ChipScene::gridContains(int x0, int y0, int x1, int y1) const
{
    return x0 >= m_gridX0 && y0 >= m_gridY0 && x1 < m_gridX0 + m_gridColumns
           && y1 < m_gridY0 + m_gridRows;
}

void ChipScene::ensureGridCovers(const QRectF &rect)
{
    int x0, y0, x1, y1;
    cellRange(rect, &x0, &y0, &x1, &y1);
    if (gridContains(x0, y0, x1, y1))
        return;

    const bool empty = m_gridColumns == 0;
    const int margin = empty ? 0 : 16;
    int nx0 = qBound(-GridLimit, (empty ? x0 : qMin(m_gridX0, x0)) - margin, GridLimit - 1);
    int ny0 = qBound(-GridLimit, (empty ? y0 : qMin(m_gridY0, y0)) - margin, GridLimit - 1);
    int nx1 = qBound(-GridLimit,
                     (empty ? x1 : qMax(m_gridX0 + m_gridColumns - 1, x1)) + margin,
                     GridLimit - 1);
    int ny1 = qBound(-GridLimit, (empty ? y1 : qMax(m_gridY0 + m_gridRows - 1, y1)) + margin,
                     GridLimit - 1);
    if (!empty && nx0 == m_gridX0 && ny0 == m_gridY0
        && nx1 == m_gridX0 + m_gridColumns - 1 && ny1 == m_gridY0 + m_gridRows - 1) {
        return; // already as large as allowed
    }

    m_gridX0 = nx0;
    m_gridY0 = ny0;
    m_gridColumns = nx1 - nx0 + 1;
    m_gridRows = ny1 - ny0 + 1;
    m_cells.assign(size_t(m_gridColumns) * size_t(m_gridRows), {});
    m_outsideGrid.clear();

    // Re-bucket everything indexed so far.
    for (int i = 0; i < count(); ++i) {
        const QRectF &b = m_indexedBounds[i];
        if (b.isNull())
            continue;
        int cx0, cy0, cx1, cy1;
        cellRange(b, &cx0, &cy0, &cx1, &cy1);
        if (!gridContains(cx0, cy0, cx1, cy1)) {
            m_outsideGrid.append(i);
            continue;
        }
        for (int y = cy0; y <= cy1; ++y)
            for (int x = cx0; x <= cx1; ++x)
                m_cells[size_t(y - m_gridY0) * m_gridColumns + (x - m_gridX0)].append(i);
    }
}

template <typename F>
void ChipScene::forEachCandidate(const QRectF &rect, F &&f) const
{
    // Chips spanning several cells are reported once.
    if (++m_visitGeneration == 0) {
        std::fill(m_visitStamp.begin(), m_visitStamp.end(), 0);
        m_visitGeneration = 1;
    }
    const quint32 generation = m_visitGeneration;
    auto visit = [&](int i) {
        if (m_visitStamp[i] == generation)
            return;
        m_visitStamp[i] = generation;
        f(i);
    };

    int x0, y0, x1, y1;
    cellRange(rect, &x0, &y0, &x1, &y1);
    x0 = qMax(x0, m_gridX0);
    y0 = qMax(y0, m_gridY0);
    x1 = qMin(x1, m_gridX0 + m_gridColumns - 1);
    y1 = qMin(y1, m_gridY0 + m_gridRows - 1);
    for (int y = y0; y <= y1; ++y) {
        const QList<int> *row = &m_cells[size_t(y - m_gridY0) * m_gridColumns];
        for (int x = x0; x <= x1; ++x) {
            for (int i : row[x - m_gridX0])
                visit(i);
        }
    }
    for (int i : m_outsideGrid)
        visit(i);
}

void ChipScene::indexInsert(int index)
{
    const QRectF bounds = paintedBounds(index);
    ensureGridCovers(bounds);
    m_indexedBounds[index] = bounds;
    int x0, y0, x1, y1;
    cellRange(bounds, &x0, &y0, &x1, &y1);
    if (gridContains(x0, y0, x1, y1)) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                m_cells[size_t(y - m_gridY0) * m_gridColumns + (x - m_gridX0)].append(index);
    } else {
        m_outsideGrid.append(index);
    }
    updateOverlaps(index, +1);
}

void ChipScene::indexRemove(int index)
{
    updateOverlaps(index, -1);
    const QRectF bounds = m_indexedBounds[index];
    int x0, y0, x1, y1;
    cellRange(bounds, &x0, &y0, &x1, &y1);
    if (gridContains(x0, y0, x1, y1)) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                m_cells[size_t(y - m_gridY0) * m_gridColumns + (x - m_gridX0)].removeOne(index);
    } else {
        m_outsideGrid.removeOne(index);
    }
    m_indexedBounds[index] = QRectF();
}

// Keeps m_overlapCount[i] = number of other chips whose painted bounds
// intersect chip i's. Views draw chips with no overlap in batches and the
// others one by one in paint order.
void ChipScene::updateOverlaps(int index, int delta)
{
    const QRectF bounds = m_indexedBounds[index];
    forEachCandidate(bounds, [&](int other) {
        if (other == index || !m_indexedBounds[other].intersects(bounds))
            return;
        m_overlapCount[other] += delta;
        m_overlapCount[index] += delta;
    });
}

void ChipScene::itemsInRect(const QRectF &rect, QList<int> *result) const
{
    result->clear();
    size_t firstWord = m_rankBits.size();
    size_t lastWord = 0;
    forEachCandidate(rect, [&](int i) {
        if (!m_indexedBounds[i].intersects(rect))
            return;
        const int rank = paintRank(i);
        const size_t word = size_t(rank) / 64;
        m_rankBits[word] |= quint64(1) << (rank % 64);
        firstWord = qMin(firstWord, word);
        lastWord = qMax(lastWord, word);
    });
    if (firstWord > lastWord)
        return;

    const int n = count();
    for (size_t word = firstWord; word <= lastWord; ++word) {
        quint64 bits = m_rankBits[word];
        m_rankBits[word] = 0;
        while (bits) {
            const int bit = int(qCountTrailingZeroBits(bits));
            bits &= bits - 1;
            const int rank = int(word * 64) + bit;
            result->append(rank >= n ? rank - n : rank);
        }
    }
}

int ChipScene::topmostItemAt(const QPointF &scenePos) const
{
    int best = -1;
    int bestRank = -1;
    forEachCandidate(QRectF(scenePos, QSizeF(0, 0)), [&](int i) {
        if (!ShapeRect.translated(m_chips[i].pos).contains(scenePos))
            return;
        const int rank = paintRank(i);
        if (rank > bestRank) {
            bestRank = rank;
            best = i;
        }
    });
    return best;
}

void ChipScene::markDirty(const QRectF &rect)
{
    m_dirty |= rect;
}

void ChipScene::flushDirty()
{
    if (m_sceneRectGrew) {
        m_sceneRectGrew = false;
        emit sceneRectChanged();
    }
    if (m_dirty.isEmpty())
        return;
    const QRectF dirty = m_dirty;
    m_dirty = QRectF();
    emit changed(dirty);
}

void ChipScene::setHoverItem(int index)
{
    if (m_hoverItem == index)
        return;
    if (m_hoverItem >= 0)
        markDirty(m_indexedBounds[m_hoverItem]);
    m_hoverItem = index;
    if (index >= 0)
        markDirty(m_indexedBounds[index]);
}

void ChipScene::setGrabberItem(int index)
{
    if (m_grabberItem == index)
        return;
    if (m_grabberItem >= 0)
        markDirty(m_indexedBounds[m_grabberItem]);
    m_grabberItem = index;
    if (index >= 0)
        markDirty(m_indexedBounds[index]);
}

void ChipScene::setSelected(int index, bool selected)
{
    Chip &chip = m_chips[index];
    if (chip.selected == selected)
        return;
    chip.selected = selected;
    if (selected) {
        m_selectedPosition[index] = int(m_selectedItems.size());
        m_selectedItems.push_back(index);
    } else {
        const int position = m_selectedPosition[index];
        const int last = m_selectedItems.back();
        m_selectedItems[position] = last;
        m_selectedPosition[last] = position;
        m_selectedItems.pop_back();
        m_selectedPosition[index] = -1;
    }
    markDirty(m_indexedBounds[index]);
}

void ChipScene::setPos(int index, const QPointF &pos)
{
    if (m_chips[index].pos == pos)
        return;
    markDirty(m_indexedBounds[index]);
    indexRemove(index);
    m_chips[index].pos = pos;
    indexInsert(index);
    markDirty(m_indexedBounds[index]);

    // Like QGraphicsScene without an explicit scene rect: it grows with the
    // items and never shrinks.
    const QRectF grown = m_sceneRect | BoundingRect.translated(pos);
    if (grown != m_sceneRect) {
        m_sceneRect = grown;
        m_sceneRectGrew = true;
    }
}

void ChipScene::addInk(int index, const QPointF &point)
{
    Chip &chip = m_chips[index];
    chip.ink.append(point);
    if (chip.ink.size() < 2)
        return;
    if (!m_indexedBounds[index].contains(paintedBounds(index))) {
        indexRemove(index);
        indexInsert(index);
    }
    markDirty(m_indexedBounds[index]);
}

void ChipScene::clearSelection()
{
    const std::vector<int> selected = m_selectedItems;
    for (int i : selected)
        setSelected(i, false);
    flushDirty();
}

void ChipScene::setSelectionArea(const QPolygonF &area, Qt::ItemSelectionOperation operation)
{
    std::vector<int> inArea;
    forEachCandidate(area.boundingRect(), [&](int i) {
        if (intersects(area, ShapeRect.translated(m_chips[i].pos)))
            inArea.push_back(i);
    });
    for (int i : inArea)
        setSelected(i, true);

    if (operation == Qt::ReplaceSelection && m_selectedItems.size() != inArea.size()) {
        std::sort(inArea.begin(), inArea.end());
        const std::vector<int> selected = m_selectedItems;
        for (int i : selected) {
            if (!std::binary_search(inArea.begin(), inArea.end(), i))
                setSelected(i, false);
        }
    }
    flushDirty();
}

bool ChipScene::mousePress(const QPointF &scenePos, Qt::MouseButton button,
                           Qt::KeyboardModifiers modifiers)
{
    int item = m_grabberItem;
    if (item < 0) {
        item = topmostItemAt(scenePos);
        setHoverItem(item);
        if (item < 0) {
            // Nobody took the press: the scene clears the selection unless
            // Ctrl extends it.
            if (!(modifiers & Qt::ControlModifier)) {
                const std::vector<int> selected = m_selectedItems;
                for (int i : selected)
                    setSelected(i, false);
            }
            flushDirty();
            return false;
        }
        setGrabberItem(item);
    }

    m_buttonDownScenePos = scenePos;
    m_buttonDownButton = button;
    // QGraphicsItem::mousePressEvent(): a plain click on an unselected item
    // makes it the only selected one; Ctrl decides on release.
    if (button == Qt::LeftButton && !(modifiers & Qt::ControlModifier)
        && !m_chips[item].selected) {
        const std::vector<int> selected = m_selectedItems;
        for (int i : selected)
            setSelected(i, false);
        setSelected(item, true);
    }
    flushDirty();
    return true;
}

void ChipScene::mouseMove(const QPointF &scenePos, Qt::MouseButtons buttons,
                          Qt::KeyboardModifiers modifiers)
{
    const int item = m_grabberItem;
    if (item < 0) {
        if (!buttons) {
            setHoverItem(topmostItemAt(scenePos));
            flushDirty();
        }
        return;
    }

    if (modifiers & Qt::ShiftModifier) {
        addInk(item, scenePos - m_chips[item].pos);
        flushDirty();
        return;
    }
    if (!(buttons & Qt::LeftButton))
        return;

    // QGraphicsItem::mouseMoveEvent(): the selection and the grabbed item
    // follow the pointer from where they were at the first move.
    if (m_movingItemsInitialPositions.isEmpty()) {
        for (int i : m_selectedItems)
            m_movingItemsInitialPositions.insert(i, m_chips[i].pos);
        m_movingItemsInitialPositions.insert(item, m_chips[item].pos);
    }
    const QPointF buttonDown =
            m_buttonDownButton == Qt::LeftButton ? m_buttonDownScenePos : QPointF();
    const QPointF delta = scenePos - buttonDown;
    for (auto it = m_movingItemsInitialPositions.cbegin();
         it != m_movingItemsInitialPositions.cend(); ++it) {
        setPos(it.key(), it.value() + delta);
        setSelected(it.key(), true);
    }
    flushDirty();
}

void ChipScene::mouseRelease(const QPointF &scenePos, Qt::MouseButton button,
                             Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers)
{
    const int item = m_grabberItem;
    if (item < 0)
        return;

    // QGraphicsItem::mouseReleaseEvent(): a click that did not move collapses
    // the selection to this item, or toggles it with Ctrl.
    if (button == Qt::LeftButton && m_buttonDownButton == Qt::LeftButton
        && scenePos == m_buttonDownScenePos) {
        if (modifiers & Qt::ControlModifier) {
            setSelected(item, !m_chips[item].selected);
        } else {
            const std::vector<int> selected = m_selectedItems;
            for (int i : selected) {
                if (i != item)
                    setSelected(i, false);
            }
            setSelected(item, true);
        }
    }
    if (!buttons) {
        m_movingItemsInitialPositions.clear();
        setGrabberItem(-1);
        setHoverItem(topmostItemAt(scenePos));
    }
    flushDirty();
}

void ChipScene::leave()
{
    setHoverItem(-1);
    flushDirty();
}
