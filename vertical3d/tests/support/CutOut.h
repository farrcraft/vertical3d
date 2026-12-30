/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Writer.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Figures.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <glm/gtc/type_precision.hpp>

namespace v3d::editor::test {

/**
 * A scene of one figure called Figure with a joint called root, whose images are written as files
 * to a project directory of its own. Its name has a random part, since two suites can run at once
 * and use one name. The directory is removed after the case.
 **/
struct CutOut {
    using Paint = std::function<glm::u8vec4(const glm::uvec2& pixel)>;

    explicit CutOut(const std::string& name) :
        project(boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_cut_out_" + name + "_%%%%-%%%%-%%%%")),
        figure(boost::make_shared<v3d::editor::scene::item::flat::Figure>()),
        figures(boost::make_shared<v3d::editor::view::figure::Figures>([this](const std::string& path) { return project / path; },
            [this](const std::string& message) { reports.push_back(message); })) {
        boost::filesystem::create_directories(project);
        figure->name("Figure");
        scene.add(figure);
        root = joint("root", figure);
    }

    ~CutOut() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    CutOut(const CutOut&) = delete;
    CutOut& operator=(const CutOut&) = delete;

    boost::shared_ptr<v3d::editor::scene::item::flat::Joint> joint(const std::string& name, const boost::shared_ptr<v3d::editor::scene::item::Item>& parent) {
        const boost::shared_ptr<v3d::editor::scene::item::flat::Joint> made = boost::make_shared<v3d::editor::scene::item::flat::Joint>();
        made->name(name);
        scene.add(made);
        BOOST_REQUIRE(scene.parent(made->id(), parent->id()));
        return made;
    }

    /**
     * Write a PNG image of eight pixels a side with alpha into the project.
     **/
    void image(const std::string& path, const Paint& paint) const {
        constexpr unsigned int side = 8;
        const boost::shared_ptr<v3d::image::Image> pixels =
            boost::make_shared<v3d::image::Image>(glm::uvec2(side), v3d::image::Image::Format::RGBA, v3d::image::Image::ChannelType::Integer8);
        for (unsigned int row = 0; row < side; row++) {
            for (unsigned int column = 0; column < side; column++) {
                const glm::u8vec4 colour = paint(glm::uvec2(column, row));
                for (int channel = 0; channel < 4; channel++) {
                    pixels->data()[(((static_cast<std::size_t>(row) * side) + column) * 4) + static_cast<std::size_t>(channel)] = colour[channel];
                }
            }
        }
        const v3d::image::Encoded bytes = v3d::image::Factory().encode(pixels, "png");
        BOOST_REQUIRE(bytes.has_value());
        BOOST_REQUIRE(v3d::asset::writeFile(project / path, *bytes).has_value());
    }

    /**
     * Put a slot in front of the others that shows the whole of an image.
     *
     * @param path the image, in the project, which need not be there
     * @param region where it is on the joint, and how large. Its image is filled in
     **/
    void slot(const std::string& name, const v3d::editor::scene::item::flat::Joint& on, const std::string& path, v3d::editor::scene::item::flat::Region region,
        v3d::editor::scene::item::flat::Slot look = {}) {
        const v3d::editor::scene::Scene::Imaged held = scene.add(v3d::editor::scene::image::File{ .id = {}, .name = path, .path = path, .size = glm::uvec2(8U),
            .pixelsPerUnit = 8.0F, .parts = { { .name = "whole" } } });
        BOOST_REQUIRE(held.has_value());
        const std::int64_t first = scene.nextDocumentId();
        scene.nextDocumentId(first + 2);
        look.id = first;
        look.name = name;
        look.joint = on.documentId();
        look.shows = name;
        region.images = { (*held)->parts.front().id };
        v3d::editor::scene::item::flat::Setup setup = figure->setup();
        setup.slots.push_back(look);
        setup.attachments.push_back({ .id = first + 1, .name = name, .slot = first, .shape = region });
        setup.skins.front().attachments.push_back(first + 1);
        const auto given = scene.setup(figure->id(), setup);
        BOOST_REQUIRE_MESSAGE(given.has_value(), (given.has_value() ? std::string() : given.error().reason));
    }

    boost::filesystem::path project;
    v3d::editor::scene::Scene scene;
    boost::shared_ptr<v3d::editor::scene::item::flat::Figure> figure;
    boost::shared_ptr<v3d::editor::scene::item::flat::Joint> root;
    std::vector<std::string> reports;   /**< what could not be drawn **/
    boost::shared_ptr<v3d::editor::view::figure::Figures> figures;
};

/**
 * The same colour all over an image.
 **/
inline CutOut::Paint plain(const glm::u8vec4& colour) {
    return [colour](const glm::uvec2& /*pixel*/) { return colour; };
}

/**
 * A colour in the lower left half of an image, from its upper left corner to its lower right, and
 * clear in the other.
 **/
inline CutOut::Paint half(const glm::u8vec4& colour) {
    return [colour](const glm::uvec2& pixel) { return pixel.x <= pixel.y ? colour : glm::u8vec4(0U); };
}

};  // namespace v3d::editor::test
