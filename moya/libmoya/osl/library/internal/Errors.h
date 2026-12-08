/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OSL/oslconfig.h>

#include <string>

namespace v3d::moya::osl::library::internal {

/**
 * The errors and warnings OSL reports to a shading system, kept as one text, so that a call that
 * fails can say why. OSL's informational messages are left out.
 **/
class Errors final : public OSL::ErrorHandler {
 public:
    /**
     * Keeps a message of OSL's, on a line of its own.
     *
     * @param errcode the kind of message, as OSL's error handler names it
     * @param msg the message
     **/
    void operator()(int errcode, const std::string & msg) override;

    /** What was kept since the last clear(), or empty. **/
    const std::string & text() const;

    /** Forgets every message kept so far. **/
    void clear();

 private:
    std::string text_;
};

};  // namespace v3d::moya::osl::library::internal
