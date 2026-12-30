// Force all rotations into the same second, including after index zero expires.
#define LOGIT_CURRENT_TIMESTAMP_MS() 1704067200123LL
#include <logit.hpp>
#include <cassert>
#include <chrono>
#include <string>

int main() {
    logit::FileLogger::Config cfg;
    cfg.directory = "rotation_ts_ret_" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    cfg.max_file_size_bytes = 16;
    cfg.max_rotated_files = 2;
    cfg.naming = logit::RotationNaming::Timestamp;
    logit::FileLogger logger(cfg);
    const logit::LogRecord rec(logit::LogLevel::LOG_LVL_INFO,
        LOGIT_CURRENT_TIMESTAMP_MS(), "test", 1, "test", "", "", -1, false);
    for (int i = 1; i <= 6; ++i) {
        logger.log(rec, "message-" + std::to_string(i));
    }
    logger.wait();
    const auto files = logger.list_log_files();
    assert(files.size() == 3);
    for (unsigned i = 0; i < files.size(); ++i) {
        const auto result = logger.read_log_file(files[i].path);
        assert(result.ok);
        assert(result.content.find("message-" + std::to_string(6 - i)) == 0);
    }
}
