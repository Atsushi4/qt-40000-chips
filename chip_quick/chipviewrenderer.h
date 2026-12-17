// SPDX-License-Identifier: BSD-3-Clause

#ifndef CHIPVIEWRENDERER_H
#define CHIPVIEWRENDERER_H

#include "chipframe.h"

#include <QCanvasPainterItemRenderer>

// Render-thread side of ChipView: paints the recorded frame. The drawing of
// one chip is the former Chip::paint().
class ChipViewRenderer : public QCanvasPainterItemRenderer
{
public:
    void synchronizeData(QCanvasPainterItem *item) override;
    void paint(QCanvasPainter *p) override;

private:
    void paintChip(QCanvasPainter *p, const ChipDraw &chip);
    void paintBatched(QCanvasPainter *p);
    void setPen(QCanvasPainter *p, QColor color, qreal width, bool cosmetic);
    void setOutlinePen(QCanvasPainter *p);
    void addLines(QCanvasPainter *p, const ChipDraw &chip);
    void addInk(QCanvasPainter *p, const ChipDraw &chip);
    void fillText(QCanvasPainter *p, const ChipDraw &chip);

    ChipFrame m_frame;
};

#endif // CHIPVIEWRENDERER_H
