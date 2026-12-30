#include <logit/loggers.hpp>
#include <logit/loggers/MdbxLogger.hpp>

#ifdef LOGIT_WITH_MDBX

#ifdef NDEBUG
#error "MDBX test assertions must remain enabled in optimized builds"
#endif

#include <cassert>
#include <cstdio>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>
#if __cplusplus >= 201703L
#include <filesystem>
#endif

namespace {

std::string make_db_path(const std::string& suffix) {
    std::ostringstream os;
    os << logit::get_exec_dir()
       << "/mdbx_logger_test_"
       << suffix
       << "_"
       << LOGIT_CURRENT_TIMESTAMP_MS()
       << ".mdbx";
    return os.str();
}

std::string make_nested_db_path(const std::string& suffix) {
    std::ostringstream os;
    os << logit::get_exec_dir()
       << "/mdbx_logger_test_"
       << suffix
       << "_"
       << LOGIT_CURRENT_TIMESTAMP_MS()
       << "/nested/logs.mdbx";
    return os.str();
}

std::string make_nested_db_root(const std::string& path) {
#if __cplusplus >= 201703L
#   if __cplusplus >= 202002L
    const auto root = std::filesystem::u8path(path).parent_path().parent_path().u8string();
    return std::string(root.begin(), root.end());
#   else
    return std::filesystem::u8path(path).parent_path().parent_path().u8string();
#   endif
#else
    const std::string marker = "/nested/logs.mdbx";
    const std::string::size_type pos = path.rfind(marker);
    return pos == std::string::npos ? std::string() : path.substr(0, pos);
#endif
}

void cleanup_db(const std::string& path) {
    std::remove(path.c_str());
    std::remove((path + "-lck").c_str());
}

void cleanup_path_tree(const std::string& path) {
    cleanup_db(path);
#if __cplusplus >= 201703L
    std::filesystem::remove_all(std::filesystem::u8path(path).parent_path().parent_path());
#endif
}

logit::LogRecord make_record(logit::LogLevel level, int64_t timestamp_ms, int line) {
    return logit::LogRecord(
        level,
        timestamp_ms,
        "mdbx_logger_test.cpp",
        line,
        "make_record",
        "message",
        "",
        -1,
        false,
        false,
        false);
}

mdbxc::Config make_raw_db_config(const std::string& path) {
    mdbxc::Config config;
    config.pathname = path;
    config.max_dbs = 4;
    config.no_subdir = true;
    config.sync_durable = true;
    return config;
}

std::string bytes_to_string(const std::vector<uint8_t>& bytes) {
    if (bytes.empty()) {
        return std::string();
    }
    return std::string(reinterpret_cast<const char*>(&bytes[0]), bytes.size());
}

std::string make_unsupported_version_value() {
    const uint32_t unsupported_schema_version = 2;
    logit::detail::MdbxByteWriter out;
    out.write_u32(unsupported_schema_version);
    return bytes_to_string(out.bytes());
}

std::string make_payload_value(
        uint64_t payload_id,
        logit::MdbxPayloadCompression compression,
        const std::string& data) {
    const uint32_t current_schema_version = 1;
    logit::detail::MdbxByteWriter out;
    out.write_u32(current_schema_version);
    out.write_u64(payload_id);
    out.write_u8(static_cast<uint8_t>(compression));
    out.write_string(data);
    return bytes_to_string(out.bytes());
}

std::string make_payload_with_unknown_compression(uint64_t payload_id) {
    const uint32_t current_schema_version = 1;
    const uint8_t unknown_payload_compression = 255;
    logit::detail::MdbxByteWriter out;
    out.write_u32(current_schema_version);
    out.write_u64(payload_id);
    out.write_u8(unknown_payload_compression);
    out.write_string("payload");
    return bytes_to_string(out.bytes());
}

void write_raw_payload_value(const std::string& path, uint64_t payload_id, const std::string& value) {
    auto connection = mdbxc::Connection::create(make_raw_db_config(path));
    mdbxc::KeyValueTable<uint64_t, std::string> payloads(connection, "log_payloads");
    payloads.insert_or_assign(payload_id, value);
}

void write_raw_session_value(const std::string& path, uint64_t session_id, const std::string& value) {
    auto connection = mdbxc::Connection::create(make_raw_db_config(path));
    mdbxc::KeyValueTable<uint64_t, std::string> sessions(connection, "log_sessions");
    sessions.insert_or_assign(session_id, value);
}

void write_raw_record_value(const std::string& path, const std::string& key, const std::string& value) {
    auto connection = mdbxc::Connection::create(make_raw_db_config(path));
    mdbxc::KeyValueTable<std::string, std::string> records(connection, "log_records_by_time");
    records.insert_or_assign(key, value);
}

void test_sync_range_session_and_sequences() {
    const std::string path = make_db_path("sync");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.app_name = "mdbx-test";
        config.async = false;

        logit::MdbxLogger logger(config);
        const uint64_t session_id = logger.session_id();
        assert(session_id != 0);

        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 2001, 10), "later-1");
        logger.log(make_record(logit::LogLevel::LOG_LVL_WARN, 2000, 11), "backward");
        logger.log(make_record(logit::LogLevel::LOG_LVL_ERROR, 2001, 12), "later-2");

        auto records = logger.read_range(2000, 2002);
        assert(records.size() == 3);
        assert(records[0].timestamp_ms == 2000);
        assert(records[0].message == "backward");
        assert(records[1].timestamp_ms == 2001);
        assert(records[2].timestamp_ms == 2001);
        assert(records[1].sequence != records[2].sequence);
        assert(records[2].sequence > records[1].sequence);
        assert(records[2].file == "mdbx_logger_test.cpp");
        assert(records[2].function == "make_record");
        assert(records[2].line == 12);
        assert(records[2].session_id == session_id);

        auto limited = logger.read_range(2000, 2002, 2);
        assert(limited.size() == 2);

        auto session_opt = logger.read_session(session_id);
        assert(session_opt);
        assert(session_opt->app_name == "mdbx-test");
        assert(session_opt->start_time_ms > 0);
        assert(session_opt->end_time_ms == 0);
        assert(session_opt->schema_version == 1);

        logger.shutdown();
        session_opt = logger.read_session(session_id);
        assert(session_opt);
        assert(session_opt->end_time_ms >= session_opt->start_time_ms);
    }

    cleanup_db(path);
}

void test_async_large_payload_spill() {
    const std::string path = make_db_path("payload");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = true;
        config.flush_interval_ms = 5;
        config.max_batch_size = 8;
        config.large_payload_threshold = 10;
        config.payload_preview_size = 5;
        config.store_large_payloads_separately = true;

        logit::MdbxLogger logger(config);

        const std::string small = "small";
        const std::string large = "abcdefghijklmnopqrstuvwxyz";
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 3000, 20), small);
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 3001, 21), large);
        logger.wait();

        auto records = logger.read_range(3000, 3002);
        assert(records.size() == 2);
        assert(records[0].message == small);
        assert(records[0].payload_id == 0);
        assert(records[1].message == "abcde");
        assert(records[1].payload_id != 0);

        auto payload_opt = logger.read_payload(records[1].payload_id);
        assert(payload_opt);
        assert(payload_opt->payload_id == records[1].payload_id);
        assert(payload_opt->compression == logit::MdbxPayloadCompression::None);
        assert(payload_opt->data == large);

        auto data_opt = logger.read_payload_data(records[1].payload_id);
        assert(data_opt);
        assert(*data_opt == large);

        logger.shutdown();
    }

    cleanup_db(path);
}

#if defined(LOGIT_HAS_ZLIB)
void test_gzip_payload_compression() {
    const std::string path = make_db_path("gzip");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;
        config.large_payload_threshold = 4;
        config.payload_preview_size = 3;
        config.payload_compression = logit::MdbxPayloadCompression::Gzip;
        config.payload_compression_level = 6;

        logit::MdbxLogger logger(config);
        const std::string large(128, 'x');
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 4000, 30), large);

        auto records = logger.read_range(4000, 4001);
        assert(records.size() == 1);
        assert(records[0].payload_id != 0);

        auto payload_opt = logger.read_payload(records[0].payload_id);
        assert(payload_opt);
        assert(payload_opt->compression == logit::MdbxPayloadCompression::Gzip);
        assert(!payload_opt->data.empty());
        assert(payload_opt->data != large);

        auto data_opt = logger.read_payload_data(records[0].payload_id);
        assert(data_opt);
        assert(*data_opt == large);

        logger.shutdown();
    }

    cleanup_db(path);
}
#endif

void test_counters_zero_for_sync_writes() {
    const std::string path = make_db_path("counters");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;

        logit::MdbxLogger logger(config);
        assert(logger.dropped_count() == 0);
        assert(logger.failed_export_count() == 0);

        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 5000, 40), "first");
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 5001, 41), "second");

        assert(logger.dropped_count() == 0);
        assert(logger.failed_export_count() == 0);
        logger.shutdown();
    }

    cleanup_db(path);
}

void test_on_error_callback() {
    const std::string path = make_db_path("error_cb");
    cleanup_db(path);

    {
        std::vector<std::string> errors;
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;
        config.on_error = [&errors](const std::string& msg) {
            errors.push_back(msg);
        };

        logit::MdbxLogger logger(config);
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 6000, 50), "ok");
        logger.shutdown();
        assert(errors.empty());
    }

    cleanup_db(path);
}

void test_nested_parent_directory_created() {
    const std::string path = make_nested_db_path("nested");
    cleanup_path_tree(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;

        logit::MdbxLogger logger(config);
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 6100, 51), "nested-ok");

        auto records = logger.read_range(6100, 6101);
        assert(records.size() == 1);
        assert(records[0].message == "nested-ok");
        logger.shutdown();
    }

    cleanup_path_tree(path);
}

void test_init_error_callback_and_rethrow() {
    const std::string path = make_nested_db_path("init_error");
    cleanup_path_tree(path);

    std::vector<std::string> errors;
    logit::MdbxLogger::Config config;
    config.path = path;
    config.async = false;
    config.on_error = [&errors](const std::string& msg) {
        errors.push_back(msg);
    };

    const std::string blocker = make_nested_db_root(path);
    FILE* blocker_file = std::fopen(blocker.c_str(), "wb");
    assert(blocker_file != nullptr);
    std::fclose(blocker_file);

    bool thrown = false;
    try {
        logit::MdbxLogger logger(config);
    } catch (const std::exception&) {
        thrown = true;
    }

    assert(thrown);
    assert(!errors.empty());
    assert(errors[0].find("MdbxLogger initialization error") != std::string::npos);

    std::remove(blocker.c_str());
    cleanup_path_tree(path);
}

void test_read_result_not_found() {
    const std::string path = make_db_path("read_not_found");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;

        logit::MdbxLogger logger(config);
        const uint64_t missing_payload_id = 404;
        const uint64_t missing_session_id = 405;

        auto payload = logger.read_payload_result(missing_payload_id);
        assert(!payload.value);
        assert(payload.error == logit::LogReadError::NotFound);
        assert(!payload.message.empty());
        assert(!logger.read_payload(missing_payload_id));

        auto payload_data = logger.read_payload_data_result(missing_payload_id);
        assert(!payload_data.value);
        assert(payload_data.error == logit::LogReadError::NotFound);
        assert(!logger.read_payload_data(missing_payload_id));

        auto session = logger.read_session_result(missing_session_id);
        assert(!session.value);
        assert(session.error == logit::LogReadError::NotFound);
        assert(!session.message.empty());
        assert(!logger.read_session(missing_session_id));

        logger.shutdown();
    }

    cleanup_db(path);
}

void test_read_result_decode_errors() {
    const std::string path = make_db_path("read_decode");
    cleanup_db(path);

    const uint64_t unsupported_version_payload_id = 501;
    const uint64_t unknown_compression_payload_id = 502;
    const uint64_t bad_gzip_payload_id = 503;
    const uint64_t unsupported_version_session_id = 504;
    const int64_t corrupt_record_timestamp_ms = 6200;
    const std::string corrupt_record_key =
        logit::detail::make_mdbx_record_key(corrupt_record_timestamp_ms, 0);

    write_raw_payload_value(path, unsupported_version_payload_id, make_unsupported_version_value());
    write_raw_payload_value(path, unknown_compression_payload_id,
        make_payload_with_unknown_compression(unknown_compression_payload_id));
    write_raw_payload_value(path, bad_gzip_payload_id,
        make_payload_value(bad_gzip_payload_id, logit::MdbxPayloadCompression::Gzip, "not-gzip-data"));
    write_raw_session_value(path, unsupported_version_session_id, make_unsupported_version_value());
    write_raw_record_value(path, corrupt_record_key, make_unsupported_version_value());

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;

        logit::MdbxLogger logger(config);

        auto unsupported_payload = logger.read_payload_result(unsupported_version_payload_id);
        assert(!unsupported_payload.value);
        assert(unsupported_payload.error == logit::LogReadError::UnsupportedVersion);
        assert(!logger.read_payload(unsupported_version_payload_id));

        auto unknown_compression_payload = logger.read_payload_result(unknown_compression_payload_id);
        assert(!unknown_compression_payload.value);
        assert(unknown_compression_payload.error == logit::LogReadError::DecodeError);

        auto bad_gzip_payload = logger.read_payload_data_result(bad_gzip_payload_id);
        assert(!bad_gzip_payload.value);
        assert(bad_gzip_payload.error == logit::LogReadError::DecompressionError);
        assert(!logger.read_payload_data(bad_gzip_payload_id));

        auto unsupported_session = logger.read_session_result(unsupported_version_session_id);
        assert(!unsupported_session.value);
        assert(unsupported_session.error == logit::LogReadError::UnsupportedVersion);
        assert(!logger.read_session(unsupported_version_session_id));

        auto corrupt_range = logger.read_range_result(
            corrupt_record_timestamp_ms,
            corrupt_record_timestamp_ms + 1);
        assert(!corrupt_range.value);
        assert(corrupt_range.error == logit::LogReadError::UnsupportedVersion);
        assert(logger.read_range(corrupt_record_timestamp_ms, corrupt_record_timestamp_ms + 1).empty());

        auto corrupt_recent = logger.read_recent_result(10, LOGIT_CURRENT_TIMESTAMP_MS());
        assert(!corrupt_recent.value);
        assert(corrupt_recent.error == logit::LogReadError::UnsupportedVersion);

        logger.shutdown();
    }

    cleanup_db(path);
}

void test_clear_logs_keeps_session_and_accepts_new_records() {
    const std::string path = make_db_path("clear_keep_session");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;
        config.large_payload_threshold = 4;
        config.payload_preview_size = 3;
        config.store_large_payloads_separately = true;

        logit::MdbxLogger logger(config);
        const uint64_t session_id = logger.session_id();
        const std::string large_payload = "large-payload-before-clear";
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 6300, 55), large_payload);

        auto before = logger.read_range(6300, 6301);
        assert(before.size() == 1);
        assert(before[0].payload_id != 0);
        const uint64_t payload_id = before[0].payload_id;
        assert(logger.read_payload(payload_id));

        logit::LogClearResult result = logger.clear_logs();
        assert(result.ok);
        assert(result.status == logit::LogClearStatus::Cleared);
        assert(result.cleared_records == 1);
        assert(logger.read_range(6300, 6301).empty());
        assert(!logger.read_payload(payload_id));

        auto session = logger.read_session(session_id);
        assert(session);
        assert(session->end_time_ms == 0);

        logger.log(make_record(logit::LogLevel::LOG_LVL_WARN, 6301, 56), "after-clear");
        auto after = logger.read_range(6301, 6302);
        assert(after.size() == 1);
        assert(after[0].message == "aft");
        assert(after[0].payload_id != 0);
        const auto stored = logger.read_payload_data(after[0].payload_id);
        assert(stored && *stored == "after-clear");

        logger.shutdown();
    }

    cleanup_db(path);
}

void test_clear_logs_can_remove_sessions() {
    const std::string path = make_db_path("clear_sessions");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;

        logit::MdbxLogger logger(config);
        const uint64_t session_id = logger.session_id();
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 6400, 57), "before-clear");

        logit::LogClearOptions options;
        options.include_sessions = true;
        logit::LogClearResult result = logger.clear_logs(options);
        assert(result.ok);
        assert(result.status == logit::LogClearStatus::Cleared);
        assert(result.cleared_records == 1);
        assert(!logger.read_session(session_id));
        const uint64_t new_session_id = logger.session_id();
        assert(new_session_id != session_id);
        assert(logger.read_session(new_session_id));

        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 6401, 58), "after-session-clear");
        auto records = logger.read_range(6401, 6402);
        assert(records.size() == 1);
        assert(records[0].session_id == new_session_id);
        logger.shutdown();
    }

    cleanup_db(path);
}

void test_read_range_empty_and_limits() {
    const std::string path = make_db_path("range");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;

        logit::MdbxLogger logger(config);
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 7000, 60), "a");
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 7001, 61), "b");
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 7002, 62), "c");

        auto empty = logger.read_range(8000, 9000);
        assert(empty.empty());

        auto all = logger.read_range(7000, 7003);
        assert(all.size() == 3);

        auto limited = logger.read_range(7000, 7003, 2);
        assert(limited.size() == 2);

        auto zero_span = logger.read_range(7001, 7001);
        assert(zero_span.empty());

        logger.shutdown();
    }

    cleanup_db(path);
}

void test_read_recent() {
    const std::string path = make_db_path("recent");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;

        logit::MdbxLogger logger(config);
        const int64_t now = LOGIT_CURRENT_TIMESTAMP_MS();
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, now - 3000, 70), "old");
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, now - 1000, 71), "mid");
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, now, 72), "new");

        auto all_asc = logger.read_recent(0, 0, logit::LogReadOrder::Ascending);
        assert(all_asc.size() == 3);
        assert(all_asc[0].message == "old");
        assert(all_asc[2].message == "new");

        auto all_desc = logger.read_recent(0, 0, logit::LogReadOrder::Descending);
        assert(all_desc.size() == 3);
        assert(all_desc[0].message == "new");
        assert(all_desc[2].message == "old");

        auto limited = logger.read_recent(2, 0, logit::LogReadOrder::Ascending);
        assert(limited.size() == 2);
        assert(limited[0].message == "mid");
        assert(limited[1].message == "new");

        auto limited_desc = logger.read_recent(2, 0, logit::LogReadOrder::Descending);
        assert(limited_desc.size() == 2);
        assert(limited_desc[0].message == "new");
        assert(limited_desc[1].message == "mid");

        auto period = logger.read_recent(10, 1500, logit::LogReadOrder::Ascending);
        assert(period.size() == 2);
        assert(period[0].message == "mid");
        assert(period[1].message == "new");

        logger.shutdown();
    }

    cleanup_db(path);
}

void test_callback_sync() {
    const std::string path = make_db_path("cb_sync");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;

        logit::MdbxLogger logger(config);
        std::vector<logit::LogRecordSnapshot> received;
        const uint64_t cb_id = logger.add_log_callback(
            [&received](const logit::LogRecordSnapshot& v) {
                received.push_back(v);
            });
        assert(cb_id != 0);

        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 8000, 80), "hello");
        assert(received.size() == 1);
        assert(received[0].message == "hello");
        assert(received[0].level == logit::LogLevel::LOG_LVL_INFO);

        assert(logger.remove_log_callback(cb_id));
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 8001, 81), "after-remove");
        assert(received.size() == 1);

        logger.shutdown();
    }

    cleanup_db(path);
}

void test_callback_async() {
    const std::string path = make_db_path("cb_async");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = true;
        config.flush_interval_ms = 5;
        config.max_batch_size = 64;

        logit::MdbxLogger logger(config);
        std::vector<logit::LogRecordSnapshot> received;
        const uint64_t cb_id = logger.add_log_callback(
            [&received](const logit::LogRecordSnapshot& v) {
                received.push_back(v);
            });
        assert(cb_id != 0);

        logger.log(make_record(logit::LogLevel::LOG_LVL_WARN, 9000, 90), "async-1");
        logger.log(make_record(logit::LogLevel::LOG_LVL_ERROR, 9001, 91), "async-2");
        logger.wait();

        assert(received.size() == 2);
        assert(received[0].message == "async-1");
        assert(received[1].message == "async-2");

        assert(logger.remove_log_callback(cb_id));
        logger.shutdown();
    }

    cleanup_db(path);
}

void test_callback_order() {
    const std::string path = make_db_path("cb_order");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = false;

        logit::MdbxLogger logger(config);
        std::vector<int> order;

        logger.add_log_callback([&order](const logit::LogRecordSnapshot&) {
            order.push_back(1);
        });
        logger.add_log_callback([&order](const logit::LogRecordSnapshot&) {
            order.push_back(2);
        });
        logger.add_log_callback([&order](const logit::LogRecordSnapshot&) {
            order.push_back(3);
        });

        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 9500, 95), "ordered");
        const std::vector<int> expected{1, 2, 3};
        assert(order == expected);

        logger.shutdown();
    }

    cleanup_db(path);
}

void test_callback_exception_safe(bool async) {
    const std::string path = make_db_path("cb_ex");
    cleanup_db(path);

    {
        logit::MdbxLogger::Config config;
        config.path = path;
        config.async = async;
        config.max_batch_size = (std::numeric_limits<std::size_t>::max)();
        std::vector<std::string> errors;
        config.on_error = [&errors](const std::string& msg) {
            errors.push_back(msg);
            throw std::runtime_error("error handler failed");
        };

        logit::MdbxLogger logger(config);
        int delivered = 0;

        logger.add_log_callback(
            [](const logit::LogRecordSnapshot&) {
                throw std::runtime_error("boom");
            });
        logger.add_log_callback(
            [&delivered](const logit::LogRecordSnapshot&) {
                ++delivered;
            });

        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 10000, 100), "ok");
        logger.wait();
        logger.log(make_record(logit::LogLevel::LOG_LVL_INFO, 10001, 101), "next");
        logger.wait();
        assert(delivered == 2);
        assert(errors.size() == 2);

        logger.shutdown();
    }

    cleanup_db(path);
}

} // namespace

int main() {
    test_sync_range_session_and_sequences();
    test_async_large_payload_spill();
#if defined(LOGIT_HAS_ZLIB)
    test_gzip_payload_compression();
#endif
    test_counters_zero_for_sync_writes();
    test_on_error_callback();
    test_nested_parent_directory_created();
    test_init_error_callback_and_rethrow();
    test_read_result_not_found();
    test_read_result_decode_errors();
    test_clear_logs_keeps_session_and_accepts_new_records();
    test_clear_logs_can_remove_sessions();
    test_read_range_empty_and_limits();
    test_read_recent();
    test_callback_sync();
    test_callback_async();
    test_callback_order();
    test_callback_exception_safe(false);
    test_callback_exception_safe(true);
    std::cout << "PASS: mdbx_logger_test" << std::endl;
    return 0;
}

#else

int main() {
    return 0;
}

#endif
