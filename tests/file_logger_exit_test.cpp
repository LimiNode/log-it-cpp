#include <logit.hpp>
#include <fstream>
#include <memory>

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    logit::FileLogger::Config config;
    config.directory = argv[1];
    config.async = false;
    logit::Logger::get_instance().add_logger(
        std::unique_ptr<logit::ILogger>(new logit::FileLogger(config)),
        std::unique_ptr<logit::ILogFormatter>(new logit::SimpleLogFormatter("%v")));
    LOGIT_INFO("final-message");
    if (argv[2][0] == 'w') {
        LOGIT_WAIT();
        const auto path = LOGIT_GET_LAST_FILE_PATH(0);
        std::ifstream in(path.c_str());
        std::string line;
        if (!std::getline(in, line) || line != "final-message") return 2;
    }
    if (argv[2][0] == 's') LOGIT_SHUTDOWN();
    // Otherwise leave the registered backend to the normal atexit handler.
    return 0;
}
