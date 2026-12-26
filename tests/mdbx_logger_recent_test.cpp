#include <cstdint>
#include <limits>

namespace {
    std::int64_t now_ms = 1800000000000LL;
}

#define LOGIT_CURRENT_TIMESTAMP_MS() ::now_ms
#include <logit.hpp>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <future>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
    using logit::LogReadOrder;
    using logit::MdbxLogger;
    constexpr std::int64_t month_ms = 31LL * 24 * 3600 * 1000;

    void require(bool condition, const char* message) {
        if (!condition) throw std::runtime_error(message);
    }

    void append(MdbxLogger& logger, std::int64_t timestamp, int line, const std::string& message) {
        const logit::LogRecord record(logit::LogLevel::LOG_LVL_INFO, timestamp,
            "recent.cpp", line, "append", "message", "", -1, false);
        logger.log(record, message);
    }

    void compare_with_range(MdbxLogger& logger) {
        const auto all = logger.read_range(0, now_ms + 1);
        require(all.size() == 603, "unexpected reopened range");
        for (const auto period : std::vector<std::int64_t>{0, 1, 7, 28, 29, 1000, month_ms}) {
            const auto start = std::lower_bound(all.begin(), all.end(), period ? now_ms - period : 0,
                [](const logit::LogRecordSnapshot& row, std::int64_t ts) { return row.timestamp_ms < ts; });
            for (std::size_t limit : {0, 1, 2, 20, 500, 602, 603, 604}) {
                const auto count = static_cast<std::size_t>(all.end() - start);
                const auto size = limit ? (std::min)(count, limit) : count;
                for (auto order : {LogReadOrder::Ascending, LogReadOrder::Descending}) {
                    const auto result = logger.read_recent_result(limit, period, order);
                    require(result.value && result.value->size() == size, "tail size or status");
                    for (std::size_t i = 0; i < size; ++i) {
                        const auto& row = result.value->at(i);
                        const auto& expected = all[all.size() -
                            (order == LogReadOrder::Ascending ? size - i : i + 1)];
                        require(row.timestamp_ms == expected.timestamp_ms && row.sequence == expected.sequence &&
                                row.session_id == expected.session_id && row.line == expected.line &&
                                row.payload_id == expected.payload_id && row.message == expected.message,
                                "tail differs from the forward cursor");
                    }
                }
            }
        }
        const auto payload = logger.read_payload_data(all.front().payload_id);
        require(payload && *payload == std::string(40, 'x'), "spilled payload lost after reopen");
    }

    void read_while_writing(MdbxLogger& logger) {
        std::promise<void> start;
        auto writer = std::async(std::launch::async, [&]() {
            start.get_future().wait();
            for (int i = 0; i < 64; ++i) append(logger, now_ms, 1000 + i, "concurrent");
        });
        start.set_value();
        for (int pass = 0; pass < 64; ++pass) {
            const auto result = logger.read_recent_result(8, 1, LogReadOrder::Descending);
            require(result.value && result.value->size() == 8, "incomplete concurrent tail");
            const auto& rows = *result.value;
            for (std::size_t i = 1; i < rows.size(); ++i) {
                require(rows[i].timestamp_ms == now_ms && rows[i - 1].sequence > rows[i].sequence,
                        "unordered concurrent tail");
            }
        }
        writer.get();
        const auto newest = logger.read_recent(1);
        require(newest.size() == 1 && newest.front().line == 1063, "missing final write");
    }

    void insert_bad_version(const std::string& path) {
        mdbxc::Config config;
        config.pathname = path;
        config.max_dbs = 4;
        config.no_subdir = true;
        auto db = mdbxc::Connection::create(config);
        mdbxc::KeyValueTable<std::string, std::string> records(db, "log_records_by_time");
        logit::detail::MdbxByteWriter version;
        version.write_u32(2);
        const auto& data = version.bytes();
        records.insert_or_assign(logit::detail::make_mdbx_record_key(now_ms - month_ms - 1, 0),
                                 std::string(data.begin(), data.end()));
    }
}

int main() {
    MdbxLogger::Config config;
    config.path = "mdbx-recent-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".mdbx";
    config.large_payload_threshold = 24;
    config.payload_preview_size = 12;
    {
        MdbxLogger logger(config);
        require(logger.read_recent(1).empty(), "nonempty fresh database");
        for (int i = 0; i < 603; ++i) {
            append(logger, now_ms - (i ? (i * 11) % 29 : month_ms), i,
                   i % 5 == 0 ? std::string(40, 'x') : std::to_string(i));
        }
        append(logger, now_ms + 1, 603, "future");
        logger.wait();
        require(!logger.failed_export_count() && !logger.dropped_count(), "fixture write failed");
    }
    config.async = false;
    {
        MdbxLogger logger(config);
        compare_with_range(logger);
        read_while_writing(logger);
    }
    insert_bad_version(config.path);
    {
        MdbxLogger logger(config);
        // The corrupt prefix is outside the newest 667 records and inside the
        // next larger read. A failed read must never expose a partial result.
        require(logger.read_recent(667).size() == 667, "decoded beyond the requested tail");
        for (std::size_t limit : {668, 0}) {
            const auto bad = logger.read_recent_result(limit);
            require(!bad.value && bad.error == logit::LogReadError::UnsupportedVersion,
                    "missing decode error inside selected rows");
        }
        require(logger.read_recent(0, month_ms).size() == 667, "read outside time interval");
        const auto saved = now_ms;
        now_ms = (std::numeric_limits<std::int64_t>::max)();
        const auto future = logger.read_recent(1);
        require(future.size() == 1 && future.front().message == "future", "upper bound overflow");
        now_ms = (std::numeric_limits<std::int64_t>::min)();
        const auto empty = logger.read_recent_result(1, month_ms);
        require(empty.value && empty.value->empty(), "lower bound underflow");
        now_ms = saved;
    }
    std::filesystem::remove(config.path);
    std::filesystem::remove(config.path + "-lck");
}
