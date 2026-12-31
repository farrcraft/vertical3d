/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/HeadlessRun.h>
#include <vertical3d/src/render/Process.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/figure/Hit.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::test {

/**
 * The project that the sleeve example makes, run by the headless program and read back.
 *
 * It is in a directory of the temporary directory, whose name has a random part since two suites
 * can run at once. It is removed after the case.
 **/
struct Sleeve final {
    /** The frame on which the elbow is bent the furthest. **/
    static constexpr int BENT = 13;
    /** The skins of the figure, in their order. **/
    enum class Skin : std::uint8_t {
        Traced,     /**< its sleeve is the mesh that was traced **/
        Linked      /**< its sleeve is linked to that one **/
    };
    /** How many pixels a picture taken through view() has a side. **/
    static constexpr unsigned int SIZE = 240;

    /**
     * @param last the start of the first line to leave out, or empty to run the whole example
     **/
    explicit Sleeve(const std::string& last = "") :
        project(boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_sleeve_%%%%-%%%%-%%%%")),
        document(boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(), project)),
        figures(boost::make_shared<v3d::editor::view::figure::Figures>([this](const std::string& path) { return v3d::editor::store::fileOf(path, project); },
            [](const std::string& message) { BOOST_ERROR(message); })) {
        const boost::filesystem::path examples(V3D_EXAMPLES);
        boost::filesystem::create_directories(project);
        boost::filesystem::copy(examples / "lamplighter", project / "lamplighter", boost::filesystem::copy_options::recursive);
        std::ifstream stream((examples / "sleeve.ts").string(), std::ios::binary);
        std::string source{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
        if (!last.empty()) {
            const std::size_t end = source.find("\n" + last);
            BOOST_REQUIRE_NE(end, std::string::npos);
            source = source.substr(0, end) + "\nproject.save();\n";
        }
        const boost::filesystem::path script = project / "sleeve.ts";
        std::ofstream(script.string(), std::ios::binary) << source;
        const std::stop_source never;
        BOOST_REQUIRE_EQUAL(v3d::editor::render::runProgram(boost::filesystem::path(V3D_HEADLESS),
            { "--script", script.string(), std::string(v3d::editor::HeadlessRun::PROJECT), project.string() }, never.get_token()), 0);
        BOOST_REQUIRE(document->open(project / v3d::editor::store::Project::MANIFEST).has_value());
        figure = v3d::editor::scene::item::as<v3d::editor::scene::item::flat::Figure>(document->scene()->named("Arm"));
        BOOST_REQUIRE(figure);
    }

    ~Sleeve() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Sleeve(const Sleeve&) = delete;
    Sleeve& operator=(const Sleeve&) = delete;

    /**
     * Have the figure wear a skin, and stand as it does on a frame.
     **/
    void stand(int frame, Skin skin) const {
        v3d::editor::scene::item::flat::Setup setup = figure->setup();
        setup.worn = setup.skins.at(static_cast<std::size_t>(skin)).id;
        BOOST_REQUIRE(document->scene()->setup(figure->id(), setup).has_value());
        document->scene()->frame(frame);
    }

    /**
     * The sleeve as the views show it.
     **/
    v3d::animation::rig::Part part() const {
        const v3d::editor::view::figure::Posed& posed = figures->of(*document->scene()).front();
        const auto found = std::ranges::find_if(posed.parts, [&posed](const v3d::animation::rig::Part& each) {
            return posed.rig->rig.slots[each.slot].name == "sleeve";
        });
        BOOST_REQUIRE(found != posed.parts.end());
        return *found;
    }

    /**
     * The image the sleeve shows, as the scene names it.
     **/
    std::string image() const {
        return figures->of(*document->scene()).front().rig->rig.images.at(part().image).texture;
    }

    /**
     * An orthographic view that holds the arm, straight or bent.
     **/
    static v3d::type::camera::Profile view() {
        v3d::type::camera::Profile made("view");
        made.orthographic(true);
        made.orthoZoom(1.1F);
        made.eye(glm::vec3(0.5F, 0.4F, 5.0F));
        made.lookat(glm::vec3(0.5F, 0.4F, 0.0F));
        made.clipping(glm::vec2(0.1F, 100.0F));
        made.size(glm::uvec2(SIZE, SIZE));
        made.pixelAspect(1.0F);
        return made;
    }

    /**
     * Hold a picture of the arm to the paint of the sleeve's image. The picture shows something at
     * each place that the paint along the outline is taken to, so no part of the outline is cut off
     * or open. The arm is one piece, with no hole in it.
     *
     * @param picture one whose top left corner shows nothing but what is behind the figure
     * @param camera what the picture was taken through
     **/
    void whole(const v3d::image::Image& picture, const v3d::type::camera::Camera& camera) const {
        const boost::shared_ptr<v3d::image::Image> paint = figures->images().of(image()).pixels;
        BOOST_REQUIRE(paint);
        BOOST_REQUIRE_EQUAL(paint->bpp(), 32U);
        const v3d::animation::rig::Part shown = part();
        std::size_t along = 0;
        std::size_t outside = 0;
        std::size_t missing = 0;
        for (int row = 0; row < static_cast<int>(paint->height()); row++) {
            for (int column = 0; column < static_cast<int>(paint->width()); column++) {
                // a renderer mixes a pixel at the edge itself with what is behind it
                if (!painted(*paint, { column, row }, 2) || painted(*paint, { column, row }, 3)) {
                    continue;
                }
                along++;
                const std::optional<glm::vec2> at = placeOf(shown, (glm::vec2(column, row) + 0.5F) / glm::vec2(paint->width(), paint->height()));
                if (!at) {
                    outside++;
                    continue;
                }
                int viewport[4] = { 0, 0, static_cast<int>(picture.width()), static_cast<int>(picture.height()) };
                const glm::ivec2 place(camera.project(glm::vec3(*at, 0.0F), viewport));
                missing += filled(picture, place.y, place.x) ? 0U : 1U;
            }
        }
        BOOST_CHECK_GT(along, 500U);
        BOOST_CHECK_EQUAL(outside, 0U);
        BOOST_CHECK_EQUAL(missing, 0U);
        BOOST_CHECK_EQUAL(pieces(picture, true), 1U);
        BOOST_CHECK_EQUAL(pieces(picture, false), 1U);
    }

    boost::filesystem::path project;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::view::figure::Figures> figures;
    boost::shared_ptr<v3d::editor::scene::item::flat::Figure> figure;

 private:
    /** Whether every pixel of an image within a distance of one is opaque. **/
    static bool painted(const v3d::image::Image& image, const glm::ivec2& at, int distance) {
        for (int down = at.y - distance; down <= at.y + distance; down++) {
            for (int across = at.x - distance; across <= at.x + distance; across++) {
                if (down < 0 || across < 0 || down >= static_cast<int>(image.height()) || across >= static_cast<int>(image.width())) {
                    return false;
                }
                if (image.data()[(((static_cast<std::size_t>(down) * image.width()) + static_cast<std::size_t>(across)) * 4) + 3] != 255U) {
                    return false;
                }
            }
        }
        return true;
    }

    /** Where a mesh takes a place on its image, or nothing for one that no triangle shows. **/
    static std::optional<glm::vec2> placeOf(const v3d::animation::rig::Part& mesh, const glm::vec2& uv) {
        for (std::size_t each = 0; each + 2 < mesh.indices.size(); each += 3) {
            const std::array<std::uint16_t, 3> corners{ mesh.indices[each], mesh.indices[each + 1], mesh.indices[each + 2] };
            if (const auto share = v3d::editor::view::figure::within({ mesh.uvs[corners[0]], mesh.uvs[corners[1]], mesh.uvs[corners[2]] }, uv)) {
                return (mesh.positions[corners[0]] * share->x) + (mesh.positions[corners[1]] * share->y) + (mesh.positions[corners[2]] * share->z);
            }
        }
        return {};
    }

    /** Whether a pixel of a picture is unlike the one in its top left corner. **/
    static bool filled(const v3d::image::Image& picture, int row, int column) {
        if (row < 0 || column < 0 || row >= static_cast<int>(picture.height()) || column >= static_cast<int>(picture.width())) {
            return false;
        }
        constexpr int least = 12;
        const std::size_t channels = picture.bpp() / 8U;
        const unsigned char* const pixel = picture.data() + (((static_cast<std::size_t>(row) * picture.width()) + static_cast<std::size_t>(column)) * channels);
        for (std::size_t channel = 0; channel < 3; channel++) {
            if (std::abs(static_cast<int>(pixel[channel]) - static_cast<int>(picture.data()[channel])) > least) {
                return true;
            }
        }
        return false;
    }

    /** How many pieces the filled pixels of a picture make, or the others. **/
    static std::size_t pieces(const v3d::image::Image& picture, bool wanted) {
        const int width = static_cast<int>(picture.width());
        const int height = static_cast<int>(picture.height());
        std::vector<bool> seen(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), false);
        std::vector<glm::ivec2> open;
        const auto visit = [&](const glm::ivec2& at) {
            if (at.x < 0 || at.y < 0 || at.x >= width || at.y >= height) {
                return false;
            }
            const std::size_t place = (static_cast<std::size_t>(at.y) * static_cast<std::size_t>(width)) + static_cast<std::size_t>(at.x);
            if (seen[place] || filled(picture, at.y, at.x) != wanted) {
                return false;
            }
            seen[place] = true;
            open.push_back(at);
            return true;
        };
        std::size_t count = 0;
        for (int row = 0; row < height; row++) {
            for (int column = 0; column < width; column++) {
                count += visit({ column, row }) ? 1U : 0U;
                while (!open.empty()) {
                    const glm::ivec2 at = open.back();
                    open.pop_back();
                    for (const glm::ivec2& step : { glm::ivec2(1, 0), glm::ivec2(-1, 0), glm::ivec2(0, 1), glm::ivec2(0, -1) }) {
                        visit(at + step);
                    }
                }
            }
        }
        return count;
    }
};

};  // namespace v3d::editor::test
