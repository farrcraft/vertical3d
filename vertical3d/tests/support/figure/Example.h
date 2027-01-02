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
#include <vertical3d/src/render/Delegate.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/render/Process.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/figure/Hit.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <algorithm>
#include <array>
#include <chrono>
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
#include <thread>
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
 * The project that an example of a figure called Arm makes, run by the headless program and read
 * back. The example shows images of the lamplighter.
 *
 * It is in a directory of the temporary directory, whose name has a random part since two suites
 * can run at once. It is removed after the case.
 **/
struct Example {
    /** How many pixels a picture taken through view() has a side. **/
    static constexpr unsigned int SIZE = 240;

    /**
     * @param name the example's file, without its extension
     * @param last the start of the first line to leave out, or empty to run the whole example
     **/
    Example(const std::string& name, const std::string& last) :
        project(boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_" + name + "_%%%%-%%%%-%%%%")),
        document(boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(), project)),
        figures(boost::make_shared<v3d::editor::view::figure::Figures>([this](const std::string& path) { return v3d::editor::store::fileOf(path, project); },
            [](const std::string& message) { BOOST_ERROR(message); })) {
        const boost::filesystem::path examples(V3D_EXAMPLES);
        boost::filesystem::create_directories(project);
        boost::filesystem::copy(examples / "lamplighter", project / "lamplighter", boost::filesystem::copy_options::recursive);
        std::ifstream stream((examples / (name + ".ts")).string(), std::ios::binary);
        std::string source{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
        if (!last.empty()) {
            const std::size_t end = source.find("\n" + last);
            BOOST_REQUIRE_NE(end, std::string::npos);
            source = source.substr(0, end) + "\nproject.save();\n";
        }
        const boost::filesystem::path script = project / (name + ".ts");
        std::ofstream(script.string(), std::ios::binary) << source;
        const std::stop_source never;
        BOOST_REQUIRE_EQUAL(v3d::editor::render::runProgram(boost::filesystem::path(V3D_HEADLESS),
            { "--script", script.string(), std::string(v3d::editor::HeadlessRun::PROJECT), project.string() }, never.get_token()), 0);
        BOOST_REQUIRE(document->open(project / v3d::editor::store::Project::MANIFEST).has_value());
        figure = v3d::editor::scene::item::as<v3d::editor::scene::item::flat::Figure>(document->scene()->named("Arm"));
        BOOST_REQUIRE(figure);
    }

    ~Example() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Example(const Example&) = delete;
    Example& operator=(const Example&) = delete;

    /**
     * What a slot shows, as the views show it.
     **/
    v3d::animation::rig::Part part(const std::string& slot) const {
        const v3d::editor::view::figure::Posed& posed = figures->of(*document->scene()).front();
        const auto found = std::ranges::find_if(posed.parts, [&](const v3d::animation::rig::Part& each) {
            return posed.rig->rig.slots[each.slot].name == slot;
        });
        BOOST_REQUIRE_MESSAGE(found != posed.parts.end(), slot);
        return *found;
    }

    /**
     * The image a slot shows, as the scene names it.
     **/
    std::string image(const std::string& slot) const {
        return figures->of(*document->scene()).front().rig->rig.images.at(part(slot).image).texture;
    }

    /**
     * The pixels of the image a slot shows.
     **/
    boost::shared_ptr<v3d::image::Image> paint(const std::string& slot) const {
        const boost::shared_ptr<v3d::image::Image> pixels = figures->images().of(image(slot)).pixels;
        BOOST_REQUIRE(pixels);
        BOOST_REQUIRE_EQUAL(pixels->bpp(), 32U);
        return pixels;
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
     * moya's picture of the scene as it stands, through a view.
     **/
    boost::shared_ptr<v3d::image::Image> rendered(const v3d::type::camera::Profile& through, const v3d::editor::scene::RenderSettings& settings) const {
        namespace render = v3d::editor::render;
        render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>(),
            [held = figures](const std::string& path) { return held->images().picture(path); });
        delegate.render(*document->scene(), through, settings);
        constexpr std::chrono::milliseconds pause{ 10 };
        constexpr int tries = 6000;
        for (int attempt = 0; attempt < tries && delegate.status().state == render::Delegate::State::Rendering; attempt++) {
            std::this_thread::sleep_for(pause);
        }
        BOOST_REQUIRE(delegate.status().state == render::Delegate::State::Finished);
        boost::shared_ptr<v3d::image::Image> picture = delegate.picture(render::Delegate::Channel::Beauty);
        BOOST_REQUIRE(picture);
        return picture;
    }

    /**
     * Hold a picture of the arm to the paint of its sleeve. The picture shows something at each
     * place that the paint along the outline is taken to, so no part of the outline is cut off or
     * open. The arm is one piece, with no hole in it.
     *
     * @param picture one whose top left corner shows nothing but what is behind the figure
     * @param camera what the picture was taken through
     * @param slots what show the sleeve, each a mesh of a part of it. Their images are painted in
     *        one outline
     **/
    void whole(const v3d::image::Image& picture, const v3d::type::camera::Camera& camera, const std::vector<std::string>& slots) const {
        const boost::shared_ptr<v3d::image::Image> sleeve = paint(slots.front());
        std::vector<v3d::animation::rig::Part> shown;
        shown.reserve(slots.size());
        for (const std::string& slot : slots) {
            shown.push_back(part(slot));
        }
        std::size_t along = 0;
        std::size_t outside = 0;
        std::size_t missing = 0;
        for (int row = 0; row < static_cast<int>(sleeve->height()); row++) {
            for (int column = 0; column < static_cast<int>(sleeve->width()); column++) {
                // a renderer mixes a pixel at the edge itself with what is behind it
                if (!painted(*sleeve, { column, row }, 2) || painted(*sleeve, { column, row }, 3)) {
                    continue;
                }
                along++;
                std::optional<glm::vec2> at;
                for (std::size_t each = 0; each < shown.size() && !at; each++) {
                    at = placeOf(shown[each], (glm::vec2(column, row) + 0.5F) / glm::vec2(sleeve->width(), sleeve->height()));
                }
                if (!at) {
                    outside++;
                    continue;
                }
                const glm::ivec2 place = pixelAt(picture, camera, *at);
                missing += filled(picture, place.y, place.x) ? 0U : 1U;
            }
        }
        BOOST_CHECK_GT(along, 500U);
        BOOST_CHECK_EQUAL(outside, 0U);
        BOOST_CHECK_EQUAL(missing, 0U);
        BOOST_CHECK_EQUAL(pieces(picture, true), 1U);
        BOOST_CHECK_EQUAL(pieces(picture, false), 1U);
    }

    /**
     * How many triangles of a part face away, or have no area.
     **/
    static std::size_t turnedOver(const v3d::animation::rig::Part& part) {
        std::size_t count = 0;
        for (std::size_t each = 0; each + 2 < part.indices.size(); each += 3) {
            const glm::vec2 corner = part.positions[part.indices[each]];
            const glm::vec2 one = part.positions[part.indices[each + 1]] - corner;
            const glm::vec2 two = part.positions[part.indices[each + 2]] - corner;
            count += (one.x * two.y) - (one.y * two.x) > 0.0F ? 0U : 1U;
        }
        return count;
    }

    boost::filesystem::path project;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::view::figure::Figures> figures;
    boost::shared_ptr<v3d::editor::scene::item::flat::Figure> figure;

 protected:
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

    /** The pixel of a picture, its column and row, that shows a place in the figure's plane. **/
    static glm::ivec2 pixelAt(const v3d::image::Image& picture, const v3d::type::camera::Camera& camera, const glm::vec2& at) {
        int viewport[4] = { 0, 0, static_cast<int>(picture.width()), static_cast<int>(picture.height()) };
        return glm::ivec2(camera.project(glm::vec3(at, 0.0F), viewport));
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

    /**
     * How many pieces the filled pixels of a picture make, or the others. Pixels that touch at a
     * corner are in one piece, since a renderer leaves such pixels along an edge.
     **/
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
                    for (int down = -1; down <= 1; down++) {
                        for (int across = -1; across <= 1; across++) {
                            visit(at + glm::ivec2(across, down));
                        }
                    }
                }
            }
        }
        return count;
    }
};

};  // namespace v3d::editor::test
