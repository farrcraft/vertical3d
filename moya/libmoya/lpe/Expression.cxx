/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/lpe/Expression.h>

#include <api/type/Failure.h>
#include <api/type/Place.h>
#include <moya/libmoya/lpe/internal/Reader.h>
#include <moya/libmoya/lpe/Pattern.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>
#include <utility>
#include <vector>

namespace v3d::moya::lpe {

std::expected<Pattern, v3d::type::Failure> parse(const std::string & text, const std::vector<std::string> & labels) {
    try {
        return internal::Reader(text, labels).whole();
    } catch (const internal::Reader::Stopped & stopped) {
        return v3d::type::fail(stopped.reason, v3d::type::Place { .source = {}, .line = 1, .column = stopped.place + 1 });
    }
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the expressions, then the groups
std::vector<std::string> labelsOf(const std::vector<std::string> & expressions, const std::vector<std::string> & groups) {
    std::vector<std::string> out = groups;
    for (const std::string & expression : expressions) {
        for (std::size_t open = expression.find('\''); open != std::string::npos;) {
            const std::size_t close = expression.find('\'', open + 1U);
            if (close == std::string::npos) {
                break;
            }
            std::string label = expression.substr(open + 1U, close - open - 1U);
            if (std::find(out.begin(), out.end(), label) == out.end()) {
                out.push_back(std::move(label));
            }
            open = expression.find('\'', close + 1U);
        }
    }
    return out;
}

};  // namespace v3d::moya::lpe
