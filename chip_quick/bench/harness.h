// SPDX-License-Identifier: BSD-3-Clause

// Benchmark and screenshot scenarios shared by the Widgets original and the
// Qt Quick port. Each toolkit provides a Driver that injects events into the
// top-left view with QCoreApplication::sendEvent() and waits for the frame
// that shows them. Not part of the normal build.
//
// Environment:
//   CHIP_HARNESS      bench | shots
//   CHIP_HARNESS_OUT  output directory
//   CHIP_HARNESS_TAG  label written into every result line (run number, ...)
//   CHIP_HARNESS_VIEWPORT  WxH of the top-left viewport (default 560x360), or "none"
//   CHIP_HARNESS_WINDOW    WxH of the window before it is first shown
//   CHIP_HARNESS_COLOR_SCHEME  light | dark (default: the system's)
//   CHIP_HARNESS_TRACE     if set, log the scene origin after each zoom step

#ifndef CHIP_HARNESS_H
#define CHIP_HARNESS_H

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QPointF>
#include <QSize>
#include <QString>
#include <QStyleHints>
#include <QTextStream>
#include <QThread>

#include <algorithm>
#include <functional>
#include <vector>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace harness {

inline void applyColorScheme()
{
    const QString scheme = qEnvironmentVariable("CHIP_HARNESS_COLOR_SCHEME");
    if (scheme == QLatin1String("dark"))
        QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    else if (scheme == QLatin1String("light"))
        QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light);
}

inline double processCpuMs()
{
#ifdef Q_OS_WIN
    FILETIME creation, exit, kernel, user;
    GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user);
    auto toMs = [](const FILETIME &t) {
        return ((quint64(t.dwHighDateTime) << 32) | t.dwLowDateTime) / 10000.0;
    };
    return toMs(kernel) + toMs(user);
#else
    return 0;
#endif
}

class Driver
{
public:
    virtual ~Driver() = default;
    virtual QString name() const = 0;
    virtual QSize viewportSize() = 0;
    virtual QSize windowSize() = 0;
    virtual void resizeWindow(const QSize &size) = 0;
    // Scene to viewport coordinates of the top-left view.
    virtual QPointF mapFromScene(const QPointF &scenePos) = 0;
    virtual void mouse(QEvent::Type type, const QPointF &viewportPos, Qt::MouseButton button,
                       Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers) = 0;
    virtual void wheel(const QPointF &viewportPos, int angleDeltaY,
                       Qt::KeyboardModifiers modifiers) = 0;
    // Moves the pointer out of the top-left view (onto its label row).
    virtual void leaveView() = 0;
    // "Select", "Drag", "Antialiasing", "rotateRight", "reset"
    virtual void clickButton(const QString &which) = 0;
    virtual int frameCount() = 0;
    virtual QImage grabWindow() = 0;
    virtual QImage grabViewport() = 0;
};

struct StepResult
{
    double ms;
    bool framed;
};

class Runner
{
public:
    explicit Runner(Driver *driver)
        : m_driver(driver)
    {
        m_outDir = qEnvironmentVariable("CHIP_HARNESS_OUT", QStringLiteral("."));
        QDir().mkpath(m_outDir);
        m_tag = qEnvironmentVariable("CHIP_HARNESS_TAG", QStringLiteral("0"));
    }

    void run()
    {
        fitViewport();
        settle(500);
        const QString mode = qEnvironmentVariable("CHIP_HARNESS", QStringLiteral("bench"));
        if (mode == QLatin1String("shots"))
            shots();
        else
            bench();
        QCoreApplication::exit(0);
    }

private:
    // Processes events until no frame was presented for quietMs.
    void settle(int quietMs = 40)
    {
        QElapsedTimer total;
        total.start();
        QElapsedTimer quiet;
        quiet.start();
        int frames = m_driver->frameCount();
        while (quiet.elapsed() < quietMs && total.elapsed() < 5000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
            QThread::msleep(1);
            const int now = m_driver->frameCount();
            if (now != frames) {
                frames = now;
                quiet.restart();
            }
        }
    }

    // Waits until a frame newer than `before` was presented.
    bool waitFrame(int before, int timeoutMs = 300)
    {
        QElapsedTimer t;
        t.start();
        while (m_driver->frameCount() == before && t.elapsed() < timeoutMs)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 1);
        return m_driver->frameCount() != before;
    }

    void fitViewport()
    {
        log(QStringLiteral("# %1 initial viewport %2x%3 window %4x%5")
                    .arg(m_driver->name())
                    .arg(m_driver->viewportSize().width())
                    .arg(m_driver->viewportSize().height())
                    .arg(m_driver->windowSize().width())
                    .arg(m_driver->windowSize().height()));
        const QStringList parts =
                qEnvironmentVariable("CHIP_HARNESS_VIEWPORT", QStringLiteral("560x360"))
                        .split(QLatin1Char('x'));
        const QSize target(parts.value(0).toInt(), parts.value(1).toInt());
        for (int i = 0; i < 12 && !target.isEmpty(); ++i) {
            settle(100);
            const QSize current = m_driver->viewportSize();
            if (current == target)
                break;
            // Two views share each dimension through the splitters.
            const QSize delta = (target - current) * 2;
            m_driver->resizeWindow(m_driver->windowSize() + delta);
        }
        settle(200);
        const QPointF origin = m_driver->mapFromScene(QPointF(0, 0));
        log(QStringLiteral("# %1 scene origin at viewport %2,%3").arg(m_driver->name()).arg(origin.x()).arg(origin.y()));
        log(QStringLiteral("# %1 viewport %2x%3 window %4x%5")
                    .arg(m_driver->name())
                    .arg(m_driver->viewportSize().width())
                    .arg(m_driver->viewportSize().height())
                    .arg(m_driver->windowSize().width())
                    .arg(m_driver->windowSize().height()));
    }

    QPointF center() const
    {
        const QSize s = m_driver->viewportSize();
        return QPointF(s.width() / 2, s.height() / 2);
    }

    // One measured step: the event(s) and the frame that shows them.
    void step(const std::function<void()> &send)
    {
        settle();
        const int before = m_driver->frameCount();
        QElapsedTimer t;
        t.start();
        send();
        const bool framed = waitFrame(before);
        m_steps.push_back({ t.nsecsElapsed() / 1e6, framed });
    }

    void unmeasured(const std::function<void()> &send)
    {
        const int before = m_driver->frameCount();
        send();
        waitFrame(before);
    }

    void beginScenario(const QString &name)
    {
        m_scenario = name;
        m_steps.clear();
        settle(150);
        m_cpuStart = processCpuMs();
        m_wall.start();
    }

    void endScenario()
    {
        const double wall = m_wall.nsecsElapsed() / 1e6;
        const double cpu = processCpuMs() - m_cpuStart;
        std::vector<double> framed;
        int noFrame = 0;
        for (size_t i = 0; i < m_steps.size(); ++i) {
            log(QStringLiteral("step,%1,%2,%3,%4,%5,%6")
                        .arg(m_driver->name(), m_tag, m_scenario)
                        .arg(i)
                        .arg(m_steps[i].ms, 0, 'f', 3)
                        .arg(m_steps[i].framed ? 1 : 0));
            if (m_steps[i].framed)
                framed.push_back(m_steps[i].ms);
            else
                ++noFrame;
        }
        std::sort(framed.begin(), framed.end());
        double mean = 0;
        for (double v : framed)
            mean += v;
        mean = framed.empty() ? 0 : mean / framed.size();
        const double median = framed.empty() ? 0 : framed[framed.size() / 2];
        const double p95 = framed.empty() ? 0 : framed[size_t(framed.size() * 0.95)];
        log(QStringLiteral("summary,%1,%2,%3,steps=%4,noframe=%5,mean=%6,median=%7,p95=%8,"
                           "cpu=%9,wall=%10")
                    .arg(m_driver->name(), m_tag, m_scenario)
                    .arg(m_steps.size())
                    .arg(noFrame)
                    .arg(mean, 0, 'f', 3)
                    .arg(median, 0, 'f', 3)
                    .arg(p95, 0, 'f', 3)
                    .arg(cpu, 0, 'f', 1)
                    .arg(wall, 0, 'f', 1));
        m_driver->grabViewport().save(QStringLiteral("%1/%2-%3-%4.png")
                                              .arg(m_outDir, m_driver->name(), m_tag,
                                                   m_scenario));
    }

    // Where the scene origin is in the viewport, with CHIP_HARNESS_TRACE set.
    void traceOrigin(const QString &label)
    {
        if (!qEnvironmentVariableIsSet("CHIP_HARNESS_TRACE"))
            return;
        const QPointF o = m_driver->mapFromScene(QPointF(0, 0));
        log(QStringLiteral("# %1 origin %2,%3").arg(label).arg(o.x()).arg(o.y()));
    }

    // QGraphicsView zooms around the real cursor (QCursor::pos()) when the
    // view has WA_UnderMouse, which sent events never set. The Qt Quick port
    // takes both from hover events, so it is moved off the view first: both
    // then zoom around the view centre.
    void zoomBy(int wheelSteps)
    {
        m_driver->leaveView();
        for (int i = 0; i < qAbs(wheelSteps); ++i) {
            unmeasured([&] {
                m_driver->wheel(center(), wheelSteps > 0 ? 120 : -120, Qt::ControlModifier);
            });
            traceOrigin(QStringLiteral("zoom"));
        }
    }

    void click(const QPointF &pos, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton,
                            modifiers);
        });
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton,
                            modifiers);
        });
    }

    // Centre of the shape of the chip at scene position (i, j) of the grid.
    QPointF chipCenter(int i, int j) { return m_driver->mapFromScene(QPointF(i + 55, j + 35)); }

    void bench()
    {
        const QPointF c = center();
        m_driver->leaveView();

        beginScenario(QStringLiteral("warmup"));
        for (int i = 0; i < 10; ++i)
            step([&] { m_driver->wheel(c, -120, Qt::NoModifier); });
        for (int i = 0; i < 10; ++i)
            step([&] { m_driver->wheel(c, 120, Qt::NoModifier); });
        endScenario();

        beginScenario(QStringLiteral("scroll"));
        for (int i = 0; i < 30; ++i)
            step([&] { m_driver->wheel(c, -120, Qt::NoModifier); });
        for (int i = 0; i < 30; ++i)
            step([&] { m_driver->wheel(c, 120, Qt::NoModifier); });
        endScenario();

        // 250 -> 4 -> 250 in steps of 6 levels: every level of detail, down
        // to all 40000 chips in the view.
        m_driver->leaveView();
        beginScenario(QStringLiteral("zoom"));
        for (int i = 0; i < 41; ++i) {
            step([&] { m_driver->wheel(c, -120, Qt::ControlModifier); });
            traceOrigin(m_scenario);
        }
        for (int i = 0; i < 41; ++i) {
            step([&] { m_driver->wheel(c, 120, Qt::ControlModifier); });
            traceOrigin(m_scenario);
        }
        endScenario();

        // Hand drag at zoom level 70 (thousands of plain rectangles).
        zoomBy(-30);
        m_driver->clickButton(QStringLiteral("Drag"));
        settle(100);
        beginScenario(QStringLiteral("pan"));
        QPointF p = c;
        step([&] {
            m_driver->mouse(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
        });
        for (int i = 0; i < 60; ++i) {
            p += i < 30 ? QPointF(6, 4) : QPointF(-6, -4);
            step([&] {
                m_driver->mouse(QEvent::MouseMove, p, Qt::NoButton, Qt::LeftButton,
                                Qt::NoModifier);
            });
        }
        step([&] {
            m_driver->mouse(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton,
                            Qt::NoModifier);
        });
        endScenario();
        m_driver->clickButton(QStringLiteral("Select"));
        zoomBy(30);
        m_driver->clickButton(QStringLiteral("reset"));
        settle(100);

        // Hover: alternate between chip shapes and the gaps between them.
        beginScenario(QStringLiteral("hover"));
        {
            const QPointF start = chipCenter(-110, 0);
            for (int i = 0; i < 60; ++i) {
                const int k = i % 12 < 6 ? i % 12 : 12 - i % 12;
                const QPointF pos = start + QPointF(55 * k, 0);
                step([&] {
                    m_driver->mouse(QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton,
                                    Qt::NoModifier);
                });
            }
        }
        endScenario();
        m_driver->leaveView();

        // Rubber band over most of the view at zoom level 130.
        zoomBy(-20);
        const QPointF empty = m_driver->mapFromScene(QPointF(5, 5));
        const QSize vs = m_driver->viewportSize();
        beginScenario(QStringLiteral("rubberband"));
        step([&] {
            m_driver->mouse(QEvent::MouseButtonPress, empty, Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
        });
        QPointF bandEnd = empty;
        for (int i = 1; i <= 40; ++i) {
            bandEnd = empty
                    + QPointF((vs.width() - empty.x() - 10) * i / 40.0,
                              (vs.height() - empty.y() - 10) * i / 40.0);
            step([&] {
                m_driver->mouse(QEvent::MouseMove, bandEnd, Qt::NoButton, Qt::LeftButton,
                                Qt::NoModifier);
            });
        }
        step([&] {
            m_driver->mouse(QEvent::MouseButtonRelease, bandEnd, Qt::LeftButton, Qt::NoButton,
                            Qt::NoModifier);
        });
        endScenario();

        // Drag the whole selection.
        beginScenario(QStringLiteral("movemany"));
        p = chipCenter(220, 140);
        step([&] {
            m_driver->mouse(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
        });
        for (int i = 0; i < 40; ++i) {
            p += QPointF(3, 2);
            step([&] {
                m_driver->mouse(QEvent::MouseMove, p, Qt::NoButton, Qt::LeftButton,
                                Qt::NoModifier);
            });
        }
        step([&] {
            m_driver->mouse(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton,
                            Qt::NoModifier);
        });
        endScenario();

        zoomBy(20);
        m_driver->clickButton(QStringLiteral("reset"));
        settle(100);
        click(m_driver->mapFromScene(QPointF(5, 5)));

        beginScenario(QStringLiteral("moveone"));
        p = chipCenter(-110, -70);
        step([&] {
            m_driver->mouse(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
        });
        for (int i = 0; i < 40; ++i) {
            p += QPointF(3, 2);
            step([&] {
                m_driver->mouse(QEvent::MouseMove, p, Qt::NoButton, Qt::LeftButton,
                                Qt::NoModifier);
            });
        }
        step([&] {
            m_driver->mouse(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton,
                            Qt::NoModifier);
        });
        endScenario();
        m_driver->leaveView();

        beginScenario(QStringLiteral("rotate"));
        for (int i = 0; i < 36; ++i)
            step([&] { m_driver->clickButton(QStringLiteral("rotateRight")); });
        endScenario();
    }

    void shot(const QString &name)
    {
        settle(300);
        m_driver->grabViewport().save(
                QStringLiteral("%1/%2-%3.png").arg(m_outDir, m_driver->name(), name));
    }

    void shots()
    {
        const QPointF c = center();
        m_driver->leaveView();
        settle(300);
        m_driver->grabWindow().save(
                QStringLiteral("%1/%2-window.png").arg(m_outDir, m_driver->name()));
        shot(QStringLiteral("01-initial"));

        zoomBy(17); // 352: text
        shot(QStringLiteral("02-zoom352"));
        zoomBy(-17);

        // Selected, hovered and pressed chips with text and pins.
        zoomBy(9); // 304
        click(chipCenter(0, 0));
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseMove, chipCenter(110, 0), Qt::NoButton, Qt::NoButton,
                            Qt::NoModifier);
        });
        shot(QStringLiteral("03-selected-hover"));
        const QPointF pressed = chipCenter(0, 70);
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseButtonPress, pressed, Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
        });
        shot(QStringLiteral("04-pressed"));
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseButtonRelease, pressed, Qt::LeftButton, Qt::NoButton,
                            Qt::NoModifier);
        });

        // Ink with Shift on the chip at (0, 0).
        QPointF inkPos = chipCenter(0, 0);
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseButtonPress, inkPos, Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
        });
        for (int i = 0; i < 20; ++i) {
            inkPos += QPointF(i < 10 ? 4 : -2, i < 10 ? 2 : 5);
            unmeasured([&] {
                m_driver->mouse(QEvent::MouseMove, inkPos, Qt::NoButton, Qt::LeftButton,
                                Qt::ShiftModifier);
            });
        }
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseButtonRelease, inkPos, Qt::LeftButton, Qt::NoButton,
                            Qt::ShiftModifier);
        });
        m_driver->leaveView();
        shot(QStringLiteral("05-ink"));

        // Move a chip so that it overlaps its neighbours.
        QPointF movePos = chipCenter(-110, 0);
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseButtonPress, movePos, Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
        });
        for (int i = 0; i < 10; ++i) {
            movePos += QPointF(6, 3);
            unmeasured([&] {
                m_driver->mouse(QEvent::MouseMove, movePos, Qt::NoButton, Qt::LeftButton,
                                Qt::NoModifier);
            });
        }
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseButtonRelease, movePos, Qt::LeftButton, Qt::NoButton,
                            Qt::NoModifier);
        });
        m_driver->leaveView();
        shot(QStringLiteral("06-moved"));
        zoomBy(-9);

        zoomBy(-10); // 190: symbol lines, no pins
        shot(QStringLiteral("07-zoom190"));
        zoomBy(2); // 202: every other pin? (lod > 0.5 at 202, == 0.5 only at 200)
        shot(QStringLiteral("08-zoom202"));
        zoomBy(-12); // 130: outlined rectangles
        shot(QStringLiteral("09-zoom130"));

        // Rubber band in progress.
        const QPointF bandStart = m_driver->mapFromScene(QPointF(5, 5));
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseButtonPress, bandStart, Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
        });
        for (int i = 1; i <= 10; ++i) {
            unmeasured([&] {
                m_driver->mouse(QEvent::MouseMove, bandStart + QPointF(15 * i, 10 * i),
                                Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            });
        }
        shot(QStringLiteral("10-rubberband"));
        unmeasured([&] {
            m_driver->mouse(QEvent::MouseButtonRelease, bandStart + QPointF(150, 100),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        });
        m_driver->leaveView();

        zoomBy(-15); // 40: plain rectangles, the whole scene
        shot(QStringLiteral("11-zoom40"));
        zoomBy(25); // 190

        for (int i = 0; i < 3; ++i)
            m_driver->clickButton(QStringLiteral("rotateRight"));
        shot(QStringLiteral("12-rotated30"));
        m_driver->clickButton(QStringLiteral("Antialiasing"));
        shot(QStringLiteral("13-rotated30-antialiased"));
        zoomBy(19); // 304
        shot(QStringLiteral("14-zoom304-rotated-antialiased"));
        m_driver->clickButton(QStringLiteral("reset"));
        shot(QStringLiteral("15-reset"));
        m_driver->grabWindow().save(
                QStringLiteral("%1/%2-window-end.png").arg(m_outDir, m_driver->name()));
        Q_UNUSED(c);
    }

    void log(const QString &line)
    {
        QFile f(QStringLiteral("%1/%2.csv").arg(m_outDir, m_driver->name()));
        if (f.open(QIODevice::Append | QIODevice::Text)) {
            QTextStream(&f) << line << '\n';
        }
    }

    Driver *m_driver;
    QString m_outDir;
    QString m_tag;
    QString m_scenario;
    std::vector<StepResult> m_steps;
    double m_cpuStart = 0;
    QElapsedTimer m_wall;
};

} // namespace harness

#endif // CHIP_HARNESS_H
