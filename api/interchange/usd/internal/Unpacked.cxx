/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Unpacked.h"

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::interchange::usd::internal {

Unpacked::Unpacked() : folder_(boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_usdz_%%%%-%%%%-%%%%")) {
    boost::filesystem::create_directories(folder_);
}

Unpacked::~Unpacked() {
    boost::system::error_code ignored;
    boost::filesystem::remove_all(folder_, ignored);
}

const boost::filesystem::path& Unpacked::folder() const noexcept {
    return folder_;
}

};  // namespace v3d::interchange::usd::internal
