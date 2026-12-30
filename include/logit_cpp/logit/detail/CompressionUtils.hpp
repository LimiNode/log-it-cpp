#pragma once
#ifndef LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_DETAIL_COMPRESSIONUTILS_HPP_INCLUDED
#define LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_DETAIL_COMPRESSIONUTILS_HPP_INCLUDED

/// \file CompressionUtils.hpp
/// \brief Shared gzip/zstd compression helpers used by OTLP and MDBX backends.

#include <cstddef>
#include <memory>
#include <vector>
#include <string>

#if defined(LOGIT_HAS_ZLIB)
#   include <zlib.h>
#endif

#if defined(LOGIT_HAS_ZSTD)
#   include <zstd.h>
#endif

namespace logit {
namespace detail {

/// \brief Compress a string with gzip.
/// \param input Uncompressed data.
/// \param[out] output Compressed result (valid only on success).
/// \param level Compression level 1-9.
/// \return true on success, false if zlib is unavailable or compression fails.
/// \note Callers must check the return value and handle fallback explicitly.
inline bool compress_string_gzip(const std::string& input, std::string& output, int level) {
#if defined(LOGIT_HAS_ZLIB)
    z_stream zs;
    zs.zalloc = Z_NULL;
    zs.zfree = Z_NULL;
    zs.opaque = Z_NULL;
    zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));
    zs.avail_in = static_cast<uInt>(input.size());
    zs.next_out = Z_NULL;
    zs.avail_out = 0;

    if (level < 1) level = 1;
    if (level > 9) level = 9;

    int window_bits = 15 + 16;
    if (deflateInit2(&zs, level, Z_DEFLATED, window_bits, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        return false;
    }

    output.clear();

    int ret = Z_OK;
    std::size_t offset = 0;
    const std::size_t buf_size = 32768;

    do {
        output.resize(offset + buf_size);
        zs.next_out = reinterpret_cast<Bytef*>(&output[offset]);
        zs.avail_out = static_cast<uInt>(buf_size);

        ret = deflate(&zs, Z_FINISH);
        if (ret == Z_STREAM_ERROR) {
            deflateEnd(&zs);
            return false;
        }

        offset = zs.total_out;
    } while (ret != Z_STREAM_END);

    output.resize(zs.total_out);
    deflateEnd(&zs);
    return true;
#else
    (void)input; (void)output; (void)level;
    return false;
#endif
}

/// \brief Decompress gzip-compressed bytes.
/// \param input Compressed data.
/// \param[out] output Decompressed result (valid only on success).
/// \return true on success, false if zlib is unavailable or decompression fails.
inline bool decompress_string_gzip(const std::string& input, std::string& output) {
    output.clear();
#if defined(LOGIT_HAS_ZLIB)
    z_stream zs = {};
    if (inflateInit2(&zs, 15 + 32) != Z_OK) return false;
    struct EndInflate {
        z_stream* stream;
        ~EndInflate() { inflateEnd(stream); }
    } guard{&zs};

    std::string decoded;
    unsigned char buffer[32768];
    std::size_t offset = 0;
    for (;;) {
        if (!zs.avail_in && offset < input.size()) {
            const std::size_t remaining = input.size() - offset;
            const std::size_t chunk = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
            zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data() + offset));
            zs.avail_in = static_cast<uInt>(chunk);
            offset += chunk;
        }
        zs.next_out = buffer;
        zs.avail_out = sizeof(buffer);
        const uInt before = zs.avail_in;
        const int ret = inflate(&zs, Z_NO_FLUSH);
        if (ret != Z_OK && ret != Z_STREAM_END) return false;
        const std::size_t produced = sizeof(buffer) - zs.avail_out;
        decoded.append(reinterpret_cast<const char*>(buffer), produced);
        if (ret == Z_STREAM_END) {
            if (!zs.avail_in && offset == input.size()) break;
            // Keep unconsumed input, but reset checksums for the next member.
            if (inflateReset(&zs) != Z_OK) return false;
        } else if (before == zs.avail_in && !produced) {
            return false;
        }
    }
    output.swap(decoded);
    return true;
#else
    (void)input; (void)output;
    return false;
#endif
}

/// \brief Compress a string with zstd.
/// \param input Uncompressed data.
/// \param[out] output Compressed result (valid only on success).
/// \param level Compression level 1-19.
/// \return true on success, false if zstd is unavailable or compression fails.
/// \note Callers must check the return value and handle fallback explicitly.
inline bool compress_string_zstd(const std::string& input, std::string& output, int level) {
#if defined(LOGIT_HAS_ZSTD)
    if (level < 1) level = 1;
    if (level > 19) level = 19;

    std::size_t bound = ZSTD_compressBound(input.size());
    output.resize(bound);

    std::size_t result = ZSTD_compress(
        &output[0], output.size(),
        input.data(), input.size(),
        level);

    if (ZSTD_isError(result)) {
        output.clear();
        return false;
    }

    output.resize(result);
    return true;
#else
    (void)input; (void)output; (void)level;
    return false;
#endif
}

/// \brief Decompress zstd-compressed bytes.
/// \param input Compressed data.
/// \param[out] output Decompressed result (valid only on success).
/// \return true on success, false if zstd is unavailable or decompression fails.
inline bool decompress_string_zstd(const std::string& input, std::string& output) {
    output.clear();
#if defined(LOGIT_HAS_ZSTD)
    // The streaming file writer need not advertise a decompressed size.
    std::unique_ptr<ZSTD_DStream, decltype(&ZSTD_freeDStream)> stream(
        ZSTD_createDStream(), &ZSTD_freeDStream);
    if (!stream || ZSTD_isError(ZSTD_initDStream(stream.get()))) return false;
    ZSTD_inBuffer source = {input.data(), input.size(), 0};
    std::vector<char> buffer(ZSTD_DStreamOutSize());
    std::string decoded;
    std::size_t remaining;
    do {
        const std::size_t before = source.pos;
        ZSTD_outBuffer chunk = {buffer.data(), buffer.size(), 0};
        remaining = ZSTD_decompressStream(stream.get(), &chunk, &source);
        if (ZSTD_isError(remaining) || (source.pos == before && !chunk.pos)) return false;
        decoded.append(buffer.data(), chunk.pos);
    } while (remaining || source.pos < source.size);
    output.swap(decoded);
    return true;
#else
    (void)input; (void)output;
    return false;
#endif
}

/// \brief Decompress a file payload based on its compressed suffix.
/// \param filename File name ending in `.gz` or `.zst`.
/// \param input Compressed file bytes.
/// \param[out] output Decompressed result (valid only on success).
/// \return true when the suffix is supported and decompression succeeds.
inline bool decompress_string_by_suffix(
        const std::string& filename,
        const std::string& input,
        std::string& output) {
    if (filename.size() >= 3 &&
        filename.compare(filename.size() - 3, 3, ".gz") == 0) {
        return decompress_string_gzip(input, output);
    }
    if (filename.size() >= 4 &&
        filename.compare(filename.size() - 4, 4, ".zst") == 0) {
        return decompress_string_zstd(input, output);
    }
    output.clear();
    return false;
}

} // namespace detail
} // namespace logit

#endif // LOGIT_CPP_HEADER_LOGIT_CPP_LOGIT_DETAIL_COMPRESSIONUTILS_HPP_INCLUDED
