// SPDX-License-Identifier: BSD-3-Clause

#ifndef PDFPRINTER_H
#define PDFPRINTER_H

#include <QImage>
#include <QObject>
#include <QQmlEngine>
#include <QRectF>
#include <QUrl>

// Replaces the QPrinter + QPrintDialog of the original, which need Qt Widgets:
// the view is written to a PDF file instead of a printer.
class PdfPrinter : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    // Puts sourceRect (logical pixels) of image on one page, scaled to fit with
    // its aspect ratio kept and aligned top-left, as QGraphicsView::render()
    // placed the viewport on the printer page.
    Q_INVOKABLE bool print(const QImage &image, const QRectF &sourceRect, const QUrl &file);
};

#endif // PDFPRINTER_H
