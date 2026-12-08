/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Errors.h"

#include <OSL/oslconfig.h>

#include <string>

namespace v3d::moya::osl::library::internal {

void Errors::operator()(int errcode, const std::string & msg) {
    if (errcode != OSL::ErrorHandler::EH_ERROR && errcode != OSL::ErrorHandler::EH_SEVERE && errcode != OSL::ErrorHandler::EH_WARNING) {
        return;
    }
    if (!text_.empty()) {
        text_ += '\n';
    }
    text_ += msg;
}

const std::string & Errors::text() const {
    return text_;
}

void Errors::clear() {
    text_.clear();
}

};  // namespace v3d::moya::osl::library::internal
