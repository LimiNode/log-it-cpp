#pragma once
#ifndef LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_LOGGERS_FILELOGGER_HPP_INCLUDED
#define LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_LOGGERS_FILELOGGER_HPP_INCLUDED

/// \file FileLogger.hpp
/// \brief File logger implementation that outputs logs to files with rotation and deletion of old logs.

#include "ILogger.hpp"
#include <iostream>
#include <fstream>
#include <mutex>
#include <atomic>
#include <queue>
#include <functional>
#include <utility>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <memory>
#include <sstream>
#include <limits>
#include <iomanip>
#include <regex>
#include <time_shield/text/time_parser.hpp>

namespace logit {

#if defined(__EMSCRIPTEN__)

    class FileLogger : public ILogger {
    public:
        struct Config {
            std::string directory        = "logs";
            bool        async            = false;
            int         auto_delete_days = 30;
            uint64_t    max_file_size_bytes = 0;
            uint32_t    max_rotated_files   = 0;
            CompressType compress       = CompressType::NONE;
            int         compress_level  = 1;
            bool        compress_async  = true;
            std::string external_cmd;
            RotationNaming naming      = RotationNaming::Sequence;
            uint32_t    seq_width       = 3;
            bool        use_dedicated_executor = false;
            std::size_t queue_capacity = 0;
            QueuePolicy queue_policy = QueuePolicy::Block;
        };

        FileLogger() { warn(); }
        FileLogger(const Config&) { warn(); }
        FileLogger(const std::string&, const bool& = true, const int& = 30,
                    const uint64_t& = 0, const uint32_t& = 0) { warn(); }
        FileLogger(const std::string&, const bool&, const int&, bool, std::size_t,
                   QueuePolicy) { warn(); }
        FileLogger(const std::string&, const bool&, const int&, uint64_t, uint32_t,
                   bool, std::size_t, QueuePolicy) { warn(); }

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
                std::cerr << "FileLogger is not supported under Emscripten" << std::endl;
            }
        }
        std::atomic<int> m_log_level = ATOMIC_VAR_INIT(static_cast<int>(LogLevel::LOG_LVL_TRACE));
    };

#else

    /// \class FileLogger
    /// \ingroup LogBackends
    /// \brief Logs messages to files with date-based rotation and automatic deletion of old logs.
    ///
    /// This logger writes logs to files organized by date. It supports asynchronous logging
    /// and manages old files based on a configurable retention period.
    ///
    /// **Key Features:**
    /// - Date-based file rotation.
    /// - Automatic cleanup of old files.
    /// - Synchronous or asynchronous operation.
    class FileLogger : public ILogger {
    public:

        /// \struct Config
        /// \brief Configuration for the file logger.
        struct Config {
            std::string directory        = "logs"; ///< Directory where log files are stored.
            bool        async            = true;   ///< Flag indicating whether logging should be asynchronous.
            int         auto_delete_days = 30;     ///< Number of days after which old log files are deleted.
            uint64_t    max_file_size_bytes = 0;   ///< Max size for log file before rotation (0 = off).
            uint32_t    max_rotated_files   = 0;   ///< Number of rotated files to keep (0 = unlimited).
            CompressType compress       = CompressType::NONE; ///< Compression algorithm for rotated files.
            int         compress_level  = 1;       ///< Compression level.
            bool        compress_async  = true;    ///< Run compression in background thread.
            std::string external_cmd;             ///< External command template.
            RotationNaming naming      = RotationNaming::Sequence; ///< Naming policy for rotated files.
            uint32_t    seq_width       = 3;       ///< Width of sequence index.
            bool        use_dedicated_executor = false; ///< Use a dedicated executor instead of the global TaskExecutor; native builds create one worker thread per logger.
            std::size_t queue_capacity = 0;       ///< Maximum queue size for the dedicated executor (0 = unlimited).
            QueuePolicy queue_policy = QueuePolicy::Block; ///< Overflow policy for the dedicated executor.
        };

        /// \brief Default constructor that uses default configuration.
        FileLogger() {
            start_logging();
        }

        /// \brief Constructor with custom configuration.
        /// \param config The configuration for the logger.
        FileLogger(const Config& config) : m_config(config) {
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
        FileLogger(
                const std::string& directory,
                const bool& async = true,
                const int& auto_delete_days = 30) {
            m_config.directory = directory;
            m_config.async = async;
            m_config.auto_delete_days = auto_delete_days;
            start_logging();
        }

        /// \brief Constructor with directory, async flag, and dedicated executor options.
        FileLogger(
                const std::string& directory,
                const bool& async,
                const int& auto_delete_days,
                bool use_dedicated_executor,
                std::size_t queue_capacity,
                QueuePolicy queue_policy)
            : FileLogger(make_config(
                    directory,
                    async,
                    auto_delete_days,
                    0,
                    0,
                    use_dedicated_executor,
                    queue_capacity,
                    queue_policy)) {}

        /// \brief Constructor with directory, size-based rotation and additional options.
        FileLogger(
                const std::string& directory,
                const bool& async,
                const int& auto_delete_days,
                uint64_t max_file_size_bytes,
                uint32_t max_rotated_files) {
            m_config.directory = directory;
            m_config.async = async;
            m_config.auto_delete_days = auto_delete_days;
            m_config.max_file_size_bytes = max_file_size_bytes;
            m_config.max_rotated_files = max_rotated_files;
            start_logging();
        }

        /// \brief Constructor with directory, rotation, and dedicated executor options.
        FileLogger(
                const std::string& directory,
                const bool& async,
                const int& auto_delete_days,
                uint64_t max_file_size_bytes,
                uint32_t max_rotated_files,
                bool use_dedicated_executor,
                std::size_t queue_capacity,
                QueuePolicy queue_policy)
            : FileLogger(make_config(
                    directory,
                    async,
                    auto_delete_days,
                    max_file_size_bytes,
                    max_rotated_files,
                    use_dedicated_executor,
                    queue_capacity,
                    queue_policy)) {}

        /// \brief Destructor to stop logging and close file.
        virtual ~FileLogger() {
            shutdown();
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

                drain_locked(false);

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

            std::lock_guard<std::mutex> lock(m_mutex);

            m_config.queue_capacity = queue_capacity;
            m_config.queue_policy = queue_policy;

            if (!m_executor) {
                return false;
            }

            m_executor->set_max_queue_size(queue_capacity);
            m_executor->set_queue_policy(queue_policy);
            return true;
        }

        /// \brief Logs a message to a file with thread safety.
        ///
        /// If asynchronous logging is enabled, the message is added to the task queue;
        /// otherwise, it is logged directly.
        ///
        /// \param record The log record containing log information.
        /// \param message The formatted log message.
        void log(const LogRecord& record, const std::string& message) override {
            std::lock_guard<std::mutex> lifecycle_lock(m_lifecycle_mutex);
            if (m_shutdown.load(std::memory_order_acquire)) return;
            m_last_log_ts = record.timestamp_ms;
            m_last_log_mono_ts = LOGIT_MONOTONIC_MS();
            if (!m_config.async) {
                std::lock_guard<std::mutex> lock(m_mutex);
                try {
                    write_log(message, record.timestamp_ms);
                } catch (const std::exception& e) {
                    std::cerr << "Log error: " << e.what() << std::endl;
                }
                return;
            }
            auto timestamp_ms = record.timestamp_ms;
            if (m_executor) {
                m_executor->add_task([this, message, timestamp_ms]() {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    try {
                        write_log(message, timestamp_ms);
                    } catch (const std::exception& e) {
                        std::cerr << "Log async log error: " << e.what() << std::endl;
                    }
                });
            } else {
                detail::TaskExecutor::get_instance().add_task([this, message, timestamp_ms]() {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    try {
                        write_log(message, timestamp_ms);
                    } catch (const std::exception& e) {
                        std::cerr << "Log async log error: " << e.what() << std::endl;
                    }
                });
            }
        }

        /// \brief Retrieves a string parameter from the logger.
        /// \param param The parameter type to retrieve.
        /// \return A string representing the requested parameter.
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
        /// \param param The parameter type to retrieve.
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
        /// \param param The parameter type to retrieve.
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

        /// \brief Lists persisted log files owned by this backend.
        /// \return Persisted log files sorted newest-first.
        std::vector<LogFileInfo> list_log_files() const override {
            const std::string directory = get_directory_path();
            const std::string current_file_path = get_last_log_file_path();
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
                if (try_make_log_file_info(file_path, current_file_path, info)) {
                    files.push_back(info);
                }
            }
#           else
            const std::vector<std::string> file_list = get_list_files(directory);
            for (size_t i = 0; i < file_list.size(); ++i) {
                LogFileInfo info;
                if (try_make_log_file_info(file_list[i], current_file_path, info)) {
                    files.push_back(info);
                }
            }
#           endif

            sort_log_files_newest_first(files);
            return files;
        }

        /// \brief Reads one persisted log file owned by this backend.
        /// \details This API reads only the already persisted file contents and
        /// does not wait for pending async writes.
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

        /// \brief Clears managed log files and reopens the current log file.
        LogClearResult clear_logs(const LogClearOptions& options = LogClearOptions()) override {
            (void)options;
            std::lock_guard<std::mutex> lifecycle_lock(m_lifecycle_mutex);
            LogClearResult result;
            if (m_shutdown.load(std::memory_order_acquire)) {
                result.ok = false;
                result.status = LogClearStatus::Failed;
                result.message = "FileLogger is shut down";
                return result;
            }

            try {
                drain_locked(false);
                std::lock_guard<std::mutex> lock(m_mutex);
                const std::vector<LogFileInfo> files = list_log_files();
                if (m_file.is_open()) {
                    m_file.flush();
                    m_file.close();
                }
                for (size_t i = 0; i < files.size(); ++i) {
                    if (remove_file_path(files[i].path)) {
                        ++result.cleared_records;
                    }
                }
                m_current_file_size = 0;
                m_recent_rotations.clear();
                m_last_log_ts.store(0, std::memory_order_release);
                m_last_log_mono_ts.store(0, std::memory_order_release);
                open_log_file(get_current_utc_date_ts());
                result.ok = true;
                result.status = LogClearStatus::Cleared;
                result.message = "cleared";
            } catch (const std::exception& e) {
                result.ok = false;
                result.status = LogClearStatus::Failed;
                result.message = std::string("FileLogger clear error: ") + e.what();
            } catch (...) {
                result.ok = false;
                result.status = LogClearStatus::Failed;
                result.message = "FileLogger clear error";
            }
            return result;
        }

        /// \brief Flushes accepted records and waits for pending compression.
        void wait() override {
            std::lock_guard<std::mutex> lifecycle_lock(m_lifecycle_mutex);
            if (!m_shutdown.load(std::memory_order_acquire)) drain_locked(false);
        }

        /// \brief Drains and closes the stream even if the registry retains this object.
        void shutdown() override {
            std::lock_guard<std::mutex> lifecycle_lock(m_lifecycle_mutex);
            if (m_shutdown.exchange(true, std::memory_order_acq_rel)) return;
            drain_locked(true);
        }

    private:
        // Caller prevents new submissions. Never wait for writes under m_mutex.
        void drain_locked(bool stop) {
            if (m_executor) {
                if (stop) m_executor->shutdown();
                else m_executor->wait();
            } else if (m_config.async) {
                detail::TaskExecutor::get_instance().wait();
            }
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_file.is_open()) {
                if (stop) m_file.close();
                else m_file.flush();
            }
            if (m_compressor) {
                if (stop) m_compressor.reset();
                else m_compressor->wait();
            }
        }

        mutable std::mutex m_mutex;    ///< Mutex to protect file operations.
        std::mutex         m_lifecycle_mutex; ///< Serializes direct log() calls with shutdown().
        Config             m_config;   ///< Configuration for the file logger.
        mutable std::ofstream m_file;     ///< Output file stream for logging.
        mutable std::mutex m_file_path_mutex; ///< Mutex to protect file path operations.
        std::string        m_file_path; ///< Path of the currently open log file.
        std::string        m_file_name; ///< Name of the currently open log file.
        int64_t            m_current_date_ts = 0; ///< Timestamp of the current log file's date.
        uint64_t           m_current_file_size = 0; ///< Current size of the log file.
        std::vector<std::string> m_recent_rotations; ///< Bounded identities rotated during the current effective day.
        std::unique_ptr<detail::CompressionWorker> m_compressor; ///< Background compressor.
        std::unique_ptr<detail::SingleThreadExecutor> m_executor; ///< Dedicated executor (null = use global).
        std::atomic<int64_t> m_last_log_ts = ATOMIC_VAR_INIT(0); ///< Timestamp of the last log.
        std::atomic<int64_t> m_last_log_mono_ts = ATOMIC_VAR_INIT(0); ///< Timestamp of the last log.
        std::atomic<int>   m_log_level = ATOMIC_VAR_INIT(static_cast<int>(LogLevel::LOG_LVL_TRACE));
        std::atomic<bool>  m_shutdown = ATOMIC_VAR_INIT(false);

        static Config make_config(
                const std::string& directory,
                bool async,
                int auto_delete_days,
                uint64_t max_file_size_bytes,
                uint32_t max_rotated_files,
                bool use_dedicated_executor,
                std::size_t queue_capacity,
                QueuePolicy queue_policy) {
            Config config;
            config.directory = directory;
            config.async = async;
            config.auto_delete_days = auto_delete_days;
            config.max_file_size_bytes = max_file_size_bytes;
            config.max_rotated_files = max_rotated_files;
            config.use_dedicated_executor = use_dedicated_executor;
            config.queue_capacity = queue_capacity;
            config.queue_policy = queue_policy;
            return config;
        }

        /// \brief Starts the logging process by initializing the file and directory.
        void start_logging() {
            // I/O streams (e.g., std::cin, std::cout, std::cerr) may be closed before the program exits.
            // In this case, calls to functions that use I/O streams (for example, the std::regex constructor)
            // can lead to undesirable behavior such as hangs or segmentation faults.
            is_valid_log_filename("2024-01-01.log");
            std::lock_guard<std::mutex> lock(m_mutex);
            try {
                initialize_directory();
                open_log_file(get_current_utc_date_ts());
                remove_old_logs();
            } catch (const std::exception& e) {
                std::cerr << "Initialization error: " << e.what() << std::endl;
            }
        }

        /// \brief Initializes the logging directory.
        void initialize_directory() {
            create_directories(get_directory_path());
        }

        /// \brief Gets the full path to the logging directory.
        /// \return The path to the logging directory.
        std::string get_directory_path() const {
#           if defined(_WIN32)
            std::string path = get_exec_dir() + "\\" + m_config.directory;
#           else
            std::string path = get_exec_dir() + "/" + m_config.directory;
#           endif
            // Directory iterators return parent paths without a trailing separator.
            while (path.size() > 1 && (path.back() == '/' || path.back() == '\\')) path.pop_back();
            return path;
        }

        /// \brief Opens a new log file based on the provided date timestamp.
        /// \param date_ts The timestamp representing the date for the log file.
        void open_log_file(const int64_t& date_ts) {
            if (m_file.is_open()) {
                m_file.close();
            }
            if (m_current_date_ts != date_ts) m_recent_rotations.clear();
            m_current_date_ts = date_ts;
            std::unique_lock<std::mutex> lock(m_file_path_mutex);
            m_file_path = create_file_path(date_ts);
            m_file_name = get_file_name(m_file_path);
            lock.unlock();
#           if defined(_WIN32)
            m_file.open(utf8_to_ansi(m_file_path), std::ios_base::app);
#           else
            m_file.open(m_file_path, std::ios_base::app);
#           endif
            if (!m_file.is_open()) {
                throw std::runtime_error("Failed to open log file: " + m_file_path);
            }
            m_file.seekp(0, std::ios::end);
            m_current_file_size = static_cast<uint64_t>(m_file.tellp());
        }

        /// \brief Creates a file path for the log file based on the date timestamp.
        /// \param date_ts The timestamp representing the date for the log file.
        /// \return The path to the log file.
        std::string create_file_path(int64_t date_ts) const {
            std::string date_str = time_shield::to_iso8601_date(date_ts);
            return get_directory_path() + "/" + date_str + ".log";
        }

        bool try_make_log_file_info(
                const std::string& file_path,
                const std::string& current_file_path,
                LogFileInfo& info) const {
            if (!is_direct_child_path(file_path, get_directory_path())) {
                return false;
            }

            const std::string filename = get_file_name(file_path);
            if (!is_valid_log_filename(filename)) {
                return false;
            }

            info.is_current = same_path(file_path, current_file_path);
            info.path = info.is_current ? current_file_path : file_path;
            info.name = filename;
            info.day_start_ms = time_shield::sec_to_ms(get_date_ts_from_filename(filename));
            info.is_compressed = is_compressed_log_filename(filename);
            return true;
        }

        LogFileReadResult read_log_file_from_info(const LogFileInfo& info) const {
            LogFileReadResult result;
            result.file = info;

            if (info.is_current) {
                std::lock_guard<std::mutex> lock(m_mutex);
                if (m_file.is_open()) {
                    m_file.flush();
                }
            }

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

        void sort_log_files_newest_first(std::vector<LogFileInfo>& files) const {
            std::sort(files.begin(), files.end(), [this](const LogFileInfo& lhs, const LogFileInfo& rhs) {
                if (lhs.day_start_ms != rhs.day_start_ms) {
                    return lhs.day_start_ms > rhs.day_start_ms;
                }
                if (lhs.is_current != rhs.is_current) {
                    return lhs.is_current && !rhs.is_current;
                }
                const FileSortKey lhs_key = make_file_sort_key(lhs);
                const FileSortKey rhs_key = make_file_sort_key(rhs);
                if (lhs_key.kind_rank != rhs_key.kind_rank) {
                    return lhs_key.kind_rank > rhs_key.kind_rank;
                }
                if (lhs_key.primary != rhs_key.primary) {
                    return lhs_key.primary > rhs_key.primary;
                }
                if (lhs_key.secondary != rhs_key.secondary) {
                    return lhs_key.secondary > rhs_key.secondary;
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
        }

        struct FileSortKey {
            int         kind_rank = 0;
            long long   primary = 0;
            long long   secondary = 0;
            std::string artifact_name;
        };

        static FileSortKey make_file_sort_key(const LogFileInfo& info) {
            FileSortKey key;
            key.artifact_name = strip_compression_suffix_impl(info.name);
            const std::string& plain_name = key.artifact_name;

            if (plain_name.size() > 15 && plain_name[10] == '_') {
                key.kind_rank = 2;
                const std::string rest = plain_name.substr(11, plain_name.size() - 15);
                const size_t dot = rest.find('.');
                const std::string time_part = dot == std::string::npos ? rest : rest.substr(0, dot);
                key.primary = std::strtoll(time_part.c_str(), nullptr, 10);
                if (dot != std::string::npos) {
                    key.secondary = std::strtoll(rest.substr(dot + 1).c_str(), nullptr, 10);
                }
                return key;
            }

            if (plain_name.size() > 15 && plain_name[10] == '.') {
                key.kind_rank = 1;
                key.primary = std::strtoll(
                    plain_name.substr(11, plain_name.size() - 15).c_str(),
                    nullptr,
                    10);
            }
            return key;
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

        bool is_compressed_log_filename(const std::string& filename) const {
            return ends_with(filename, ".gz") || ends_with(filename, ".zst");
        }

        std::string strip_compression_suffix(const std::string& filename) const {
            return strip_compression_suffix_impl(filename);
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

        bool ends_with(const std::string& value, const std::string& suffix) const {
            return ends_with_impl(value, suffix);
        }

        static bool ends_with_impl(const std::string& value, const std::string& suffix) {
            return value.size() >= suffix.size() &&
                   value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
        }

        /// \brief Writes a log message to the file.
        /// \param message The log message to write.
        /// \param timestamp_ms The timestamp of the log message in milliseconds.
        void write_log(const std::string& message, const int64_t& timestamp_ms) {
            const int64_t message_date_ts = time_shield::start_of_day(time_shield::ms_to_sec(timestamp_ms));
            if (message_date_ts != m_current_date_ts || !m_file.is_open()) {
                if (m_compressor) m_compressor->wait();
                open_log_file(message_date_ts);
            }
            if (m_config.max_file_size_bytes > 0) {
                const uint64_t add = static_cast<uint64_t>(message.size() + 1);
                if (m_current_file_size && m_current_file_size + add > m_config.max_file_size_bytes) {
                    rotate_current_file();
                }
            }
            if (m_file.is_open()) {
                m_file << message << '\n';
                m_current_file_size += static_cast<uint64_t>(message.size() + 1);
            }
            remove_old_logs();
        }

        void rotate_current_file() {
            // Complete the previous rotation before inspecting names or expiring
            // files. The new job can still run concurrently with normal writes.
            if (m_compressor) m_compressor->wait();
            const std::string base = time_shield::to_iso8601_date(m_current_date_ts);
            auto history = FileLogger::list_log_files();
            const std::string rotated_str = make_rotated_name(base, history);
            if (m_file.is_open()) m_file.close();
#           if __cplusplus >= 201703L
            std::error_code ec;
            fs::rename(fs::u8path(m_file_path), fs::u8path(rotated_str), ec);
            const bool renamed = !ec;
#           elif defined(_WIN32)
            const bool renamed = std::rename(utf8_to_ansi(m_file_path).c_str(),
                                             utf8_to_ansi(rotated_str).c_str()) == 0;
#           else
            const bool renamed = std::rename(m_file_path.c_str(), rotated_str.c_str()) == 0;
#           endif
            open_log_file(m_current_date_ts);
            if (!renamed) {
                // Keep appending to the original file and retry on the next write.
                std::cerr << "Failed to rotate log file: " << m_file_path << std::endl;
                return;
            }
            if (m_config.max_rotated_files > 0) {
                enforce_rotation_retention(base, history, get_file_name(rotated_str));
            }

            if (m_config.compress != CompressType::NONE) {
                if (m_config.compress_async) {
                    if (!m_compressor) {
                        m_compressor.reset(new detail::CompressionWorker(
                            m_config.compress, m_config.compress_level, m_config.external_cmd));
                    }
                    m_compressor->enqueue(rotated_str);
                } else {
                    detail::compress_file(m_config.compress, rotated_str, m_config.compress_level, m_config.external_cmd);
                }
            }
        }

        // Known rotations take priority over pre-existing mixed naming policies.
        // Keep the reader's deterministic order for history whose age is unknown.
        void enforce_rotation_retention(const std::string& base, std::vector<LogFileInfo>& history,
                                        const std::string& latest) {
            m_recent_rotations.push_back(latest);
            if (m_recent_rotations.size() > m_config.max_rotated_files) {
                m_recent_rotations.erase(m_recent_rotations.begin());
            }
            std::stable_partition(history.begin(), history.end(), [this](const LogFileInfo& file) {
                const std::string artifact = strip_compression_suffix(file.name);
                return std::find(m_recent_rotations.begin(), m_recent_rotations.end(), artifact) !=
                       m_recent_rotations.end();
            });
            std::string previous;
            std::size_t count = 1;
            for (const auto& file : history) {
                if (file.name.compare(0, base.size(), base) != 0) continue;
                const auto key = make_file_sort_key(file);
                if (key.kind_rank == 0) continue;
                if (key.artifact_name != previous) {
                    previous = key.artifact_name;
                    ++count;
                }
                if (count > m_config.max_rotated_files) remove_file_path(file.path);
            }
        }

        // Do not fill holes left by retention: lower numbers are older, even
        // when starting a new process or switching compression codecs.
        std::string make_rotated_name(const std::string& base, const std::vector<LogFileInfo>& history) const {
            const bool sequence = m_config.naming == RotationNaming::Sequence;
            const std::string prefix = sequence ? base : timestamp_prefix(base);
            long long last = sequence ? 0 : -1;
            for (const auto& file : history) {
                if (file.name.compare(0, prefix.size(), prefix) != 0 ||
                    file.name[prefix.size()] != '.') continue;
                const auto key = make_file_sort_key(file);
                if (key.kind_rank != (sequence ? 1 : 2)) continue;
                last = (std::max)(last, sequence ? key.primary : key.secondary);
            }
            if (last == (std::numeric_limits<long long>::max)()) {
                throw std::overflow_error("Rotation index exhausted");
            }
            std::ostringstream name;
            name << get_directory_path() << "/" << prefix;
            if (last >= 0) {
                name << '.';
                if (sequence) name << std::setw(m_config.seq_width) << std::setfill('0');
                name << last + 1;
            }
            return name.str() + ".log";
        }

        std::string timestamp_prefix(const std::string& base) const {
            int64_t ts_ms = LOGIT_CURRENT_TIMESTAMP_MS();
            time_t sec = static_cast<time_t>(time_shield::ms_to_sec(ts_ms));
            std::tm tm{};
#           if defined(_WIN32)
            gmtime_s(&tm, &sec);
#           else
            gmtime_r(&sec, &tm);
#           endif
            char buf[32];
            std::strftime(buf, sizeof(buf), "%H%M%S", &tm);
            std::string timepart(buf);
            if (m_config.naming == RotationNaming::TimestampMs) {
                char msbuf[4];
                const unsigned millis = static_cast<unsigned>((ts_ms % 1000 + 1000) % 1000);
                std::snprintf(msbuf, sizeof(msbuf), "%03u", millis);
                timepart += msbuf;
            }
            return base + "_" + timepart;
        }

        /// \brief Removes old log files based on the auto-delete days configuration.
        void remove_old_logs() {
            const int64_t threshold_ts = m_current_date_ts - (time_shield::SEC_PER_DAY * m_config.auto_delete_days);
#           if __cplusplus >= 201703L
#           ifdef _WIN32
            fs::path dir_path = fs::u8path(get_directory_path());
#           else
            fs::path dir_path(get_directory_path());
#           endif

            if (!fs::exists(dir_path) ||
                !fs::is_directory(dir_path)) {
                return;
            }

            for (const auto& entry : fs::directory_iterator(dir_path)) {
                if (!fs::is_regular_file(entry.status())) continue;
                std::string filename = entry.path().filename().string();
                if (is_valid_log_filename(filename)) {
                    const int64_t file_date_ts = get_date_ts_from_filename(filename);
                    if (file_date_ts < threshold_ts) {
                        fs::remove(entry.path());
                    }
                }
            }
#           else
            const std::string directory = get_directory_path();
            const auto file_list = get_list_files(directory);
            for (const auto& file_path : file_list) {
                if (!is_direct_child_path(file_path, directory)) continue;
                // Extract the file name
                std::string filename = file_path.substr(file_path.find_last_of("/\\") + 1);
                if (is_valid_log_filename(filename)) {
                    const int64_t file_date_ts = get_date_ts_from_filename(filename);
                    if (file_date_ts < threshold_ts) {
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
            const std::string plain_name = strip_compression_suffix(filename);
            // Pending writes can outlive static destructors before the registry's
            // exit hook drains them. Keep these shared matchers alive until exit.
            static const std::regex* const current_pattern =
                new const std::regex(R"(^\d{4}-\d{2}-\d{2}\.log$)");
            static const std::regex* const sequence_pattern =
                new const std::regex(R"(^\d{4}-\d{2}-\d{2}\.\d+\.log$)");
            static const std::regex* const timestamp_pattern =
                new const std::regex(R"(^\d{4}-\d{2}-\d{2}_\d{6}(\d{3})?(\.\d+)?\.log$)");
            return std::regex_match(plain_name, *current_pattern) ||
                   std::regex_match(plain_name, *sequence_pattern) ||
                   std::regex_match(plain_name, *timestamp_pattern);
        }

        /// \brief Extracts the date timestamp from the log filename.
        /// \param filename The filename to extract the date from.
        /// \return The date timestamp.
        int64_t get_date_ts_from_filename(const std::string& filename) const {
            return time_shield::ts(filename.substr(0, 10));
        }

        /// \brief Gets the current UTC date timestamp in seconds.
        /// \return The current UTC date timestamp in seconds.
        int64_t get_current_utc_date_ts() const {
            return time_shield::start_of_day(time_shield::ms_to_sec(current_timestamp_ms()));
        }

        /// \brief Gets the current timestamp in milliseconds.
        /// \return The current timestamp in milliseconds.
        int64_t current_timestamp_ms() const {
            return LOGIT_CURRENT_TIMESTAMP_MS();
        }

        /// \brief Retrieves the last log file path.
        /// \return The last log file path.
        std::string get_last_log_file_path() const {
            std::lock_guard<std::mutex> lock(m_file_path_mutex);
            return m_file_path;
        }

        /// \brief Retrieves the last log file name.
        /// \return The last log file name.
        std::string get_last_log_file_name() const {
            std::lock_guard<std::mutex> lock(m_file_path_mutex);
            return m_file_name;
        }

        /// \brief Retrieves the timestamp of the last log.
        /// \return The last log timestamp.
        int64_t get_last_log_ts() const {
            return m_last_log_ts;
        }

        /// \brief Retrieves the time since the last log.
        /// \return The time in milliseconds since the last log.
        int64_t get_time_since_last_log() const {
            return LOGIT_MONOTONIC_MS() - m_last_log_mono_ts;
        }
    }; // FileLogger

#endif // defined(__EMSCRIPTEN__)

}; // namespace logit

#endif // LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_LOGGERS_FILELOGGER_HPP_INCLUDED
