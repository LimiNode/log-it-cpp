#include <logit.hpp>
#if defined(LOGIT_HAS_ZSTD)
#include <zstd.h>
#include <string>
#include <vector>
#include <fstream>
#include <chrono>

int main() {
    logit::FileLogger::Config cfg;
    cfg.directory = "zstd_test_" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    cfg.compress = logit::CompressType::ZSTD;
    cfg.compress_level = 3;
    const std::string msg(ZSTD_CStreamInSize() * 2, 'z');
    cfg.max_file_size_bytes = msg.size() + 2;
    cfg.compress_async = false;
    logit::Logger::get_instance().add_logger(
        std::unique_ptr<logit::FileLogger>(new logit::FileLogger(cfg)),
        std::unique_ptr<logit::SimpleLogFormatter>(new logit::SimpleLogFormatter("%v")));

    LOGIT_INFO(msg);
    LOGIT_INFO(msg);
    LOGIT_WAIT();
    std::string current = LOGIT_GET_LAST_FILE_PATH(0);

    std::string rotated = current;
    size_t pos = rotated.rfind(".log");
    rotated.insert(pos, ".001");
    rotated += ".zst";

    const logit::LogFileReadResult read = LOGIT_READ_LOG_FILE(0, rotated);
    if (!read.ok || read.content.find(msg) == std::string::npos) return 1;
    const std::vector<std::string> requested = {rotated};
    const std::vector<logit::LogFileReadResult> read_many =
        LOGIT_READ_LOG_FILES(0, requested);
    if (read_many.size() != 1 || !read_many[0].ok ||
        read_many[0].content.find(msg) == std::string::npos) return 1;

    std::ifstream in(rotated.c_str(), std::ios::binary | std::ios::ate);
    if (!in) return 1;
    std::streamsize size = in.tellg();
    in.seekg(0, std::ios::beg);
    std::vector<char> compressed(static_cast<size_t>(size));
    if (!in.read(compressed.data(), size)) return 1;

    in.close();
    std::vector<char> decompressed(msg.size() + 2);
    size_t ret = ZSTD_decompress(decompressed.data(), decompressed.size(), compressed.data(), compressed.size());
    if (ZSTD_isError(ret)) return 1;
    std::string out(decompressed.data(), ret);
    if (out != read.content || out != read_many[0].content) return 1;
    std::ofstream truncated(rotated.c_str(), std::ios::binary | std::ios::trunc);
    truncated.write(compressed.data(), size - 1);
    truncated.close();
    if (!truncated) return 1;
    const auto bad = LOGIT_READ_LOG_FILE(0, rotated);
    const bool ok = !bad.ok && bad.content.empty();
    LOGIT_SHUTDOWN();
    return ok ? 0 : 1;
}
#else
int main() { return 0; }
#endif
