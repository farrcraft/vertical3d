/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Warnings.h"

#include <api/log/Logger.h>
#include <api/rib/Parameters.h>

#include <set>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::ri::internal {

Warnings::Warnings(const boost::shared_ptr<v3d::log::Logger> & logger) : logger_(logger) {
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the key, then what is logged
void Warnings::once(const std::string & key, const std::string & message) {
    if (logged_.insert(key).second) {
        logger_->get()->warn("{}", message);
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the request, then its name
void Warnings::unread(const std::string & request, const std::string & name, const v3d::rib::ParameterList & parameters,
    const std::set<std::string> & read) {
    for (const std::string & parameter : parameters.names()) {
        if (read.contains(parameter)) {
            continue;
        }
        std::string named = request;
        if (!name.empty()) {
            named.append(" \"").append(name).append("\"");
        }
        std::string key = named;
        key.append(" ").append(parameter);
        std::string message = named;
        message.append("'s \"").append(parameter).append("\" is not read, so it changes nothing");
        once(key, message);
    }
}

};  // namespace v3d::moya::ri::internal
