/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <boost/filesystem/path.hpp>

namespace v3d::interchange::usd::internal {

/**
 * A folder of its own for the layer and the images of a package, removed with this. No other write
 * names it, so the layer OpenUSD holds open from one write is never taken for the next.
 **/
class Unpacked final {
 public:
    Unpacked();
    ~Unpacked();
    Unpacked(const Unpacked&) = delete;
    Unpacked& operator=(const Unpacked&) = delete;

    const boost::filesystem::path& folder() const noexcept;

 private:
    boost::filesystem::path folder_;
};

};  // namespace v3d::interchange::usd::internal
