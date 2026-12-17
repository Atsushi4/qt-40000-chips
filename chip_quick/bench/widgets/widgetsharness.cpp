// SPDX-License-Identifier: BSD-3-Clause

// Harness driver for the Widgets original: its main() plus the driver.

#include "../harness.h"
#include "mainwindow.h"
#include "view.h"

#include <QApplication>
#include <QGraphicsView>
#include <QLabel>
#include <QMouseEvent>
#include <QTimer>
#include <QToolButton>
#include <QWheelEvent>

namespace {

class WidgetsDriver : public harness::Driver, public QObject
{
public:
    explicit WidgetsDriver(MainWindow *window)
        : m_window(window)
    {
        for (View *view : window->findChildren<View *>()) {
            for (QLabel *label : view->findChildren<QLabel *>()) {
                if (label->text() == QLatin1String("Top left view"))
                    m_view = view;
            }
        }
        m_graphicsView = m_view->view();
        for (QToolButton *button : m_view->findChildren<QToolButton *>()) {
            if (!button->text().isEmpty())
                m_buttons.insert(button->text(), button);
        }
        window->installEventFilter(this);
    }

    QString name() const override { return QStringLiteral("widgets"); }

    QSize viewportSize() override { return m_graphicsView->viewport()->size(); }
    QSize windowSize() override { return m_window->size(); }
    void resizeWindow(const QSize &size) override { m_window->resize(size); }

    QPointF mapFromScene(const QPointF &scenePos) override
    {
        return QPointF(m_graphicsView->mapFromScene(scenePos));
    }

    void mouse(QEvent::Type type, const QPointF &viewportPos, Qt::MouseButton button,
               Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers) override
    {
        QWidget *viewport = m_graphicsView->viewport();
        QMouseEvent event(type, viewportPos, viewport->mapToGlobal(viewportPos), button,
                          buttons, modifiers);
        QCoreApplication::sendEvent(viewport, &event);
    }

    void wheel(const QPointF &viewportPos, int angleDeltaY,
               Qt::KeyboardModifiers modifiers) override
    {
        QWidget *viewport = m_graphicsView->viewport();
        QWheelEvent event(viewportPos, viewport->mapToGlobal(viewportPos), QPoint(),
                          QPoint(0, angleDeltaY), Qt::NoButton, modifiers, Qt::NoScrollPhase,
                          false);
        QCoreApplication::sendEvent(viewport, &event);
    }

    void leaveView() override
    {
        QEvent event(QEvent::Leave);
        QCoreApplication::sendEvent(m_graphicsView->viewport(), &event);
    }

    void clickButton(const QString &which) override
    {
        if (which == QLatin1String("rotateRight"))
            QMetaObject::invokeMethod(m_view, "rotateRight");
        else if (QToolButton *button = m_buttons.value(which == QLatin1String("reset")
                                                               ? QStringLiteral("0")
                                                               : which))
            button->click();
        else
            qWarning("harness: no button %s", qPrintable(which));
    }

    int frameCount() override { return m_frames; }

    QImage grabWindow() override { return m_window->grab().toImage(); }
    QImage grabViewport() override { return m_graphicsView->viewport()->grab().toImage(); }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        // The window paints every dirty widget while it handles this event.
        if (watched == m_window && event->type() == QEvent::UpdateRequest)
            ++m_frames;
        return false;
    }

private:
    MainWindow *m_window;
    View *m_view = nullptr;
    QGraphicsView *m_graphicsView = nullptr;
    QHash<QString, QToolButton *> m_buttons;
    int m_frames = 0;
};

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
    harness::applyColorScheme();

    MainWindow window;
    const QStringList size = qEnvironmentVariable("CHIP_HARNESS_WINDOW").split(QLatin1Char('x'));
    if (size.size() == 2)
        window.resize(size[0].toInt(), size[1].toInt());
    window.show();

    WidgetsDriver driver(&window);
    harness::Runner runner(&driver);
    QTimer::singleShot(1500, [&] { runner.run(); });

    return app.exec();
}
