/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/figure/Example.h>

#include <cstddef>
#include <cstdint>
#include <string>

#include <boost/test/unit_test.hpp>

namespace v3d::editor::test {

/**
 * The sleeve example, whose slot sleeve shows a mesh in each of two skins.
 **/
struct Sleeve final : Example {
    /** The frame on which the elbow is bent the furthest. **/
    static constexpr int BENT = 13;
    /** The skins of the figure, in their order. **/
    enum class Skin : std::uint8_t {
        Traced,     /**< its sleeve is the mesh that was traced **/
        Linked      /**< its sleeve is linked to that one **/
    };

    /**
     * @param last the start of the first line to leave out, or empty to run the whole example
     **/
    explicit Sleeve(const std::string& last = "") :
        Example("sleeve", last) {
    }

    /**
     * Have the figure wear a skin, and stand as it does on a frame.
     **/
    void stand(int frame, Skin skin) const {
        v3d::editor::scene::item::flat::Setup setup = figure->setup();
        setup.worn = setup.skins.at(static_cast<std::size_t>(skin)).id;
        BOOST_REQUIRE(document->scene()->setup(figure->id(), setup).has_value());
        document->scene()->frame(frame);
    }
};

};  // namespace v3d::editor::test
