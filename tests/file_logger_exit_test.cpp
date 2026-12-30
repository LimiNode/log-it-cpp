#include <logit.hpp>
#include <cstdlib>
#include <fstream>
#include <future>
#include <memory>
#include <string>

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    const std::string mode(argv[2]);
    static std::promise<void> release;
    auto& registry = logit::Logger::get_instance();
    const bool late = mode == "late" || mode == "unique";
    if (late) {
        // Release queued writes after any statics created by the backend have
        // been destroyed, but before the registry's earlier exit hook runs.
        if (std::atexit([] { release.set_value(); }) != 0) return 3;
        const auto gate = release.get_future().share();
        logit::detail::TaskExecutor::get_instance().add_task([gate] { gate.wait(); });
    }
    std::unique_ptr<logit::ILogger> backend;
    if (mode == "unique") {
        const auto dir = logit::get_exec_dir() + "/" + argv[1];
        logit::create_directories(dir);
        std::ofstream(dir + "/unrelated") << "keep"; // Exercise the initial file scan.
        backend.reset(new logit::UniqueFileLogger(argv[1], true));
    } else {
        logit::FileLogger::Config config;
        config.directory = argv[1];
        config.async = late;
        config.max_file_size_bytes = 16;
        backend.reset(new logit::FileLogger(config));
    }
    registry.add_logger(std::move(backend),
        std::unique_ptr<logit::ILogFormatter>(new logit::SimpleLogFormatter("%v")));
    if (mode == "late") LOGIT_INFO("first-record");
    LOGIT_INFO("final-message");
    if (mode == "wait") {
        LOGIT_WAIT();
        const auto path = LOGIT_GET_LAST_FILE_PATH(0);
        std::ifstream in(path.c_str());
        std::string line;
        if (!std::getline(in, line) || line != "final-message") return 2;
    }
    if (mode == "shutdown") LOGIT_SHUTDOWN();
    // Otherwise leave the registered backend to the normal atexit handler.
    return 0;
}
