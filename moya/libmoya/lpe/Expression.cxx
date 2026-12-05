/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/lpe/Expression.h>

#include <api/type/Failure.h>
#include <api/type/Place.h>
#include <moya/libmoya/lpe/internal/Reader.h>
#include <moya/libmoya/lpe/Pattern.h>

#include <expected>
#include <string>
#include <vector>

namespace v3d::moya::lpe {

std::expected<Pattern, v3d::type::Failure> parse(const std::string & text, const std::vector<std::string> & labels) {
    try {
        return internal::Reader(text, labels).whole();
    } catch (const internal::Reader::Stopped & stopped) {
        return v3d::type::fail(stopped.reason, v3d::type::Place { .source = {}, .line = 1, .column = stopped.place + 1 });
    }
}

};  // namespace v3d::moya::lpe
