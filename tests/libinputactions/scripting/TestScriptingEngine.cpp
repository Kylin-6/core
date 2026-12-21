#include "Test.h"
#include <QThread>
#include <libinputactions/input/backends/InputBackend.h>
#include <libinputactions/scripting/ScriptingEngine.h>
#include <libinputactions/variables/VariableRegistry.h>

namespace InputActions
{

class TestScriptingEngine : public Test
{
    Q_OBJECT

private slots:
    void watchdog_idleMainThreadStall_doesNotTrigger()
    {
        ScriptingEngine engine(g_inputBackend, g_variableRegistry);
        engine.initializeWatchdog();

        // Simulate a main-thread stall (e.g. KWin/GPU pause) with no JS executing.
        QThread::msleep(2600);

        QVERIFY(!engine.m_watchdogTriggered.load());
        QVERIFY(!engine.qtEngine().isInterrupted());
        QCOMPARE(engine.m_executionStartMs.load(), int64_t{0});
    }

    void watchdog_nestedExecution_resetsStateAndDoesNotTriggerWhenIdle()
    {
        ScriptingEngine engine(g_inputBackend, g_variableRegistry);
        engine.initializeWatchdog();

        const auto fn = engine.evaluate("() => 1 + 1");
        QCOMPARE(ScriptingEngine::call(fn, {}, &engine).toInt(), 2);

        {
            const ScriptingEngine::ExecutionGuard outer(engine);
            const auto outerStart = engine.m_executionStartMs.load();
            QVERIFY(outerStart > 0);
            QCOMPARE(engine.m_executionDepth, 1u);

            {
                const ScriptingEngine::ExecutionGuard inner(engine);
                QCOMPARE(engine.m_executionDepth, 2u);
                QCOMPARE(engine.m_executionStartMs.load(), outerStart);
            }

            QCOMPARE(engine.m_executionDepth, 1u);
            QCOMPARE(engine.m_executionStartMs.load(), outerStart);
        }

        QCOMPARE(engine.m_executionDepth, 0u);
        QCOMPARE(engine.m_executionStartMs.load(), int64_t{0});

        QThread::msleep(2600);

        QVERIFY(!engine.m_watchdogTriggered.load());
        QVERIFY(!engine.qtEngine().isInterrupted());
    }

    void watchdog_infiniteLoop_interruptsEngine()
    {
        ScriptingEngine engine(g_inputBackend, g_variableRegistry);
        engine.initializeWatchdog();

        const auto result = engine.evaluate("while (true) {}");

        QVERIFY(result.isError());
        QVERIFY(engine.m_watchdogTriggered.load());
        QVERIFY(engine.qtEngine().isInterrupted());
        QCOMPARE(engine.m_executionDepth, 0u);
        QCOMPARE(engine.m_executionStartMs.load(), int64_t{0});
    }
};

}

QTEST_MAIN(InputActions::TestScriptingEngine)
#include "TestScriptingEngine.moc"
