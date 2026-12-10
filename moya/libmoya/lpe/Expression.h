/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/lpe/Pattern.h>

#include <expected>
#include <string>
#include <vector>

/** Light path expressions, read from OSL's grammar and compiled for the device. Host code. **/
namespace v3d::moya::lpe {

/**
 * An expression read as OSL's light path expressions are written, under a render's labels, as
 * labelsOf() gives them. Spaces between its parts are ignored.
 *
 * - An event is written <type scattering label>, each place a letter, a quoted label, a '.' for
 *   any, or a set of them in brackets, [...], or of all but them, [^...]. Places left off match
 *   anything. The types are C, R, T, V, L, O and B, and the scatterings D, G, S and s.
 * - A type's letter alone is that type's event, and a scattering's letter alone an event of that
 *   scattering. A quoted label alone, such as 'key', is an event of that label, and '.' is any
 *   event.
 * - A set of events in brackets matches any of them, and [^...] any event but them.
 * - Patterns follow one another, are grouped in parentheses, and are alternatives across |.
 *   A pattern is repeated by *, +, ?, {n}, {n,} or {n,m}, a count at most kMostRepeats.
 *
 * An event in a medium, V, has no scattering, so it matches a scattering's place only where that
 * place is left off or is '.'. A scattering's letter alone, such as D, matches no event in a
 * medium. Moya's paths have no background or straight events, so B and s match none.
 *
 * A light carries the label of its light group, and a reflection or a transmission the label of
 * the closure it scatters by. No other event carries one. A label the render's labels do not
 * hold matches none.
 *
 * @return the pattern, or why the expression cannot be read, placed on line 1 at the column,
 *         from 1, where reading stopped
 **/
[[nodiscard]] std::expected<Pattern, v3d::type::Failure> parse(const std::string & text, const std::vector<std::string> & labels);

/**
 * The labels a render's expressions are read under: the names of its light groups, in order, then
 * each label an expression quotes that none of them is, in the order the expressions first quote
 * it. A closure's label that is not among them carries no label, since no expression names it.
 **/
[[nodiscard]] std::vector<std::string> labelsOf(const std::vector<std::string> & expressions, const std::vector<std::string> & groups);

};  // namespace v3d::moya::lpe
