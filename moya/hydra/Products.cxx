/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Products.h"

#include <api/type/Failure.h>
#include <moya/libmoya/channel/Raw.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Output.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "prim/Primvar.h"
#include "prim/Settings.h"
#include "Setter.h"

namespace v3d::moya::hydra {

namespace {

/** The framebuffer output that holds the channels the bound AOVs read. **/
constexpr std::string_view kBuffers = "hydra";

};  // namespace

Products::Products(scene::Scene & scene, Setter & setter) : scene_(scene), setter_(setter) {}

bool Products::apply(const std::vector<prim::Settings::Product> & products) {
    products_ = products;
    return reconcile();
}

bool Products::bind(const std::vector<Bound> & aovs) {
    aovs_ = aovs;
    return reconcile();
}

std::string Products::read(const std::string & aov) const {
    const auto found = read_.find(aov);
    return found != read_.end() ? found->second : std::string();
}

std::optional<scene::build::Parameters> Products::aovChannel(const std::string & name, std::uint32_t components) {
    const auto raw = [](std::string_view source, std::uint32_t count) {
        return scene::build::Parameters { { "sourceType", scene::Value::string("raw") }, { "sourceName", scene::Value::string(std::string(source)) },
            { "components", scene::Value::integer(static_cast<std::int32_t>(count)) } };
    };
    const std::int32_t held = static_cast<std::int32_t>(std::clamp(components, 1U, 4U));
    static const std::map<std::string, std::string> kHydra { { "depth", "depth" }, { "cameraDepth", "depth" }, { "primId", "instance" }, { "elementId", "face" } };
    if (const auto renamed = kHydra.find(name); renamed != kHydra.end()) {
        return raw(renamed->second, 1U);
    }
    constexpr std::string_view kLpe = "lpe:";
    constexpr std::string_view kPrimvars = "primvars:";
    if (name.starts_with(kLpe) && name.size() > kLpe.size()) {
        return scene::build::Parameters { { "sourceType", scene::Value::string("lpe") }, { "sourceName", scene::Value::string(name.substr(kLpe.size())) },
            { "components", scene::Value::integer(held) } };
    }
    if (name.starts_with(kPrimvars) && name.size() > kPrimvars.size()) {
        return scene::build::Parameters { { "sourceType", scene::Value::string("primvar") },
            { "sourceName", scene::Value::string(prim::Primvar::nameOf(name.substr(kPrimvars.size()))) }, { "components", scene::Value::integer(held) } };
    }
    if (const channel::Raw * value = channel::rawNamed(name); value != nullptr) {
        return raw(value->name, value->components);
    }
    return std::nullopt;
}

scene::build::Parameters Products::fromSettings(const std::string & kind, const prim::Namespaced & settings, const std::vector<std::string> & excluded,
    const std::string & about) {
    scene::build::Parameters out;
    const scene::Schema & schema = scene_.schema();
    const std::vector<scene::Declaration> & declarations = schema.kind(*schema.find(kind)).parameters;
    for (const auto & [name, value] : settings) {
        std::string setting = "the setting moya:";
        setting.append(name).append(" of ").append(about);
        const auto declared = std::ranges::find_if(declarations, [&name](const scene::Declaration & declaration) { return declaration.name == name; });
        if (declared == declarations.end() || std::ranges::find(excluded, name) != excluded.end()) {
            setter_.warn(setting.append(" names no parameter of a ").append(kind).append(" a setting gives, so it changes nothing"));
            continue;
        }
        const std::expected<scene::Value, v3d::type::Failure> parameter = prim::parameterOf(*declared, value);
        if (!parameter) {
            setter_.warn(setting + " " + parameter.error().describe() + ", so it changes nothing");
            continue;
        }
        out.emplace_back(name, *parameter);
    }
    return out;
}

bool Products::made(std::map<std::string, Made> & held, const std::string & kind, const std::string & name, const scene::build::Parameters & parameters) {
    auto found = held.find(name);
    bool edited = false;
    if (found == held.end()) {
        found = held.emplace(name, Made { .handle = scene_.create(kind, name), .set = {} }).first;
        edited = true;
    }
    return setter_.reassign(found->second.handle, kind, found->second.set, parameters) || edited;
}

bool Products::reconcile() {
    Plan wanted;
    for (const prim::Settings::Product & product : products_) {
        plan(wanted, product);
    }
    planAovs(wanted);
    const bool edited = make(wanted);
    return prune(wanted) || edited;
}

void Products::plan(Plan & wanted, const prim::Settings::Product & product) {
    const std::string about = "the render product " + product.path.GetString();
    scene::build::Output written { .file = product.file.empty() ? product.path.GetName() : product.file };
    if (product.type == "deepRaster") {
        written.written = scene::build::Output::Written::Deep;
    } else if (!product.type.empty() && product.type != "raster") {
        setter_.warn(about + " is of the type " + product.type + ", which moya writes no file of, so it is left out");
        return;
    }
    Wanted output { .name = product.path.GetString(), .parameters = written.parameters(), .channels = {} };
    for (auto & parameter : fromSettings("output", product.moya, { "file", "format", "channels" }, about)) {
        output.parameters.push_back(std::move(parameter));
    }
    for (const prim::Settings::Product::Var & var : product.vars) {
        plan(wanted, output, var);
    }
    wanted.outputs.push_back(std::move(output));
}

void Products::plan(Plan & wanted, Wanted & output, const prim::Settings::Product::Var & var) {
    if (var.beauty()) {
        return;
    }
    const std::string about = "the render var " + var.path.GetString();
    std::expected<scene::build::Parameters, v3d::type::Failure> channel = var.channel();
    if (!channel) {
        setter_.warn(about + " " + channel.error().describe() + ", so it is left out");
        return;
    }
    for (auto & parameter : fromSettings("channel", var.moya, { "sourceType", "sourceName" }, about)) {
        channel->push_back(std::move(parameter));
    }
    if (const auto before = wanted.channels.find(var.name); before == wanted.channels.end()) {
        wanted.channels.emplace(var.name, *channel);
        wanted.order.push_back(var.name);
        wanted.namedBy.emplace(var.name, var.path.GetString());
    } else if (before->second != *channel) {
        setter_.warn(about + " names the channel " + var.name + ", which " + wanted.namedBy[var.name] + " names otherwise, so it is that one");
    }
    if (std::ranges::find(output.channels, var.name) == output.channels.end()) {
        output.channels.push_back(var.name);
    }
}

void Products::planAovs(Plan & wanted) {
    read_.clear();
    Wanted buffers { .name = std::string(kBuffers), .parameters = {}, .channels = {} };
    for (const Bound & aov : aovs_) {
        if (!wanted.channels.contains(aov.name)) {
            const std::optional<scene::build::Parameters> channel = aovChannel(aov.name, aov.components);
            if (!channel) {
                setter_.warn("the AOV " + aov.name + " names no channel moya renders, so its buffer is left as it was allocated");
                continue;
            }
            wanted.channels.emplace(aov.name, *channel);
            wanted.order.push_back(aov.name);
        }
        read_[aov.name] = aov.name;
        if (std::ranges::find(buffers.channels, aov.name) == buffers.channels.end()) {
            buffers.channels.push_back(aov.name);
        }
    }
    if (!buffers.channels.empty()) {
        buffers.parameters = scene::build::Output { .file = std::string(kBuffers), .written = scene::build::Output::Written::Framebuffer }.parameters();
        wanted.outputs.push_back(std::move(buffers));
    }
}

bool Products::make(Plan & wanted) {
    bool edited = false;
    for (const std::string & name : wanted.order) {
        edited = made(channels_, "channel", name, wanted.channels.at(name)) || edited;
    }
    for (Wanted & output : wanted.outputs) {
        std::vector<scene::Handle> handles;
        handles.reserve(output.channels.size());
        for (const std::string & channel : output.channels) {
            handles.push_back(channels_.at(channel).handle);
        }
        output.parameters.emplace_back("channels", scene::Value::handles(handles));
        edited = made(outputs_, "output", output.name, output.parameters) || edited;
    }
    return edited;
}

bool Products::prune(const Plan & wanted) {
    bool edited = false;
    // an output no longer wanted is removed before the channels it names
    for (auto output = outputs_.begin(); output != outputs_.end();) {
        const auto kept = [&output](const Wanted & each) {
            return each.name == output->first;
        };
        if (std::ranges::any_of(wanted.outputs, kept)) {
            ++output;
            continue;
        }
        scene_.remove(output->second.handle);
        output = outputs_.erase(output);
        edited = true;
    }
    for (auto channel = channels_.begin(); channel != channels_.end();) {
        if (wanted.channels.contains(channel->first)) {
            ++channel;
            continue;
        }
        scene_.remove(channel->second.handle);
        channel = channels_.erase(channel);
        edited = true;
    }
    return edited;
}

};  // namespace v3d::moya::hydra
