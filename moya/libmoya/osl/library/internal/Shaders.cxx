/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shaders.h"

#include <OSL/oslcomp.h>
#include <OSL/oslquery.h>

#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/Parameter.h>
#include <moya/libmoya/osl/library/Shader.h>
#include <moya/libmoya/osl/library/internal/Errors.h>

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::moya::osl::library::internal {

namespace {

/** Gives a text to a function that receives it. **/
void give(Text to, void * context, const std::string & text) {
    to(context, text.c_str(), text.size());
}

/** OSL's name of one element of a parameter's type, as Parameter::type says. **/
std::string typeOf(const OSL::OSLQuery::Parameter & parameter) {
    if (parameter.isclosure) {
        return "closure color";
    }
    if (parameter.isstruct) {
        return "struct " + parameter.structname.string();
    }
    return parameter.type.elementtype().c_str();
}

/** A parameter's length, as Parameter::length says. **/
std::int32_t lengthOf(const OSL::OSLQuery::Parameter & parameter) {
    if (parameter.varlenarray || parameter.type.is_unsized_array()) {
        return kAnyLength;
    }
    return parameter.type.arraylen;
}

};  // namespace

std::uint32_t compile(const char * source, std::size_t size, const char * file, const char * headers, void * context, Text compiled, Text failed) {
    static std::mutex one;  // process-wide: one compile at a time in the process
    const std::lock_guard<std::mutex> held(one);
    Errors errors;
    OSL::OSLCompiler compiler(&errors);
    // the source's own directory holds the files it includes, as oslc searches it
    const std::string named(file);
    const std::size_t slash = named.find_last_of("/\\");
    const std::vector<std::string> options { "-I" + (slash == std::string::npos ? std::string(".") : named.substr(0, slash)) };
    std::string oso;
    if (!compiler.compile_buffer(std::string_view(source, size), oso, options, headers, file)) {
        give(failed, context, errors.text().empty() ? std::string("OSL gives no reason") : errors.text());
        return 0;
    }
    give(compiled, context, oso);
    return 1;
}

std::uint32_t query(const char * oso, std::size_t size, void * context, Read read, Text failed) {
    OSL::OSLQuery queried;
    if (!queried.open_bytecode(std::string_view(oso, size))) {
        // OSL's reader writes why to its default error handler, and keeps no reason for the query
        const std::string why = queried.geterror();
        give(failed, context, why.empty() ? std::string("OSL cannot parse it") : why);
        return 0;
    }
    // the texts and arrays each Parameter points into, kept until read returns
    std::vector<std::string> types;
    std::vector<std::vector<const char *>> strings;
    types.reserve(queried.nparams());
    strings.reserve(queried.nparams());
    std::vector<Parameter> parameters;
    parameters.reserve(queried.nparams());
    for (const OSL::OSLQuery::Parameter & each : queried.parameters()) {
        types.push_back(typeOf(each));
        std::vector<const char *> & texts = strings.emplace_back();
        for (const OSL::ustring & text : each.sdefault) {
            texts.push_back(text.c_str());
        }
        parameters.push_back(Parameter { .name = each.name.c_str(),
            .type = types.back().c_str(),
            .length = lengthOf(each),
            .output = each.isoutput ? 1U : 0U,
            .defaulted = each.validdefault ? 1U : 0U,
            .floats = each.fdefault.data(),
            .floatCount = each.fdefault.size(),
            .ints = each.idefault.data(),
            .intCount = each.idefault.size(),
            .strings = texts.data(),
            .stringCount = texts.size() });
    }
    const Shader shader { .name = queried.shadername().c_str(),
        .kind = queried.shadertype().c_str(),
        .parameters = parameters.data(),
        .count = parameters.size() };
    read(context, &shader);
    return 1;
}

};  // namespace v3d::moya::osl::library::internal
