/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::moya::device {

/**
 * What a device traces rays through: a scene's prototypes in the device's memory, in the form its
 * traversal reads. A device builds its own, from an assembly of hierarchies or from triangles
 * placed for the brute-force traversal, and a device's work takes only a traversal that device
 * built. Host code holds one and never looks inside it.
 **/
class Traversal {
 public:
    Traversal() = default;
    Traversal(const Traversal &) = delete;
    Traversal & operator=(const Traversal &) = delete;
    Traversal(Traversal &&) = delete;
    Traversal & operator=(Traversal &&) = delete;
    virtual ~Traversal() = default;
};

};  // namespace v3d::moya::device
