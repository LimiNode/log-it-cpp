#include <atomic>
#include <chrono>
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
    }
    LOGIT_SHUTDOWN();
}
