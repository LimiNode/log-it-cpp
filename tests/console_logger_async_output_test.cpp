#include <atomic>
#include <chrono>
#include <cstdint>
#include <future>
#include <iostream>
#include <sstream>
#include <thread>

namespace {
std::atomic<std::int64_t> now_ms(1700000000101LL);
}
#define LOGIT_CURRENT_TIMESTAMP_MS() ::now_ms.load()
#include <logit.hpp>

namespace {

namespace chrono = std::chrono;
using logit::ConsoleLogger;
using logit::detail::QueuePolicy;
const logit::LogLevel info = logit::LogLevel::LOG_LVL_INFO;
const chrono::seconds deadline(3);

// The first flush is a real, in-progress write. No queue item is needed to hold the worker.
class OutputGate : public std::stringbuf {
public:
    bool entered() { return m_entered.get_future().wait_for(deadline) == std::future_status::ready; }
    void release() { m_release.set_value(); }

private:
    int sync() override {
        if (m_first) {
            m_first = false;
            m_entered.set_value();
            m_release.get_future().wait();
        }
        return 0;
    }

    bool m_first = true;
    std::promise<void> m_entered;
    std::promise<void> m_release;
};

logit::LogRecord record() {
    return logit::LogRecord(info, now_ms.load(), "", 0, "", "", "", -1, false);
}

bool test_macro_producer() {
    OutputGate gate;
    std::ostream stream(&gate);
    ConsoleLogger::Config config;
    config.routes.push_back(logit::ConsoleStreamRoute::to_stream(info, info, stream));
    LOGIT_ADD_CONSOLE_CONFIG(config, "%ms %v");
    auto first = std::async(std::launch::async, [] { LOGIT_STREAM_INFO() << "first"; });
    const bool entered = gate.entered();
    now_ms.store(1700000000234LL);
    auto second = std::async(std::launch::async, [] { LOGIT_STREAM_INFO() << "second"; });
    const bool returned = second.wait_for(deadline) == std::future_status::ready;
    const auto timestamp = LOGIT_GET_LAST_LOG_TIMESTAMP(0);
    now_ms.store(1700000000999LL);
    gate.release();
    first.get();
    second.get();
    LOGIT_WAIT();
    LOGIT_SHUTDOWN();
    return entered && returned && timestamp == 1700000000234LL &&
           gate.str() == "1700000000101 first\n1700000000234 second\n";
}

bool test_pressure(bool dedicated, QueuePolicy policy) {
    OutputGate gate;
    std::ostream stream(&gate);
    if (!dedicated) {
        LOGIT_SET_MAX_QUEUE(2);
        LOGIT_SET_QUEUE_POLICY(policy);
        LOGIT_RESET_DROPPED_TASKS();
    }
    ConsoleLogger logger(stream, true, dedicated, 2, policy);
    auto first = std::async(std::launch::async, [&] { logger.log(record(), "active"); });
    const bool entered = gate.entered();
    auto fill = std::async(std::launch::async, [&] {
        logger.log(record(), "one");
        logger.log(record(), "two");
    });
    const bool filled = fill.wait_for(deadline) == std::future_status::ready;
    std::promise<void> started;
    auto last = std::async(std::launch::async, [&] {
        started.set_value();
        logger.log(record(), "three");
    });
    started.get_future().wait();
    const bool block = policy == QueuePolicy::Block;
    const auto bound = block ? chrono::milliseconds(100) : chrono::duration_cast<chrono::milliseconds>(deadline);
    const bool waiting = last.wait_for(bound) == std::future_status::timeout;
    gate.release();
    first.get();
    fill.get();
    last.get();
    logger.shutdown();
    bool evict = policy == QueuePolicy::DropOldest;
#ifdef LOGIT_USE_MPSC_RING
    // Producers cannot discard from the consumer end of the shared MPSC ring.
    if (!dedicated) evict = false;
#endif
    const std::string expected = block ? "active\none\ntwo\nthree\n" :
        (evict ? "active\ntwo\nthree\n" : "active\none\ntwo\n");
    return entered && filled && waiting == block && gate.str() == expected;
}

bool test_route_change_and_drain(bool use_shutdown) {
    OutputGate gate;
    std::ostream old_stream(&gate);
    std::ostringstream new_stream;
    ConsoleLogger logger(new_stream, true);
    auto config = logger.get_config();
    config.routes.push_back(logit::ConsoleStreamRoute::to_stream(info, info, old_stream));
    logger.set_config(config);
    auto first = std::async(std::launch::async, [&] { logger.log(record(), "active"); });
    const bool entered = gate.entered();
    auto change = std::async(std::launch::async, [&] {
        logger.log(record(), "queued");
        config.routes.clear();
        config.default_color = logit::TextColor::Blue;
        config.async = !use_shutdown;
        config.use_dedicated_executor = true;
        logger.set_config(config);
    });
    const bool changed = change.wait_for(deadline) == std::future_status::ready;
    std::promise<void> started;
    auto drain = std::async(std::launch::async, [&] {
        started.set_value();
        if (use_shutdown) logger.shutdown();
        else logger.wait();
    });
    started.get_future().wait();
    const bool waiting = drain.wait_for(chrono::milliseconds(100)) == std::future_status::timeout;
    gate.release();
    first.get();
    change.get();
    drain.get();
    logger.log(record(), "after");
    logger.shutdown();
    return entered && changed && waiting && gate.str() == "active\nqueued\n" &&
           new_stream.str() == (use_shutdown ? "" : "after\n");
}

bool test_synchronous_output() {
    OutputGate gate;
    std::ostream stream(&gate);
    ConsoleLogger logger(stream, false);
    auto write = std::async(std::launch::async, [&] { logger.log(record(), "sync"); });
    const bool entered = gate.entered();
    const bool blocked = write.wait_for(chrono::milliseconds(0)) == std::future_status::timeout;
    auto config = std::async(std::launch::async, [&] { return logger.get_config(); });
    const bool responsive = config.wait_for(deadline) == std::future_status::ready;
    auto shutdown = std::async(std::launch::async, [&] { logger.shutdown(); });
    const bool waiting = shutdown.wait_for(chrono::milliseconds(100)) == std::future_status::timeout;
    gate.release();
    write.get();
    shutdown.get();
    logger.log(record(), "ignored");
    return entered && blocked && responsive && !config.get().async && waiting && gate.str() == "sync\n";
}

bool test_retiring_executor() {
    OutputGate gate;
    std::ostream stream(&gate);
    ConsoleLogger logger(stream, true, true);
    logger.log(record(), "active");
    const bool entered = gate.entered();
    logger.log(record(), "queued");
    auto config = logger.get_config();
    config.async = false;
    auto retire = std::async(std::launch::async, [&] { logger.set_config(config); });
    const auto until = chrono::steady_clock::now() + deadline;
    while (logger.get_config().async && chrono::steady_clock::now() < until) std::this_thread::yield();
    const bool changed = !logger.get_config().async;
    auto shutdown = std::async(std::launch::async, [&] { logger.shutdown(); });
    const bool waiting = shutdown.wait_for(chrono::milliseconds(100)) == std::future_status::timeout;
    gate.release();
    retire.get();
    shutdown.get();
    return entered && changed && waiting && gate.str() == "active\nqueued\n";
}

} // namespace

int main() {
    for (bool dedicated : {false, true}) {
        for (auto policy : {QueuePolicy::Block, QueuePolicy::DropNewest, QueuePolicy::DropOldest}) {
            if (!test_pressure(dedicated, policy)) {
                std::cerr << "FAIL: blocked output, dedicated=" << dedicated
                          << " policy=" << static_cast<int>(policy) << '\n';
                return 1;
            }
        }
    }
    LOGIT_SET_MAX_QUEUE(256);
    LOGIT_SET_QUEUE_POLICY(QueuePolicy::Block);
    if (!test_synchronous_output() || !test_retiring_executor()) {
        std::cerr << "FAIL: sync write or retiring executor outlived shutdown\n";
        return 1;
    }
    if (!test_route_change_and_drain(false) || !test_route_change_and_drain(true)) {
        std::cerr << "FAIL: queued stream lifetime across config change\n";
        return 1;
    }
    if (!test_macro_producer()) {
        std::cerr << "FAIL: macro producer or timestamp\n";
        return 1;
    }
    return 0;
}
