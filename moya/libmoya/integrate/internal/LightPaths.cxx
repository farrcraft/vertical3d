/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/internal/LightPaths.h>

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/kernel/integrate/Expressions.h>
#include <moya/libmoya/lpe/Automaton.h>
#include <moya/libmoya/lpe/Compile.h>
#include <moya/libmoya/channel/Channel.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::integrate::internal {

namespace {

/** The components of a channel a light path expression fills: ACEScg's red, green and blue. **/
constexpr std::uint32_t kComponents = 3;

/** What each state accepts, as one flag for each expression, by its place in the set. **/
std::vector<std::uint32_t> flagsOf(const lpe::Automaton & automaton) {
    std::vector<std::uint32_t> out;
    out.reserve(automaton.accepts.size());
    for (const std::vector<std::uint32_t> & accepted : automaton.accepts) {
        std::uint32_t flags = 0;
        for (const std::uint32_t expression : accepted) {
            flags |= 1U << expression;
        }
        out.push_back(flags);
    }
    return out;
}

};  // namespace

LightPaths::LightPaths(device::Device & device, const std::vector<channel::Channel> & channels, const film::Film & film,
    const std::vector<std::string> & labels, const boost::shared_ptr<log::Logger> & logger) {
    std::vector<std::string> expressions;
    std::vector<kernel::integrate::Expressions::Channel> filled;
    for (const channel::Channel & channel : channels) {
        if (channel.source != channel::Source::Lpe) {
            continue;
        }
        const bool fits = channel.film.components == kComponents && filled.size() < kernel::integrate::kMostExpressions;
        if (!fits) {
            if (logger) {
                logger->get()->warn("channel {} of {} components collects the light path expression {}, which the path tracer fills only for one of {} "
                                    "components among the first {}, so it holds zero",
                    channel.film.name, channel.film.components, channel.sourceName, kComponents, kernel::integrate::kMostExpressions);
            }
            continue;
        }
        expressions.push_back(channel.sourceName);
        filled.push_back(kernel::integrate::Expressions::Channel { .offset = film.offset(channel.film.name), .combine = channel.film.combine });
    }
    std::vector<std::uint32_t> next;
    std::vector<std::uint32_t> accepts;
    if (!filled.empty()) {
        const std::expected<lpe::Compiled, v3d::type::Failure> compiled = lpe::compile(expressions, labels);
        if (compiled) {
            for (const lpe::Compiled::Unread & unread : compiled->unread) {
                if (logger) {
                    logger->get()->warn("the light path expression {} cannot be read, so its channel holds zero: {}", expressions[unread.expression],
                        unread.failure.describe());
                }
            }
            next = compiled->automaton.next;
            symbols_ = compiled->automaton.symbols;
            accepts = flagsOf(compiled->automaton);
        } else {
            if (logger) {
                logger->get()->error("{}, so every channel of a light path expression holds zero", compiled.error().describe());
            }
            filled.clear();
        }
    }
    next_ = device::uploaded(device, next);
    accepts_ = device::uploaded(device, accepts);
    channels_ = device::uploaded(device, filled);
}

kernel::integrate::Expressions LightPaths::view() const {
    return kernel::integrate::Expressions { .next = device::view<std::uint32_t>(*next_),
        .accepts = device::view<std::uint32_t>(*accepts_),
        .channels = device::view<kernel::integrate::Expressions::Channel>(*channels_),
        .symbols = symbols_ };
}

};  // namespace v3d::moya::integrate::internal
