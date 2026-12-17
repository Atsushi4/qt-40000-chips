// Copyright (C) 2021 The Qt Company Ltd.
// SPDX-License-Identifier: (LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only) AND BSD-3-Clause
// Contains code adapted from Qt's Graphics View, QAbstractScrollArea and QAbstractSlider
// (LGPL/GPL) and from the 40000 Chips example (BSD-3-Clause).

#include "chipview.h"
#include "chipviewrenderer.h"

#include <QGuiApplication>
#include <QKeySequence>
#include <QLineF>
#include <QQuickWindow>
#include <QStyleHints>
#include <QtMath>

#include <climits>

namespace {

// QPlatformTheme::ScrollSingleStepDistance: a wheel line or arrow key moves
// the viewport by 1/20 of its size.
constexpr int SingleStepDivisor = 20;

int qRoundBound(qreal d)
{
    if (d <= qreal(INT_MIN))
        return INT_MIN;
    if (d >= qreal(INT_MAX))
        return INT_MAX;
    return d >= 0.0 ? int(d + 0.5) : int(d - int(d - 1) + 0.5) + int(d - 1);
}

// QStyleOptionGraphicsItem::levelOfDetailFromTransform()
qreal levelOfDetail(const QTransform &worldTransform)
{
    if (worldTransform.type() <= QTransform::TxTranslate)
        return 1;
    const QLineF v1(0, 0, 1, 0);
    const QLineF v2(0, 0, 0, 1);
    return qSqrt(worldTransform.map(v1).length() * worldTransform.map(v2).length());
}

} // namespace

qreal ChipView::Axis::size() const
{
    const int total = maximum - minimum + pageStep;
    return total > 0 ? qreal(pageStep) / total : 1;
}

qreal ChipView::Axis::position() const
{
    const int total = maximum - minimum + pageStep;
    return total > 0 ? qreal(value - minimum) / total : 0;
}

ChipView::ChipView(QQuickItem *parent)
    : QCanvasPainterItem(parent)
{
    setAcceptedMouseButtons(Qt::AllButtons);
    setAcceptHoverEvents(true);
    setActiveFocusOnTab(true);
}

QCanvasPainterItemRenderer *ChipView::createItemRenderer() const
{
    return new ChipViewRenderer;
}

void ChipView::setScene(ChipScene *scene)
{
    if (m_scene == scene)
        return;
    if (m_scene)
        disconnect(m_scene, nullptr, this, nullptr);
    m_scene = scene;
    if (m_scene) {
        connect(m_scene, &ChipScene::changed, this, &ChipView::sceneChangedIn);
        connect(m_scene, &ChipScene::sceneRectChanged, this, [this] {
            recalculateContentSize();
            scheduleFrame();
        });
        recalculateContentSize();
        m_lastCenterPoint = m_scene->sceneRect().center();
    }
    emit sceneChanged();
    scheduleFrame();
}

void ChipView::setZoomLevel(int level)
{
    if (m_zoomLevel == level)
        return;
    m_zoomLevel = level;
    emit zoomLevelChanged();
    setupMatrix();
}

void ChipView::setRotationAngle(int degrees)
{
    if (m_rotationAngle == degrees)
        return;
    m_rotationAngle = degrees;
    emit rotationAngleChanged();
    setupMatrix();
}

void ChipView::setDragMode(DragMode mode)
{
    if (m_dragMode == mode)
        return;
    clearRubberBand();
    m_dragMode = mode;
    if (m_dragMode == ScrollHandDrag)
        setCursor(Qt::OpenHandCursor);
    else
        unsetCursor();
    emit dragModeChanged();
}

void ChipView::setInteractive(bool interactive)
{
    if (m_interactive == interactive)
        return;
    m_interactive = interactive;
    emit interactiveChanged();
}

void ChipView::setAntialiasedRendering(bool on)
{
    if (m_antialiasedRendering == on)
        return;
    m_antialiasedRendering = on;
    emit antialiasedRenderingChanged();
    scheduleFrame();
}

void ChipView::setPenColor(const QColor &color)
{
    if (m_penColor == color)
        return;
    m_penColor = color;
    emit penColorChanged();
    scheduleFrame();
}

void ChipView::setScrollBarExtent(int extent)
{
    if (m_scrollBarExtent == extent)
        return;
    m_scrollBarExtent = extent;
    emit scrollBarExtentChanged();
    layoutViewport();
}

void ChipView::setHorizontalScrollPosition(qreal position)
{
    Axis &axis = m_horizontal;
    setScrollValue(axis, qRound(axis.minimum
                                + position * (axis.maximum - axis.minimum + axis.pageStep)));
}

void ChipView::setVerticalScrollPosition(qreal position)
{
    Axis &axis = m_vertical;
    setScrollValue(axis, qRound(axis.minimum
                                + position * (axis.maximum - axis.minimum + axis.pageStep)));
}

QTransform ChipView::viewportTransform() const
{
    return m_matrix * QTransform::fromTranslate(-m_horizontal.scroll(), -m_vertical.scroll());
}

QPointF ChipView::viewToScene(const QPointF &viewPos) const
{
    const QPointF p = viewPos + QPointF(m_horizontal.scroll(), m_vertical.scroll());
    return m_matrix.inverted().map(p);
}

QPoint ChipView::sceneToView(const QPointF &scenePos) const
{
    const QPointF p = m_matrix.map(scenePos) - QPointF(m_horizontal.scroll(), m_vertical.scroll());
    return p.toPoint();
}

QRectF ChipView::visibleSceneRect() const
{
    return viewportTransform().inverted().mapRect(
            QRectF(0, 0, m_viewportWidth, m_viewportHeight));
}

void ChipView::setupMatrix()
{
    const qreal scale = qPow(qreal(2), (m_zoomLevel - 250) / qreal(50));

    QTransform matrix;
    matrix.scale(scale, scale);
    matrix.rotate(m_rotationAngle);

    // QGraphicsView::setTransform()
    if (matrix == m_matrix)
        return;
    m_matrix = matrix;
    m_transforming = true;
    if (m_scene) {
        recalculateContentSize();
        centerViewUnderMouse();
    } else {
        updateLastCenterPoint();
    }
    if (m_interactive)
        replayLastMouseEvent();
    m_transforming = false;
    scheduleFrame();
}

// QGraphicsViewPrivate::recalculateContentSize() with both scroll bars
// Qt::ScrollBarAsNeeded and the default (centred) alignment.
void ChipView::recalculateContentSize()
{
    const int maxWidth = int(width());
    const int maxHeight = int(height());
    int viewportWidth = maxWidth;
    int viewportHeight = maxHeight;
    const QRectF viewRect = m_scene ? m_matrix.mapRect(m_scene->sceneRect()) : QRectF();

    bool useHorizontal = viewRect.width() > viewportWidth;
    bool useVertical = viewRect.height() > viewportHeight;
    if (useHorizontal && viewRect.height() > viewportHeight - m_scrollBarExtent)
        useVertical = true;
    if (useVertical && viewRect.width() > viewportWidth - m_scrollBarExtent)
        useHorizontal = true;
    if (useHorizontal)
        viewportHeight -= m_scrollBarExtent;
    if (useVertical)
        viewportWidth -= m_scrollBarExtent;

    const QPointF savedLastCenterPoint = m_lastCenterPoint;

    auto updateAxis = [this](Axis &axis, qreal low, qreal high, int viewportSize, int maxSize) {
        const qreal oldIndent = axis.indent;
        const int first = qRoundBound(low);
        const int last = qRoundBound(high - viewportSize);
        if (first >= last) {
            axis.indent = maxSize / 2 - (low + high) / 2;
            axis.minimum = 0;
            axis.maximum = 0;
            setScrollValue(axis, axis.value);
        } else {
            axis.indent = 0;
            axis.minimum = first;
            axis.maximum = last;
            axis.pageStep = viewportSize;
            axis.singleStep = viewportSize / SingleStepDivisor;
            setScrollValue(axis, axis.value);
            if (oldIndent != 0)
                setScrollValue(axis, int(-oldIndent));
        }
    };
    updateAxis(m_horizontal, viewRect.left(), viewRect.right(), viewportWidth, maxWidth);
    updateAxis(m_vertical, viewRect.top(), viewRect.bottom(), viewportHeight, maxHeight);

    m_lastCenterPoint = savedLastCenterPoint;
    emit scrollBarsChanged();
    emit scrollPositionChanged();

    // QAbstractScrollArea shows or hides its scroll bars for new ranges from a
    // queued call, so a zoom finishes with the old viewport size.
    if (m_horizontal.barVisible != (m_horizontal.minimum < m_horizontal.maximum)
        || m_vertical.barVisible != (m_vertical.minimum < m_vertical.maximum)) {
        QMetaObject::invokeMethod(this, &ChipView::layoutViewport, Qt::QueuedConnection);
    }
}

// QAbstractScrollAreaPrivate::layoutChildren()
void ChipView::layoutViewport()
{
    m_horizontal.barVisible = m_horizontal.minimum < m_horizontal.maximum;
    m_vertical.barVisible = m_vertical.minimum < m_vertical.maximum;
    const int viewportWidth = int(width()) - (m_vertical.barVisible ? m_scrollBarExtent : 0);
    const int viewportHeight = int(height()) - (m_horizontal.barVisible ? m_scrollBarExtent : 0);
    emit scrollBarsChanged();
    if (viewportWidth == m_viewportWidth && viewportHeight == m_viewportHeight)
        return;
    m_viewportWidth = viewportWidth;
    m_viewportHeight = viewportHeight;

    // QGraphicsView::resizeEvent()
    recalculateContentSize();
    if (!m_shown) {
        // Until the first frame: QGraphicsView::showEvent() centres on the
        // point setScene() remembered, the centre of the scene.
        centerOn(m_lastCenterPoint);
    } else {
        // QGraphicsView::resizeAnchor NoAnchor: the top-left stays.
        updateLastCenterPoint();
    }
    scheduleFrame();
}

void ChipView::setScrollValue(Axis &axis, int value)
{
    value = qBound(axis.minimum, value, axis.maximum);
    if (axis.value == value)
        return;
    axis.value = value;
    // QGraphicsView::scrollContentsBy(). Before the first frame the layout
    // passes through sizes a QGraphicsView never sees (it gets one resize
    // when shown); scrolling for them must not move the remembered centre.
    if (!m_transforming && m_shown) {
        updateLastCenterPoint();
        if (m_interactive)
            replayLastMouseEvent();
    }
    emit scrolled();
    emit scrollPositionChanged();
    scheduleFrame();
}

void ChipView::centerOn(const QPointF &scenePos)
{
    const QPointF viewPoint = m_matrix.map(scenePos);
    if (!m_horizontal.indent)
        setScrollValue(m_horizontal, qRound(viewPoint.x() - m_viewportWidth / 2.0));
    if (!m_vertical.indent)
        setScrollValue(m_vertical, qRound(viewPoint.y() - m_viewportHeight / 2.0));
    m_lastCenterPoint = scenePos;
}

// QGraphicsView::AnchorUnderMouse: the scene point under the cursor stays put
// when the cursor is over the view, else the viewport centre does.
void ChipView::centerViewUnderMouse()
{
    if (m_underMouse) {
        const QPointF center(m_viewportWidth / 2.0, m_viewportHeight / 2.0);
        const QPointF transformationDiff = viewToScene(center) - viewToScene(m_cursorPos);
        centerOn(m_lastMouseMoveScenePoint + transformationDiff);
    } else {
        centerOn(m_lastCenterPoint);
    }
}

void ChipView::updateLastCenterPoint()
{
    m_lastCenterPoint = viewToScene(QPointF(m_viewportWidth / 2.0, m_viewportHeight / 2.0));
}

void ChipView::ensureVisible(const QRectF &rect, int xmargin, int ymargin)
{
    const qreal viewWidth = m_viewportWidth;
    const qreal viewHeight = m_viewportHeight;
    const QRectF viewRect = m_matrix.mapRect(rect);

    const qreal left = m_horizontal.scroll();
    const qreal right = left + viewWidth;
    const qreal top = m_vertical.scroll();
    const qreal bottom = top + viewHeight;

    if (viewRect.left() <= left + xmargin) {
        if (!m_horizontal.indent)
            setScrollValue(m_horizontal, int(viewRect.left() - xmargin - 0.5));
    }
    if (viewRect.right() >= right - xmargin) {
        if (!m_horizontal.indent)
            setScrollValue(m_horizontal, int(viewRect.right() - viewWidth + xmargin + 0.5));
    }
    if (viewRect.top() <= top + ymargin) {
        if (!m_vertical.indent)
            setScrollValue(m_vertical, int(viewRect.top() - ymargin - 0.5));
    }
    if (viewRect.bottom() >= bottom - ymargin) {
        if (!m_vertical.indent)
            setScrollValue(m_vertical, int(viewRect.bottom() - viewHeight + ymargin + 0.5));
    }
}

void ChipView::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QCanvasPainterItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size())
        layoutViewport();
}

void ChipView::itemChange(ItemChange change, const ItemChangeData &value)
{
    QCanvasPainterItem::itemChange(change, value);
    if (change == ItemSceneChange && value.window && !m_shown) {
        connect(value.window, &QQuickWindow::frameSwapped, this, [this] { m_shown = true; },
                Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    }
}

void ChipView::scheduleFrame()
{
    polish();
    update();
}

void ChipView::sceneChangedIn(const QRectF &dirtySceneRect)
{
    if (dirtySceneRect.intersects(visibleSceneRect()))
        scheduleFrame();
}

void ChipView::updatePolish()
{
    const QTransform transform = viewportTransform();
    m_frame.transform = transform;
    m_frame.levelOfDetail = levelOfDetail(transform);
    m_frame.viewport = QRectF(0, 0, m_viewportWidth, m_viewportHeight);
    m_frame.penColor = m_penColor;
    m_frame.antialiased = m_antialiasedRendering;

    QList<ChipDraw> chips;
    if (m_scene) {
        m_scene->itemsInRect(visibleSceneRect(), &m_visibleItems);
        chips.reserve(m_visibleItems.size());
        const int hover = m_scene->hoverItem();
        const int grabber = m_scene->mouseGrabberItem();
        for (int i : std::as_const(m_visibleItems)) {
            const ChipScene::Chip &chip = m_scene->chip(i);
            // Chip::paint(): State_Selected, State_MouseOver, State_Sunken
            QColor fill = chip.selected ? chip.color.darker(150) : chip.color;
            if (i == hover)
                fill = fill.lighter(125);
            const QRgb body = i == grabber ? fill.darker(120).rgb() : fill.rgb();
            chips.append({ chip.pos, chip.ink, fill.rgb(), body, chip.column, chip.row,
                           m_scene->overlapsAnotherChip(i) });
        }
    }
    m_frame.chips = chips;
}

void ChipView::mouseMoveHandler(const QPointF &viewPos, Qt::MouseButtons buttons,
                                Qt::KeyboardModifiers modifiers)
{
    updateRubberBand(viewPos, buttons);

    m_useLastMouseEvent = true;
    m_lastMouseEventPos = viewPos;
    m_lastMouseEventButtons = buttons;
    m_lastMouseEventModifiers = modifiers;
    m_lastMouseEventAccepted = false;

    if (!m_interactive || m_handScrolling || !m_scene)
        return;
    const QPointF scenePos = viewToScene(QPointF(viewPos.toPoint()));
    m_lastMouseMoveScenePoint = scenePos;
    m_lastMouseEventAccepted = m_scene->mouseGrabberItem() >= 0;
    m_scene->mouseMove(scenePos, buttons, modifiers);
}

// After a scroll or transform the scene under a resting pointer changed:
// QGraphicsView sends the last mouse event again (hover, drag, rubber band).
void ChipView::replayLastMouseEvent()
{
    if (!m_useLastMouseEvent || !m_scene)
        return;
    mouseMoveHandler(m_lastMouseEventPos, m_lastMouseEventButtons, m_lastMouseEventModifiers);
}

void ChipView::updateRubberBand(const QPointF &viewPos, Qt::MouseButtons buttons)
{
    if (m_dragMode != RubberBandDrag || !m_interactive || !m_rubberBanding)
        return;
    const QPoint ep = viewPos.toPoint();
    if ((m_mousePressViewPoint - ep).manhattanLength()
        < QGuiApplication::styleHints()->startDragDistance()) {
        return;
    }
    if (!buttons) {
        clearRubberBand();
        return;
    }

    const QPoint mp = sceneToView(m_mousePressScenePoint);
    const QRect rect(qMin(mp.x(), ep.x()), qMin(mp.y(), ep.y()), qAbs(mp.x() - ep.x()) + 1,
                     qAbs(mp.y() - ep.y()) + 1);
    if (rect != m_rubberBandRect) {
        m_rubberBandRect = rect;
        emit rubberBandRectChanged();
    }

    // QGraphicsView::viewToScene(const QRect &)
    const QRect area = rect.adjusted(0, 0, 1, 1);
    const QPolygonF selectionArea{ viewToScene(area.topLeft()), viewToScene(area.topRight()),
                                   viewToScene(area.bottomRight()),
                                   viewToScene(area.bottomLeft()) };
    if (m_scene)
        m_scene->setSelectionArea(selectionArea, m_rubberBandSelectionOperation);
}

void ChipView::clearRubberBand()
{
    if (m_dragMode != RubberBandDrag || !m_interactive || !m_rubberBanding)
        return;
    m_rubberBanding = false;
    m_rubberBandSelectionOperation = Qt::ReplaceSelection;
    if (!m_rubberBandRect.isNull()) {
        m_rubberBandRect = QRect();
        emit rubberBandRectChanged();
    }
}

void ChipView::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus(Qt::MouseFocusReason);
    event->accept();

    const QPointF pos = event->position();
    m_useLastMouseEvent = true;
    m_lastMouseEventPos = pos;
    m_lastMouseEventButtons = event->buttons();
    m_lastMouseEventModifiers = event->modifiers();
    m_lastMouseEventAccepted = false;

    if (m_interactive && m_scene) {
        m_mousePressViewPoint = pos.toPoint();
        m_mousePressScenePoint = viewToScene(QPointF(m_mousePressViewPoint));
        m_lastMouseMoveScenePoint = m_mousePressScenePoint;
        m_lastMouseEventAccepted =
                m_scene->mousePress(m_mousePressScenePoint, event->button(), event->modifiers());
        if (m_lastMouseEventAccepted)
            return;
    }

    if (m_dragMode == RubberBandDrag && !m_rubberBanding) {
        if (m_interactive) {
            m_rubberBanding = true;
            if (!m_rubberBandRect.isNull()) {
                m_rubberBandRect = QRect();
                emit rubberBandRectChanged();
            }
            if (m_scene) {
                if (event->modifiers() & Qt::ControlModifier) {
                    m_rubberBandSelectionOperation = Qt::AddToSelection;
                } else {
                    m_rubberBandSelectionOperation = Qt::ReplaceSelection;
                    m_scene->clearSelection();
                }
            }
        }
    } else if (m_dragMode == ScrollHandDrag && event->button() == Qt::LeftButton) {
        m_handScrolling = true;
        m_handScrollMotions = 0;
        setCursor(Qt::ClosedHandCursor);
    }
}

void ChipView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragMode == ScrollHandDrag && m_handScrolling) {
        const QPoint delta = event->position().toPoint() - m_lastMouseEventPos.toPoint();
        setScrollValue(m_horizontal, m_horizontal.value - delta.x());
        setScrollValue(m_vertical, m_vertical.value - delta.y());
        ++m_handScrollMotions;
    }
    m_cursorPos = event->position();
    mouseMoveHandler(event->position(), event->buttons(), event->modifiers());
}

void ChipView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragMode == RubberBandDrag && m_interactive && !event->buttons()) {
        clearRubberBand();
    } else if (m_dragMode == ScrollHandDrag && event->button() == Qt::LeftButton) {
        setCursor(Qt::OpenHandCursor);
        m_handScrolling = false;
        // Barely moved and no chip took it: a click on the scene.
        if (m_scene && m_interactive && !m_lastMouseEventAccepted && m_handScrollMotions <= 6)
            m_scene->clearSelection();
    }

    m_useLastMouseEvent = true;
    m_lastMouseEventPos = event->position();
    m_lastMouseEventButtons = event->buttons();
    m_lastMouseEventModifiers = event->modifiers();

    if (!m_interactive || !m_scene)
        return;
    m_lastMouseEventAccepted = m_scene->mouseGrabberItem() >= 0;
    m_scene->mouseRelease(viewToScene(QPointF(event->position().toPoint())), event->button(),
                          event->buttons(), event->modifiers());
}

// A popup or another item took the mouse: end the gesture as a release would.
void ChipView::mouseUngrabEvent()
{
    clearRubberBand();
    if (m_handScrolling) {
        m_handScrolling = false;
        if (m_dragMode == ScrollHandDrag)
            setCursor(Qt::OpenHandCursor);
    }
    if (m_scene && m_scene->mouseGrabberItem() >= 0) {
        m_scene->mouseRelease(viewToScene(QPointF(m_lastMouseEventPos.toPoint())), Qt::NoButton,
                              Qt::NoButton, m_lastMouseEventModifiers);
    }
    m_lastMouseEventButtons = Qt::NoButton;
}

void ChipView::hoverEnterEvent(QHoverEvent *event)
{
    m_underMouse = true;
    m_cursorPos = event->position();
    mouseMoveHandler(event->position(), Qt::NoButton, event->modifiers());
}

void ChipView::hoverMoveEvent(QHoverEvent *event)
{
    // Qt Quick repeats hover events at an unchanged position every frame.
    if (event->position() == m_cursorPos)
        return;
    m_cursorPos = event->position();
    mouseMoveHandler(event->position(), Qt::NoButton, event->modifiers());
}

void ChipView::hoverLeaveEvent(QHoverEvent *event)
{
    Q_UNUSED(event);
    m_underMouse = false;
    m_useLastMouseEvent = false;
    if (m_scene)
        m_scene->leave();
}

#if QT_CONFIG(wheelevent)
void ChipView::wheelEvent(QWheelEvent *event)
{
    event->accept();
    // GraphicsView::wheelEvent() of the original
    if (event->modifiers() & Qt::ControlModifier) {
        emit zoomRequested(event->angleDelta().y() > 0 ? 6 : -6);
        return;
    }

    // QAbstractScrollArea::wheelEvent() and QAbstractSlider::wheelEvent()
    const QPoint angleDelta = event->angleDelta();
    Axis &axis = qAbs(angleDelta.x()) > qAbs(angleDelta.y()) ? m_horizontal : m_vertical;
    const bool vertical = angleDelta.y() != 0;
    int delta = vertical ? angleDelta.y() : angleDelta.x();
    if (event->inverted())
        delta = -delta;
    scrollByWheel(axis, vertical ? Qt::Vertical : Qt::Horizontal, event->modifiers(), delta);
}
#endif

// QAbstractSliderPrivate::scrollByDelta() of a QScrollBar (inverted controls).
void ChipView::scrollByWheel(Axis &axis, Qt::Orientation orientation,
                             Qt::KeyboardModifiers modifiers, int delta)
{
    if (orientation == Qt::Horizontal)
        delta = -delta;
    const qreal offset = qreal(delta) / 120;

    int stepsToScroll = 0;
    if ((modifiers & Qt::ControlModifier) || (modifiers & Qt::ShiftModifier)) {
        stepsToScroll = qBound(-axis.pageStep, int(offset * axis.pageStep), axis.pageStep);
        axis.wheelAccumulated = 0;
    } else {
        const qreal stepsToScrollF =
                QGuiApplication::styleHints()->wheelScrollLines() * offset * axis.singleStep;
        if (axis.wheelAccumulated != 0 && (offset / axis.wheelAccumulated) < 0)
            axis.wheelAccumulated = 0;
        axis.wheelAccumulated += stepsToScrollF;
        stepsToScroll = qBound(-axis.pageStep, int(axis.wheelAccumulated), axis.pageStep);
        axis.wheelAccumulated -= int(axis.wheelAccumulated);
        if (stepsToScroll == 0)
            return;
    }
    setScrollValue(axis, axis.value - stepsToScroll);
}

void ChipView::keyPressEvent(QKeyEvent *event)
{
    // QAbstractScrollArea::keyPressEvent(); the chips take no keys.
    if (event->matches(QKeySequence::MoveToPreviousPage)) {
        setScrollValue(m_vertical, m_vertical.value - m_vertical.pageStep);
    } else if (event->matches(QKeySequence::MoveToNextPage)) {
        setScrollValue(m_vertical, m_vertical.value + m_vertical.pageStep);
    } else {
        switch (event->key()) {
        case Qt::Key_Up:
            setScrollValue(m_vertical, m_vertical.value - m_vertical.singleStep);
            break;
        case Qt::Key_Down:
            setScrollValue(m_vertical, m_vertical.value + m_vertical.singleStep);
            break;
        case Qt::Key_Left:
            setScrollValue(m_horizontal, m_horizontal.value - m_horizontal.singleStep);
            break;
        case Qt::Key_Right:
            setScrollValue(m_horizontal, m_horizontal.value + m_horizontal.singleStep);
            break;
        default:
            event->ignore();
            return;
        }
    }
    event->accept();
}
