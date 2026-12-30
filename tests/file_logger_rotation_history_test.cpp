#define LOGIT_CURRENT_TIMESTAMP_MS() 1704067200123LL
#include <logit.hpp>
#include <cassert>
#include <chrono>
#include <fstream>
#include <string>

namespace {
    void check_mixed_naming_history(logit::CompressType codec) {
        logit::FileLogger::Config cfg;
        cfg.directory = "mixed_history_" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count());
        cfg.async = false;
        cfg.max_rotated_files = 2;
        cfg.max_file_size_bytes = 16;
        cfg.compress = codec;
        cfg.compress_async = true;
        logit::FileLogger logger(cfg);
        const auto current = logger.get_string_param(logit::LoggerParam::LastFilePath);
        const auto base = current.substr(0, current.size() - 4);
        std::ofstream(base + "_120000.log") << "older";
        const logit::LogRecord rec(logit::LogLevel::LOG_LVL_INFO, LOGIT_CURRENT_TIMESTAMP_MS(),
                                   "test", 1, "test", "", "", -1, false);
        for (int i = 1; i <= 4; ++i) {
            logger.log(rec, "message-" + std::to_string(i));
        }
        logger.wait();
        const auto files = logger.list_log_files();
        assert(files.size() == 3);
        for (unsigned i = 0; i < files.size(); ++i) {
            const auto result = logger.read_log_file(files[i].path);
            assert(result.ok);
            assert(result.content.find("message-" + std::to_string(4 - i)) == 0);
        }
    }

    void check_rotation_boundary(bool block_rename) {
        logit::FileLogger::Config cfg;
        cfg.directory = "boundary_" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count());
        cfg.async = false;
        cfg.max_rotated_files = 1;
        cfg.max_file_size_bytes = 4;
        logit::FileLogger logger(cfg);
        const auto current = logger.get_string_param(logit::LoggerParam::LastFilePath);
        const auto base = current.substr(0, current.size() - 4);
        if (block_rename) {
            // A directory cannot be replaced by a file. Keep writing if rename fails.
            logit::create_directories(base + ".001.log/child");
        } else {
            // A timestamp from an earlier naming policy sorts ahead of sequences.
            std::ofstream(base + "_120000.log") << "older";
        }
        const logit::LogRecord rec(logit::LogLevel::LOG_LVL_INFO, LOGIT_CURRENT_TIMESTAMP_MS(),
                                   "test", 1, "test", "", "", -1, false);
        logger.log(rec, "first");
        logger.log(rec, "second");
        logger.wait();
        const auto files = logger.list_log_files();
        assert(files.size() == (block_rename ? 1u : 2u));
        const auto newest = logger.read_log_file(current);
        assert(newest.ok && newest.content.find("second") != std::string::npos);
        const auto first = logger.read_log_file(files.back().path);
        assert(first.ok && first.content.find("first") == 0);
    }

    void check_history(logit::CompressType codec, bool background, unsigned limit) {
        logit::FileLogger::Config cfg;
        cfg.directory = "history_" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count());
        cfg.async = background;
        cfg.use_dedicated_executor = background;
        cfg.compress = codec;
        cfg.compress_async = background;
        cfg.max_rotated_files = limit;
        cfg.max_file_size_bytes = 16;
        const int64_t stamp = LOGIT_CURRENT_TIMESTAMP_MS();
        const logit::LogRecord rec(logit::LogLevel::LOG_LVL_INFO, stamp, "test", 1,
                                   "test", "", "", -1, false);
        const std::string nested = logit::get_exec_dir() + "/" + cfg.directory + "/other";
        logit::create_directories(nested);
        const std::string child = nested + "/2000-01-01.001.log";
        std::ofstream(child.c_str()) << "keep";
        if (background) cfg.directory += "/";
        std::string unrelated;
        for (int pass = 0; pass < 2; ++pass) {
            logit::FileLogger logger(cfg);
            if (!pass) {
                const auto files = logger.list_log_files();
                assert(files.size() == 1);
                unrelated = files.front().path + ".notes";
                std::ofstream(unrelated.c_str()) << "keep";
            }
            for (int i = 1; i <= 3; ++i) {
                logger.log(rec, "message-" + std::to_string(3 * pass + i));
            }
            if (!pass) logger.wait();
            else logger.shutdown();
            const auto files = logger.list_log_files();
            const unsigned total = pass ? 6 : 3;
            const unsigned expected = limit && total > limit ? limit + 1 : total;
            assert(files.size() == expected);
            for (unsigned i = 0; i < expected; ++i) {
                assert(files[i].is_current == (i == 0));
                assert(files[i].is_compressed == (i != 0 && codec != logit::CompressType::NONE));
                const auto result = logger.read_log_file(files[i].path);
                assert(result.ok);
                const std::string message = "message-" + std::to_string(total - i);
                assert(result.content == message + "\n" || result.content == message + "\r\n");
            }
            assert(std::ifstream(unrelated.c_str()).good());
            assert(std::ifstream(child.c_str()).good());
        }
    }
}

int main() {
    check_mixed_naming_history(logit::CompressType::NONE);
    check_rotation_boundary(true);
    check_rotation_boundary(false);
    check_history(logit::CompressType::NONE, false, 1);
    check_history(logit::CompressType::NONE, true, 2);
#ifdef LOGIT_HAS_ZLIB
    check_mixed_naming_history(logit::CompressType::GZIP);
    check_history(logit::CompressType::GZIP, false, 0);
    check_history(logit::CompressType::GZIP, true, 2);
#endif
#ifdef LOGIT_HAS_ZSTD
    check_mixed_naming_history(logit::CompressType::ZSTD);
    check_history(logit::CompressType::ZSTD, false, 0);
    check_history(logit::CompressType::ZSTD, true, 2);
#endif
}
