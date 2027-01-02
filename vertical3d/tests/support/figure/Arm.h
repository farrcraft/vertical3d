/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/image/Image.h>
#include <api/type/camera/Camera.h>
#include <vertical3d/tests/support/figure/Example.h>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::test {

/**
 * The arm example, whose slots upper and forearm show the two halves of its sleeve. They are welded
 * at the elbow.
 **/
struct Arm final : Example {
    /** The first frame and the last. The elbow is straight on both, and bent between them. **/
    static constexpr int FIRST = 1;
    static constexpr int LAST = 25;
    /** Where the seam is on the images of both halves, from their left side. **/
    static constexpr float SEAM = 0.8F / 1.5F;

    /**
     * @param last the start of the first line to leave out, or empty to run the whole example
     **/
    explicit Arm(const std::string& last = "") :
        Example("arm", last) {
    }

    /**
     * The slots that show the sleeve.
     **/
    static std::vector<std::string> halves() {
        return { "upper", "forearm" };
    }

    /**
     * The points that are in one place at rest, each by its number in the upper half and in the
     * forearm.
     **/
    std::vector<std::pair<std::size_t, std::size_t>> seam() const {
        const std::vector<glm::vec2> over = part("upper").uvs;
        const std::vector<glm::vec2> under = part("forearm").uvs;
        std::vector<std::pair<std::size_t, std::size_t>> met;
        for (std::size_t one = 0; one < over.size(); one++) {
            for (std::size_t other = 0; other < under.size(); other++) {
                if (glm::distance(over[one], under[other]) < 1.0e-5F) {
                    met.emplace_back(one, other);
                }
            }
        }
        return met;
    }

    /**
     * How far the points along the seam are apart as the arm stands, at the most.
     **/
    float gap() const {
        const std::vector<glm::vec2> over = part("upper").positions;
        const std::vector<glm::vec2> under = part("forearm").positions;
        const std::vector<std::pair<std::size_t, std::size_t>> met = seam();
        BOOST_REQUIRE_EQUAL(met.size(), 3U);
        float most = 0.0F;
        for (const auto& [one, other] : met) {
            most = std::max(most, glm::distance(over[one], under[other]));
        }
        return most;
    }

    /**
     * Check that a picture shows nothing of what is behind the arm along the seam. A pixel there
     * may be as near in brightness to what is behind as the nearer half beside it is, and no more
     * than a quarter of the way on from there.
     *
     * @param picture one whose top left corner shows nothing but what is behind the figure
     * @param camera what the picture was taken through
     **/
    void closed(const v3d::image::Image& picture, const v3d::type::camera::Camera& camera) const {
        // past the darker rim of the paint, and far enough from the seam to be in one half alone
        constexpr int rim = 8;
        constexpr float aside = 0.03F;
        const boost::shared_ptr<v3d::image::Image> sleeve = paint("upper");
        const v3d::animation::rig::Part over = part("upper");
        const v3d::animation::rig::Part under = part("forearm");
        const int column = static_cast<int>(SEAM * static_cast<float>(sleeve->width()));
        const int behind = brightnessAt(picture, { 0, 0 });
        std::size_t along = 0;
        std::size_t open = 0;
        for (int row = 0; row < static_cast<int>(sleeve->height()); row++) {
            if (!painted(*sleeve, { column, row }, rim)) {
                continue;
            }
            along++;
            const float down = (static_cast<float>(row) + 0.5F) / static_cast<float>(sleeve->height());
            const std::optional<glm::vec2> above = placeOf(over, { SEAM - aside, down });
            const std::optional<glm::vec2> below = placeOf(under, { SEAM + aside, down });
            const std::optional<glm::vec2> edge = placeOf(over, { SEAM - 1.0e-4F, down });
            BOOST_REQUIRE(above && below && edge);
            const int beside = std::min(std::abs(brightnessAt(picture, pixelAt(picture, camera, *above)) - behind),
                std::abs(brightnessAt(picture, pixelAt(picture, camera, *below)) - behind));
            const int between = std::abs(brightnessAt(picture, pixelAt(picture, camera, *edge)) - behind);
            open += between * 4 < beside * 3 ? 1U : 0U;
        }
        BOOST_CHECK_GT(along, 30U);
        BOOST_CHECK_EQUAL(open, 0U);
    }

 private:
    /** The sum of the channels of a pixel that is in a picture. **/
    static int brightnessAt(const v3d::image::Image& picture, const glm::ivec2& at) {
        BOOST_REQUIRE(at.x >= 0 && at.y >= 0 && at.x < static_cast<int>(picture.width()) && at.y < static_cast<int>(picture.height()));
        const std::size_t pixel = (static_cast<std::size_t>(at.y) * picture.width()) + static_cast<std::size_t>(at.x);
        const unsigned char* const colour = picture.data() + (pixel * (picture.bpp() / 8U));
        return static_cast<int>(colour[0]) + static_cast<int>(colour[1]) + static_cast<int>(colour[2]);
    }
};

};  // namespace v3d::editor::test
