/*
 @licstart  The following is the entire license notice for the JavaScript code in this file.

 The MIT License (MIT)

 Copyright (C) 1997-2020 by Dimitri van Heesch

 Permission is hereby granted, free of charge, to any person obtaining a copy of this software
 and associated documentation files (the "Software"), to deal in the Software without restriction,
 including without limitation the rights to use, copy, modify, merge, publish, distribute,
 sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all copies or
 substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING
 BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
 DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

 @licend  The above is the entire license notice for the JavaScript code in this file
*/
var NAVTREE =
[
  [ "LogIt++", "index.html", [
    [ "LogIt++ Library", "index.html", "index" ],
    [ "Quick start and documentation map", "quickstart.html", [
      [ "Quick start", "quickstart.html#autotoc_md0", [
        [ "Minimal application", "quickstart.html#autotoc_md1", null ],
        [ "Documentation map", "quickstart.html#autotoc_md2", null ],
        [ "Public API boundary", "quickstart.html#autotoc_md3", null ]
      ] ]
    ] ],
    [ "Installation guide", "installation.html", [
      [ "Installation guide", "installation.html#autotoc_md4", [
        [ "Requirements", "installation.html#autotoc_md5", null ],
        [ "Vendored checkout", "installation.html#autotoc_md6", null ],
        [ "Git submodule", "installation.html#autotoc_md7", null ],
        [ "Installed package", "installation.html#autotoc_md8", null ],
        [ "pkg-config consumer", "installation.html#autotoc_md9", null ],
        [ "Optional dependencies and features", "installation.html#autotoc_md10", null ],
        [ "Install limitations", "installation.html#autotoc_md11", null ],
        [ "Package managers", "installation.html#autotoc_md12", null ]
      ] ]
    ] ],
    [ "Configuration loading", "md_docs_2configuration-loading.html", [
      [ "Enabling the JSON frontend", "md_docs_2configuration-loading.html#autotoc_md14", null ],
      [ "Parsing", "md_docs_2configuration-loading.html#autotoc_md15", null ],
      [ "Atomic registration", "md_docs_2configuration-loading.html#autotoc_md16", null ]
    ] ],
    [ "Backend matrix", "backends.html", [
      [ "Backend matrix", "backends.html#autotoc_md17", [
        [ "Delivery models", "backends.html#autotoc_md18", null ],
        [ "Packaging", "backends.html#autotoc_md19", null ]
      ] ]
    ] ],
    [ "API reference and concepts", "api_reference.html", [
      [ "Overview", "api_reference.html#reference_overview_sec", null ],
      [ "Macro-first usage", "api_reference.html#macro_first_usage_sec", null ],
      [ "Backpressure and queue variants", "api_reference.html#backpressure_sec", null ],
      [ "Macro Examples", "api_reference.html#macro_examples_sec", [
        [ "Long-form macros", "api_reference.html#macro_examples_long", null ],
        [ "Short aliases", "api_reference.html#macro_examples_short", null ],
        [ "Diagnostic context (MDC/NDC)", "api_reference.html#macro_examples_context", null ],
        [ "Optional backends", "api_reference.html#macro_examples_optional", null ],
        [ "Targeted, conditional, and scope helpers", "api_reference.html#macro_examples_targeted", null ],
        [ "In-memory snapshot logger", "api_reference.html#macro_examples_memory", null ],
        [ "Common stored-log API", "api_reference.html#macro_examples_shared_reader", null ]
      ] ],
      [ "Features", "api_reference.html#features_sec", [
        [ "Flexible Log Formatting", "api_reference.html#flexible_formatting", null ],
        [ "Logging with Macros", "api_reference.html#macro_logging", null ],
        [ "Support for Multiple Backends", "api_reference.html#multiple_backends", null ],
        [ "Asynchronous Logging", "api_reference.html#async_logging", null ],
        [ "Queue Buffer Modes", "api_reference.html#buffer_modes", null ],
        [ "Stream-Based Logging", "api_reference.html#stream_logging", null ],
        [ "Compile-Time Log Level", "api_reference.html#compile_level", null ],
        [ "Extensibility", "api_reference.html#extensibility", null ]
      ] ],
      [ "Usage", "api_reference.html#usage_sec", null ],
      [ "Customizing Log Formats", "api_reference.html#log_formatting_sec", [
        [ "Examples of Formatting Patterns", "api_reference.html#pattern_example", [
          [ "Example for Setting a Custom Console Logger Format", "api_reference.html#autotoc_md20", null ],
          [ "Example Using Macros for Simplicity", "api_reference.html#autotoc_md21", null ]
        ] ]
      ] ],
      [ "Log Message Formatting Flags", "api_reference.html#format_flags_sec", [
        [ "Date and Time Flags", "api_reference.html#datetime_flags", null ],
        [ "Weekday and Month Names", "api_reference.html#weekday_month_flags", null ],
        [ "Log Level", "api_reference.html#log_level_flags", null ],
        [ "File and Function Information", "api_reference.html#file_function_flags", null ],
        [ "Thread Information", "api_reference.html#thread_flags", null ],
        [ "Color Formatting", "api_reference.html#color_flags", null ],
        [ "Message Content", "api_reference.html#message_flags", null ],
        [ "Alignment and Truncation", "api_reference.html#alignment_truncation_flags", null ],
        [ "Advanced Path Handling", "api_reference.html#advanced_path_handling", null ]
      ] ],
      [ "Shortened Logging Macros", "api_reference.html#short_macros", [
        [ "Available TRACE-level macros:", "api_reference.html#autotoc_md22", null ]
      ] ],
      [ "Configuration Macros", "api_reference.html#config_macros", null ],
      [ "Custom Logger Backend and Formatter", "api_reference.html#custom_backend_sec", [
        [ "Custom Logger Example", "api_reference.html#custom_logger", null ],
        [ "Custom Formatter Example", "api_reference.html#custom_formatter", null ],
        [ "Summary", "api_reference.html#summary_custom_backend", null ]
      ] ],
      [ "Installation", "api_reference.html#install_sec", [
        [ "Step 1: Clone the Repository", "api_reference.html#step1", null ],
        [ "Step 2: Include the LogIt++ Headers in Your Project", "api_reference.html#step2", null ],
        [ "Step 3: Configure Dependencies", "api_reference.html#step3", null ],
        [ "Step 4: Using fmt (Optional)", "api_reference.html#step4", null ],
        [ "CMake options", "api_reference.html#cmake_options_sec", null ]
      ] ],
      [ "Benchmarks", "api_reference.html#bench_sec", [
        [ "Step 5: Build and Run Your Project", "api_reference.html#step5", null ]
      ] ],
      [ "Repository", "api_reference.html#repo_sec", null ],
      [ "License", "api_reference.html#license_sec", null ]
    ] ],
    [ "Performance and benchmarks", "benchmarks.html", [
      [ "Performance and benchmarks", "benchmarks.html#autotoc_md23", [
        [ "Interpreting results", "benchmarks.html#autotoc_md24", null ],
        [ "Historical snapshot", "benchmarks.html#autotoc_md25", null ],
        [ "Harness details", "benchmarks.html#autotoc_md26", null ],
        [ "Async pipeline research target", "benchmarks.html#autotoc_md27", null ],
        [ "Producer path profiling", "benchmarks.html#autotoc_md28", null ]
      ] ]
    ] ],
    [ "Comparison with other C++ logging libraries", "comparison.html", [
      [ "LogIt++ compared with other C++ logging libraries", "comparison.html#autotoc_md29", [
        [ "What LogIt++ optimizes for", "comparison.html#autotoc_md30", null ],
        [ "Feature comparison", "comparison.html#autotoc_md31", null ],
        [ "Developer ergonomics", "comparison.html#autotoc_md32", null ],
        [ "Why IceCream-Cpp is a different comparison", "comparison.html#autotoc_md33", null ],
        [ "Async delivery and queue semantics", "comparison.html#autotoc_md34", null ],
        [ "Structured data, storage, and telemetry", "comparison.html#autotoc_md35", null ],
        [ "Performance snapshot", "comparison.html#autotoc_md36", null ],
        [ "Trade-offs", "comparison.html#autotoc_md37", null ],
        [ "Which library should I choose?", "comparison.html#autotoc_md38", null ],
        [ "Sources and reproducibility", "comparison.html#autotoc_md39", null ]
      ] ]
    ] ],
    [ "OTLP/HTTP logger", "otlp_http_logger.html", [
      [ "OTLP/HTTP logger", "otlp_http_logger.html#autotoc_md40", [
        [ "CMake", "otlp_http_logger.html#autotoc_md41", null ],
        [ "Usage", "otlp_http_logger.html#autotoc_md42", null ],
        [ "OtlpPayloadLogger callback exporter", "otlp_http_logger.html#autotoc_md43", null ],
        [ "Export model", "otlp_http_logger.html#autotoc_md44", null ],
        [ "Structured typed attributes", "otlp_http_logger.html#autotoc_md45", [
          [ "Configuration flags", "otlp_http_logger.html#autotoc_md46", null ],
          [ "Type mapping", "otlp_http_logger.html#autotoc_md47", null ],
          [ "Name sanitization and deduplication", "otlp_http_logger.html#autotoc_md48", null ],
          [ "Reserved prefix", "otlp_http_logger.html#autotoc_md49", null ],
          [ "Cardinality warning", "otlp_http_logger.html#autotoc_md50", null ],
          [ "Deprecation notice", "otlp_http_logger.html#autotoc_md51", null ]
        ] ],
        [ "Diagnostics", "otlp_http_logger.html#autotoc_md52", null ],
        [ "Notes", "otlp_http_logger.html#autotoc_md53", null ]
      ] ]
    ] ],
    [ "Prometheus Logger", "prometheus_logger.html", [
      [ "Prometheus Logger", "prometheus_logger.html#autotoc_md54", [
        [ "Overview", "prometheus_logger.html#autotoc_md55", null ],
        [ "Built-in Metrics", "prometheus_logger.html#autotoc_md56", null ],
        [ "CMake Options", "prometheus_logger.html#autotoc_md57", null ],
        [ "Usage: PrometheusPayloadLogger", "prometheus_logger.html#autotoc_md58", null ],
        [ "Usage: PrometheusHttpServerLogger", "prometheus_logger.html#autotoc_md59", null ],
        [ "Custom Metrics", "prometheus_logger.html#autotoc_md60", null ],
        [ "Prometheus Scrape Config", "prometheus_logger.html#autotoc_md61", null ],
        [ "Limitations", "prometheus_logger.html#autotoc_md62", null ]
      ] ]
    ] ],
    [ "TaskExecutor Implementation Notes", "task_executor.html", [
      [ "TaskExecutor Implementation Notes", "task_executor.html#autotoc_md63", [
        [ "Implementation variants", "task_executor.html#autotoc_md64", [
          [ "Default deque worker (without LOGIT_USE_MPSC_RING)", "task_executor.html#autotoc_md65", null ],
          [ "Lock-free MPSC ring (LOGIT_USE_MPSC_RING)", "task_executor.html#autotoc_md66", null ],
          [ "Emscripten builds without pthreads", "task_executor.html#autotoc_md67", null ]
        ] ],
        [ "Backpressure semantics", "task_executor.html#autotoc_md68", null ],
        [ "Hot queue resize (LOGIT_USE_MPSC_RING)", "task_executor.html#autotoc_md69", null ],
        [ "Ordering and completion guarantees", "task_executor.html#autotoc_md70", null ],
        [ "Singleton and lifetime management", "task_executor.html#autotoc_md71", null ],
        [ "Emscripten (no pthreads)", "task_executor.html#autotoc_md72", null ],
        [ "API surface and macros", "task_executor.html#autotoc_md73", [
          [ "Examples", "task_executor.html#autotoc_md74", null ]
        ] ],
        [ "Thread-safety and TSAN considerations", "task_executor.html#autotoc_md75", null ],
        [ "Performance and tuning", "task_executor.html#autotoc_md76", null ]
      ] ]
    ] ],
    [ "Queue Back-Pressure Controls", "backpressure.html", [
      [ "Queue Back-Pressure Controls", "backpressure.html#autotoc_md77", null ]
    ] ],
    [ "Roadmap and delivery checklist — LogIt++", "md_docs_2future-plans.html", [
      [ "Delivered", "md_docs_2future-plans.html#autotoc_md79", null ],
      [ "Next planned work", "md_docs_2future-plans.html#autotoc_md80", null ],
      [ "Intentionally deferred", "md_docs_2future-plans.html#autotoc_md81", null ],
      [ "How to update this document", "md_docs_2future-plans.html#autotoc_md82", null ]
    ] ],
    [ "ADR NNNN: Short decision title", "md_docs_2adr_20000-template.html", [
      [ "Context", "md_docs_2adr_20000-template.html#autotoc_md84", null ],
      [ "Decision", "md_docs_2adr_20000-template.html#autotoc_md85", null ],
      [ "Consequences", "md_docs_2adr_20000-template.html#autotoc_md86", null ],
      [ "Alternatives considered", "md_docs_2adr_20000-template.html#autotoc_md87", null ],
      [ "References", "md_docs_2adr_20000-template.html#autotoc_md88", null ]
    ] ],
    [ "ADR 0001: Aggregate-first public headers and API boundary", "md_docs_2adr_20001-aggregate-first-public-headers.html", [
      [ "Context", "md_docs_2adr_20001-aggregate-first-public-headers.html#autotoc_md90", null ],
      [ "Decision", "md_docs_2adr_20001-aggregate-first-public-headers.html#autotoc_md91", null ],
      [ "Consequences", "md_docs_2adr_20001-aggregate-first-public-headers.html#autotoc_md92", null ],
      [ "Alternatives considered", "md_docs_2adr_20001-aggregate-first-public-headers.html#autotoc_md93", null ]
    ] ],
    [ "ADR 0002: Shared and dedicated asynchronous executors", "md_docs_2adr_20002-async-executor-model.html", [
      [ "Context", "md_docs_2adr_20002-async-executor-model.html#autotoc_md95", null ],
      [ "Decision", "md_docs_2adr_20002-async-executor-model.html#autotoc_md96", null ],
      [ "Consequences", "md_docs_2adr_20002-async-executor-model.html#autotoc_md97", null ]
    ] ],
    [ "ADR 0003: Immutable logger registry snapshots", "md_docs_2adr_20003-immutable-registry-snapshots.html", [
      [ "Context", "md_docs_2adr_20003-immutable-registry-snapshots.html#autotoc_md99", null ],
      [ "Decision", "md_docs_2adr_20003-immutable-registry-snapshots.html#autotoc_md100", null ],
      [ "Consequences", "md_docs_2adr_20003-immutable-registry-snapshots.html#autotoc_md101", null ]
    ] ],
    [ "ADR 0004: TimeShield compatibility and dependency reuse", "md_docs_2adr_20004-timeshield-compatibility.html", [
      [ "Context", "md_docs_2adr_20004-timeshield-compatibility.html#autotoc_md103", null ],
      [ "Decision", "md_docs_2adr_20004-timeshield-compatibility.html#autotoc_md104", null ],
      [ "Consequences", "md_docs_2adr_20004-timeshield-compatibility.html#autotoc_md105", null ]
    ] ],
    [ "ADR 0005: Benchmark evidence and comparison methodology", "md_docs_2adr_20005-benchmark-methodology.html", [
      [ "Context", "md_docs_2adr_20005-benchmark-methodology.html#autotoc_md107", null ],
      [ "Decision", "md_docs_2adr_20005-benchmark-methodology.html#autotoc_md108", null ],
      [ "Consequences", "md_docs_2adr_20005-benchmark-methodology.html#autotoc_md109", null ]
    ] ],
    [ "ADR 0006: Explicit capability for concurrent dispatch", "md_docs_2adr_20006-concurrent-dispatch-capability.html", [
      [ "Context", "md_docs_2adr_20006-concurrent-dispatch-capability.html#autotoc_md111", null ],
      [ "Decision", "md_docs_2adr_20006-concurrent-dispatch-capability.html#autotoc_md112", null ],
      [ "Consequences", "md_docs_2adr_20006-concurrent-dispatch-capability.html#autotoc_md113", null ]
    ] ],
    [ "ADR 0007: Transparent compressed-file reads", "md_docs_2adr_20007-transparent-compressed-file-reads.html", [
      [ "Context", "md_docs_2adr_20007-transparent-compressed-file-reads.html#autotoc_md115", null ],
      [ "Decision", "md_docs_2adr_20007-transparent-compressed-file-reads.html#autotoc_md116", null ],
      [ "Consequences", "md_docs_2adr_20007-transparent-compressed-file-reads.html#autotoc_md117", null ],
      [ "Alternatives considered", "md_docs_2adr_20007-transparent-compressed-file-reads.html#autotoc_md118", null ],
      [ "References", "md_docs_2adr_20007-transparent-compressed-file-reads.html#autotoc_md119", null ]
    ] ],
    [ "ADR 0008: Binary log record format research prototype", "md_docs_2adr_20008-binary-log-record-format-research.html", [
      [ "Context", "md_docs_2adr_20008-binary-log-record-format-research.html#autotoc_md121", null ],
      [ "Decision", "md_docs_2adr_20008-binary-log-record-format-research.html#autotoc_md122", null ],
      [ "Consequences", "md_docs_2adr_20008-binary-log-record-format-research.html#autotoc_md123", null ],
      [ "Alternatives considered", "md_docs_2adr_20008-binary-log-record-format-research.html#autotoc_md124", null ],
      [ "References", "md_docs_2adr_20008-binary-log-record-format-research.html#autotoc_md125", null ]
    ] ],
    [ "ADR 0009: Versioned configuration loading contract", "md_docs_2adr_20009-configuration-loading-contract.html", [
      [ "Context", "md_docs_2adr_20009-configuration-loading-contract.html#autotoc_md127", null ],
      [ "Decision", "md_docs_2adr_20009-configuration-loading-contract.html#autotoc_md128", null ],
      [ "Consequences", "md_docs_2adr_20009-configuration-loading-contract.html#autotoc_md129", null ],
      [ "Alternatives considered", "md_docs_2adr_20009-configuration-loading-contract.html#autotoc_md130", [
        [ "Bind JSON directly to each Config", "md_docs_2adr_20009-configuration-loading-contract.html#autotoc_md131", null ],
        [ "Permissive unknown-field handling", "md_docs_2adr_20009-configuration-loading-contract.html#autotoc_md132", null ],
        [ "Make nlohmann::json a required core dependency", "md_docs_2adr_20009-configuration-loading-contract.html#autotoc_md133", null ],
        [ "Include hot reload in the first API", "md_docs_2adr_20009-configuration-loading-contract.html#autotoc_md134", null ]
      ] ],
      [ "References", "md_docs_2adr_20009-configuration-loading-contract.html#autotoc_md135", null ]
    ] ],
    [ "ADR 0010: Atomic registration of prepared configuration batches", "md_docs_2adr_20010-atomic-configuration-registration.html", [
      [ "Context", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md137", null ],
      [ "Decision", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md138", [
        [ "Append-only registration and identity", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md139", null ],
        [ "Validate every prepared batch", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md140", null ],
        [ "Ownership boundary", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md141", null ],
        [ "Strong exception safety and result publication", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md142", null ],
        [ "Registration/shutdown linearization and locks", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md143", null ],
        [ "Atomicity and side effects", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md144", null ]
      ] ],
      [ "Consequences", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md145", null ],
      [ "Regression matrix for implementation", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md146", null ],
      [ "Alternatives considered", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md147", [
        [ "Move prepared pointers into unique_ptr", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md148", null ],
        [ "Convert shared_ptr through get()", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md149", null ],
        [ "Register each entry with the existing add_logger()", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md150", null ],
        [ "Share one object across strategies with a global lock registry", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md151", null ],
        [ "Replace the registry wholesale on every configuration load", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md152", null ]
      ] ],
      [ "References", "md_docs_2adr_20010-atomic-configuration-registration.html#autotoc_md153", null ]
    ] ],
    [ "Architecture Decision Records", "md_docs_2adr_2README.html", [
      [ "Statuses", "md_docs_2adr_2README.html#autotoc_md155", null ],
      [ "Creating an ADR", "md_docs_2adr_2README.html#autotoc_md156", null ],
      [ "Accepted decisions", "md_docs_2adr_2README.html#autotoc_md157", null ],
      [ "Proposed decisions", "md_docs_2adr_2README.html#autotoc_md158", null ]
    ] ],
    [ "Topics", "topics.html", "topics" ],
    [ "Namespaces", "namespaces.html", [
      [ "Namespace List", "namespaces.html", "namespaces_dup" ],
      [ "Namespace Members", "namespacemembers.html", [
        [ "All", "namespacemembers.html", null ],
        [ "Functions", "namespacemembers_func.html", null ],
        [ "Typedefs", "namespacemembers_type.html", null ],
        [ "Enumerations", "namespacemembers_enum.html", null ]
      ] ]
    ] ],
    [ "Classes", "annotated.html", [
      [ "Class List", "annotated.html", "annotated_dup" ],
      [ "Class Index", "classes.html", null ],
      [ "Class Hierarchy", "hierarchy.html", "hierarchy" ],
      [ "Class Members", "functions.html", [
        [ "All", "functions.html", "functions_dup" ],
        [ "Functions", "functions_func.html", "functions_func" ],
        [ "Variables", "functions_vars.html", "functions_vars" ],
        [ "Typedefs", "functions_type.html", null ],
        [ "Enumerations", "functions_enum.html", null ],
        [ "Related Symbols", "functions_rela.html", null ]
      ] ]
    ] ],
    [ "Files", "files.html", [
      [ "File List", "files.html", "files_dup" ],
      [ "File Members", "globals.html", [
        [ "All", "globals.html", "globals_dup" ],
        [ "Functions", "globals_func.html", null ],
        [ "Enumerations", "globals_enum.html", null ],
        [ "Enumerator", "globals_eval.html", null ],
        [ "Macros", "globals_defs.html", "globals_defs" ]
      ] ]
    ] ]
  ] ]
];

var NAVTREEINDEX =
[
"BufferedLogEntry_8hpp.html",
"api_reference.html#cmake_options_sec",
"classlogit_1_1ConsoleLogger.html#a6c40849844af9cbd4e275a4e3a12fcdc",
"classlogit_1_1LogStream.html#ad8083a415e03386c5113e72cb0bb6913",
"classlogit_1_1MdbxLogger.html#a8af21ac3916eb053a05039cb6f1a01f7",
"classlogit_1_1PrometheusPayloadLogger.html#a1d81d2bc26fa024276120d1448f50570",
"classlogit_1_1detail_1_1MdbxByteWriter.html#aab46fb4b05f48b5c9f2962dd8e6c1fb6",
"configuration__json_8hpp.html#a784415df3a9cf3cf3983cb5ec201c6dd",
"functions_vars_h.html",
"log__macros_8hpp.html#a61454093e19e8f1f241716f53d7e61d3",
"log__macros_8hpp.html#afd47fd2b20ff175156452aa666e4ed59",
"namespacelogit.html#ae7d326ac6dced6cb044446eb1a1df45c",
"structlogit_1_1EventLogLogger_1_1Config.html",
"structlogit_1_1MdbxLogger_1_1Config.html#a75629ebb25346971e5b735bb820ae66e",
"structlogit_1_1PrometheusRegistry_1_1Entry.html#a00f9ee48e091e9fa800ce1f814eaee29",
"task_executor.html#autotoc_md64"
];

var SYNCONMSG = 'click to disable panel synchronisation';
var SYNCOFFMSG = 'click to enable panel synchronisation';