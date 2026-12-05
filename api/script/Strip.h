/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <string_view>

namespace v3d::script {

/**
 * Take the types out of TypeScript, and leave JavaScript to run.
 *
 * Each annotation, type argument, assertion and declaration of types is blanked with spaces,
 * and its line breaks are kept, so every line and column of the JavaScript is where it was. A
 * return type that runs onto another line takes the ) before it to its end, since => may not
 * follow a line break. Syntax with no JavaScript to keep when its types go is refused: an
 * enum, a namespace, a parameter property, a type assertion written `<T>value`, import = and
 * export =. A source that does not read as TypeScript is refused too.
 *
 * The types are never checked.
 *
 * @return the JavaScript left, the source's length and lines, or why the source was refused and
 *         at which line and column, counted from 1 and the column in bytes
 **/
[[nodiscard]] std::expected<std::string, v3d::type::Failure> strip(std::string_view source);

};  // namespace v3d::script
