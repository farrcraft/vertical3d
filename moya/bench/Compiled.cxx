/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/bench/Compiled.h>

#include <api/type/Failure.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Shader.h>
#include <moya/libmoya/scene/Handle.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::bench {

namespace {

/** The seconds a call takes. **/
template <typename Call>
double seconds(const Call & call) {
    const auto start = std::chrono::steady_clock::now();
    call();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

};  // namespace

std::pair<double, std::string> compiledSource(const std::string & source, std::uint32_t repeats) {
    const std::expected<osl::Library, v3d::type::Failure> & loaded = osl::Library::installed();
    if (!loaded) {
        throw std::runtime_error(loaded.error().describe());
    }
    double fastest = std::numeric_limits<double>::infinity();
    std::string text;
    for (std::uint32_t repeat = 0; repeat < repeats; ++repeat) {
        std::expected<std::string, v3d::type::Failure> compiled;
        fastest = std::min(fastest, seconds([&]() {
            compiled = osl::compile(*loaded, source);
        }));
        if (!compiled) {
            throw std::runtime_error(compiled.error().describe());
        }
        text = std::move(*compiled);
    }
    boost::filesystem::path oso(source);
    oso.replace_extension(".oso");
    std::ofstream out(oso.string(), std::ios::binary | std::ios::trunc);
    out << text;
    if (!out.flush()) {
        throw std::runtime_error("cannot write " + oso.string());
    }
    return { fastest, oso.string() };
}

double compiledMaterial(const material::Library & library, const scene::Scene & scene, const std::string & name, std::uint32_t repeats) {
    const scene::Handle handle = *scene.find("material", name);
    double fastest = std::numeric_limits<double>::infinity();
    for (std::uint32_t repeat = 0; repeat < repeats; ++repeat) {
        std::optional<material::Compiled> made;
        std::vector<std::string> primvars;
        fastest = std::min(fastest, seconds([&]() {
            made.emplace(material::compile(library, scene, handle, primvars));
        }));
        if (made.has_value() && !made->reports.empty()) {
            throw std::runtime_error("material " + name + " compiled with a report: " + made->reports.front());
        }
    }
    return fastest;
}

};  // namespace v3d::moya::bench
