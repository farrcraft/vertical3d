/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/wrap/Binding.h>
#include <vertical3d/src/store/Buffer.h>
#include <vertical3d/src/store/codec/Codec.h>

#include <expected>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::internal {

/**
 * A wrap's binding as its document holds it: the numberings and whether the surface is mirrored in
 * the deformer's payload, and the vertices and the places in two blobs, "rest" and "places".
 **/
using Bound = boost::shared_ptr<const scene::deform::wrap::Binding>;

/**
 * @return what the payload holds of a binding, which is null for a wrap that is not bound
 **/
boost::json::value encoded(const Bound& binding);

/**
 * @return the blobs of a binding, or none for a wrap that is not bound
 **/
std::vector<Buffer> blobsOf(const Bound& binding);

/**
 * Read a binding from its payload and its blobs.
 *
 * @return the binding, null for a wrap that is not bound, or why it cannot be read
 **/
[[nodiscard]] std::expected<Bound, v3d::type::Failure> readBinding(const boost::json::value& payload, const codec::Blobs& blobs);

};  // namespace v3d::editor::store::internal
