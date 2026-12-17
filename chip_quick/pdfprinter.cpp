// SPDX-License-Identifier: BSD-3-Clause

#include "pdfprinter.h"

#include <QPainter>
#include <QPdfWriter>

bool PdfPrinter::print(const QImage &image, const QRectF &sourceRect, const QUrl &file)
{
    if (image.isNull() || !file.isLocalFile())
        return false;
    const qreal dpr = image.devicePixelRatio();
    const QRect pixels = QRectF(sourceRect.topLeft() * dpr, sourceRect.size() * dpr)
                                 .toAlignedRect()
                                 .intersected(image.rect());
    const QImage viewport = image.copy(pixels);

    QPdfWriter writer(file.toLocalFile());
    QPainter painter;
    if (!painter.begin(&writer))
        return false;
    const QRect page = painter.viewport();
    const qreal scale =
            qMin(qreal(page.width()) / viewport.width(), qreal(page.height()) / viewport.height());
    painter.drawImage(QRectF(0, 0, viewport.width() * scale, viewport.height() * scale), viewport);
    return painter.end();
}
