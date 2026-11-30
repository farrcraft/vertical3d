/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <memory>
#include <string>

// cgltf's document, declared here so that including this header does not need cgltf's. A
// source that reads the document includes cgltf.h itself.
struct cgltf_data;

namespace v3d::interchange {

/**
 * A glTF 2.0 document as cgltf holds it, ready to read: parsed, its buffers loaded, and every
 * accessor checked against its buffer view and every view against its buffer. cgltf reads an
 * accessor without checking its bounds, so nothing reads a document that has not been checked.
 *
 * The check also requires a primitive's attributes to share one count, and a sampler's output
 * to match its input. It does not compare a skin's inverse bind matrices with its joints.
 *
 * The file owns what cgltf allocated, and frees it when destroyed. Every pointer into data(),
 * an embedded image's bytes among them, is valid only while the file is.
 **/
class GltfFile final {
 public:
    /**
     * Read a .gltf or a .glb, and every buffer it names, through asset::readFile.
     *
     * @return the document, or why not: the file or a buffer cannot be read, the file is not
     *         glTF 2.0 or not valid JSON, or the document fails the check
     **/
    [[nodiscard]] static std::expected<GltfFile, v3d::type::Failure> open(const std::string& path);

    /**
     * @return the document
     **/
    const cgltf_data& data() const noexcept;

 private:
    struct Free {
        void operator()(cgltf_data* data) const noexcept;
    };

    explicit GltfFile(cgltf_data* data) noexcept;

    std::unique_ptr<cgltf_data, Free> data_;
};

};  // namespace v3d::interchange
