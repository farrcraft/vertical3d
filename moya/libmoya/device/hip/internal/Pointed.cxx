/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/hip/internal/Pointed.h>

#include <cstddef>
#include <cstdlib>
#include <optional>
#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device::hip::internal {

Pointed::Pointed(const boost::filesystem::path & runtime) : hip_(variable("HIP_PATH")), rocm_(variable("ROCM_PATH")) {
    setVariable("HIP_PATH", runtime.parent_path().parent_path().string());
    setVariable("ROCM_PATH", std::nullopt);
}

Pointed::~Pointed() {
    setVariable("HIP_PATH", hip_);
    setVariable("ROCM_PATH", rocm_);
}

std::optional<std::string> Pointed::variable(const char * name) {
#ifdef _WIN32
    char * value = nullptr;
    std::size_t length = 0;
    if (_dupenv_s(&value, &length, name) != 0 || value == nullptr) {
        return std::nullopt;
    }
    std::string out(value);
    std::free(value);  // NOLINT(cppcoreguidelines-no-malloc, cppcoreguidelines-owning-memory)
    return out;
#else
    const char * value = std::getenv(name);  // NOLINT(concurrency-mt-unsafe) - read once, while the HIP library starts
    return value == nullptr ? std::nullopt : std::optional<std::string>(value);
#endif
}

void Pointed::setVariable(const char * name, const std::optional<std::string> & value) {
#ifdef _WIN32
    static_cast<void>(_putenv_s(name, value ? value->c_str() : ""));
#else
    if (value) {
        static_cast<void>(setenv(name, value->c_str(), 1));  // NOLINT(concurrency-mt-unsafe) - set once, while the HIP library starts
    } else {
        static_cast<void>(unsetenv(name));  // NOLINT(concurrency-mt-unsafe) - set once, while the HIP library starts
    }
#endif
}

};  // namespace v3d::moya::device::hip::internal
