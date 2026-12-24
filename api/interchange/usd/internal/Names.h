/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <set>
#include <string>
#include <string_view>

namespace v3d::interchange::usd::internal {

/**
 * A name a prim or a primvar can take. A name USD takes is kept as it is. Otherwise each character
 * USD refuses becomes an underscore, and a leading digit gains one before it. An empty name becomes
 * the fallback.
 **/
std::string identifierOf(const std::string& name, std::string_view fallback);

/**
 * A name that is not among those taken, which gain it: the name itself, or with _1, _2 and so on
 * after it.
 **/
std::string untaken(const std::string& name, std::set<std::string>* taken);

};  // namespace v3d::interchange::usd::internal
