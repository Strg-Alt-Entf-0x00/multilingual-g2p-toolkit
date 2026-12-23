/**
 * @file mg2p.hpp
 * @brief Zero-overhead header-only C++17/20 RAII wrapper for Multilingual G2P
 *
 * Keeps the core engine in pure ISO C99 (universal ABI for ESP-IDF, C, Python,
 * Node, Rust, WASM) while offering idiomatic, exception-safe C++ ergonomics.
 */

#ifndef MG2P_HPP
#define MG2P_HPP

#include "mg2p.h"

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace mg2p {

class Error : public std::runtime_error {
public:
    explicit Error(mg2p_err_t code)
        : std::runtime_error(mg2p_err_str(code)), code_(code) {}
    mg2p_err_t code() const noexcept { return code_; }

private:
    mg2p_err_t code_;
};

class Engine {
public:
    explicit Engine(const std::string& locale,
                    const mg2p_config_t* config = nullptr)
        : handle_(nullptr), locale_(locale) {
        mg2p_err_t err = mg2p_init(locale.c_str(), config, &handle_);
        if (err != MG2P_OK) {
            throw Error(err);
        }
    }

    ~Engine() {
        if (handle_) {
            mg2p_deinit(handle_);
            handle_ = nullptr;
        }
    }

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    Engine(Engine&& other) noexcept
        : handle_(other.handle_), locale_(std::move(other.locale_)) {
        other.handle_ = nullptr;
    }

    Engine& operator=(Engine&& other) noexcept {
        if (this != &other) {
            if (handle_) mg2p_deinit(handle_);
            handle_ = other.handle_;
            locale_ = std::move(other.locale_);
            other.handle_ = nullptr;
        }
        return *this;
    }

    std::string phonemize(std::string_view text, bool ipa = true,
                          bool rules_only = false) const {
        std::string input(text);
        std::string out(1024, '\0');
        mg2p_options_t opts = MG2P_OPTIONS_DEFAULT();
        opts.format = ipa ? MG2P_FORMAT_IPA : MG2P_FORMAT_KIRSHENBAUM;
        opts.rules_only = rules_only;

        mg2p_err_t err = mg2p_phonemize_ex(
            handle_, input.c_str(), out.data(), out.size(), &opts);
        if (err != MG2P_OK) {
            throw Error(err);
        }
        out.resize(std::char_traits<char>::length(out.c_str()));
        return out;
    }

    std::vector<mg2p_segment_t> phonemize_stream(std::string_view text) const {
        std::string input(text);
        std::vector<mg2p_segment_t> segs(256);
        mg2p_stream_t stream{};
        mg2p_err_t err = mg2p_phonemize_stream(
            handle_, input.c_str(), segs.data(), segs.size(), &stream);
        if (err != MG2P_OK) {
            throw Error(err);
        }
        segs.resize(stream.segment_count);
        return segs;
    }

    const std::string& locale() const noexcept { return locale_; }
    size_t heap_usage() const noexcept { return mg2p_get_heap_usage(handle_); }
    mg2p_handle_t raw() const noexcept { return handle_; }

    static std::vector<std::string> available_locales() {
        size_t count = 0;
        const char** raw_locales = mg2p_get_locales(&count);
        std::vector<std::string> result;
        result.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            result.emplace_back(raw_locales[i]);
        }
        return result;
    }

private:
    mg2p_handle_t handle_;
    std::string locale_;
};

} // namespace mg2p

#endif // MG2P_HPP
