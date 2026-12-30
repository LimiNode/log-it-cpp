#include <logit.hpp>

#ifdef LOGIT_WITH_OTLP

#include <server_http.hpp>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <limits>
#include <locale>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace std::chrono_literals;
using HttpServer = SimpleWeb::Server<SimpleWeb::HTTP>;
using Logger = logit::OtlpHttpLogger;

void require(bool value, const char* message) {
    if (!value) {
        std::fprintf(stderr, "OTLP callback test failed: %s\n", message);
        std::abort();
    }
}

// Count arrivals before releasing responses. A second handler must be able to
// run while the first is paused, otherwise the server itself serializes POSTs.
class Collector {
public:
    explicit Collector(bool hold = false, int status = 200) : released(!hold) {
        server.config.address = "127.0.0.1";
        server.config.port = 0;
        server.config.thread_pool_size = 3;
        server.resource["^/v1/logs$"]["POST"] = [this, status](
                std::shared_ptr<HttpServer::Response> response,
                std::shared_ptr<HttpServer::Request> request) {
            int reply = status;
            {
                std::unique_lock<std::mutex> lock(mutex);
                bodies.push_back(request->content.string());
                changed.notify_all();
                if (fail_first && bodies.size() == 1) {
                    reply = 503;
                } else {
                    changed.wait(lock, [this] { return released; });
                }
            }
            response->write(static_cast<SimpleWeb::StatusCode>(reply), "{}");
        };
        auto ready = std::make_shared<std::promise<unsigned short>>();
        auto listening = ready->get_future();
        thread = std::thread([this, ready] {
            server.start([ready](unsigned short port) { ready->set_value(port); });
        });
        require(listening.wait_for(5s) == std::future_status::ready, "server startup");
        config.host = "http://127.0.0.1:" + std::to_string(listening.get());
        config.path = "/v1/logs";
        config.export_interval_ms = 10;
        config.request_timeout_sec = 10;
        config.retry_attempts = 0;
    }

    ~Collector() {
        release();
        server.stop();
        thread.join();
    }

    bool arrived(std::size_t count, std::chrono::milliseconds timeout = 5s) {
        std::unique_lock<std::mutex> lock(mutex);
        return changed.wait_for(lock, timeout, [&] { return bodies.size() >= count; });
    }

    void release() {
        std::lock_guard<std::mutex> lock(mutex);
        released = true;
        changed.notify_all();
    }

    void reject_first_attempt() {
        std::lock_guard<std::mutex> lock(mutex);
        fail_first = true;
    }

    std::vector<std::string> received() {
        std::lock_guard<std::mutex> lock(mutex);
        return bodies;
    }

    Logger::Config config;

private:
    HttpServer server;
    std::thread thread;
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<std::string> bodies;
    bool released;
    bool fail_first = false;
};

logit::LogRecord record() {
    return logit::LogRecord(logit::LogLevel::LOG_LVL_WARN, 1710000000123LL,
        "test.cpp", 120, "test_func", "test", "", -1, false, false, false);
}

void in_flight_limit(std::size_t limit) {
    Collector collector(true);
    collector.config.max_batch_size = 1;
    collector.config.max_in_flight_requests = limit;
    Logger logger(collector.config);
    logger.log(record(), "first");
    require(collector.arrived(1), "first POST");
    logger.log(record(), "second");
    if (limit == 1) {
        require(!collector.arrived(2, 250ms), "second POST while first slot is busy");
    } else {
        require(collector.arrived(2), "second POST with a free slot");
    }
    collector.release();
    logger.wait();
    const auto bodies = collector.received();
    require(bodies.size() == 2, "both POSTs drained");
    require(bodies[0].find("first") != std::string::npos &&
            bodies[1].find("second") != std::string::npos, "POST contents");
}

void shutdown_with_backlog(bool cancel) {
    Collector collector(true);
    collector.config.max_batch_size = 1;
    collector.config.max_in_flight_requests = 1;
    collector.config.cancel_on_shutdown = cancel;
    Logger logger(collector.config);
    logger.log(record(), "in flight");
    require(collector.arrived(1), "POST before shutdown");
    logger.log(record(), "backlog");

    auto stopping = std::async(std::launch::async, [&] { logger.shutdown(); });
    if (cancel) {
        require(stopping.wait_for(1s) == std::future_status::ready, "cancel blocked on response");
    } else {
        require(stopping.wait_for(250ms) == std::future_status::timeout, "shutdown skipped response");
    }
    collector.release();
    stopping.get();
    logger.shutdown();
    require(collector.received().size() == (cancel ? 1u : 2u), "shutdown backlog disposition");
}

// Pause the worker during JSON encoding, after dequeue and before the first
// HTTP request. This uses the real serializer without a production test hook.
class PauseDouble final : public std::num_put<char> {
public:
    mutable std::promise<void> entered;
    std::promise<void> release;

private:
    mutable std::once_flag first;
    const std::shared_future<void> resume = release.get_future().share();

    iter_type do_put(iter_type out, std::ios_base& stream, char fill, double value) const override {
        if (value == 3.14) {
            std::call_once(first, [this] {
                entered.set_value();
                resume.wait();
            });
        }
        return std::num_put<char>::do_put(out, stream, fill, value);
    }
};

void wait_for_submission_and_callback() {
    Collector collector(true);
    collector.config.format.include_args = true;
    Logger logger(collector.config);
    auto item = record();
    item.args_array.emplace_back("px", 3.14);

    auto* gate = new PauseDouble;
    const std::locale paused(std::locale::classic(), gate);
    const auto previous = std::locale::global(paused);
    logger.log(item, "wait test");
    const auto state = gate->entered.get_future().wait_for(5s);
    std::locale::global(previous);
    require(state == std::future_status::ready, "worker did not enter serialization");

    std::promise<void> started;
    auto waiting = std::async(std::launch::async, [&] {
        started.set_value();
        logger.wait();
    });
    started.get_future().wait();
    require(waiting.wait_for(250ms) == std::future_status::timeout, "wait skipped serialization");
    gate->release.set_value();
    require(collector.arrived(1), "POST after serialization");
    require(waiting.wait_for(250ms) == std::future_status::timeout, "wait skipped callback");
    collector.release();
    waiting.get();
    require(collector.received().size() == 1, "single export");
}

void wait_for_retry() {
    Collector collector(true);
    collector.reject_first_attempt();
    collector.config.retry_attempts = 2;
    collector.config.retry_delay_ms = 10;
    collector.config.max_in_flight_requests = 1;
    Logger logger(collector.config);
    logger.log(record(), "retry");
    require(collector.arrived(2), "retry after 503");
    auto waiting = std::async(std::launch::async, [&] { logger.wait(); });
    require(waiting.wait_for(250ms) == std::future_status::timeout, "wait skipped final retry");
    logger.log(record(), "next request");
    require(!collector.arrived(3, 250ms), "retry released the only request slot");
    collector.release();
    waiting.get();
    logger.wait();
    const auto bodies = collector.received();
    require(bodies.size() == 3 && bodies[0] == bodies[1] &&
            bodies[2].find("next request") != std::string::npos, "replayed request body");
    require(logger.get_int_param(logit::LoggerParam::FailedExportCount) == 1, "failed attempt count");
}

void split_payload() {
    Collector collector;
    collector.config.max_batch_size = (std::numeric_limits<std::size_t>::max)();
    collector.config.max_payload_bytes = 1024;
    collector.config.max_in_flight_requests = 8;
    Logger logger(collector.config);
    for (int i = 0; i < 50; ++i) {
        logger.log(record(), "split message " + std::to_string(i));
    }
    logger.wait();

    const auto bodies = collector.received();
    require(bodies.size() > 1, "payload splitting");
    std::string contents;
    for (const auto& body : bodies) contents += body;
    for (int i = 0; i < 50; ++i) {
        const auto token = "\"body\":{\"stringValue\":\"split message " + std::to_string(i) + "\"}";
        const auto pos = contents.find(token);
        require(pos != std::string::npos && contents.find(token, pos + token.size()) == std::string::npos,
                "missing or duplicated split record");
    }
}

// The process registry is terminal after shutdown. Exercise the public macros
// once and use independent backend lifetimes for the other scenarios.
void macro_export_and_error_count() {
    Collector success;
    Collector failure(false, 500);
    LOGIT_ADD_LOGGER(logit::OtlpHttpLogger, (success.config), logit::SimpleLogFormatter, ("%v"));
    LOGIT_ADD_LOGGER(logit::OtlpHttpLogger, (failure.config), logit::SimpleLogFormatter, ("%v"));
    LOGIT_WARN("single batch callback test");
    LOGIT_WAIT();
    const auto bodies = success.received();
    require(bodies.size() == 1 && bodies[0].find("\"resourceLogs\"") != std::string::npos,
            "single batch through registry");
    require(!failure.received().empty(), "HTTP 500 request");
    require(LOGIT_GET_INT_PARAM(0, logit::LoggerParam::FailedExportCount) == 0, "successful POST");
    require(LOGIT_GET_INT_PARAM(1, logit::LoggerParam::FailedExportCount) > 0, "HTTP 500 counter");
    LOGIT_SHUTDOWN();
}

} // namespace

int main() {
    wait_for_submission_and_callback();
    wait_for_retry();
    in_flight_limit(1);
    in_flight_limit(2);
    shutdown_with_backlog(false);
    shutdown_with_backlog(true);
    split_payload();
    macro_export_and_error_count();
    return 0;
}

#else

int main() {
    return 0;
}

#endif
