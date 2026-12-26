#pragma once
#ifndef LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_LOGGERS_CONSOLELOGGER_HPP_INCLUDED
#define LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_LOGGERS_CONSOLELOGGER_HPP_INCLUDED

/// \file ConsoleLogger.hpp
/// \brief Console logger implementation that outputs logs to the console with color support.

#include "ILogger.hpp"
#include "ConsoleLogger/ConsoleStreamRoute.hpp"
#include <condition_variable>
#include <iostream>
#include <memory>
#include <vector>
#if defined(_WIN32)
#include <windows.h>
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#if defined(LOGIT_EM_BROWSER_COLORS)
EM_JS(void, log_ansi_js, (int lvl, const char* cmsg, const char* cdefcolor), {
  const msg = UTF8ToString(cmsg);
  const def = UTF8ToString(cdefcolor);
  const isNode = (typeof process !== 'undefined' && process.versions && process.versions.node);
  const fn = lvl >= 5 ? console.error : (lvl == 4 ? console.warn : console.log);
  if (isNode) { fn(msg); return; }
  const map = {30:"black",31:"darkred",32:"darkgreen",33:"olive",34:"darkblue",35:"purple",36:"teal",37:"lightgray",
               90:"gray",91:"red",92:"green",93:"yellow",94:"blue",95:"magenta",96:"cyan",97:"white"};
  const re = /\x1b\[(\d+)m/g;
  let last = 0, m, style = 'color:' + def;
  const fmt = [];
  const styles = [];
  while ((m = re.exec(msg)) !== null) {
    if (m.index > last) { fmt.push('%c' + msg.slice(last, m.index)); styles.push(style); }
    style = 'color:' + (map[m[1]] || def);
    last = re.lastIndex;
  }
  if (last < msg.length) { fmt.push('%c' + msg.slice(last)); styles.push(style); }
  fn(fmt.join(''), ...styles);
});
#else
EM_JS(void, log_level, (int lvl, const char* msg), {
  const s = UTF8ToString(msg);
  const fn = lvl >= 5 ? console.error : (lvl == 4 ? console.warn : console.log);
  fn(s);
});
#endif
#endif
#include <mutex>
#include <atomic>

namespace logit {

    /// \class ConsoleLogger
    /// \ingroup LogBackends
    /// \brief Outputs log messages to the console with optional ANSI color support.
    ///
    /// This logger supports synchronous and asynchronous logging. It also handles
    /// platform-specific differences in handling colored console output.
    ///
    /// **Key Features:**
    /// - Cross-platform color support (ANSI on Linux/macOS, Windows-specific handling).
    /// - Thread-safe logging.
    /// - Synchronous or asynchronous operation.
    /// - Configurable output stream: defaults to `std::cout`; can be redirected to
    ///   any `std::ostream&` (e.g. `std::cerr`, a file stream). The lifetime of the
    ///   target stream is owned by the caller. Keep replaced routes alive through
    ///   the next wait() or shutdown() since queued writes retain their original target.
    /// - Optional level-based routing via `Config::routes`: maps log level ranges
    ///   to specific streams so diagnostics can be split from regular output.
    ///   When `routes` is empty, every record is written to the primary stream.
    ///   ANSI/Windows color support is preserved for `std::cout` and `std::cerr`;
    ///   for any other stream, colors are disabled.
    class ConsoleLogger : public ILogger {
    public:

        /// \struct Config
        /// \brief Configuration for the console logger.
        struct Config {
            TextColor default_color = LOGIT_DEFAULT_COLOR; ///< Default text color for console output.
#ifdef __EMSCRIPTEN__
            bool async = false; ///< Async logging disabled under Emscripten.
#else
            bool async = true;  ///< Flag indicating whether logging should be asynchronous.
#endif
            bool use_dedicated_executor = false; ///< Use a dedicated executor instead of the global TaskExecutor; native builds create one worker thread per logger.
            std::size_t queue_capacity = 0;       ///< Maximum queue size for the dedicated executor (0 = unlimited).
            QueuePolicy queue_policy = QueuePolicy::Block; ///< Overflow policy for the dedicated executor.
            /// \brief Optional level-based stream routing.
            /// \details When non-empty, the first matching route (inclusive range
            /// `[min_level, max_level]`) wins. Falls back to the primary stream when
            /// no route matches. Empty by default, preserving the historical single-stream behavior.
            std::vector<ConsoleStreamRoute> routes;
        };

        /// \brief Default constructor that uses default configuration and std::cout.
        ConsoleLogger() : m_stream(&std::cout) {
            reset_color();
        }

        /// \brief Constructor with custom configuration and the default std::cout stream.
        /// \param config The configuration for the logger.
        ConsoleLogger(const Config& config)
            : ConsoleLogger(std::cout, config) {}

        /// \brief Constructor with a custom primary output stream and default config.
        /// \param stream Output stream to write records to. Lifetime is owned by the caller.
        explicit ConsoleLogger(std::ostream& stream)
            : m_stream(&stream) {
            reset_color();
        }

        /// \brief Constructor with a custom primary output stream and configuration.
        /// \param stream Output stream to write records to. Lifetime is owned by the caller.
        /// \param config The configuration for the logger.
        ConsoleLogger(std::ostream& stream, const Config& config)
            : m_config(config), m_stream(&stream) {
            reset_color();
            if (m_config.async && m_config.use_dedicated_executor) {
                m_executor.reset(new detail::SingleThreadExecutor());
                configure_executor(m_executor, m_config);
            }
        }

        /// \brief Constructor with asynchronous flag and std::cout.
        /// \param async Boolean flag for asynchronous logging.
        ConsoleLogger(const bool async) : m_stream(&std::cout) {
            m_config.async = async;
            reset_color();
        }

        /// \brief Constructor with asynchronous flag and a custom primary output stream.
        /// \param stream Output stream to write records to. Lifetime is owned by the caller.
        /// \param async Boolean flag for asynchronous logging.
        ConsoleLogger(std::ostream& stream, const bool async) : m_stream(&stream) {
            m_config.async = async;
            reset_color();
        }

        /// \brief Constructor with asynchronous and dedicated executor options.
        ConsoleLogger(
                bool async,
                bool use_dedicated_executor,
                std::size_t queue_capacity = 0,
                QueuePolicy queue_policy = QueuePolicy::Block)
            : ConsoleLogger(make_config(
                    async,
                    use_dedicated_executor,
                    queue_capacity,
                    queue_policy)) {}

        /// \brief Constructor with a custom primary output stream, async mode, and executor options.
        ConsoleLogger(
                std::ostream& stream,
                bool async,
                bool use_dedicated_executor,
                std::size_t queue_capacity = 0,
                QueuePolicy queue_policy = QueuePolicy::Block)
            : ConsoleLogger(stream, make_config(
                    async,
                    use_dedicated_executor,
                    queue_capacity,
                    queue_policy)) {}

        virtual ~ConsoleLogger() {
            shutdown();
        }

        /// \brief Sets the logger configuration.
        /// This method sets the logger's configuration and ensures thread safety with a mutex lock.
        /// \param config The new configuration.
        void set_config(const Config& config) {
            std::shared_ptr<detail::SingleThreadExecutor> old_executor;
            {
                std::unique_lock<std::mutex> lock(m_mutex);
                if (m_shutdown.load(std::memory_order_acquire)) return;
                wait_for_pending_dispatches(lock);
                if (m_shutdown.load(std::memory_order_acquire)) return;
                m_config = config;
                if (m_config.async && m_config.use_dedicated_executor) {
                    if (!m_executor) {
                        m_executor.reset(new detail::SingleThreadExecutor());
                    }
                    configure_executor(m_executor, m_config);
                } else if (m_executor) {
                    old_executor.swap(m_executor);
                    // A concurrent drain must include this retiring executor.
                    ++m_pending_dispatches;
                }
            }
            if (old_executor) {
                PendingDispatch retiring(*this);
                old_executor->shutdown();
            }
        }

        /// \brief Gets the current logger configuration.
        /// Returns the logger's configuration with thread safety ensured.
        /// \return The current configuration.
        Config get_config() const {
            std::lock_guard<std::mutex> lock(m_mutex);
            return m_config;
        }

        /// \brief Logs a message to the console with thread safety.
        ///
        /// If asynchronous logging is enabled, the message is added to the task queue;
        /// otherwise, it is logged directly.
        ///
        /// \param record The log record containing log information.
        /// \param message The formatted log message.
        void log(const LogRecord& record, const std::string& message) override {
            if (m_shutdown.load(std::memory_order_acquire)) return;
            std::unique_lock<std::mutex> lock(m_mutex);
            if (m_shutdown.load(std::memory_order_acquire)) return;
            m_last_log_ts = record.timestamp_ms;
            const auto executor = m_executor;
            const bool async = m_config.async;
            const auto color = m_config.default_color;
#ifdef __EMSCRIPTEN__
            const int level = static_cast<int>(record.log_level);
            const auto write = [this, level, color](const std::string& text) {
                std::lock_guard<std::mutex> output_lock(m_output_mutex);
#   if defined(LOGIT_EM_BROWSER_COLORS)
                log_ansi_js(level, text.c_str(), text_color_to_css(color));
#   else
                (void)color;
                log_level(level, text.c_str());
#   endif
            };
#else
            std::ostream* const stream = select_stream_for(record.log_level);
            const auto write = [this, stream, color](const std::string& text) {
                std::lock_guard<std::mutex> output_lock(m_output_mutex);
                write_colored_message(*stream, text, color);
            };
#endif
            if (async && !executor) m_shared_pending = true;
            ++m_pending_dispatches;
            lock.unlock();

            PendingDispatch pending(*this);
            if (!async) {
                write(message);
                return;
            }
            // Only the executor's overflow policy may backpressure an async producer.
            auto task = [write, message]() { write(message); };
            if (executor) {
                executor->add_task(std::move(task));
            } else {
                detail::TaskExecutor::get_instance().add_task(std::move(task));
            }
        }

        /// \brief Retrieves a string parameter from the logger.
        ///
        /// This function does not return parameters related to file-based loggers, such as
        /// `LastFileName` and `LastFilePath`.
        ///
        /// \param param The parameter type to retrieve.
        /// \return A string representing the requested parameter, or an empty string if the parameter is unsupported.
        std::string get_string_param(const LoggerParam& param) const override {
            switch (param) {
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

        /// \brief Waits for all asynchronous tasks to complete.
        /// If asynchronous logging is enabled, waits for all pending log messages to be written.
        void wait() override {
            drain(false);
        }

        /// \brief Rejects new messages and drains writes from all previous configurations.
        void shutdown() override {
            m_shutdown.store(true, std::memory_order_release);
            drain(true);
        }

    private:
        mutable std::mutex m_mutex;    ///< Configuration and in-progress dispatches.
        std::mutex m_output_mutex;     ///< Serializes physical writes across executor changes.
        std::mutex m_drain_mutex;      ///< Serializes drain snapshots, never acquired by producers.
        bool m_shared_pending = false; ///< Shared work may survive a change to sync or dedicated mode.
        Config             m_config;    ///< Configuration for the console logger.
        std::ostream*      m_stream;    ///< Primary output stream; lifetime owned by the caller.
        std::atomic<int64_t> m_last_log_ts = ATOMIC_VAR_INIT(0);
        std::atomic<int>    m_log_level = ATOMIC_VAR_INIT(static_cast<int>(LogLevel::LOG_LVL_TRACE));
        std::atomic<bool> m_shutdown = ATOMIC_VAR_INIT(false);
        std::shared_ptr<detail::SingleThreadExecutor> m_executor;
        std::condition_variable m_dispatch_cv;
        std::size_t m_pending_dispatches = 0;

        void drain(bool stop) {
            std::lock_guard<std::mutex> draining(m_drain_mutex);
            std::unique_lock<std::mutex> lock(m_mutex);
            wait_for_pending_dispatches(lock);
            const auto executor = m_executor;
            if (stop) m_executor.reset();
            const bool shared = m_shared_pending;
            m_shared_pending = false;
            lock.unlock();

            if (executor) {
                if (stop) executor->shutdown();
                else executor->wait();
            }
            if (shared) detail::TaskExecutor::get_instance().wait();
        }

        /// \brief Selects the target stream for a given log level.
        /// \details Uses Config::routes when non-empty; falls back to the
        /// primary stream. Routes with kind == Custom and a null
        /// custom_stream are skipped, so the next route or the primary
        /// stream wins. Must be called under m_mutex.
        std::ostream* select_stream_for(LogLevel level) const {
            for (const auto& route : m_config.routes) {
                if (route.min_level > route.max_level) continue;
                if (level < route.min_level || level > route.max_level) continue;
                switch (route.kind) {
                case ConsoleStreamKind::Cout:
                    return &std::cout;
                case ConsoleStreamKind::Cerr:
                    return &std::cerr;
                case ConsoleStreamKind::Custom:
                    if (route.custom_stream) return route.custom_stream;
                    break;
                }
            }
            return m_stream;
        }

        /// \brief Returns true for streams whose console handle we may drive
        /// (std::cout, std::cerr). Custom streams skip ANSI/Windows coloring.
        static bool is_standard_console_stream(const std::ostream& stream) {
            return &stream == &std::cout || &stream == &std::cerr;
        }

        /// \brief Writes one formatted message to a stream, applying colors
        /// when supported. Must be called under m_output_mutex.
        void write_colored_message(std::ostream& stream, const std::string& message, TextColor color) const {
#       ifdef __EMSCRIPTEN__
            (void)stream;
            (void)message;
            (void)color;
#       elif defined(_WIN32)
            if (is_standard_console_stream(stream)) {
                handle_ansi_colors_windows(message, stream, color);
            } else {
                stream << message << std::endl;
            }
#       else
            (void)color;
            stream << message << std::endl;
#       endif
        }

        static void configure_executor(
                const std::shared_ptr<detail::SingleThreadExecutor>& executor,
                const Config& config) {
            if (!executor) return;
            executor->set_max_queue_size(config.queue_capacity);
            executor->set_queue_policy(config.queue_policy);
        }

        static Config make_config(
                bool async,
                bool use_dedicated_executor,
                std::size_t queue_capacity,
                QueuePolicy queue_policy) {
            Config config;
            config.async = async;
            config.use_dedicated_executor = use_dedicated_executor;
            config.queue_capacity = queue_capacity;
            config.queue_policy = queue_policy;
            return config;
        }

        class PendingDispatch {
        public:
            explicit PendingDispatch(ConsoleLogger& logger) : m_logger(logger) {}
            ~PendingDispatch() { m_logger.finish_pending_dispatch(); }
            PendingDispatch(const PendingDispatch&) = delete;
            PendingDispatch& operator=(const PendingDispatch&) = delete;

        private:
            ConsoleLogger& m_logger;
        };

        void wait_for_pending_dispatches(std::unique_lock<std::mutex>& lock) {
            m_dispatch_cv.wait(lock, [this]() { return m_pending_dispatches == 0; });
        }

        void finish_pending_dispatch() {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (--m_pending_dispatches == 0) {
                m_dispatch_cv.notify_all();
            }
        }

#       ifdef __EMSCRIPTEN__
        /// \brief Convert TextColor to a CSS color name.
        const char* text_color_to_css(TextColor color) const {
            switch (color) {
                case TextColor::Black:       return "black";
                case TextColor::DarkRed:     return "darkred";
                case TextColor::DarkGreen:   return "darkgreen";
                case TextColor::DarkYellow:  return "olive";
                case TextColor::DarkBlue:    return "darkblue";
                case TextColor::DarkMagenta: return "purple";
                case TextColor::DarkCyan:    return "teal";
                case TextColor::LightGray:   return "lightgray";
                case TextColor::DarkGray:    return "gray";
                case TextColor::Red:         return "red";
                case TextColor::Green:       return "green";
                case TextColor::Yellow:      return "yellow";
                case TextColor::Blue:        return "blue";
                case TextColor::Magenta:     return "magenta";
                case TextColor::Cyan:        return "cyan";
                case TextColor::White:       return "white";
                default:                     return "inherit";
            }
        }
#       endif

#       if defined(_WIN32)

        // Windows console colors
        enum class WinColor {
            Black = 0,
            DarkBlue = 1,
            DarkGreen = 2,
            DarkCyan = 3,
            DarkRed = 4,
            DarkMagenta = 5,
            DarkYellow = 6,
            Gray = 7,
            DarkGray = 8,
            Blue = 9,
            Green = 10,
            Cyan = 11,
            Red = 12,
            Magenta = 13,
            Yellow = 14,
            White = 15,
        };

        /// \brief Handle ANSI color codes in the message for Windows console.
        /// \param message The message containing ANSI color codes.
        /// \param stream Target output stream (std::cout or std::cerr).
        /// \param color Default color captured when the message was submitted.
        void handle_ansi_colors_windows(const std::string& message, std::ostream& stream, TextColor color) const {
            std::string::size_type start = 0;
            std::string::size_type pos = 0;

            HANDLE handle_stdout = (&stream == &std::cerr)
                ? GetStdHandle(STD_ERROR_HANDLE)
                : GetStdHandle(STD_OUTPUT_HANDLE);

            while ((pos = message.find("\033[", start)) != std::string::npos) {
                // Output the part of the string before the ANSI code
                if (pos > start) {
                    stream << message.substr(start, pos - start);
                }

                // Find the end of the ANSI code
                std::string::size_type end_pos = message.find('m', pos);
                if (end_pos != std::string::npos) {
                    // Extract the ANSI code
                    std::string ansi_code = message.substr(pos + 2, end_pos - pos - 2);
                    apply_color_from_ansi_code(ansi_code, handle_stdout, color);

                    // Update position
                    start = end_pos + 1;
                } else {
                    break;
                }
            }

            // Output any remaining part of the message
            if (start < message.size()) {
                stream << message.substr(start);
            }
            if (!message.empty()) stream << std::endl;

            // Reset the console color to default
            SetConsoleTextAttribute(handle_stdout, static_cast<WORD>(text_color_to_win_color(color)));
        }

        /// \brief Apply color based on ANSI code for Windows console.
        /// \param ansi_code The ANSI code string.
        /// \param handle_stdout The console handle.
        /// \param color Default color for reset and unknown codes.
        void apply_color_from_ansi_code(const std::string& ansi_code, HANDLE handle_stdout, TextColor color) const {
            WORD color_value = static_cast<WORD>(text_color_to_win_color(color)); // Default color
            const int code = std::stoi(ansi_code);
            switch (code) {
                case 30: color_value = static_cast<WORD>(WinColor::Black); break;
                case 31: color_value = static_cast<WORD>(WinColor::DarkRed); break;
                case 32: color_value = static_cast<WORD>(WinColor::DarkGreen); break;
                case 33: color_value = static_cast<WORD>(WinColor::DarkYellow); break;
                case 34: color_value = static_cast<WORD>(WinColor::DarkBlue); break;
                case 35: color_value = static_cast<WORD>(WinColor::DarkMagenta); break;
                case 36: color_value = static_cast<WORD>(WinColor::DarkCyan); break;
                case 37: color_value = static_cast<WORD>(WinColor::Gray); break;
                case 90: color_value = static_cast<WORD>(WinColor::DarkGray); break;
                case 91: color_value = static_cast<WORD>(WinColor::Red); break;
                case 92: color_value = static_cast<WORD>(WinColor::Green); break;
                case 93: color_value = static_cast<WORD>(WinColor::Yellow); break;
                case 94: color_value = static_cast<WORD>(WinColor::Blue); break;
                case 95: color_value = static_cast<WORD>(WinColor::Magenta); break;
                case 96: color_value = static_cast<WORD>(WinColor::Cyan); break;
                case 97: color_value = static_cast<WORD>(WinColor::White); break;
                default:
                    // Unknown code, use default color
                    break;
            };
            // Set the console text attribute to the desired color
            SetConsoleTextAttribute(handle_stdout, color_value);
        }

        /// \brief Convert TextColor to WinColor.
        /// \param color The TextColor value.
        /// \return Corresponding WinColor value.
        WinColor text_color_to_win_color(const TextColor& color) const {
            switch (color) {
                case TextColor::Black:       return WinColor::Black;
                case TextColor::DarkRed:     return WinColor::DarkRed;
                case TextColor::DarkGreen:   return WinColor::DarkGreen;
                case TextColor::DarkYellow:  return WinColor::DarkYellow;
                case TextColor::DarkBlue:    return WinColor::DarkBlue;
                case TextColor::DarkMagenta: return WinColor::DarkMagenta;
                case TextColor::DarkCyan:    return WinColor::DarkCyan;
                case TextColor::LightGray:   return WinColor::Gray;
                case TextColor::DarkGray:    return WinColor::DarkGray;
                case TextColor::Red:         return WinColor::Red;
                case TextColor::Green:       return WinColor::Green;
                case TextColor::Yellow:      return WinColor::Yellow;
                case TextColor::Blue:        return WinColor::Blue;
                case TextColor::Magenta:     return WinColor::Magenta;
                case TextColor::Cyan:        return WinColor::Cyan;
                case TextColor::White:       return WinColor::White;
                default:                     return WinColor::White;
            }
        }
#       endif


        /// \brief Resets the console text color to the default.
        /// \details Only writes color escape codes for standard console
        /// streams (std::cout / std::cerr); custom streams stay plain.
        void reset_color() {
            if (!is_standard_console_stream(*m_stream)) return;
#           ifdef __EMSCRIPTEN__
            // No persistent console color in browsers
            return;
#           elif defined(_WIN32)
            handle_ansi_colors_windows(std::string(), *m_stream, m_config.default_color);
#           else
            *m_stream << to_string(m_config.default_color);
#           endif
        }

        /// \brief Retrieves the timestamp of the last log.
        /// \return The last log timestamp.
        int64_t get_last_log_ts() const {
            return m_last_log_ts;
        }

        /// \brief Retrieves the time since the last log.
        /// \return The time in milliseconds since the last log.
        int64_t get_time_since_last_log() const {
            return LOGIT_CURRENT_TIMESTAMP_MS() - m_last_log_ts;
        }
    }; // ConsoleLogger

}; // namespace logit

#endif // LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_LOGGERS_CONSOLELOGGER_HPP_INCLUDED
