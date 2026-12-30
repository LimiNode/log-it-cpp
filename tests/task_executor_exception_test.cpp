#include <logit.hpp>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <ostream>
#include <stdexcept>
#include <streambuf>

namespace {
    struct FailedWrite final : std::streambuf {
        std::streamsize xsputn(const char*, std::streamsize) override { return 0; }
    };
}

int main() {
    FailedWrite buffer;
    std::ostream output(&buffer);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    logit::ConsoleLogger::Config cfg;
    cfg.async = true;
    logit::ConsoleLogger sink(output, cfg);
    logit::LogRecord rec(logit::LogLevel::LOG_LVL_INFO, 0, "test", 0, "test",
                         "message", "", -1, false);
    auto& executor = logit::detail::TaskExecutor::get_instance();
    assert(reinterpret_cast<std::uintptr_t>(&executor) % alignof(logit::detail::TaskExecutor) == 0);
    std::atomic<int> completed(0);
    sink.log(rec, "message");
    executor.add_task([] { throw std::runtime_error("task failure"); });
    executor.add_task([&completed] { ++completed; });
    sink.wait();
    executor.wait();
    assert(output.bad());
    assert(completed == 1);
    assert(executor.dropped_tasks() == 0);
    sink.shutdown();
    executor.shutdown();
}
