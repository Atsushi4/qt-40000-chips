// Copyright (C) 2016 The Qt Company Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "chipviewrenderer.h"
#include "chipview.h"

#include <QCanvasPainter>
#include <QHash>

#include <vector>

void ChipViewRenderer::synchronizeData(QCanvasPainterItem *item)
{
    m_frame = static_cast<ChipView *>(item)->m_frame;
}

void ChipViewRenderer::paint(QCanvasPainter *p)
{
    p->setClipRect(m_frame.viewport);
    p->setAntialias(m_frame.antialiased ? 1.0 : 0.0);
    paintBatched(p);
}

// QPen widths as the raster engine draws them: a cosmetic pen is one pixel
// wide whatever the scale. A non-cosmetic pen thinner than a pixel is also
// drawn one pixel wide, with its colour faded by its width in pixels
// (QCosmeticStroker), unless the view is rotated and antialiased.
// Sets the transform too, so call it before adding the path to stroke.
void ChipViewRenderer::setPen(QCanvasPainter *p, QColor color, qreal width, bool cosmetic)
{
    const qreal lod = m_frame.levelOfDetail;
    const bool rotated = m_frame.transform.type() >= QTransform::TxRotate;
    const bool hairline = cosmetic || (width * lod <= 1 && !(rotated && m_frame.antialiased));
    if (hairline && !cosmetic)
        color.setAlphaF(color.alphaF() * width * lod);
    p->setLineWidth(hairline ? 1 / lod : width);
    p->setStrokeStyle(color);

    // Without antialiasing QCosmeticStroker puts a hairline at x into the
    // pixel column that contains x. A one pixel stroke centred on x does the
    // same, except at a whole x, where it takes the column to the left.
    constexpr qreal nudge = 1.0 / 128;
    p->setTransform(hairline && !m_frame.antialiased
                            ? m_frame.transform * QTransform::fromTranslate(nudge, nudge)
                            : m_frame.transform);
}

// The original paints with QGraphicsView::DontSavePainterState, so outlines
// and pins use whatever pen the previous chip left: the viewport's initial
// pen (window text colour, width 1) below level of detail 1, and from 1 on
// the black cosmetic pen each chip sets after its grey lines. Only the first
// chip of a repaint differs there; this port uses the black pen for all.
void ChipViewRenderer::setOutlinePen(QCanvasPainter *p)
{
    if (m_frame.levelOfDetail < 1)
        setPen(p, m_frame.penColor, 1, false);
    else
        setPen(p, Qt::black, 0, true);
}

void ChipViewRenderer::addLines(QCanvasPainter *p, const ChipDraw &chip)
{
    const qreal lod = m_frame.levelOfDetail;
    const qreal x = chip.pos.x();
    const qreal y = chip.pos.y();
    if (lod >= 0.5) {
        for (int i = 0; i <= 10; i += (lod > 0.5 ? 1 : 2)) {
            p->moveTo(x + 18 + 7 * i, y + 13);
            p->lineTo(x + 18 + 7 * i, y + 5);
            p->moveTo(x + 18 + 7 * i, y + 54);
            p->lineTo(x + 18 + 7 * i, y + 62);
        }
        for (int i = 0; i <= 6; i += (lod > 0.5 ? 1 : 2)) {
            p->moveTo(x + 5, y + 18 + i * 5);
            p->lineTo(x + 13, y + 18 + i * 5);
            p->moveTo(x + 94, y + 18 + i * 5);
            p->lineTo(x + 102, y + 18 + i * 5);
        }
    }
    if (lod >= 0.4) {
        static const QLineF lineData[] = {
            QLineF(25, 35, 35, 35),
            QLineF(35, 30, 35, 40),
            QLineF(35, 30, 45, 35),
            QLineF(35, 40, 45, 35),
            QLineF(45, 30, 45, 40),
            QLineF(45, 35, 55, 35)
        };
        for (const QLineF &line : lineData) {
            p->moveTo(chip.pos + line.p1());
            p->lineTo(chip.pos + line.p2());
        }
    }
}

void ChipViewRenderer::addInk(QCanvasPainter *p, const ChipDraw &chip)
{
    p->moveTo(chip.pos + chip.ink.first());
    for (qsizetype i = 1; i < chip.ink.size(); ++i)
        p->lineTo(chip.pos + chip.ink.at(i));
}

void ChipViewRenderer::fillText(QCanvasPainter *p, const ChipDraw &chip)
{
    QFont font("Times", 10);
    font.setStyleStrategy(QFont::ForceOutline);
    p->save();
    p->setTransform(m_frame.transform);
    p->translate(chip.pos);
    p->scale(0.1, 0.1);
    p->setFont(font);
    p->setFillStyle(Qt::black);
    p->fillText(QString("Model: VSC-2000 (Very Small Chip) at %1x%2").arg(chip.column).arg(chip.row),
                170, 180);
    p->fillText(QString("Serial number: DLWR-WEER-123L-ZZ33-SDSJ"), 170, 200);
    p->fillText(QString("Manufacturer: Chip Manufacturer"), 170, 220);
    p->restore();
}

// Chip::paint() for one chip.
void ChipViewRenderer::paintChip(QCanvasPainter *p, const ChipDraw &chip)
{
    const qreal lod = m_frame.levelOfDetail;
    const qreal x = chip.pos.x();
    const qreal y = chip.pos.y();

    p->setTransform(m_frame.transform);
    if (lod < 0.2) {
        p->setFillStyle(QColor::fromRgb(chip.fill));
        if (lod < 0.125) {
            p->fillRect(x, y, 110, 70);
            return;
        }
        p->fillRect(x + 13, y + 13, 97, 57);
        setPen(p, m_frame.penColor, 1, false);
        p->setLineJoin(QCanvasPainter::LineJoin::Miter);
        p->strokeRect(x + 13, y + 13, 97, 57);
        return;
    }

    p->setFillStyle(QColor::fromRgb(chip.body));
    p->fillRect(x + 14, y + 14, 79, 39);
    setOutlinePen(p);
    p->setLineJoin(QCanvasPainter::LineJoin::Miter);
    p->strokeRect(x + 14, y + 14, 79, 39);

    p->setLineCap(QCanvasPainter::LineCap::Square);
    if (lod >= 1) {
        setPen(p, Qt::gray, 1, false);
        p->beginPath();
        p->moveTo(x + 15, y + 54);
        p->lineTo(x + 94, y + 54);
        p->moveTo(x + 94, y + 53);
        p->lineTo(x + 94, y + 15);
        p->stroke();
    }

    if (lod >= 2)
        fillText(p, chip);

    setOutlinePen(p);
    p->beginPath();
    addLines(p, chip);
    p->stroke();

    if (chip.ink.size() > 1) {
        setPen(p, Qt::red, 1, false);
        p->setLineCap(QCanvasPainter::LineCap::Round);
        p->setLineJoin(QCanvasPainter::LineJoin::Round);
        p->beginPath();
        addInk(p, chip);
        p->stroke();
    }
}

// Same picture as paintChip() for every chip, with one fill per colour and
// one stroke per kind of line. Exact only for chips that overlap no other
// chip; the others are painted one by one afterwards, in paint order.
void ChipViewRenderer::paintBatched(QCanvasPainter *p)
{
    const qreal lod = m_frame.levelOfDetail;
    QHash<QRgb, std::vector<const ChipDraw *>> byColor;
    std::vector<const ChipDraw *> batched;
    std::vector<const ChipDraw *> individual;
    batched.reserve(m_frame.chips.size());
    for (const ChipDraw &chip : std::as_const(m_frame.chips)) {
        if (chip.overlapsAnotherChip) {
            individual.push_back(&chip);
        } else {
            batched.push_back(&chip);
            byColor[lod < 0.2 ? chip.fill : chip.body].push_back(&chip);
        }
    }

    const QRectF bodyRect = lod < 0.125 ? QRectF(0, 0, 110, 70)
            : lod < 0.2                ? QRectF(13, 13, 97, 57)
                                       : QRectF(14, 14, 79, 39);
    p->setTransform(m_frame.transform);
    for (auto it = byColor.cbegin(); it != byColor.cend(); ++it) {
        p->setFillStyle(QColor::fromRgb(it.key()));
        p->beginPath();
        for (const ChipDraw *chip : it.value())
            p->rect(bodyRect.translated(chip->pos));
        p->fill();
    }

    if (lod >= 0.125) {
        if (lod < 0.2)
            setPen(p, m_frame.penColor, 1, false);
        else
            setOutlinePen(p);
        p->setLineJoin(QCanvasPainter::LineJoin::Miter);
        p->beginPath();
        for (const ChipDraw *chip : batched)
            p->rect(bodyRect.translated(chip->pos));
        p->stroke();
    }

    if (lod >= 0.2) {
        p->setLineCap(QCanvasPainter::LineCap::Square);
        if (lod >= 1) {
            setPen(p, Qt::gray, 1, false);
            p->beginPath();
            for (const ChipDraw *chip : batched) {
                const qreal x = chip->pos.x();
                const qreal y = chip->pos.y();
                p->moveTo(x + 15, y + 54);
                p->lineTo(x + 94, y + 54);
                p->moveTo(x + 94, y + 53);
                p->lineTo(x + 94, y + 15);
            }
            p->stroke();
        }
        if (lod >= 2) {
            for (const ChipDraw *chip : batched)
                fillText(p, *chip);
        }
        if (lod >= 0.4) {
            setOutlinePen(p);
            p->beginPath();
            for (const ChipDraw *chip : batched)
                addLines(p, *chip);
            p->stroke();
        }
    }

    bool anyInk = false;
    for (const ChipDraw *chip : batched)
        anyInk |= chip->ink.size() > 1;
    if (lod >= 0.2 && anyInk) {
        setPen(p, Qt::red, 1, false);
        p->setLineCap(QCanvasPainter::LineCap::Round);
        p->setLineJoin(QCanvasPainter::LineJoin::Round);
        p->beginPath();
        for (const ChipDraw *chip : batched) {
            if (chip->ink.size() > 1)
                addInk(p, *chip);
        }
        p->stroke();
    }

    for (const ChipDraw *chip : individual) {
        p->save();
        paintChip(p, *chip);
        p->restore();
    }
}
