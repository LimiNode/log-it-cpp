# Changelog

All notable changes to this project will be documented in this file.

## [Unreleased]

### Fixed

- Flush synchronous file logs at normal exit and drain pending compression
  during file logger waits, reconfiguration, clearing and shutdown.
- Keep filename matchers alive while late FileLogger and UniqueFileLogger
  submissions drain during normal process exit.
- Preserve recent rotations across restarts and compression. Sequence indices
  no longer reuse gaps below retained archives. Limit cleanup to managed files.
- Read streaming zstd frames and concatenated gzip members completely. Reject
  truncated archives without returning a successful prefix.
- Isolate throwing tasks in both shared executor queue implementations so the
  worker can finish its accounting and process subsequent submissions.
- Respect the shared MPSC executor's extended alignment in C++11 builds.
- Reserve OTLP and MDBX batches for the records actually queued, not the
  configured upper limit. Contain exceptions from MDBX error callbacks.
- Reject zero batch or queue sizes for asynchronous OTLP exporters. Validate
  numeric ranges and available codecs before materializing built-in backends,
  and reject empty callback bindings during runtime preparation.

## [v1.1.0] - 2026-12-26

### Added

- Added transparent `.gz` and `.zst` reads for persisted file APIs when the
  corresponding compression feature is enabled.
- Added a non-public binary log record format and reader research prototype.
- Added the parser-neutral configuration model, diagnostics, structural
  validation, and side-effect-free materialization contract for Configuration
  Loading v1.
- Added side-effect-free built-in configuration validation and default
  materialization for file, memory, MDBX, OTLP, and Prometheus plans.
- Added typed binding resolution and preparation of runtime logger and
  formatter pairs. Factory side effects such as opening files occur before
  publication and cannot be rolled back by the registry.
- Added a built-in runtime factory that converts materialized file, memory,
  OTLP, and Prometheus plans into logger instances using typed bindings.
- Added MDBX runtime factory support when the optional MDBX backend is enabled.
- Added optional typed MDBX `on_error` binding support and build-feature-aware
  validation for MDBX payload compression.
- Added an optional nlohmann::json frontend that maps JSON text or values into
  the parser-neutral configuration model without performing runtime side effects.
- Added C++11 append-only atomic registration of prepared backend/formatter
  batches with per-ID routing options and immutable ID-to-index results.
  Existing `add_logger` calls, indices and logging macros remain supported.
  Properties files, live replacement and hot reload are outside this API.

### Changed

- Async console jobs capture their output stream, color, timestamp and text
  at submission. A slow write leaves configuration available to producers.
  Keep caller-owned streams alive until `wait()` or `shutdown()` returns.
  Queue limits still apply and a stalled stream can delay shutdown indefinitely.
- Positive MDBX recent-read limits now decode only the newest matching rows.
  Errors in selected rows fail the read. A zero limit still reads and validates
  the entire time window. This change does not expire or remove records.
- Release builds keep assertions enabled in the test targets. Installed users
  retain control of `NDEBUG`.

### Fixed

- Fixed legacy logger registration exception safety by constructing the new
  registry snapshot before live mutation, and serialized registration with shutdown.
- Rejected prepared aliases without shared ownership. Parameter reads release
  the registry before calling a backend and finish before backend shutdown.
- Fixed last-file queries hanging after `UniqueFileLogger` drops a queued
  write. Each producer sees its last successfully written file or an empty
  result if none succeeded. A reused thread ID no longer exposes the
  previous producer's path to a new thread.
- Restored strict C++11 support for the shared POSIX crash handler and fixed
  the crash test with JSON enabled.
- Corrected the MDBX clear regression to check the stored preview and full
  payload separately.
- Fixed a race in the MPSC `TaskExecutor::wait()` completion barrier that could
  allow a wait to return before the final accepted task completed.
- Fixed early return from asynchronous `OtlpHttpLogger::wait()` while a
  dequeued batch was being encoded or a retry was pending. Intermediate
  HTTP failures count as attempts and keep the request slot until completion.
- Fixed Release tests for OTLP callbacks and floating-point attributes.
  Bundled zstd now registers its own tool tests only when explicitly enabled.

### Compatibility

- The core public API remains compatible with C++11.
- The MDBX, OTLP/HTTP, and Prometheus HTTP integrations require C++17.
- Queue behavior remains explicit. The shared MPSC ring rejects the incoming
  task for both drop policies. The shared deque and dedicated executors evict
  the oldest queued task under `DropOldest`.

## [v1.0.2] - 2026-09-19

### Added

- Raw and section logging macros for unformatted diagnostic snapshots, plus in-memory and persisted snapshot/file access APIs.
- POSIX syslog, Windows Event Log, POSIX/Windows crash logger, Prometheus payload/registry/HTTP server, OTLP/HTTP, and MDBX logger backends.
- Structured OTLP attributes, callback-based exporting, payload splitting, compression, export counters, and MDC/NDC context support.
- Compile-time and runtime log-level controls, conditional/frequency/tagging helpers, stream/printf/fmt/scope macro families, and configurable console output.
- File rotation by size and timestamp with retention policies and gzip/zstd/external-command compression.
- Configurable asynchronous backpressure, queue policies, lock-free MPSC execution, hot queue resizing, and dedicated executor controls.
- Emscripten support, CMake/pkg-config package metadata, vcpkg integration, install-consumer coverage, and latency benchmarks.

### Changed

- Reorganized public umbrella headers and moved implementation helpers under `detail` while preserving header-only ODR safety.
- Made logger configuration, shutdown, queue resizing, and single-thread executor lifecycle behavior explicit and consistent across backends.

### Fixed

- Corrected file rotation ordering/error handling, async shutdown and flushing, queue drop accounting, MPSC lifecycle handling, and benchmark synchronization.
- Fixed platform portability issues, crash-filter naming collisions, disabled-fmt macro behavior, scope duration logging, and missing/self-contained header dependencies.

### Packaging / Build

- Refreshed bundled dependency revisions and canonical repository URLs.
- Updated the required TimeShield dependency to the 2.0.x line (minimum 2.0.0)
  and migrated to its v2 header layout.
- Added fail-closed installation checks for unsupported bundled optional dependencies and source-tree-only Prometheus server headers.

### CI / Testing

- Expanded regression coverage for sanitizers, TSAN, ODR, Emscripten, optional compression/backends, package consumers, and platform-specific behavior.

### Documentation

- Refreshed README, README-RU, Doxygen, examples, macro references, task-executor guidance, and scoped `AGENTS.md` instructions.

## [v1.0.1] - 2025-08-05
- Added initial CMake integration for building, installing, and consuming the header-only package.
- Added Emscripten build support with browser console output and runtime export wiring.
- Added minimum log-level control macros and related logger configuration coverage.
- Improved Doxygen mainpage and macro documentation, including version tag injection during documentation publishing.
- Added docs grouping support and updated publish workflow paths.
- Cleaned up public include dependencies and redundant includes while preserving compatibility with existing entry headers.
- Restored and updated the TimeShield submodule reference used by the release.
- Fixed path utility comments, Doxygen comments, `argument_utils` unused parameter warnings, formatter fallthrough warnings, and `VariableValue` overload ambiguity for `bool`.

## [v1.0.0] - 2025-07-17
- Initial public release of the header-only LogIt++ logging library.
- Added console, file, and unique-file logger backends with asynchronous task execution.
- Added configurable log formatting with pattern compiler support and formatter interfaces.
- Added logging macros for trace, debug, info, warn, error, and fatal levels.
- Added stream-style logging and variable argument formatting helpers.
- Added path, encoding, formatting, and argument parsing utilities.
- Added examples for basic logging, custom backends, customized settings, and short macro names.
- Added README, README-RU, Doxygen configuration, generated documentation styling, and MIT license metadata.
