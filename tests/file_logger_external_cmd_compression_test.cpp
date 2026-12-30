#include <logit.hpp>
#if defined(LOGIT_HAS_ZLIB)
#include <zlib.h>
#include <chrono>
#include <fstream>
#include <string>

int main() {
#ifdef _WIN32
    // The test exercises the platform's external `gzip` command.  Windows
    // CI does not promise a POSIX shell or gzip executable, so let CTest mark
    // this environment-only case as skipped.
    return 77;
#else
    logit::FileLogger::Config cfg;
    cfg.directory = "ext_cmd_test_" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    cfg.compress = logit::CompressType::EXTERNAL_CMD;
    cfg.external_cmd = "gzip -k {file}";
    cfg.max_file_size_bytes = 20;
    cfg.max_rotated_files = 1;
    cfg.compress_async = true;
    logit::Logger::get_instance().add_logger(
        std::unique_ptr<logit::FileLogger>(new logit::FileLogger(cfg)),
        std::unique_ptr<logit::SimpleLogFormatter>(new logit::SimpleLogFormatter("%v")));

    const std::string msg = "0123456789";
    LOGIT_INFO("first-file");
    LOGIT_INFO(msg);
    LOGIT_INFO(msg);
    LOGIT_WAIT();
    std::string current = LOGIT_GET_LAST_FILE_PATH(0);

    // gzip -k leaves two representations of one rotation. A wait must cover
    // compression and retention must keep or expire the pair as a unit.
    const auto base = current.substr(0, current.rfind(".log"));
    if (std::ifstream(base + ".001.log") || std::ifstream(base + ".001.log.gz")) return 1;
    const auto rotated = base + ".002.log";
    if (!std::ifstream(rotated)) return 1;
    std::string gz = rotated + ".gz";

    gzFile gzfile = gzopen(gz.c_str(), "rb");
    if (!gzfile) return 1;
    char buf[128];
    std::string out;
    int n;
    while ((n = gzread(gzfile, buf, sizeof(buf))) > 0) out.append(buf, n);
    gzclose(gzfile);
    LOGIT_SHUTDOWN();
    return out.find(msg) != std::string::npos ? 0 : 1;
#endif
}
#else
int main() { return 0; }
#endif
