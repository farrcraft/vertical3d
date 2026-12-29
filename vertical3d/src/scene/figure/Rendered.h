/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "Rigs.h"
#include "Surfaces.h"

namespace v3d::editor::scene::figure {

/**
 * The surfaces of a scene's figures as a render shows them.
 *
 * Each figure is posed as the scene's evaluation has it and wears its skin. One that renders do not
 * show is left out, and so are the parts on a joint they do not show. A clip on such a joint still
 * cuts.
 **/
class Rendered final {
 public:
    /**
     * @param locate finds the images. Without it every part is plain
     **/
    explicit Rendered(const Surfaces::Locate& locate = {});

    /**
     * The surfaces of an evaluation of a scene, each figure's from the back to the front.
     *
     * @param scene the same one at each call
     **/
    const Surfaces::Made& of(const Scene& scene, const evaluation::Evaluation& evaluation);

    /**
     * A figure's number in moya's scene, which is its place among the scene's figures, from 1.
     *
     * @param figure the document id of one the last call gave surfaces of
     **/
    std::int32_t number(std::int64_t figure) const;

    /**
     * Why each figure that the last call left out for having no rig has none, as a sentence that
     * names it.
     **/
    const std::vector<std::string>& faults() const noexcept;

 private:
    Rigs rigs_;
    Surfaces surfaces_;
    std::map<std::int64_t, std::int32_t> numbers_;      /**< by document id **/
    std::vector<std::string> faults_;
};

};  // namespace v3d::editor::scene::figure
