#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <future>
#include <thread>

namespace {
    struct Gate {
        std::promise<void> entered;
        std::promise<void> release;
    };

    const auto producer = std::this_thread::get_id();
    std::atomic<Gate*> next_cleanup{nullptr};

    // UniqueFileLogger samples the clock during cleanup on its worker. Parking
    // one real write there leaves exactly two free slots in either executor.
    std::int64_t test_clock() {
        if (std::this_thread::get_id() != producer) {
            if (Gate* gate = next_cleanup.exchange(nullptr)) {
                gate->entered.set_value();
                gate->release.get_future().wait();
            }
        }
        return 1700000000101LL;
    }
}

#define LOGIT_CURRENT_TIMESTAMP_MS() ::test_clock()
#include <logit.hpp>
#include <cassert>
#include <fstream>
#include <string>

namespace {
    bool last_file_is(int index, const std::string& expected) {
        const std::string path = LOGIT_GET_LAST_FILE_PATH(index);
        const std::string name = LOGIT_GET_LAST_FILE_NAME(index);
        if (expected.empty()) return path.empty() && name.empty();
        if (name.empty() || logit::get_file_name(path) != name) return false;
        std::ifstream input(path.c_str(), std::ios::binary);
        std::string text;
        return std::getline(input, text) && text == expected;
    }

    // The local static outlives the atexit callback. The producer's thread-local
    // state, however, may already have been destroyed by the second call.
    void write_at_exit() {
        static logit::UniqueFileLogger logger("unique-exit-" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()), false);
        const logit::LogRecord record(logit::LogLevel::LOG_LVL_INFO, test_clock(),
            "test.cpp", 1, "exit", "exit", "", -1, false);
        logger.log(record, "exit");
        assert(!logger.get_string_param(logit::LoggerParam::LastFilePath).empty());
        assert(logger.clear_logs(logit::LogClearOptions()).ok);
    }

    void successive_producers(int index) {
        // A dispatcher forwarding a record must not claim its origin's path.
        auto* logger = LOGIT_GET_LOGGER_AS(index, logit::UniqueFileLogger);
        assert(logger);
        const auto forward = [&](const std::string& message) {
            const logit::LogRecord record(logit::LogLevel::LOG_LVL_INFO, test_clock(),
                "test.cpp", 1, "forward", message, "", index, false);
            std::thread dispatcher([&] {
                logger->log(record, message);
                assert(last_file_is(index, ""));
            });
            dispatcher.join();
            assert(last_file_is(index, message));
        };
        forward("forwarded");

        // A platform may recycle the native ID as soon as the previous thread
        // joins. No new producer may inherit that thread's successful path.
        for (int i = 0; i != 4; ++i) {
            std::thread next([&] {
                assert(last_file_is(index, ""));
                if (i % 2 == 0) {
                    LOGIT_STREAM_INFO_TO(index) << "producer-" << i;
                    assert(last_file_is(index, "producer-" + std::to_string(i)));
                } else {
                    forward("forwarded-" + std::to_string(i));
                }
            });
            next.join();
        }
        assert(last_file_is(index, "forwarded"));
        assert(LOGIT_CLEAR_LOGGER(index).ok);
    }

    void exercise(int index, bool dedicated, logit::QueuePolicy policy) {
        auto* logger = LOGIT_GET_LOGGER_AS(index, logit::UniqueFileLogger);
        assert(logger);
        if (dedicated) {
            assert(logger->set_queue_config(2, logit::QueuePolicy::Block));
        } else {
            LOGIT_RESET_DROPPED_TASKS();
            LOGIT_SET_QUEUE_POLICY(LOGIT_QUEUE_BLOCK);
        }
        assert(last_file_is(index, ""));
        bool evicts = policy == logit::QueuePolicy::DropOldest;
#ifdef LOGIT_USE_MPSC_RING
        // The global ring rejects incoming tasks for both drop policies.
        evicts = evicts && dedicated;
#endif
        Gate gate;
        next_cleanup.store(&gate);
        LOGIT_STREAM_INFO_TO(index) << "active";
        gate.entered.get_future().wait();

        // Both producers stay alive through their own queries. One loses all
        // its messages. The original producer must retain the active path.
        std::promise<void> filled;
        std::promise<void> submitted;
        std::promise<void> drained;
        const auto done = drained.get_future().share();
        auto first = std::async(std::launch::async, [&]() {
            LOGIT_STREAM_INFO_TO(index) << "first-1";
            LOGIT_STREAM_INFO_TO(index) << "first-2";
            filled.set_value();
            done.wait();
            return last_file_is(index, evicts ? "" : "first-2");
        });
        filled.get_future().wait();
        // Change policy with a full queue and a worker still inside file cleanup.
        if (dedicated) {
            assert(logger->set_queue_config(2, policy));
        } else {
            LOGIT_SET_QUEUE_POLICY(policy);
        }
        LOGIT_STREAM_INFO_TO(index) << "middle-1";
        LOGIT_STREAM_INFO_TO(index) << "middle-2";
        auto last = std::async(std::launch::async, [&]() {
            LOGIT_STREAM_INFO_TO(index) << "last-1";
            LOGIT_STREAM_INFO_TO(index) << "last-2";
            submitted.set_value();
            done.wait();
            return last_file_is(index, evicts ? "last-2" : "");
        });
        submitted.get_future().wait();
        gate.release.set_value();
        LOGIT_WAIT();
        drained.set_value();
        assert(first.get() && last.get());
        assert(last_file_is(index, "active"));
        assert(LOGIT_LIST_LOG_FILES(index).size() == 3);
        if (!dedicated) assert(LOGIT_GET_DROPPED_TASKS() == 4);

        // A live policy change must allow subsequent submissions to complete.
        if (dedicated) {
            assert(logger->set_queue_config(2, logit::QueuePolicy::Block));
        } else {
            LOGIT_SET_QUEUE_POLICY(LOGIT_QUEUE_BLOCK);
        }
        for (int i = 0; i != 5; ++i) {
            LOGIT_STREAM_INFO_TO(index) << "accepted-" << i;
        }
        assert(last_file_is(index, "accepted-4"));
        LOGIT_WAIT();
        assert(LOGIT_LIST_LOG_FILES(index).size() == 8);
        assert(LOGIT_CLEAR_LOGGER(index).ok);
        assert(last_file_is(index, ""));
    }
}

int main() {
    write_at_exit();
    assert(std::atexit(write_at_exit) == 0);
    LOGIT_SET_MAX_QUEUE(2);
    for (int index = 0; index != 2; ++index) {
        logit::UniqueFileLogger::Config config;
        config.async = true;
        config.use_dedicated_executor = index != 0;
        config.directory = "unique-drop-" + std::to_string(index) + "-" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        LOGIT_ADD_UNIQUE_FILE_LOGGER_CONFIG_SINGLE_MODE(config, "%v");
        exercise(index, config.use_dedicated_executor, logit::QueuePolicy::DropNewest);
        exercise(index, config.use_dedicated_executor, logit::QueuePolicy::DropOldest);
        successive_producers(index);
    }
    LOGIT_SHUTDOWN();
}
