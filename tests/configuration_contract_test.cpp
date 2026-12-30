#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <logit.hpp>

namespace {

void require_impl(bool condition, const char* expression,
                  const char* file, int line) {
    if (!condition) {
        std::fprintf(stderr, "%s:%d: requirement failed: %s\n", file, line, expression);
        std::abort();
    }
}

#define require(condition) \
    require_impl(static_cast<bool>(condition), #condition, __FILE__, __LINE__)

struct RecordingMaterializer : logit::ConfigurationMaterializer {
    mutable int validate_calls = 0;
    mutable int materialize_calls = 0;
    bool add_validation_diagnostic = false;
    bool add_materialization_diagnostic = false;
    int validation_diagnostic_at = -1;
    int fail_materialization_at = -1;

    bool validate_backend(const logit::ConfigurationLoggerSpec& logger,
                          logit::ConfigurationDiagnostics& diagnostics) const override {
        ++validate_calls;
        if (add_validation_diagnostic &&
            (validation_diagnostic_at < 0 || validate_calls == validation_diagnostic_at)) {
            diagnostics.add(logit::ConfigurationErrorCode::UnavailableBackend,
                            "type",
                            "test validation diagnostic");
        }
        if (logger.type == "file" && logger.backend.find("directory") == logger.backend.end()) {
            diagnostics.add(logit::ConfigurationErrorCode::UnknownField,
                            "loggers[0].backend",
                            "test materializer requires directory");
            return false;
        }
        return true;
    }

    bool materialize_backend(const logit::ConfigurationLoggerSpec& logger,
                             logit::ConfigurationMaterializedLogger& output,
                             logit::ConfigurationDiagnostics& diagnostics) const override {
        ++materialize_calls;
        if (add_materialization_diagnostic) {
            diagnostics.add(logit::ConfigurationErrorCode::MissingProgrammaticBinding,
                            "binding",
                            "test materialization diagnostic");
        }
        if (fail_materialization_at == materialize_calls) {
            return false;
        }
        output.id = logger.id;
        output.type = logger.type;
        output.strategy = logger.strategy;
        output.backend = logger.backend;
        return true;
    }
};

struct RecordingBindingResolver : logit::ConfigurationBindingResolver {
    bool provide_binding = true;
    bool provide_null_binding = false;
    bool provide_wrong_type = false;
    int missing_at = -1;
    mutable int calls = 0;

    bool resolve(const logit::ConfigurationMaterializedLogger& logger,
                 logit::ConfigurationBindingSet& bindings,
                 logit::ConfigurationDiagnostics&) const override {
        ++calls;
        if (provide_binding && !logger.required_bindings.empty() &&
            (missing_at < 0 || calls != missing_at)) {
            if (provide_null_binding) {
                bindings.set("on_payload", std::shared_ptr<int>());
            } else if (provide_wrong_type) {
                bindings.set("on_payload", std::shared_ptr<std::string>(new std::string("wrong")));
            } else {
                bindings.set("on_payload", std::shared_ptr<int>(new int(1)));
            }
        }
        return true;
    }
};

struct PayloadBindingResolver : logit::ConfigurationBindingResolver {
    bool empty_callback = false;
    bool resolve(const logit::ConfigurationMaterializedLogger& logger,
                 logit::ConfigurationBindingSet& bindings,
                 logit::ConfigurationDiagnostics&) const override {
        if (!logger.required_bindings.empty()) {
            std::function<void(std::string)> callback = [](std::string) {};
            if (empty_callback) callback = nullptr;
            bindings.set("on_payload",
                         std::shared_ptr<std::function<void(std::string)>>(new std::function<void(std::string)>(callback)));
        }
        return true;
    }
};

struct OptionalErrorBindingResolver : logit::ConfigurationBindingResolver {
    bool provide_error = false;
    bool provide_wrong_type = false;
    bool provide_empty = false;

    bool resolve(const logit::ConfigurationMaterializedLogger&,
                 logit::ConfigurationBindingSet& bindings,
                 logit::ConfigurationDiagnostics&) const override {
        if (provide_error) {
            if (provide_wrong_type) {
                bindings.set("on_error", std::shared_ptr<int>(new int(1)));
            } else {
                std::function<void(const std::string&)> callback = [](const std::string&) {};
                if (provide_empty) callback = nullptr;
                bindings.set("on_error",
                             std::shared_ptr<std::function<void(const std::string&)>>(
                                 new std::function<void(const std::string&)>(callback)));
            }
        }
        return true;
    }
};

struct RecordingLoggerFactory : logit::ConfigurationLoggerFactory {
    mutable int calls = 0;
    int fail_at = -1;

    std::shared_ptr<logit::ILogger> instantiate(
        const logit::ConfigurationMaterializedLogger&,
        const logit::ConfigurationBindingSet& bindings,
        logit::ConfigurationDiagnostics& diagnostics) const override {
        ++calls;
        if (!bindings.get<int>("on_payload")) {
            diagnostics.add(logit::ConfigurationErrorCode::InstantiationFailed,
                            "binding.on_payload",
                            "Test factory rejected a binding with the wrong type");
            return std::shared_ptr<logit::ILogger>();
        }
        if (fail_at == calls) return std::shared_ptr<logit::ILogger>();
        return std::shared_ptr<logit::ILogger>(new logit::MemoryLogger());
    }
};

logit::ConfigurationDocument valid_document() {
    logit::ConfigurationDocument document;
    document.schema_version = 1;
    logit::ConfigurationLoggerSpec logger;
    logger.id = "file-main";
    logger.type = "file";
    logger.strategy.has_level = true;
    logger.strategy.level = logit::LogLevel::LOG_LVL_INFO;
    logger.backend["directory"] = logit::ConfigurationValue::make_string("logs");
    logger.backend["async"] = logit::ConfigurationValue::make_boolean(true);
    logger.backend["use_dedicated_executor"] =
        logit::ConfigurationValue::make_boolean(true);
    logger.backend["queue_capacity"] =
        logit::ConfigurationValue::make_unsigned(8192);
    logger.backend["queue_policy"] =
        logit::ConfigurationValue::make_string("block");
    document.loggers.push_back(logger);
    return document;
}

void check_invalid_field(const std::string& type, const std::string& name,
                         const logit::ConfigurationValue& value,
                         logit::ConfigurationErrorCode code = logit::ConfigurationErrorCode::InvalidValue) {
    auto doc = valid_document();
    logit::ConfigurationLoggerSpec invalid;
    invalid.id = "invalid";
    invalid.type = type;
    invalid.backend[name] = value;
    doc.loggers.push_back(invalid);
    logit::ConfigurationPlan plan;
    plan.schema_version = 42;
    logit::ConfigurationDiagnostics diagnostics;
    require(!logit::materialize_configuration(doc, logit::BuiltinConfigurationMaterializer(), plan, diagnostics));
    require(plan.schema_version == 42);
    require(diagnostics.has_code(code));
    require(diagnostics.items()[0].path == "loggers[1].backend." + name);
}

void test_backend_limits() {
    using Value = logit::ConfigurationValue;
    check_invalid_field("file", "max_rotated_files", Value::make_unsigned(4294967297ULL));
    check_invalid_field("file", "seq_width", Value::make_unsigned(4294967296ULL));
    check_invalid_field("file", "seq_width", Value::make_unsigned(2147483648ULL));
    check_invalid_field("file", "auto_delete_days", Value::make_signed(-1));
    check_invalid_field("unique_file", "auto_delete_days", Value::make_signed(2147483648LL));
    check_invalid_field("file", "compress_level", Value::make_signed(-2147483649LL));
#ifndef LOGIT_HAS_ZLIB
    check_invalid_field("file", "compress", Value::make_string("gzip"),
                        logit::ConfigurationErrorCode::UnavailableBackend);
#ifdef LOGIT_WITH_OTLP
    check_invalid_field("otlp_http", "compression", Value::make_string("gzip"),
                        logit::ConfigurationErrorCode::UnavailableBackend);
#endif
#endif
#ifndef LOGIT_HAS_ZSTD
    check_invalid_field("file", "compress", Value::make_string("zstd"),
                        logit::ConfigurationErrorCode::UnavailableBackend);
#ifdef LOGIT_WITH_OTLP
    check_invalid_field("otlp_http", "compression", Value::make_string("zstd"),
                        logit::ConfigurationErrorCode::UnavailableBackend);
#endif
#endif
#ifdef LOGIT_WITH_PROMETHEUS_SERVER
    check_invalid_field("prometheus_http", "port", Value::make_unsigned(65536));
#endif
    auto document = valid_document();
    document.loggers[0].backend["max_rotated_files"] =
        Value::make_unsigned((std::numeric_limits<std::uint32_t>::max)());
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics diagnostics;
    require(logit::materialize_configuration(document, logit::BuiltinConfigurationMaterializer(), plan, diagnostics));
    plan.loggers[0].backend["max_rotated_files"] = Value::make_unsigned(4294967297ULL);
    std::vector<std::shared_ptr<logit::ILogger>> existing(1, std::make_shared<logit::MemoryLogger>());
    const auto previous = existing.front();
    require(!logit::instantiate_configuration(plan, RecordingBindingResolver(),
             logit::BuiltinConfigurationLoggerFactory(), existing, diagnostics));
    require(existing.size() == 1 && existing.front() == previous);
    require(diagnostics.items()[0].path == "loggers[0].backend.max_rotated_files");
    plan.loggers[0].backend["max_rotated_files"] = Value::make_unsigned(2);
    plan.loggers[0].backend["seq_width"] = Value::make_unsigned(2147483648ULL);
    require(!logit::instantiate_configuration(plan, RecordingBindingResolver(),
             logit::BuiltinConfigurationLoggerFactory(), existing, diagnostics));
    require(existing.size() == 1 && existing.front() == previous);
    require(diagnostics.items()[0].path == "loggers[0].backend.seq_width");
}

#ifdef LOGIT_WITH_OTLP
template<typename Backend>
void check_otlp_limits(const std::string& type) {
    for (const std::string& field : {std::string("max_batch_size"), std::string("max_queue_size")}) {
        check_invalid_field(type, field, logit::ConfigurationValue::make_unsigned(0));
        typename Backend::Config config;
        config.drop_on_overflow = false;
        if (field == "max_queue_size") config.max_queue_size = 0;
        else config.max_batch_size = 0;
        bool rejected = false;
        try {
            Backend backend(config);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        require(rejected);
        config.async = false;
        Backend synchronous(config);
        synchronous.shutdown();
    }
}
#endif

#if defined(LOGIT_WITH_PROMETHEUS) || defined(LOGIT_WITH_OTLP)
void check_empty_callback(const std::string& type) {
    auto doc = valid_document();
    doc.loggers[0].backend.clear();
    doc.loggers[0].type = type;
    logit::ConfigurationDiagnostics diagnostics;
    logit::ConfigurationPlan plan;
    require(logit::materialize_configuration(doc, logit::BuiltinConfigurationMaterializer(), plan, diagnostics));
    PayloadBindingResolver resolver;
    resolver.empty_callback = true;
    logit::ConfigurationPreparedSet prepared;
    require(!logit::prepare_configuration(plan, resolver, logit::BuiltinConfigurationLoggerFactory(),
                                         prepared, diagnostics));
    require(diagnostics.has_code(logit::ConfigurationErrorCode::MissingProgrammaticBinding));
    require(diagnostics.items()[0].path == "loggers[0].binding.on_payload");
}
#endif

void test_validation_and_materialization() {
    const logit::ConfigurationDocument document = valid_document();
    const logit::ConfigurationDiagnostics diagnostics = logit::validate_configuration(document);
    require(diagnostics.empty());

    RecordingMaterializer materializer;
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics materialization_diagnostics;
    require(logit::materialize_configuration(document,
                                             materializer,
                                             plan,
                                             materialization_diagnostics));
    require(materialization_diagnostics.empty());
    require(materializer.validate_calls == 1);
    require(materializer.materialize_calls == 1);
    require(plan.loggers.size() == 1);
    require(plan.loggers[0].id == "file-main");
}

void test_structural_diagnostics() {
    logit::ConfigurationDocument document = valid_document();
    document.schema_version = 2;
    document.loggers[0].backend.erase("use_dedicated_executor");

    logit::ConfigurationLoggerSpec duplicate = document.loggers[0];
    document.loggers.push_back(duplicate);
    const logit::ConfigurationDiagnostics diagnostics = logit::validate_configuration(document);
    require(diagnostics.has_code(logit::ConfigurationErrorCode::UnsupportedSchemaVersion));
    require(diagnostics.has_code(logit::ConfigurationErrorCode::DuplicateLoggerId));
    require(diagnostics.has_code(logit::ConfigurationErrorCode::UnsupportedCombination));
}

void test_nested_values_are_representable() {
    std::vector<logit::ConfigurationValue> routes;
    routes.push_back(logit::ConfigurationValue::make_object(
        std::map<std::string, logit::ConfigurationValue>{{
            "min_level", logit::ConfigurationValue::make_string("info")
        }}));
    const logit::ConfigurationValue value = logit::ConfigurationValue::make_array(routes);
    std::vector<logit::ConfigurationValue> observed;
    require(value.get_array(observed));
    require(observed.size() == 1);
    std::map<std::string, logit::ConfigurationValue> observed_route;
    require(observed[0].get_object(observed_route));
    require(observed_route["min_level"].type() ==
           logit::ConfigurationValue::Type::String);
}

void test_diagnostics_fail_closed() {
    const logit::ConfigurationDocument document = valid_document();

    RecordingMaterializer validation_diagnostic;
    validation_diagnostic.add_validation_diagnostic = true;
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics diagnostics;
    require(!logit::materialize_configuration(document,
                                              validation_diagnostic,
                                              plan,
                                              diagnostics));
    require(validation_diagnostic.materialize_calls == 0);
    require(!diagnostics.empty());

    RecordingMaterializer materialization_diagnostic;
    materialization_diagnostic.add_materialization_diagnostic = true;
    require(!logit::materialize_configuration(document,
                                              materialization_diagnostic,
                                              plan,
                                              diagnostics));
    require(!diagnostics.empty());
}

void test_plan_is_preserved_on_late_failure() {
    logit::ConfigurationDocument document = valid_document();
    document.loggers.push_back(document.loggers[0]);
    document.loggers[1].id = "file-secondary";

    RecordingMaterializer materializer;
    materializer.fail_materialization_at = 2;
    logit::ConfigurationPlan plan;
    plan.schema_version = 77;
    logit::ConfigurationMaterializedLogger sentinel;
    sentinel.id = "existing";
    plan.loggers.push_back(sentinel);
    logit::ConfigurationDiagnostics diagnostics;
    require(!logit::materialize_configuration(document, materializer, plan, diagnostics));
    require(plan.schema_version == 77);
    require(plan.loggers.size() == 1);
    require(plan.loggers[0].id == "existing");
}

void test_materializer_is_not_called_after_validation_failure() {
    logit::ConfigurationDocument document = valid_document();
    document.loggers[0].backend.erase("use_dedicated_executor");

    RecordingMaterializer materializer;
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics diagnostics;
    require(!logit::materialize_configuration(document, materializer, plan, diagnostics));
    require(materializer.validate_calls == 0);
    require(materializer.materialize_calls == 0);
}

void test_builtin_materializer_applies_file_defaults() {
    logit::ConfigurationDocument document;
    document.schema_version = 1;
    logit::ConfigurationLoggerSpec logger;
    logger.id = "file-defaults";
    logger.type = "file";
    document.loggers.push_back(logger);

    logit::BuiltinConfigurationMaterializer materializer;
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics diagnostics;
    require(logit::materialize_configuration(document, materializer, plan, diagnostics));
    require(diagnostics.empty());

    std::string directory;
    std::uint64_t queue_capacity = 1;
    bool async = false;
    require(plan.loggers[0].backend.at("directory").get_string(directory));
    require(directory == "logs");
    require(plan.loggers[0].backend.at("async").get_boolean(async));
    require(async);
    require(plan.loggers[0].backend.at("queue_capacity").get_unsigned(queue_capacity));
    require(queue_capacity == 0);
}

void test_builtin_materializer_rejects_unknown_field() {
    logit::ConfigurationDocument document;
    document.schema_version = 1;
    logit::ConfigurationLoggerSpec logger;
    logger.id = "memory-invalid";
    logger.type = "memory";
    logger.backend["not_a_memory_option"] = logit::ConfigurationValue::make_boolean(true);
    document.loggers.push_back(logger);

    logit::BuiltinConfigurationMaterializer materializer;
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics diagnostics;
    require(!logit::materialize_configuration(document, materializer, plan, diagnostics));
    require(diagnostics.has_code(logit::ConfigurationErrorCode::UnknownField));
}

void test_builtin_materializer_handles_optional_backends_explicitly() {
    logit::ConfigurationDocument document;
    document.schema_version = 1;
    logit::ConfigurationLoggerSpec logger;
    logger.id = "mdbx-or-optional";
    logger.type = "mdbx";
    document.loggers.push_back(logger);

    logit::BuiltinConfigurationMaterializer materializer;
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics diagnostics;
    const bool materialized =
        logit::materialize_configuration(document, materializer, plan, diagnostics);
#if defined(LOGIT_WITH_MDBX)
    require(materialized);
    require(diagnostics.empty());
    require(plan.loggers[0].backend.at("path").type() ==
           logit::ConfigurationValue::Type::String);
#else
    require(!materialized);
    require(diagnostics.has_code(logit::ConfigurationErrorCode::UnavailableBackend));
#endif
}

void test_materializer_diagnostics_are_rebased_to_logger_index() {
    logit::ConfigurationDocument document = valid_document();
    document.loggers.push_back(document.loggers[0]);
    document.loggers[1].id = "file-secondary";

    RecordingMaterializer materializer;
    materializer.add_validation_diagnostic = true;
    materializer.validation_diagnostic_at = 2;
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics diagnostics;
    require(!logit::materialize_configuration(document, materializer, plan, diagnostics));
    require(diagnostics.size() == 1);
    require(diagnostics.items()[0].path == "loggers[1].type");
}

void test_callback_backends_record_required_bindings_when_available() {
#if defined(LOGIT_WITH_OTLP)
    logit::ConfigurationDocument document;
    document.schema_version = 1;
    logit::ConfigurationLoggerSpec logger;
    logger.id = "otlp-payload";
    logger.type = "otlp_payload";
    document.loggers.push_back(logger);

    logit::BuiltinConfigurationMaterializer materializer;
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics diagnostics;
    require(logit::materialize_configuration(document, materializer, plan, diagnostics));
    require(diagnostics.empty());
    require(plan.loggers[0].required_bindings.size() == 1);
    require(plan.loggers[0].required_bindings[0] == "on_payload");
#endif
}

void test_optional_format_defaults_merge_recursively() {
#if defined(LOGIT_WITH_OTLP)
    {
        logit::ConfigurationDocument document;
        document.schema_version = 1;
        logit::ConfigurationLoggerSpec logger;
        logger.id = "otlp-partial-format";
        logger.type = "otlp_http";
        std::map<std::string, logit::ConfigurationValue> format;
        format["service_name"] = logit::ConfigurationValue::make_string("orders");
        logger.backend["format"] = logit::ConfigurationValue::make_object(format);
        document.loggers.push_back(logger);

        logit::BuiltinConfigurationMaterializer materializer;
        logit::ConfigurationPlan plan;
        logit::ConfigurationDiagnostics diagnostics;
        require(logit::materialize_configuration(document, materializer, plan, diagnostics));
        std::map<std::string, logit::ConfigurationValue> observed;
        require(plan.loggers[0].backend["format"].get_object(observed));
        std::string service_name;
        bool include_source = false;
        require(observed["service_name"].get_string(service_name));
        require(service_name == "orders");
        require(observed["include_source"].get_boolean(include_source));
        require(include_source);
    }
#endif
#if defined(LOGIT_WITH_PROMETHEUS) || defined(LOGIT_WITH_PROMETHEUS_SERVER)
    {
        logit::ConfigurationDocument document;
        document.schema_version = 1;
        logit::ConfigurationLoggerSpec logger;
        logger.id = "prometheus-partial-format";
#if defined(LOGIT_WITH_PROMETHEUS_SERVER)
        logger.type = "prometheus_http";
#else
        logger.type = "prometheus_payload";
        logger.backend["emit_on_log"] = logit::ConfigurationValue::make_boolean(true);
#endif
        std::map<std::string, logit::ConfigurationValue> format;
        format["metric_prefix"] = logit::ConfigurationValue::make_string("app_");
        logger.backend["format"] = logit::ConfigurationValue::make_object(format);
        document.loggers.push_back(logger);

        logit::BuiltinConfigurationMaterializer materializer;
        logit::ConfigurationPlan plan;
        logit::ConfigurationDiagnostics diagnostics;
        require(logit::materialize_configuration(document, materializer, plan, diagnostics));
        std::map<std::string, logit::ConfigurationValue> observed;
        require(plan.loggers[0].backend["format"].get_object(observed));
        std::string metric_prefix;
        bool include_help = false;
        require(observed["metric_prefix"].get_string(metric_prefix));
        require(metric_prefix == "app_");
        require(observed["include_help"].get_boolean(include_help));
        require(include_help);
#if !defined(LOGIT_WITH_PROMETHEUS_SERVER)
        bool emit_on_log = false;
        bool emit_on_wait = false;
        require(plan.loggers[0].backend["emit_on_log"].get_boolean(emit_on_log));
        require(plan.loggers[0].backend["emit_on_wait"].get_boolean(emit_on_wait));
        require(emit_on_log);
        require(emit_on_wait);
#endif

        std::map<std::string, logit::ConfigurationValue> invalid_label;
        invalid_label["name"] = logit::ConfigurationValue::make_string("env");
        invalid_label["value"] = logit::ConfigurationValue::make_string("prod");
        invalid_label["typo"] = logit::ConfigurationValue::make_unsigned(1);
        std::vector<logit::ConfigurationValue> labels;
        labels.push_back(logit::ConfigurationValue::make_object(invalid_label));
        document.loggers[0].backend["format"] =
            logit::ConfigurationValue::make_object(
                std::map<std::string, logit::ConfigurationValue>{
                    {"const_labels", logit::ConfigurationValue::make_array(labels)}});
        diagnostics = logit::ConfigurationDiagnostics();
        require(!logit::materialize_configuration(document, materializer, plan, diagnostics));
        require(diagnostics.has_code(logit::ConfigurationErrorCode::UnknownField));
    }
#endif
}

void test_runtime_binding_and_instantiation_are_atomic() {
    logit::ConfigurationPlan plan;
    plan.schema_version = 1;
    logit::ConfigurationMaterializedLogger first;
    first.id = "callback-entry";
    first.required_bindings.push_back("on_payload");
    plan.loggers.push_back(first);

    RecordingBindingResolver resolver;
    RecordingLoggerFactory factory;
    std::vector<std::shared_ptr<logit::ILogger>> loggers;
    std::shared_ptr<logit::ILogger> sentinel(new logit::MemoryLogger());
    loggers.push_back(sentinel);
    logit::ConfigurationDiagnostics diagnostics;
    require(logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
    require(diagnostics.empty());
    require(loggers.size() == 1);
    require(loggers[0] != sentinel);

    resolver.provide_binding = false;
    loggers.clear();
    loggers.push_back(sentinel);
    require(!logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
    require(diagnostics.items()[0].path == "loggers[0].binding.on_payload");
    require(loggers.size() == 1);
    require(loggers[0] == sentinel);

    resolver.provide_binding = true;
    resolver.provide_null_binding = true;
    factory.calls = 0;
    require(!logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
    require(diagnostics.has_code(logit::ConfigurationErrorCode::MissingProgrammaticBinding));
    require(factory.calls == 0);

    resolver.provide_null_binding = false;
    resolver.provide_wrong_type = true;
    logit::ConfigurationBindingSet bindings;
    bindings.set("value", std::shared_ptr<int>(new int(1)));
    require(bindings.get<int>("value"));
    require(!bindings.get<std::string>("value"));
    resolver.provide_wrong_type = false;

    resolver.provide_binding = true;
    resolver.provide_wrong_type = true;
    factory.calls = 0;
    loggers.clear();
    loggers.push_back(sentinel);
    require(!logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
    require(diagnostics.has_code(logit::ConfigurationErrorCode::InstantiationFailed));
    require(factory.calls == 1);
    require(loggers.size() == 1);
    require(loggers[0] == sentinel);
    resolver.provide_wrong_type = false;

    resolver.provide_binding = true;
    factory.calls = 0;
    logit::ConfigurationMaterializedLogger second = first;
    second.id = "second";
    plan.loggers.push_back(second);
    resolver.calls = 0;
    resolver.missing_at = 2;
    require(!logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
    require(diagnostics.has_code(logit::ConfigurationErrorCode::MissingProgrammaticBinding));
    require(factory.calls == 0);
    require(loggers.size() == 1);
    require(loggers[0] == sentinel);

    resolver.provide_binding = true;
    resolver.missing_at = -1;
    factory.fail_at = 2;
    require(!logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
    require(diagnostics.has_code(logit::ConfigurationErrorCode::InstantiationFailed));
}

void test_builtin_runtime_factory_consumes_materialized_plan() {
    logit::ConfigurationDocument document;
    document.schema_version = 1;
    logit::ConfigurationLoggerSpec logger;
    logger.id = "memory-runtime";
    logger.type = "memory";
    document.loggers.push_back(logger);

    logit::BuiltinConfigurationMaterializer materializer;
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics diagnostics;
    require(logit::materialize_configuration(document, materializer, plan, diagnostics));

    RecordingBindingResolver resolver;
    logit::BuiltinConfigurationLoggerFactory factory;
    std::vector<std::shared_ptr<logit::ILogger>> loggers;
    require(logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
    require(diagnostics.empty());
    require(loggers.size() == 1);
    require(std::dynamic_pointer_cast<logit::MemoryLogger>(loggers[0]));
}

struct EmptyBindingResolver : logit::ConfigurationBindingResolver {
    bool resolve(const logit::ConfigurationMaterializedLogger&,
                 logit::ConfigurationBindingSet&,
                 logit::ConfigurationDiagnostics&) const override {
        return true;
    }
};

struct PreconfiguredLoggerFactory : logit::ConfigurationLoggerFactory {
    std::shared_ptr<logit::ILogger> instantiate(
        const logit::ConfigurationMaterializedLogger&,
        const logit::ConfigurationBindingSet&,
        logit::ConfigurationDiagnostics&) const override {
        std::shared_ptr<logit::MemoryLogger> logger(new logit::MemoryLogger());
        logger->set_log_level(logit::LogLevel::LOG_LVL_ERROR);
        return logger;
    }
};

void test_legacy_instantiation_preserves_factory_contract() {
    logit::ConfigurationPlan plan;
    plan.schema_version = 1;
    logit::ConfigurationMaterializedLogger entry;
    entry.id = "legacy";
    entry.type = "custom";
    entry.strategy.has_level = true;
    entry.strategy.level = logit::LogLevel::LOG_LVL_INFO;
    entry.strategy.has_formatter = true;
    entry.strategy.formatter.type = "unsupported";
    plan.loggers.push_back(entry);

    EmptyBindingResolver resolver;
    PreconfiguredLoggerFactory factory;
    logit::ConfigurationDiagnostics diagnostics;
    std::vector<std::shared_ptr<logit::ILogger> > loggers;
    require(logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
    require(diagnostics.empty());
    require(loggers.size() == 1);
    require(loggers[0]->get_log_level() == logit::LogLevel::LOG_LVL_ERROR);

    logit::ConfigurationPreparedSet prepared;
    require(!logit::prepare_configuration(plan, resolver, factory, prepared, diagnostics));
    require(diagnostics.has_code(logit::ConfigurationErrorCode::InvalidValue));
}

void test_prepared_runtime_applies_strategy_atomically() {
    logit::ConfigurationDocument document;
    document.schema_version = 1;

    logit::ConfigurationLoggerSpec patterned;
    patterned.id = "patterned";
    patterned.type = "memory";
    patterned.strategy.has_level = true;
    patterned.strategy.level = logit::LogLevel::LOG_LVL_INFO;
    patterned.strategy.has_formatter = true;
    patterned.strategy.formatter.has_pattern = true;
    patterned.strategy.formatter.pattern = "%l|%v";
    document.loggers.push_back(patterned);

    logit::ConfigurationLoggerSpec json;
    json.id = "json";
    json.type = "memory";
    json.strategy.has_formatter = true;
    json.strategy.formatter.has_json_format = true;
    json.strategy.formatter.json_format = true;
    document.loggers.push_back(json);

    logit::ConfigurationLoggerSpec defaults;
    defaults.id = "defaults";
    defaults.type = "memory";
    document.loggers.push_back(defaults);

    logit::BuiltinConfigurationMaterializer materializer;
    logit::ConfigurationPlan plan;
    logit::ConfigurationDiagnostics diagnostics;
    require(logit::materialize_configuration(document, materializer, plan, diagnostics));

    EmptyBindingResolver resolver;
    logit::BuiltinConfigurationLoggerFactory factory;
    logit::ConfigurationPreparedSet prepared;
    require(logit::prepare_configuration(plan, resolver, factory, prepared, diagnostics));
    require(prepared.schema_version == 1);
    require(prepared.loggers.size() == 3);
    require(prepared.loggers[0].id == "patterned");
    require(prepared.loggers[1].id == "json");
    require(prepared.loggers[2].id == "defaults");
    require(prepared.loggers[0].level == logit::LogLevel::LOG_LVL_INFO);
    require(prepared.loggers[1].level == logit::LogLevel::LOG_LVL_TRACE);
    require(prepared.loggers[0].formatter);
    require(prepared.loggers[1].formatter);
    require(prepared.loggers[2].formatter);

    logit::LogRecord record(logit::LogLevel::LOG_LVL_INFO, 0, "test.cpp", 7,
                            "test", "hello", "", -1, false);
    require(prepared.loggers[0].formatter->format(record) == "INFO|hello");
    require(prepared.loggers[1].formatter->format(record).find("\"format\"") != std::string::npos);
    logit::SimpleLogFormatter default_formatter;
    require(prepared.loggers[2].formatter->format(record) == default_formatter.format(record));
    require(prepared.loggers[0].logger->get_log_level() == logit::LogLevel::LOG_LVL_INFO);

    const logit::ConfigurationPreparedLogger retained = prepared.loggers[0];
    prepared.loggers.clear();
    require(retained.logger->get_log_level() == logit::LogLevel::LOG_LVL_INFO);
    require(retained.formatter->format(record) == "INFO|hello");

    logit::ConfigurationPreparedSet sentinel;
    logit::ConfigurationPreparedLogger existing;
    existing.id = "existing";
    sentinel.loggers.push_back(existing);
    logit::ConfigurationMaterializedLogger invalid = plan.loggers[0];
    invalid.strategy.has_formatter = true;
    invalid.strategy.formatter.type = "unsupported";
    plan.loggers[0] = invalid;
    require(!logit::prepare_configuration(plan, resolver, factory, sentinel, diagnostics));
    require(diagnostics.has_code(logit::ConfigurationErrorCode::InvalidValue));
    require(diagnostics.items()[0].path == "loggers[0].strategy.formatter.type");
    require(sentinel.loggers.size() == 1);
    require(sentinel.loggers[0].id == "existing");
}

void test_builtin_runtime_factory_supports_payload_backends() {
#if defined(LOGIT_WITH_MDBX)
    {
        const std::string path = "configuration_runtime_mdbx_test.mdbx";
        std::remove(path.c_str());
        std::remove((path + "-lck").c_str());
        logit::ConfigurationDocument document;
        document.schema_version = 1;
        logit::ConfigurationLoggerSpec logger;
        logger.id = "mdbx-runtime";
        logger.type = "mdbx";
        logger.backend["path"] = logit::ConfigurationValue::make_string(path);
        logger.backend["async"] = logit::ConfigurationValue::make_boolean(false);
        document.loggers.push_back(logger);

        logit::BuiltinConfigurationMaterializer materializer;
        logit::ConfigurationPlan plan;
        logit::ConfigurationDiagnostics diagnostics;
        require(logit::materialize_configuration(document, materializer, plan, diagnostics));
        RecordingBindingResolver resolver;
        logit::BuiltinConfigurationLoggerFactory factory;
        std::vector<std::shared_ptr<logit::ILogger>> loggers;
        require(logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
        require(loggers.size() == 1);
        require(std::dynamic_pointer_cast<logit::MdbxLogger>(loggers[0]));
        loggers.clear();

        OptionalErrorBindingResolver optional_resolver;
        optional_resolver.provide_error = true;
        require(logit::instantiate_configuration(plan, optional_resolver, factory, loggers, diagnostics));
        require(loggers.size() == 1);
        require(std::dynamic_pointer_cast<logit::MdbxLogger>(loggers[0]));
        loggers.clear();

        optional_resolver.provide_wrong_type = true;
        std::shared_ptr<logit::ILogger> sentinel(new logit::MemoryLogger());
        loggers.push_back(sentinel);
        require(!logit::instantiate_configuration(plan, optional_resolver, factory, loggers, diagnostics));
        require(diagnostics.has_code(logit::ConfigurationErrorCode::InstantiationFailed));
        require(loggers.size() == 1);
        require(loggers[0] == sentinel);

        optional_resolver.provide_wrong_type = false;
        optional_resolver.provide_empty = true;
        require(!logit::instantiate_configuration(plan, optional_resolver, factory, loggers, diagnostics));
        require(diagnostics.has_code(logit::ConfigurationErrorCode::InstantiationFailed));
        require(diagnostics.items()[0].path == "loggers[0].binding.on_error");
        require(loggers.size() == 1 && loggers[0] == sentinel);

        std::remove(path.c_str());
        std::remove((path + "-lck").c_str());
    }

#if !defined(LOGIT_HAS_ZLIB) || !defined(LOGIT_HAS_ZSTD)
    {
        logit::ConfigurationDocument document;
        document.schema_version = 1;
        logit::ConfigurationLoggerSpec logger;
        logger.id = "mdbx-unavailable-compression";
        logger.type = "mdbx";
#if !defined(LOGIT_HAS_ZLIB)
        logger.backend["payload_compression"] = logit::ConfigurationValue::make_string("gzip");
#else
        logger.backend["payload_compression"] = logit::ConfigurationValue::make_string("zstd");
#endif
        document.loggers.push_back(logger);
        logit::BuiltinConfigurationMaterializer materializer;
        logit::ConfigurationPlan plan;
        logit::ConfigurationDiagnostics diagnostics;
        require(!logit::materialize_configuration(document, materializer, plan, diagnostics));
        require(diagnostics.has_code(logit::ConfigurationErrorCode::UnavailableBackend));
        require(diagnostics.items()[0].path == "loggers[0].backend.payload_compression");
    }
#endif
#endif
#if defined(LOGIT_WITH_OTLP)
    {
        logit::ConfigurationDocument document;
        document.schema_version = 1;
        logit::ConfigurationLoggerSpec logger;
        logger.id = "otlp-payload-runtime";
        logger.type = "otlp_payload";
        logger.backend["async"] = logit::ConfigurationValue::make_boolean(false);
        document.loggers.push_back(logger);

        logit::BuiltinConfigurationMaterializer materializer;
        logit::ConfigurationPlan plan;
        logit::ConfigurationDiagnostics diagnostics;
        require(logit::materialize_configuration(document, materializer, plan, diagnostics));
        PayloadBindingResolver resolver;
        logit::BuiltinConfigurationLoggerFactory factory;
        std::vector<std::shared_ptr<logit::ILogger>> loggers;
        require(logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
        require(loggers.size() == 1);
        require(std::dynamic_pointer_cast<logit::OtlpPayloadLogger>(loggers[0]));
    }
    {
        logit::ConfigurationDocument document;
        document.schema_version = 1;
        logit::ConfigurationLoggerSpec logger;
        logger.id = "otlp-http-runtime";
        logger.type = "otlp_http";
        logger.backend["async"] = logit::ConfigurationValue::make_boolean(false);
        document.loggers.push_back(logger);

        logit::BuiltinConfigurationMaterializer materializer;
        logit::ConfigurationPlan plan;
        logit::ConfigurationDiagnostics diagnostics;
        require(logit::materialize_configuration(document, materializer, plan, diagnostics));
        RecordingBindingResolver resolver;
        logit::BuiltinConfigurationLoggerFactory factory;
        std::vector<std::shared_ptr<logit::ILogger>> loggers;
        require(logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
        require(loggers.size() == 1);
        require(std::dynamic_pointer_cast<logit::OtlpHttpLogger>(loggers[0]));
    }
#endif
#if defined(LOGIT_WITH_PROMETHEUS)
    {
        logit::ConfigurationDocument document;
        document.schema_version = 1;
        logit::ConfigurationLoggerSpec logger;
        logger.id = "prometheus-payload-runtime";
        logger.type = "prometheus_payload";
        document.loggers.push_back(logger);

        logit::BuiltinConfigurationMaterializer materializer;
        logit::ConfigurationPlan plan;
        logit::ConfigurationDiagnostics diagnostics;
        require(logit::materialize_configuration(document, materializer, plan, diagnostics));
        PayloadBindingResolver resolver;
        logit::BuiltinConfigurationLoggerFactory factory;
        std::vector<std::shared_ptr<logit::ILogger>> loggers;
        require(logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
        require(loggers.size() == 1);
        require(std::dynamic_pointer_cast<logit::PrometheusPayloadLogger>(loggers[0]));
    }
#endif
#if defined(LOGIT_WITH_PROMETHEUS_SERVER)
    {
        logit::ConfigurationDocument document;
        document.schema_version = 1;
        logit::ConfigurationLoggerSpec logger;
        logger.id = "prometheus-http-runtime";
        logger.type = "prometheus_http";
        logger.backend["start_immediately"] = logit::ConfigurationValue::make_boolean(false);
        document.loggers.push_back(logger);

        logit::BuiltinConfigurationMaterializer materializer;
        logit::ConfigurationPlan plan;
        logit::ConfigurationDiagnostics diagnostics;
        require(logit::materialize_configuration(document, materializer, plan, diagnostics));
        RecordingBindingResolver resolver;
        logit::BuiltinConfigurationLoggerFactory factory;
        std::vector<std::shared_ptr<logit::ILogger>> loggers;
        require(logit::instantiate_configuration(plan, resolver, factory, loggers, diagnostics));
        require(loggers.size() == 1);
        require(std::dynamic_pointer_cast<logit::PrometheusHttpServerLogger>(loggers[0]));
    }
#endif
}

} // namespace

int main() {
    test_backend_limits();
#ifdef LOGIT_WITH_OTLP
    check_otlp_limits<logit::OtlpPayloadLogger>("otlp_payload");
    check_otlp_limits<logit::OtlpHttpLogger>("otlp_http");
    check_empty_callback("otlp_payload");
#endif
#ifdef LOGIT_WITH_PROMETHEUS
    check_empty_callback("prometheus_payload");
#endif
    test_validation_and_materialization();
    test_structural_diagnostics();
    test_nested_values_are_representable();
    test_diagnostics_fail_closed();
    test_plan_is_preserved_on_late_failure();
    test_materializer_is_not_called_after_validation_failure();
    test_builtin_materializer_applies_file_defaults();
    test_builtin_materializer_rejects_unknown_field();
    test_builtin_materializer_handles_optional_backends_explicitly();
    test_materializer_diagnostics_are_rebased_to_logger_index();
    test_callback_backends_record_required_bindings_when_available();
    test_optional_format_defaults_merge_recursively();
    test_runtime_binding_and_instantiation_are_atomic();
    test_builtin_runtime_factory_consumes_materialized_plan();
    test_prepared_runtime_applies_strategy_atomically();
    test_legacy_instantiation_preserves_factory_contract();
    test_builtin_runtime_factory_supports_payload_backends();
    return 0;
}
