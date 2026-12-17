// SPDX-License-Identifier: BSD-3-Clause

// Harness driver for the Qt Quick port. Compiled into the app only with
// -DCHIP_BENCH=ON; it starts when CHIP_HARNESS is set.

#include "../chipview.h"
#include "harness.h"

#include <QGuiApplication>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QTimer>
#include <QWheelEvent>

#include <atomic>

namespace {

void collectItems(QQuickItem *item, QList<QQuickItem *> *out)
{
    out->append(item);
    for (QQuickItem *child : item->childItems())
        collectItems(child, out);
}

class QuickDriver : public harness::Driver
{
public:
    explicit QuickDriver(QQuickWindow *window)
        : m_window(window)
    {
        QObject::connect(window, &QQuickWindow::frameSwapped, window,
                         [this] { ++m_frames; }, Qt::DirectConnection);
        QList<QQuickItem *> items;
        collectItems(window->contentItem(), &items);
        for (QQuickItem *item : items) {
            if (auto *view = qobject_cast<ChipView *>(item)) {
                m_view = view;
                break;
            }
        }
        m_root = m_view;
        while (m_root && m_root->property("name").toString() != QLatin1String("Top left view"))
            m_root = m_root->parentItem();
        items.clear();
        collectItems(m_root, &items);
        for (QQuickItem *item : items) {
            const QVariant text = item->property("text");
            if (text.isValid() && item->metaObject()->indexOfMethod("click()") >= 0)
                m_buttons.insert(text.toString(), item);
            if (item->property("from").toInt() == -360) {
                const QList<QQuickItem *> row = item->parentItem()->childItems();
                m_buttons.insert(QStringLiteral("rotateRight"), row.value(row.indexOf(item) + 1));
            }
        }
        m_buttons.insert(QStringLiteral("reset"), m_buttons.value(QStringLiteral("0")));
    }

    QString name() const override { return QStringLiteral("quick"); }

    QSize viewportSize() override
    {
        return QSize(m_view->viewportWidth(), m_view->viewportHeight());
    }
    QSize windowSize() override { return m_window->size(); }
    void resizeWindow(const QSize &size) override { m_window->resize(size); }

    QPointF mapFromScene(const QPointF &scenePos) override
    {
        return QPointF(m_view->viewportTransform().map(scenePos).toPoint());
    }

    void mouse(QEvent::Type type, const QPointF &viewportPos, Qt::MouseButton button,
               Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers) override
    {
        const QPointF windowPos = m_view->mapToScene(viewportPos);
        QMouseEvent event(type, windowPos, windowPos, m_window->mapToGlobal(windowPos), button,
                          buttons, modifiers);
        QCoreApplication::sendEvent(m_window, &event);
    }

    void wheel(const QPointF &viewportPos, int angleDeltaY,
               Qt::KeyboardModifiers modifiers) override
    {
        const QPointF windowPos = m_view->mapToScene(viewportPos);
        QWheelEvent event(windowPos, m_window->mapToGlobal(windowPos), QPoint(),
                          QPoint(0, angleDeltaY), Qt::NoButton, modifiers, Qt::NoScrollPhase,
                          false);
        QCoreApplication::sendEvent(m_window, &event);
    }

    void leaveView() override
    {
        const QPointF windowPos = m_root->mapToScene(QPointF(m_root->width() / 2, 4));
        QMouseEvent event(QEvent::MouseMove, windowPos, windowPos,
                          m_window->mapToGlobal(windowPos), Qt::NoButton, Qt::NoButton,
                          Qt::NoModifier);
        QCoreApplication::sendEvent(m_window, &event);
    }

    void clickButton(const QString &which) override
    {
        if (QQuickItem *button = m_buttons.value(which))
            QMetaObject::invokeMethod(button, "click");
        else
            qWarning("harness: no button %s", qPrintable(which));
    }

    int frameCount() override { return m_frames.load(); }

    QImage grabWindow() override { return m_window->grabWindow(); }

    QImage grabViewport() override
    {
        const QImage image = m_window->grabWindow();
        const qreal dpr = image.devicePixelRatio();
        const QPointF topLeft = m_view->mapToScene(QPointF(0, 0));
        return image.copy(QRectF(topLeft * dpr, QSizeF(viewportSize()) * dpr).toAlignedRect());
    }

private:
    QQuickWindow *m_window;
    ChipView *m_view = nullptr;
    QQuickItem *m_root = nullptr;
    QHash<QString, QQuickItem *> m_buttons;
    std::atomic<int> m_frames{ 0 };
};

// Gives the window its size before it is first shown, so that the views
// start centred as they do in the original.
class InitialSize : public QObject
{
public:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Show && qobject_cast<QQuickWindow *>(watched)) {
            const QStringList size =
                    qEnvironmentVariable("CHIP_HARNESS_WINDOW").split(QLatin1Char('x'));
            if (size.size() == 2)
                static_cast<QWindow *>(watched)->resize(size[0].toInt(), size[1].toInt());
            QCoreApplication::instance()->removeEventFilter(this);
        }
        return false;
    }
};

void startHarness()
{
    if (!qEnvironmentVariableIsSet("CHIP_HARNESS"))
        return;
    // The benchmark measures the work per frame, not the display's refresh.
    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setSwapInterval(0);
    QSurfaceFormat::setDefaultFormat(format);
    static InitialSize initialSize;
    QCoreApplication::instance()->installEventFilter(&initialSize);

    QTimer::singleShot(0, [] {
        harness::applyColorScheme();
        QQuickWindow *window = nullptr;
        for (QWindow *w : QGuiApplication::topLevelWindows()) {
            if ((window = qobject_cast<QQuickWindow *>(w)))
                break;
        }
        if (!window) {
            qWarning("harness: no QQuickWindow");
            QCoreApplication::exit(2);
            return;
        }
        static QuickDriver driver(window);
        static harness::Runner runner(&driver);
        // Let the window get exposed and render its first frames.
        QTimer::singleShot(1500, [] { runner.run(); });
    });
}

} // namespace

Q_COREAPP_STARTUP_FUNCTION(startHarness)
