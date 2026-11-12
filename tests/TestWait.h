#ifndef DARTOMAT_TESTS_TESTWAIT_H
#define DARTOMAT_TESTS_TESTWAIT_H

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QEventLoop>
#include <functional>

// Runs the Qt event loop until `condition` holds or `timeoutMs` passed.
// Returns whether the condition was met. For the plain (framework-free)
// test executables that exercise timer/signal-driven code.
inline bool waitFor(const std::function<bool()> &condition, int timeoutMs = 2000)
{
    QDeadlineTimer deadline(timeoutMs);
    while (!condition()) {
        if (deadline.hasExpired()) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return true;
}

#endif // DARTOMAT_TESTS_TESTWAIT_H
