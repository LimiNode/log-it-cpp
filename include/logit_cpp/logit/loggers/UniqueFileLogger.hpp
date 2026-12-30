#pragma once
#ifndef LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_LOGGERS_UNIQUEFILELOGGER_HPP_INCLUDED
#define LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_LOGGERS_UNIQUEFILELOGGER_HPP_INCLUDED

/// \file UniqueFileLogger.hpp
/// \brief Logger that writes each log message to a unique file with auto-deletion of old logs.

#include "ILogger.hpp"
#include <iostream>
#include <fstream>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <queue>
#include <functional>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <random>
#include <algorithm>
#include <unordered_map>
#include <regex>
#include <memory>

namespace logit {

#if defined(__EMSCRIPTEN__)

    class UniqueFileLogger : public ILogger {
    public:
        struct Config {
            std::string directory = "unique_logs";
            bool        async     = false;
            int         auto_delete_days = 30;
            size_t      hash_length = 8;
            bool        use_dedicated_executor = false;
            std::size_t queue_capacity = 0;
            QueuePolicy queue_policy = QueuePolicy::Block;
        };

        UniqueFileLogger() { warn(); }
        UniqueFileLogger(const Config&) { warn(); }
        UniqueFileLogger(const std::string&, bool = true, int = 30, size_t = 8) { warn(); }
        UniqueFileLogger(const std::string&, bool, int, size_t, bool, std::size_t,
                         QueuePolicy) { warn(); }

        void log(const LogRecord&, const std::string&) override { warn(); }
        std::string get_string_param(const LoggerParam&) const override { return {}; }
        int64_t get_int_param(const LoggerParam&) const override { return 0; }
        double get_float_param(const LoggerParam&) const override { return 0.0; }
        void set_log_level(LogLevel) override {}
        LogLevel get_log_level() const override { return LogLevel::LOG_LVL_TRACE; }
        void wait() override {}

    private:
        void warn() const {
            static bool warned = false;
            if (!warned) {
                warned = true;
                std::cerr << "UniqueFileLogger is not supported under Emscripten" << std::endl;
            }
        }
        std::atomic<int> m_log_level = ATOMIC_VAR_INIT(static_cast<int>(LogLevel::LOG_LVL_TRACE));
    };

#else

    /// \class UniqueFileLogger
    /// \ingroup LogBackends
    /// \brief Writes each log message to a unique file with automatic cleanup.
    ///
    /// This logger generates a unique file for each log message. The filename includes
    /// a timestamp and a hash to ensure uniqueness. It also deletes old log files
    /// after a specified number of days.
    ///
    /// **Key Features:**
    /// - Unique file generation for each log message.
    /// - Automatic deletion of old files.
    /// - Synchronous or asynchronous operation.
    class UniqueFileLogger : public ILogger {
    public:

        /// \struct Config
        /// \brief Configuration for the unique file logger.
        struct Config {
            std::string directory           = "unique_logs"; ///< Directory where log files are stored.
            bool        async               = true; ///< Flag indicating whether logging should be asynchronous.
            int         auto_delete_days    = 30;   ///< Number of days after which old log files are deleted.
            size_t      hash_length         = 8;    ///< Length of the hash used in filenames.
            bool        use_dedicated_executor = false; ///< Use a dedicated executor instead of the global TaskExecutor; native builds create one worker thread per logger.
            std::size_t queue_capacity = 0;       ///< Maximum queue size for the dedicated executor (0 = unlimited).
            QueuePolicy queue_policy = QueuePolicy::Block; ///< Overflow policy for the dedicated executor.
        };

        /// \brief Default constructor that uses default configuration.
        UniqueFileLogger() {
            start_logging();
        }

        /// \brief Constructor with custom configuration.
        /// \param config The configuration for the logger.
        UniqueFileLogger(const Config& config) : m_config(config) {
            if (m_config.async && m_config.use_dedicated_executor) {
                m_executor.reset(new detail::SingleThreadExecutor());
                m_executor->set_max_queue_size(m_config.queue_capacity);
                m_executor->set_queue_policy(m_config.queue_policy);
            }
            start_logging();
        }

        /// \brief Constructor with directory and asynchronous flag.
        /// \param directory The directory where log files will be stored.
        /// \param async Boolean flag for asynchronous logging.
        /// \param auto_delete_days Number of days after which old log files are deleted.
        /// \param hash_length Length of the hash used in filenames.
        UniqueFileLogger(
            const std::string& directory,
            bool async = true,
            int auto_delete_days = 30,
            size_t hash_length = 8) {
            m_config.directory = directory;
            m_config.async = async;
            m_config.auto_delete_days = auto_delete_days;
            m_config.hash_length = hash_length;
            start_logging();
        }

        /// \brief Constructor with directory, async flag, and dedicated executor options.
        UniqueFileLogger(
            const std::string& directory,
            bool async,
            int auto_delete_days,
            size_t hash_length,
            bool use_dedicated_executor,
            std::size_t queue_capacity,
            QueuePolicy queue_policy)
            : UniqueFileLogger(make_config(
                    directory,
                    async,
                    auto_delete_days,
                    hash_length,
                    use_dedicated_executor,
                    queue_capacity,
                    queue_policy)) {}

        virtual ~UniqueFileLogger() {
            shutdown();
            stop_logging();
        }

        /// \brief Updates executor-related configuration at runtime.
        /// \details This call is blocking. If asynchronous logging is currently enabled,
        /// it waits until already accepted tasks are drained before changing async mode
        /// or executor ownership. Only async, use_dedicated_executor, queue_capacity,
        /// and queue_policy are applied. File/rotation/compression fields are ignored.
        /// For hot queue tuning without switching executor mode, use set_queue_config().
        void set_config(const Config& config) {
            std::unique_ptr<detail::SingleThreadExecutor> old_executor;
            {
                std::lock_guard<std::mutex> lifecycle_lock(m_lifecycle_mutex);
                if (m_shutdown.load(std::memory_order_acquire)) return;

                wait_locked();

                {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    m_config.async = config.async;
                    m_config.use_dedicated_executor = config.use_dedicated_executor;
                    m_config.queue_capacity = config.queue_capacity;
                    m_config.queue_policy = config.queue_policy;
                    if (m_config.async && m_config.use_dedicated_executor) {
                        if (!m_executor) {
                            m_executor.reset(new detail::SingleThreadExecutor());
                        }
                        m_executor->set_max_queue_size(m_config.queue_capacity);
                        m_executor->set_queue_policy(m_config.queue_policy);
                    } else if (m_executor) {
                        old_executor = std::move(m_executor);
                        m_executor.reset();
                    }
                }
            }
            if (old_executor) {
                old_executor->shutdown();
            }
        }

        /// \brief Updates queue_capacity and queue_policy at runtime without draining tasks.
        /// \param queue_capacity New maximum queue size (0 = unlimited).
        /// \param queue_policy Overflow policy for the executor queue.
        /// \return true if a dedicated executor was present and updated;
        ///         false if the logger is shut down or uses the global executor.
        /// \details Unlike set_config(), this method never blocks on task drain and never
        /// changes async mode or executor ownership. If no dedicated executor exists,
        /// only the stored config fields are updated for future reference.
        bool set_queue_config(std::size_t queue_capacity,
                              QueuePolicy queue_policy) {
            std::lock_guard<std::mutex> lifecycle_lock(m_lifecycle_mutex);

            if (m_shutdown.load(std::memory_order_acquire)) {
                return false;
            }

            // These fields and executor ownership are protected by the lifecycle
            // lock. A policy change must not wait behind file I/O.
            m_config.queue_capacity = queue_capacity;
            m_config.queue_policy = queue_policy;

            if (!m_executor) {
                return false;
            }

            m_executor->set_max_queue_size(queue_capacity);
            m_executor->set_queue_policy(queue_policy);
            return true;
        }

        /// \brief Logs a message to a unique file with thread safety.
        ///
        /// If asynchronous logging is enabled, the message is added to the task queue;
        /// otherwise, it is logged directly.
        ///
        /// \param record The log record containing log information.
        /// \param message The log message to write.
        void log(const LogRecord& record, const std::string& message) override {
            std::lock_guard<std::mutex> lifecycle_lock(m_lifecycle_mutex);
            if (m_shutdown.load(std::memory_order_acquire)) return;
            m_last_log_ts = record.timestamp_ms;
            m_last_log_mono_ts = LOGIT_MONOTONIC_MS();
            std::shared_ptr<ThreadLogInfo> info;
            {
                std::lock_guard<std::mutex> lock(m_thread_log_info_mutex);
                auto& slot = m_thread_log_info[record.thread_id];
                if (!slot || slot->retired()) {
                    // Pending jobs keep the retired producer's state alive.
                    slot = std::make_shared<ThreadLogInfo>();
                }
                if (record.thread_id == std::this_thread::get_id()) slot->bind_producer();
                info = slot;
            }
            if (!m_config.async) {
                write_and_publish(*info, message, record.timestamp_ms);
                return;
            }

            // Enqueue without the producer lock. Eviction can destroy another
            // pending write for this same producer inside add_task().
            PendingWrite async_task(*this, std::move(info), message, record.timestamp_ms);
            if (m_executor) {
                m_executor->add_task(std::move(async_task));
            } else {
                detail::TaskExecutor::get_instance().add_task(std::move(async_task));
            }
        }

        /// \brief Retrieves a string parameter from the logger.
        /// \param param The logger parameter to retrieve.
        /// \return A string representing the requested parameter, or an empty string if the parameter is unsupported.
        std::string get_string_param(const LoggerParam& param) const override {
            switch (param) {
            case LoggerParam::LastFileName: return get_last_log_file_name();
            case LoggerParam::LastFilePath: return get_last_log_file_path();
            case LoggerParam::LastLogTimestamp: return std::to_string(get_last_log_ts());
            case LoggerParam::TimeSinceLastLog: return std::to_string(get_time_since_last_log());
            default:
                break;
            };
            return std::string();
        }

        /// \brief Retrieves an integer parameter from the logger.
        /// \param param The logger parameter to retrieve.
        /// \return An integer representing the requested parameter, or 0 if the parameter is unsupported.
        int64_t get_int_param(const LoggerParam& param) const override {
            switch (param) {
            case LoggerParam::LastLogTimestamp: return get_last_log_ts();
            case LoggerParam::TimeSinceLastLog: return get_time_since_last_log();
            default:
                break;
            };
            return 0;
        }

        /// \brief Retrieves a floating-point parameter from the logger.
        /// \param param The logger parameter to retrieve.
        /// \return A double representing the requested parameter, or 0.0 if the parameter is unsupported.
        double get_float_param(const LoggerParam& param) const override {
            switch (param) {
            case LoggerParam::LastLogTimestamp:
                return static_cast<double>(get_last_log_ts()) / 1000.0;
            case LoggerParam::TimeSinceLastLog:
                return static_cast<double>(get_time_since_last_log()) / 1000.0;
            default:
                break;
            };
            return 0.0;
        }

        /// \brief Sets the minimal log level for this logger.
        void set_log_level(LogLevel level) override {
            m_log_level = static_cast<int>(level);
        }

        /// \brief Gets the minimal log level for this logger.
        LogLevel get_log_level() const override {
            return static_cast<LogLevel>(m_log_level.load());
        }

        /// \brief Waits for all asynchronous tasks to complete.
        void wait() override {
            std::lock_guard<std::mutex> lifecycle_lock(m_lifecycle_mutex);
            wait_locked();
        }

        /// \brief Clears managed unique log files.
        LogClearResult clear_logs(const LogClearOptions& options = LogClearOptions()) override {
            (void)options;
            // Keep admission closed from the drain through the history reset.
            std::lock_guard<std::mutex> lifecycle_lock(m_lifecycle_mutex);
            wait_locked();
            LogClearResult result;
            if (m_shutdown.load(std::memory_order_acquire)) {
                result.ok = false;
                result.status = LogClearStatus::Failed;
                result.message = "UniqueFileLogger is shut down";
                return result;
            }

            try {
                std::lock_guard<std::mutex> lock(m_mutex);
                const std::vector<LogFileInfo> files = list_log_files();
                for (size_t i = 0; i < files.size(); ++i) {
                    if (remove_file_path(files[i].path)) {
                        ++result.cleared_records;
                    }
                }
                {
                    std::lock_guard<std::mutex> info_lock(m_thread_log_info_mutex);
                    m_thread_log_info.clear();
                }
                m_last_log_ts.store(0, std::memory_order_release);
                m_last_log_mono_ts.store(0, std::memory_order_release);
                result.ok = true;
                result.status = LogClearStatus::Cleared;
                result.message = "cleared";
            } catch (const std::exception& e) {
                result.ok = false;
                result.status = LogClearStatus::Failed;
                result.message = std::string("UniqueFileLogger clear error: ") + e.what();
            } catch (...) {
                result.ok = false;
                result.status = LogClearStatus::Failed;
                result.message = "UniqueFileLogger clear error";
            }
            return result;
        }

        /// \brief Stops logger-owned asynchronous resources after draining pending writes.
        void shutdown() override {
            {
                std::lock_guard<std::mutex> lifecycle_lock(m_lifecycle_mutex);
                if (m_shutdown.exchange(true, std::memory_order_acq_rel)) return;
            }
            if (m_executor) {
                m_executor->shutdown();
            } else if (m_config.async) {
                detail::TaskExecutor::get_instance().wait();
            }
        }

    private:
        mutable std::mutex m_mutex;    ///< Mutex to protect file operations.
        std::mutex         m_lifecycle_mutex; ///< Serializes direct log() calls with shutdown().
        Config             m_config;   ///< Configuration for the unique file logger.
        std::unique_ptr<detail::SingleThreadExecutor> m_executor; ///< Dedicated executor (null = use global).

        struct ThreadLogInfo {
            // A native ID can be reused after join. Bind only on direct access,
            // never to a dispatcher forwarding another thread's record. Both
            // methods run under m_thread_log_info_mutex.
            void bind_producer() {
                if (bound) return;
                // A static destructor can still write synchronously after the
                // calling thread's non-trivial thread-local objects are gone.
                static thread_local bool finished = false;
                if (finished) return;
                struct Lifetime {
                    std::shared_ptr<Producer> token = std::make_shared<Producer>();
                    ~Lifetime() { finished = true; }
                };
                static thread_local const Lifetime lifetime;
                producer = lifetime.token;
                bound = true;
            }

            bool retired() const noexcept {
                return bound && producer.expired();
            }

            struct Producer {};
            std::weak_ptr<Producer> producer;
            bool bound = false;
            std::mutex mutex;
            std::condition_variable done;
            std::size_t pending = 0;
            std::string last_file_path;
        };

        // Each live copy owns one wait obligation. Moving a task transfers it.
        // Destruction on rejection, eviction or failure uses only producer state,
        // which outlives the logger if an executor retires its last copy later.
        class PendingWrite {
        public:
            PendingWrite(UniqueFileLogger& logger, std::shared_ptr<ThreadLogInfo> info,
                         const std::string& message, int64_t timestamp_ms)
                : m_logger(logger), m_info(std::move(info)),
                  m_message(message), m_timestamp_ms(timestamp_ms) {
                std::lock_guard<std::mutex> lock(m_info->mutex);
                ++m_info->pending;
            }

            PendingWrite(const PendingWrite& other)
                : PendingWrite(other.m_logger, other.m_info, other.m_message, other.m_timestamp_ms) {}

            PendingWrite(PendingWrite&&) = default;

            ~PendingWrite() {
                if (!m_info) return;
                std::lock_guard<std::mutex> lock(m_info->mutex);
                if (--m_info->pending == 0) m_info->done.notify_all();
            }

            void operator()() const {
                m_logger.write_and_publish(*m_info, m_message, m_timestamp_ms);
            }

        private:
            UniqueFileLogger& m_logger;
            std::shared_ptr<ThreadLogInfo> m_info;
            std::string m_message;
            int64_t m_timestamp_ms;
        };

        mutable std::mutex m_thread_log_info_mutex;
        std::unordered_map<std::thread::id, std::shared_ptr<ThreadLogInfo>> m_thread_log_info;

        std::atomic<int64_t> m_last_log_ts = ATOMIC_VAR_INIT(0); ///< Timestamp of the last log.
        std::atomic<int64_t> m_last_log_mono_ts = ATOMIC_VAR_INIT(0); ///< Timestamp of the last log.
        std::atomic<int>    m_log_level = ATOMIC_VAR_INIT(static_cast<int>(LogLevel::LOG_LVL_TRACE));
        std::atomic<bool>   m_shutdown = ATOMIC_VAR_INIT(false);

        static Config make_config(
                const std::string& directory,
                bool async,
                int auto_delete_days,
                size_t hash_length,
                bool use_dedicated_executor,
                std::size_t queue_capacity,
                QueuePolicy queue_policy) {
            Config config;
            config.directory = directory;
            config.async = async;
            config.auto_delete_days = auto_delete_days;
            config.hash_length = hash_length;
            config.use_dedicated_executor = use_dedicated_executor;
            config.queue_capacity = queue_capacity;
            config.queue_policy = queue_policy;
            return config;
        }

        void wait_locked() {
            if (!m_config.async) return;
            if (m_executor) {
                m_executor->wait();
            } else {
                detail::TaskExecutor::get_instance().wait();
            }
        }

        void write_and_publish(ThreadLogInfo& info, const std::string& message, int64_t timestamp_ms) {
            std::lock_guard<std::mutex> lock(m_mutex);
            try {
                std::string path = write_log(message, timestamp_ms);
                std::lock_guard<std::mutex> info_lock(info.mutex);
                info.last_file_path.swap(path);
            } catch (const std::exception& e) {
                std::cerr << "Log error: " << e.what() << std::endl;
            }
            try {
                remove_old_logs();
            } catch (const std::exception& e) {
                std::cerr << "Log error: " << e.what() << std::endl;
            }
        }

        /// \brief Starts the logging process by initializing the directory and removing old logs.
        void start_logging() {
            // Compile matchers before iostream/locale teardown, even for an empty directory.
            is_valid_log_filename("2024-01-01_00-00-00-000-test.log");
            std::lock_guard<std::mutex> lock(m_mutex);
            try {
                initialize_directory();
                remove_old_logs();
            } catch (const std::exception& e) {
                std::cerr << "Initialization error: " << e.what() << std::endl;
            }
        }

        /// \brief Stops the logging process by waiting for tasks.
        void stop_logging() {
            wait();
        }

        /// \brief Initializes the logging directory.
        void initialize_directory() {
            create_directories(get_directory_path());
        }

        /// \brief Gets the full path to the logging directory.
        /// \return The path to the logging directory.
        std::string get_directory_path() const {
            return get_exec_dir() + "/" + m_config.directory;
        }

        /// \brief Writes a log message to a unique file.
        /// \param message The log message to write.
        /// \param timestamp_ms The timestamp of the log message in milliseconds.
        /// \return The name of the file the message was written to.
        std::string write_log(const std::string& message, const int64_t& timestamp_ms) {
            std::string file_path = create_unique_file_path(timestamp_ms);
#           if defined(_WIN32)
            std::ofstream file(utf8_to_ansi(file_path), std::ios_base::binary);
#           else
            std::ofstream file(file_path, std::ios_base::binary);
#           endif
            if (!file.is_open()) {
                throw std::runtime_error("Failed to open log file: " + file_path);
            }
            file.write(message.data(), message.size());
            file.close();
            if (!file) {
                throw std::runtime_error("Failed to write log file: " + file_path);
            }
            return file_path;
        }

        /// \brief Creates a unique file path based on the timestamp and a hash.
        /// \param timestamp_ms The timestamp in milliseconds.
        /// \return The unique file path.
        std::string create_unique_file_path(const int64_t& timestamp_ms) const {
            const std::string timestamp_str = format_timestamp(timestamp_ms);
            const std::string hash_str = generate_fixed_length_hash(m_config.hash_length);
            return get_directory_path() + "/" + timestamp_str + "-" + hash_str + ".log";
        }

        /// \brief Formats the timestamp into a string with date and time.
        /// \param timestamp_ms The timestamp in milliseconds.
        /// \return The formatted timestamp string.
        std::string format_timestamp(const int64_t& timestamp_ms) const {
            const auto dt = time_shield::to_date_time_ms<time_shield::DateTimeStruct>(timestamp_ms);
            char buffer[32] = {0};
            snprintf(buffer, sizeof(buffer), "%lld-%.2d-%.2d_%.2d-%.2d-%.2d-%.3d",
                     static_cast<long long>(dt.year), dt.mon, dt.day, dt.hour, dt.min, dt.sec, dt.ms);
            return std::string(buffer);
        }

        /// \brief Generates a fixed-length hash string.
        /// \param length The desired length of the hash.
        /// \return The hash string.
        std::string generate_fixed_length_hash(size_t length) const {
            static const char charset[] =
                "0123456789"
                "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                "abcdefghijklmnopqrstuvwxyz";
            static thread_local std::mt19937 generator(std::random_device{}());
            static thread_local std::uniform_int_distribution<size_t> distribution(0, sizeof(charset) - 2);

            std::string hash;
            hash.reserve(length);
            for (size_t i = 0; i < length; ++i) {
                hash += charset[distribution(generator)];
            }
            return hash;
        }

        bool try_make_log_file_info(const std::string& file_path, LogFileInfo& info) const {
            if (!is_direct_child_path(file_path, get_directory_path())) {
                return false;
            }

            const std::string filename = get_file_name(file_path);
            if (!is_valid_log_filename(filename)) {
                return false;
            }

            info.path = file_path;
            info.name = filename;
            info.day_start_ms = time_shield::sec_to_ms(get_date_ts_from_filename(filename));
            info.is_current = false;
            info.is_compressed = is_compressed_log_filename(filename);
            return true;
        }

        LogFileReadResult read_log_file_from_info(const LogFileInfo& info) const {
            LogFileReadResult result;
            result.file = info;
            std::string file_bytes;
            if (!read_plain_file(info.path, file_bytes)) {
                result.ok = false;
                return result;
            }
            if (info.is_compressed) {
                result.ok = detail::decompress_string_by_suffix(
                        info.path, file_bytes, result.content);
            } else {
                result.content = std::move(file_bytes);
                result.ok = true;
            }
            return result;
        }

        bool read_plain_file(const std::string& file_path, std::string& out) const {
#           if defined(_WIN32)
            std::ifstream in(utf8_to_ansi(file_path).c_str(), std::ios_base::binary);
#           else
            std::ifstream in(file_path.c_str(), std::ios_base::binary);
#           endif
            if (!in.is_open()) {
                out.clear();
                return false;
            }

            std::ostringstream stream;
            stream << in.rdbuf();
            out = stream.str();
            return !in.bad();
        }

        bool remove_file_path(const std::string& file_path) const {
#           if defined(_WIN32)
            return std::remove(utf8_to_ansi(file_path).c_str()) == 0;
#           else
            return std::remove(file_path.c_str()) == 0;
#           endif
        }

        bool is_direct_child_path(const std::string& file_path, const std::string& directory_path) const {
#           if __cplusplus >= 201703L
#               if defined(_WIN32)
            return fs::u8path(file_path).parent_path().lexically_normal() ==
                   fs::u8path(directory_path).lexically_normal();
#               else
            return fs::path(file_path).parent_path().lexically_normal() ==
                   fs::path(directory_path).lexically_normal();
#               endif
#           else
            const size_t pos = file_path.find_last_of("/\\");
            if (pos == std::string::npos) return false;
            std::string parent = file_path.substr(0, pos);
            return parent == directory_path;
#           endif
        }

        bool same_path(const std::string& lhs, const std::string& rhs) const {
#           if __cplusplus >= 201703L
#               if defined(_WIN32)
            return fs::u8path(lhs).lexically_normal() == fs::u8path(rhs).lexically_normal();
#               else
            return fs::path(lhs).lexically_normal() == fs::path(rhs).lexically_normal();
#               endif
#           else
            return normalize_path_separators(lhs) == normalize_path_separators(rhs);
#           endif
        }

        std::string normalize_path_separators(const std::string& path) const {
            std::string normalized = path;
            for (size_t i = 0; i < normalized.size(); ++i) {
                if (normalized[i] == '\\') normalized[i] = '/';
            }
            return normalized;
        }

        struct UniqueFileSortKey {
            std::string timestamp_prefix;
            std::string artifact_name;
        };

        static UniqueFileSortKey make_file_sort_key(const LogFileInfo& info) {
            UniqueFileSortKey key;
            key.artifact_name = strip_compression_suffix_impl(info.name);
            key.timestamp_prefix =
                key.artifact_name.size() >= 23 ? key.artifact_name.substr(0, 23) : key.artifact_name;
            return key;
        }

        bool is_compressed_log_filename(const std::string& filename) const {
            return ends_with(filename, ".gz") || ends_with(filename, ".zst");
        }

        bool ends_with(const std::string& value, const std::string& suffix) const {
            return ends_with_impl(value, suffix);
        }

        static bool ends_with_impl(const std::string& value, const std::string& suffix) {
            return value.size() >= suffix.size() &&
                   value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
        }

        static std::string strip_compression_suffix_impl(const std::string& filename) {
            if (ends_with_impl(filename, ".gz")) {
                return filename.substr(0, filename.size() - 3);
            }
            if (ends_with_impl(filename, ".zst")) {
                return filename.substr(0, filename.size() - 4);
            }
            return filename;
        }

        /// \brief Removes old log files based on the auto-delete days configuration.
        void remove_old_logs() {
            const int64_t threshold_ts =
                time_shield::ms_to_sec(current_timestamp_ms()) -
                (m_config.auto_delete_days * time_shield::SEC_PER_DAY);
#           if __cplusplus >= 201703L

#           if defined(_WIN32)
            fs::path dir_path = fs::u8path(get_directory_path());
#           else
            fs::path dir_path(get_directory_path());
#           endif

            if (!fs::exists(dir_path) || !fs::is_directory(dir_path)) {
                return;
            }

            for (const auto& entry : fs::directory_iterator(dir_path)) {
                if (!fs::is_regular_file(entry.status())) continue;
                std::string filename = entry.path().filename().string();
                if (is_valid_log_filename(filename)) {
                    const int64_t file_ts = get_date_ts_from_filename(filename);
                    if (file_ts < threshold_ts) {
                        fs::remove(entry.path());
                    }
                }
            }
#           else
            const std::vector<std::string> file_list = get_list_files(get_directory_path());
            for (const auto& file_path : file_list) {
                std::string filename = get_file_name(file_path);
                if (is_valid_log_filename(filename)) {
                    const int64_t file_ts = get_date_ts_from_filename(filename);
                    if (file_ts < threshold_ts) {
#                       if defined(_WIN32)
                        remove(utf8_to_ansi(file_path).c_str());
#                       else
                        remove(file_path.c_str());
#                       endif
                    }
                }
            }
#           endif
        }

        /// \brief Checks if the filename matches the log file naming pattern.
        /// \param filename The filename to check.
        /// \return True if the filename matches the pattern, false otherwise.
        bool is_valid_log_filename(const std::string& filename) const {
            // Matchers must outlive static destruction while accepted writes drain.
            static const std::regex* const pattern = new const std::regex(
                R"(^(\d{4}-\d{2}-\d{2}_\d{2}-\d{2}-\d{2}-\d{3})-[-_A-Za-z0-9]+\.log(\.gz|\.zst)?$)");
            return std::regex_match(filename, *pattern);
        }

        /// \brief Extracts the date timestamp from the filename.
        /// \param filename The filename to extract the date from.
        /// \return The date timestamp.
        int64_t get_date_ts_from_filename(const std::string& filename) const {
            return time_shield::ts(filename.substr(0, 10));
        }

        /// \brief Gets the current timestamp in milliseconds.
        /// \return The current timestamp in milliseconds.
        int64_t current_timestamp_ms() const {
            return LOGIT_CURRENT_TIMESTAMP_MS();
        }

        /// \brief Returns the name of the last successful write by this producer.
        std::string get_last_log_file_name() const {
            const std::string path = get_last_log_file_path();
            return path.empty() ? std::string() : get_file_name(path);
        }

        /// \brief Waits for writes or discards and returns an empty path before the first success.
        std::string get_last_log_file_path() const {
            std::shared_ptr<ThreadLogInfo> info;
            {
                std::lock_guard<std::mutex> lock(m_thread_log_info_mutex);
                const auto it = m_thread_log_info.find(std::this_thread::get_id());
                if (it == m_thread_log_info.end() || !it->second || it->second->retired()) return {};
                info = it->second;
                info->bind_producer();
            }
            std::unique_lock<std::mutex> lock(info->mutex);
            info->done.wait(lock, [&info]() { return info->pending == 0; });
            return info->last_file_path;
        }

        /// \brief Retrieves the timestamp of the last log.
        /// \return The timestamp of the last log in milliseconds.
        int64_t get_last_log_ts() const {
            return m_last_log_ts;
        }

        /// \brief Retrieves the time elapsed since the last log.
        /// \return The time in milliseconds since the last log was written.
        int64_t get_time_since_last_log() const {
            return LOGIT_MONOTONIC_MS() - m_last_log_mono_ts;
        }

    public:
        /// \brief Lists persisted log files owned by this backend.
        /// \return Persisted unique-log files sorted newest-first.
        std::vector<LogFileInfo> list_log_files() const override {
            const std::string directory = get_directory_path();
            std::vector<LogFileInfo> files;

#           if __cplusplus >= 201703L
#               if defined(_WIN32)
            fs::path dir_path = fs::u8path(directory);
#               else
            fs::path dir_path(directory);
#               endif
            if (!fs::exists(dir_path) || !fs::is_directory(dir_path)) {
                return files;
            }

            for (const auto& entry : fs::directory_iterator(dir_path)) {
                if (!fs::is_regular_file(entry.status())) continue;
#               if defined(_WIN32)
                const std::string file_path = entry.path().u8string();
#               else
                const std::string file_path = entry.path().string();
#               endif
                LogFileInfo info;
                if (try_make_log_file_info(file_path, info)) {
                    files.push_back(info);
                }
            }
#           else
            const std::vector<std::string> file_list = get_list_files(directory);
            for (size_t i = 0; i < file_list.size(); ++i) {
                LogFileInfo info;
                if (try_make_log_file_info(file_list[i], info)) {
                    files.push_back(info);
                }
            }
#           endif

            std::sort(files.begin(), files.end(), [this](const LogFileInfo& lhs, const LogFileInfo& rhs) {
                const UniqueFileSortKey lhs_key = make_file_sort_key(lhs);
                const UniqueFileSortKey rhs_key = make_file_sort_key(rhs);
                if (lhs_key.timestamp_prefix != rhs_key.timestamp_prefix) {
                    return lhs_key.timestamp_prefix > rhs_key.timestamp_prefix;
                }
                if (lhs_key.artifact_name == rhs_key.artifact_name &&
                    lhs.is_compressed != rhs.is_compressed) {
                    return !lhs.is_compressed && rhs.is_compressed;
                }
                if (lhs_key.artifact_name != rhs_key.artifact_name) {
                    return lhs_key.artifact_name > rhs_key.artifact_name;
                }
                return normalize_path_separators(lhs.path) > normalize_path_separators(rhs.path);
            });
            return files;
        }

        /// \brief Reads one persisted log file owned by this backend.
        /// \param path Full path returned by `list_log_files()`.
        /// \return Read result. Rotated `.gz` and `.zst` files are decompressed
        /// when the corresponding feature is enabled.
        LogFileReadResult read_log_file(const std::string& path) const override {
            const std::vector<LogFileInfo> files = list_log_files();
            for (size_t i = 0; i < files.size(); ++i) {
                if (same_path(files[i].path, path)) {
                    return read_log_file_from_info(files[i]);
                }
            }

            LogFileReadResult result;
            result.file.path = path;
            result.file.name = get_file_name(path);
            result.ok = false;
            return result;
        }

        /// \brief Reads several persisted log files owned by this backend.
        /// \param paths Full paths returned by `list_log_files()`.
        /// \return Per-file results in the same order as the request.
        std::vector<LogFileReadResult> read_log_files(const std::vector<std::string>& paths) const override {
            const std::vector<LogFileInfo> files = list_log_files();
            std::vector<LogFileReadResult> results;
            results.reserve(paths.size());

            for (size_t i = 0; i < paths.size(); ++i) {
                bool found = false;
                for (size_t j = 0; j < files.size(); ++j) {
                    if (same_path(files[j].path, paths[i])) {
                        results.push_back(read_log_file_from_info(files[j]));
                        found = true;
                        break;
                    }
                }

                if (!found) {
                    LogFileReadResult result;
                    result.file.path = paths[i];
                    result.file.name = get_file_name(paths[i]);
                    result.ok = false;
                    results.push_back(result);
                }
            }

            return results;
        }


    }; // UniqueFileLogger

#endif // defined(__EMSCRIPTEN__)

}; // namespace logit

#endif // LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_LOGGERS_UNIQUEFILELOGGER_HPP_INCLUDED
