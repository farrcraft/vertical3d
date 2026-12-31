/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ImageCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/rig/FigureParts.h>
#include <vertical3d/src/command/image/Change.h>
#include <vertical3d/src/command/image/Files.h>
#include <vertical3d/src/command/image/Parts.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <algorithm>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::app::rig {

namespace {

using Change = command::image::Change;
using script::Type;

/**
 * The image that "image" names. Left out, it is the scene's only one, which then fills the
 * parameter.
 * @param what what the command does, which begins a refusal
 **/
std::expected<Change::Subject, v3d::type::Failure> imageNamed(const document::Document& document, script::Arguments* arguments, const std::string& what) {
    const scene::Images& images = document.scene()->images();
    if (!arguments->has("image") && images.size() != 1) {
        return v3d::type::fail(what + ": the scene has " + (images.empty() ? "no image" : "several images, so name one"));
    }
    const std::string named = arguments->text("image", [&images]() { return images.front()->name; });
    return Change::Subject{ .scene = document.scene(), .project = document.project(), .image = named };
}

/**
 * The image with the part that "part" names of it. Left out, it is the image's only one, which then
 * fills the parameter.
 **/
std::expected<Change::Subject, v3d::type::Failure> partNamed(const Change::Subject& subject, script::Arguments* arguments, const std::string& what) {
    const scene::Images& images = subject.scene->images();
    const auto image = std::ranges::find_if(images, [&subject](const boost::shared_ptr<const scene::image::File>& each) { return each->name == subject.image; });
    if (image == images.end()) {
        return v3d::type::fail(what + ": there is no image called " + subject.image);
    }
    const std::vector<scene::image::Part>& parts = (*image)->parts;
    if (!arguments->has("part") && parts.size() != 1) {
        return v3d::type::fail(what + ": " + subject.image + " has " + (parts.empty() ? "no part" : "several parts, so name one"));
    }
    Change::Subject found = subject;
    found.part = arguments->text("part", [&parts]() { return parts.front().name; });
    return found;
}

/**
 * The rectangle that "area" gives, or nothing when it was left out, for the whole image.
 **/
std::expected<std::optional<scene::image::Area>, v3d::type::Failure> areaOf(const script::Arguments& arguments, const std::string& what) {
    if (!arguments.has("area")) {
        return std::nullopt;
    }
    const std::vector<int> given = arguments.integers("area");
    const bool below = std::ranges::any_of(given, [](int each) { return each < 0; });
    if (given.size() != 4 || below) {
        return v3d::type::fail(what + ": an area is its left, its top, its width and its height in pixels, none below 0");
    }
    return scene::image::Area{ .corner = glm::uvec2(given[0], given[1]), .size = glm::uvec2(given[2], given[3]) };
}

};  // namespace

/**
 **/
ImageCommands::ImageCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void ImageCommands::registerCommands(CommandTable* table) const {
    using Made = std::function<document::Outcome(const Change::Subject& subject, script::Arguments* arguments)>;
    const auto image = [this, table](const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made) {
        taken.insert(taken.begin(), { "image", Type::Text });
        table->script(name, taken, [this, what, made](script::Arguments* arguments) {
            return parts_.reporter.report(imageNamed(*parts_.document, arguments, what).and_then([&](const Change::Subject& subject) {
                return made(subject, arguments);
            }));
        });
    };
    image("image::rename", { { "name", Type::Text } }, "rename image", [this](const Change::Subject& subject, script::Arguments* arguments) {
        return parts_.document->image(command::image::rename(subject, textOf(arguments, "name")));
    });
    image("image::path", { { "file", Type::Text } }, "image path", [this](const Change::Subject& subject, script::Arguments* arguments) -> document::Outcome {
        const std::string file = textOf(arguments, "file");
        if (file.empty()) {
            return v3d::type::fail("image path: a file is given");
        }
        return parts_.document->moveImage(subject, file);
    });
    image("image::pixels_per_unit", { { "pixels", Type::Number } }, "image pixels per unit",
        [this](const Change::Subject& subject, script::Arguments* arguments) -> document::Outcome {
            if (!arguments->has("pixels")) {
                return v3d::type::fail("image pixels per unit: a number of pixels is given, above 0");
            }
            return parts_.document->image(command::image::scale(subject, static_cast<float>(arguments->number("pixels", []() { return 0.0; }))));
        });
    image("image::read_again", {}, "read image again", [this](const Change::Subject& subject, script::Arguments* /*arguments*/) {
        return parts_.document->readAgain(subject);
    });
    image("image::remove", {}, "remove image", [this](const Change::Subject& subject, script::Arguments* /*arguments*/) {
        return parts_.document->image(Change::remove(subject));
    });
    image("image::add_part", { { "name", Type::Text }, { "area", Type::Integers } }, "add image part",
        [this](const Change::Subject& subject, script::Arguments* arguments) {
            return areaOf(*arguments, "add image part").and_then([&](const std::optional<scene::image::Area>& area) {
                return parts_.document->image(command::image::addPart(subject, textOf(arguments, "name"), area));
            });
        });
    image("image::rename_part", { { "part", Type::Text }, { "name", Type::Text } }, "rename image part",
        [this](const Change::Subject& subject, script::Arguments* arguments) {
            return partNamed(subject, arguments, "rename image part").and_then([&](const Change::Subject& part) {
                return parts_.document->image(command::image::renamePart(part, textOf(arguments, "name")));
            });
        });
    image("image::place_part", { { "part", Type::Text }, { "area", Type::Integers } }, "place image part",
        [this](const Change::Subject& subject, script::Arguments* arguments) {
            return partNamed(subject, arguments, "place image part").and_then([&](const Change::Subject& part) {
                return areaOf(*arguments, "place image part").and_then([&](const std::optional<scene::image::Area>& area) {
                    return parts_.document->image(command::image::placePart(part, area));
                });
            });
        });
    image("image::remove_part", { { "part", Type::Text } }, "remove image part", [this](const Change::Subject& subject, script::Arguments* arguments) {
        return partNamed(subject, arguments, "remove image part").and_then([&](const Change::Subject& part) {
            return parts_.document->image(command::image::removePart(part));
        });
    });
}

};  // namespace v3d::editor::app::rig
