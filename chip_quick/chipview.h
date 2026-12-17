// Copyright (C) 2021 The Qt Company Ltd.
// SPDX-License-Identifier: (LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only) AND BSD-3-Clause
// Contains code adapted from Qt's Graphics View, QAbstractScrollArea and QAbstractSlider
// (LGPL/GPL) and from the 40000 Chips example (BSD-3-Clause).

#ifndef CHIPVIEW_H
#define CHIPVIEW_H

#include "chipframe.h"
#include "chipscene.h"

#include <QCanvasPainterItem>
#include <QPointer>
#include <QQmlEngine>
#include <QTransform>

// One view of the shared ChipScene: the former QGraphicsView with its scroll
// model, transformation anchor, rubber band and hand drag. The scroll bars are
// QML ScrollBars placed over the right and bottom edges of this item, bound to
// the scroll properties below.
class ChipView : public QCanvasPainterItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(ChipScene *scene READ scene WRITE setScene NOTIFY sceneChanged FINAL)
    Q_PROPERTY(int zoomLevel READ zoomLevel WRITE setZoomLevel NOTIFY zoomLevelChanged FINAL)
    Q_PROPERTY(int rotationAngle READ rotationAngle WRITE setRotationAngle
                       NOTIFY rotationAngleChanged FINAL)
    Q_PROPERTY(DragMode dragMode READ dragMode WRITE setDragMode NOTIFY dragModeChanged FINAL)
    Q_PROPERTY(bool interactive READ isInteractive WRITE setInteractive NOTIFY interactiveChanged
                       FINAL)
    Q_PROPERTY(bool antialiasedRendering READ antialiasedRendering WRITE setAntialiasedRendering
                       NOTIFY antialiasedRenderingChanged FINAL)
    // Colour of the pen a fresh QPainter on the viewport starts with.
    Q_PROPERTY(QColor penColor READ penColor WRITE setPenColor NOTIFY penColorChanged FINAL)
    Q_PROPERTY(int scrollBarExtent READ scrollBarExtent WRITE setScrollBarExtent
                       NOTIFY scrollBarExtentChanged FINAL)

    Q_PROPERTY(int viewportWidth READ viewportWidth NOTIFY scrollBarsChanged FINAL)
    Q_PROPERTY(int viewportHeight READ viewportHeight NOTIFY scrollBarsChanged FINAL)
    Q_PROPERTY(bool horizontalScrollBarVisible READ horizontalScrollBarVisible
                       NOTIFY scrollBarsChanged FINAL)
    Q_PROPERTY(bool verticalScrollBarVisible READ verticalScrollBarVisible
                       NOTIFY scrollBarsChanged FINAL)
    Q_PROPERTY(qreal horizontalScrollSize READ horizontalScrollSize NOTIFY scrollBarsChanged FINAL)
    Q_PROPERTY(qreal verticalScrollSize READ verticalScrollSize NOTIFY scrollBarsChanged FINAL)
    Q_PROPERTY(qreal horizontalScrollPosition READ horizontalScrollPosition
                       WRITE setHorizontalScrollPosition NOTIFY scrollPositionChanged FINAL)
    Q_PROPERTY(qreal verticalScrollPosition READ verticalScrollPosition
                       WRITE setVerticalScrollPosition NOTIFY scrollPositionChanged FINAL)
    Q_PROPERTY(QRect rubberBandRect READ rubberBandRect NOTIFY rubberBandRectChanged FINAL)

public:
    enum DragMode { RubberBandDrag, ScrollHandDrag };
    Q_ENUM(DragMode)

    explicit ChipView(QQuickItem *parent = nullptr);

    ChipScene *scene() const { return m_scene; }
    void setScene(ChipScene *scene);
    int zoomLevel() const { return m_zoomLevel; }
    void setZoomLevel(int level);
    int rotationAngle() const { return m_rotationAngle; }
    void setRotationAngle(int degrees);
    DragMode dragMode() const { return m_dragMode; }
    void setDragMode(DragMode mode);
    bool isInteractive() const { return m_interactive; }
    void setInteractive(bool interactive);
    bool antialiasedRendering() const { return m_antialiasedRendering; }
    void setAntialiasedRendering(bool on);
    QColor penColor() const { return m_penColor; }
    void setPenColor(const QColor &color);
    int scrollBarExtent() const { return m_scrollBarExtent; }
    void setScrollBarExtent(int extent);

    int viewportWidth() const { return m_viewportWidth; }
    int viewportHeight() const { return m_viewportHeight; }
    bool horizontalScrollBarVisible() const { return m_horizontal.barVisible; }
    bool verticalScrollBarVisible() const { return m_vertical.barVisible; }
    qreal horizontalScrollSize() const { return m_horizontal.size(); }
    qreal verticalScrollSize() const { return m_vertical.size(); }
    qreal horizontalScrollPosition() const { return m_horizontal.position(); }
    void setHorizontalScrollPosition(qreal position);
    qreal verticalScrollPosition() const { return m_vertical.position(); }
    void setVerticalScrollPosition(qreal position);
    QRect rubberBandRect() const { return m_rubberBandRect; }

    // Scene to item coordinates, like QGraphicsView::viewportTransform().
    QTransform viewportTransform() const;

    // QGraphicsView::ensureVisible(): scrolls as little as possible so that
    // rect (scene coordinates) lies inside the viewport with the margins.
    Q_INVOKABLE void ensureVisible(const QRectF &rect, int xmargin = 50, int ymargin = 50);

signals:
    void sceneChanged();
    void zoomLevelChanged();
    void rotationAngleChanged();
    void dragModeChanged();
    void interactiveChanged();
    void antialiasedRenderingChanged();
    void penColorChanged();
    void scrollBarExtentChanged();
    void scrollBarsChanged();
    void scrollPositionChanged();
    // A scroll bar value changed (QAbstractSlider::valueChanged of either bar).
    void scrolled();
    void rubberBandRectChanged();
    // Ctrl+wheel: the zoom slider is to move by levels.
    void zoomRequested(int levels);

protected:
    QCanvasPainterItemRenderer *createItemRenderer() const override;
    void updatePolish() override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    void hoverEnterEvent(QHoverEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;
#if QT_CONFIG(wheelevent)
    void wheelEvent(QWheelEvent *event) override;
#endif
    void keyPressEvent(QKeyEvent *event) override;

private:
    friend class ChipViewRenderer;

    // One scroll bar of QAbstractScrollArea: integer range and value, or an
    // indent when the scene fits and is centred.
    struct Axis
    {
        int minimum = 0;
        int maximum = 0;
        int value = 0;
        int pageStep = 0;
        int singleStep = 0;
        qreal indent = 0;
        bool barVisible = false;
        float wheelAccumulated = 0;

        qint64 scroll() const { return qint64(-indent) + value; }
        qreal size() const;
        qreal position() const;
    };

    void setupMatrix();
    void recalculateContentSize();
    void layoutViewport();
    void setScrollValue(Axis &axis, int value);
    void centerOn(const QPointF &scenePos);
    void centerViewUnderMouse();
    void updateLastCenterPoint();
    QPointF viewToScene(const QPointF &viewPos) const;
    QPoint sceneToView(const QPointF &scenePos) const;
    QRectF visibleSceneRect() const;
    void scrollByWheel(Axis &axis, Qt::Orientation orientation, Qt::KeyboardModifiers modifiers,
                       int delta);

    void mouseMoveHandler(const QPointF &viewPos, Qt::MouseButtons buttons,
                          Qt::KeyboardModifiers modifiers);
    void replayLastMouseEvent();
    void updateRubberBand(const QPointF &viewPos, Qt::MouseButtons buttons);
    void clearRubberBand();
    void sceneChangedIn(const QRectF &dirtySceneRect);
    void scheduleFrame();

    QPointer<ChipScene> m_scene;
    int m_zoomLevel = 250;
    int m_rotationAngle = 0;
    DragMode m_dragMode = RubberBandDrag;
    bool m_interactive = true;
    bool m_antialiasedRendering = false;
    QColor m_penColor = Qt::black;
    int m_scrollBarExtent = 0;

    QTransform m_matrix;
    Axis m_horizontal;
    Axis m_vertical;
    int m_viewportWidth = 0;
    int m_viewportHeight = 0;
    bool m_transforming = false;
    QPointF m_lastCenterPoint;
    bool m_shown = false;

    bool m_underMouse = false;
    QPointF m_cursorPos;
    bool m_useLastMouseEvent = false;
    QPointF m_lastMouseEventPos;
    Qt::MouseButtons m_lastMouseEventButtons;
    Qt::KeyboardModifiers m_lastMouseEventModifiers;
    bool m_lastMouseEventAccepted = false;
    QPointF m_lastMouseMoveScenePoint;
    QPoint m_mousePressViewPoint;
    QPointF m_mousePressScenePoint;

    bool m_rubberBanding = false;
    Qt::ItemSelectionOperation m_rubberBandSelectionOperation = Qt::ReplaceSelection;
    QRect m_rubberBandRect;
    bool m_handScrolling = false;
    int m_handScrollMotions = 0;

    ChipFrame m_frame;
    QList<int> m_visibleItems;
};

#endif // CHIPVIEW_H
