/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FigureCommands.h"

#include <api/image/Factory.h>
#include <api/type/Failure.h>
#include <api/ui/shell/FileDialog.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/rig/FigureParts.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::app::rig {

/**
 **/
FigureCommands::FigureCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void FigureCommands::registerCommands(CommandTable* table) const {
    registerFigures(table);
    registerSlots(table);
    registerRegions(table);
}

/**
 **/
void FigureCommands::registerFigures(CommandTable* table) const {
    using script::Type;
    table->script("create::figure", { { "name", Type::Text } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(parts_.document->createFigure(textOf(arguments, "name")));
    });
    table->script("create::figure_from_psd", { { "file", Type::Text }, { "name", Type::Text }, { "pixels", Type::Number } }, [this](script::Arguments* arguments) {
        std::optional<float> pixels;
        if (arguments->has("pixels")) {
            pixels = static_cast<float>(arguments->number("pixels", []() { return 0.0; }));
        }
        return parts_.reporter.report(parts_.document->createFigureFrom(textOf(arguments, "file"), textOf(arguments, "name"), pixels));
    });
    table->script("figure::add_images", { { "files", Type::Texts }, { "joint", Type::Item } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(jointNamed(*parts_.document, arguments, "add images").and_then([&](const boost::shared_ptr<scene::item::flat::Joint>& joint) {
            return parts_.document->addImages(joint, textsOf(arguments, "files"));
        }));
    });
    // a click on a part selects its joint, and this goes from the joint to the figure
    table->script("select::figure", { { "items", Type::Items } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(selectFigures(arguments));
    });
    table->press("create::figure_images", [this, table]() { chooseImages(table); });
    table->press("create::painted_figure", [this, table]() { choosePainted(table); });
    // left without a state, it changes the one the figure has
    table->script("figure::lit", { { "figure", Type::Item }, { "lit", Type::Boolean } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(figureNamed(*parts_.document, arguments, "light figure").and_then([&](const Change::Subject& subject) {
            const bool lit = arguments->boolean("lit", [&subject]() { return !subject.figure->lit(); });
            return parts_.document->light(subject.figure, lit);
        }));
    });
    table->script("figure::pixels_per_unit", { { "figure", Type::Item }, { "image", Type::Text }, { "pixels", Type::Number } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(figureNamed(*parts_.document, arguments, "pixels per unit").and_then([&](const Change::Subject& subject) -> document::Outcome {
            if (!arguments->has("pixels")) {
                return v3d::type::fail("pixels per unit: a number of pixels is given, above 0");
            }
            const float pixels = static_cast<float>(arguments->number("pixels", []() { return 0.0; }));
            return parts_.document->figure(command::figure::scaleImages(subject, parts_.document->project(), textOf(arguments, "image"), pixels));
        }));
    });
}

/**
 **/
document::Outcome FigureCommands::selectFigures(script::Arguments* arguments) const {
    scene::Scene& scene = *parts_.document->scene();
    return items(scene, arguments, "items", "select figure").and_then([&scene](const scene::Items& given) -> document::Outcome {
        std::map<unsigned int, boost::shared_ptr<scene::item::flat::Figure>> figures;
        for (const boost::shared_ptr<scene::item::Item>& item : given) {
            if (const boost::shared_ptr<scene::item::flat::Figure> figure = scene::figureWith(scene, item)) {
                figures.emplace(figure->id(), figure);
            }
        }
        if (figures.empty()) {
            return v3d::type::fail("select figure: a figure or a joint of one is selected or given");
        }
        scene.deselect();
        std::string names;
        for (const auto& [id, figure] : figures) {
            figure->selected(true);
            names += (names.empty() ? "" : ", ") + figure->name();
        }
        return document::Done{ .message = "selected " + names, .undoable = false };
    });
}

/**
 **/
void FigureCommands::registerSlots(CommandTable* table) const {
    using script::Type;
    table->script("slot::add", { { "joint", Type::Item }, { "name", Type::Text } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(jointNamed(*parts_.document, arguments, "add slot").and_then([&](const boost::shared_ptr<scene::item::flat::Joint>& joint) {
            const Change::Subject subject{ .scene = parts_.document->scene(), .figure = scene::figureWith(*parts_.document->scene(), joint) };
            return parts_.document->figure(command::figure::addSlot(subject, joint, textOf(arguments, "name")));
        }));
    });
    const auto slot = [this, table](const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made) {
        taken.insert(taken.begin(), { { "figure", Type::Item }, { "slot", Type::Text } });
        table->script(name, taken, [this, what, made](script::Arguments* arguments) {
            return parts_.reporter.report(slotNamed(*parts_.document, *parts_.slots, arguments, what).and_then([&](const Change::Subject& subject) {
                return made(subject, arguments);
            }));
        });
    };
    // a script cannot call a function named delete
    slot("slot::remove", {}, "remove slot", [this](const Change::Subject& subject, script::Arguments* /*arguments*/) {
        return parts_.document->figure(command::figure::removeSlot(subject));
    });
    slot("slot::duplicate", { { "name", Type::Text } }, "duplicate slot", [this](const Change::Subject& subject, script::Arguments* arguments) {
        return parts_.document->figure(command::figure::duplicateSlot(subject, textOf(arguments, "name")));
    });
    slot("slot::rename", { { "name", Type::Text } }, "rename slot", [this](const Change::Subject& subject, script::Arguments* arguments) {
        return parts_.document->figure(command::figure::renameSlot(subject, textOf(arguments, "name")));
    });
    slot("slot::move", { { "joint", Type::Item }, { "keep_place", Type::Boolean } }, "move slot",
        [this](const Change::Subject& subject, script::Arguments* arguments) { return putOn(subject, arguments); });
    slot("slot::reorder", { { "place", Type::Integer } }, "reorder slot",
        [this](const Change::Subject& subject, script::Arguments* arguments) { return reorder(subject, arguments); });
    slot("slot::color", { { "color", Type::Numbers } }, "color slot",
        [this](const Change::Subject& subject, const script::Arguments* arguments) { return colour(subject, *arguments); });
    slot("slot::dark_color", { { "color", Type::Vector } }, "dark color", [this](const Change::Subject& subject, const script::Arguments* arguments) {
        const std::optional<glm::vec4> dark = colourOf(*arguments, "color");
        return parts_.document->figure(command::figure::darkenSlot(subject, dark ? std::optional(glm::vec3(*dark)) : std::nullopt));
    });
    slot("slot::blend", { { "blend", Type::Text } }, "blend slot",
        [this](const Change::Subject& subject, script::Arguments* arguments) { return blend(subject, arguments); });
    slot("slot::show", { { "region", Type::Text } }, "show in slot", [this](const Change::Subject& subject, script::Arguments* arguments) {
        return parts_.document->figure(command::figure::showInSlot(subject, textOf(arguments, "region")));
    });
}

/**
 **/
void FigureCommands::registerRegions(CommandTable* table) const {
    using script::Type;
    table->script("region::add", { { "figure", Type::Item }, { "slot", Type::Text }, { "files", Type::Texts }, { "name", Type::Text }, { "skin", Type::Text } },
        [this](script::Arguments* arguments) {
            return parts_.reporter.report(slotNamed(*parts_.document, *parts_.slots, arguments, "add region").and_then([&](const Change::Subject& subject) {
                return parts_.document->addRegion(subject, textsOf(arguments, "files"), textOf(arguments, "name"));
            }));
        });
    const auto region = [this, table](const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made) {
        taken.insert(taken.begin(), { { "figure", Type::Item }, { "slot", Type::Text }, { "region", Type::Text } });
        taken.push_back({ "skin", Type::Text });
        table->script(name, taken, [this, what, made](script::Arguments* arguments) {
            return parts_.reporter.report(regionNamed(*parts_.document, *parts_.slots, arguments, what).and_then([&](const Change::Subject& subject) {
                return made(subject, arguments);
            }));
        });
    };
    region("region::remove", {}, "remove region", [this](const Change::Subject& subject, script::Arguments* /*arguments*/) {
        return parts_.document->figure(command::figure::removeRegion(subject));
    });
    region("region::rename", { { "name", Type::Text } }, "rename region", [this](const Change::Subject& subject, script::Arguments* arguments) {
        return parts_.document->figure(command::figure::renameRegion(subject, textOf(arguments, "name")));
    });
    region("region::place", { { "translation", Type::Pair }, { "rotation", Type::Number }, { "scale", Type::Pair }, { "size", Type::Pair } }, "place region",
        [this](const Change::Subject& subject, script::Arguments* arguments) { return place(subject, arguments); });
    region("region::color", { { "color", Type::Numbers } }, "color region", [this](const Change::Subject& subject, const script::Arguments* arguments) -> document::Outcome {
        const std::optional<glm::vec4> given = colourOf(*arguments, "color");
        if (!given) {
            return v3d::type::fail("color region: a color of three numbers is given, or of four with its alpha");
        }
        return parts_.document->figure(command::figure::colourRegion(subject, *given));
    });
    region("region::images", { { "files", Type::Texts }, { "shown", Type::Integer }, { "resize", Type::Boolean } }, "region images",
        [this](const Change::Subject& subject, script::Arguments* arguments) { return images(subject, arguments); });
    table->press("region::choose_images", [this, table]() { chooseSequence(table); });
}

/**
 **/
void FigureCommands::chooseImages(CommandTable* table) const {
    script::Arguments chosen;
    const auto joint = jointNamed(*parts_.document, &chosen, "add images");
    if (!joint) {
        std::ignore = parts_.reporter.refuse(joint.error().reason);
        return;
    }
    askImages([table, named = (*joint)->name()](const boost::json::array& files) {
        // the command says itself why it refused
        std::ignore = table->run("figure::add_images", { { "files", files }, { "joint", named } });
    });
}

/**
 **/
void FigureCommands::choosePainted(CommandTable* table) const {
    parts_.choice.open(parts_.document->project()->directory(), { .name = "Painted Files", .extensions = { ".psd", ".psb" } },
        [table](const boost::filesystem::path& file) { std::ignore = table->run("create::figure_from_psd", { { "file", file.generic_string() } }); });
}

/**
 **/
void FigureCommands::chooseSequence(CommandTable* table) const {
    script::Arguments chosen;
    const Subjected subject = regionNamed(*parts_.document, *parts_.slots, &chosen, "region images");
    if (!subject) {
        std::ignore = parts_.reporter.refuse(subject.error().reason);
        return;
    }
    askImages([table, figure = subject->figure->name(), slot = subject->slot, region = subject->region](const boost::json::array& files) {
        std::ignore = table->run("region::images", { { "figure", figure }, { "slot", slot }, { "region", region }, { "files", files } });
    });
}

/**
 **/
void FigureCommands::askImages(const Picked& picked) const {
    v3d::ui::shell::FileDialog::Filter kind{ .name = "Images" };
    for (const std::string& each : v3d::image::Factory().readable()) {
        kind.extensions.push_back("." + each);
    }
    parts_.choice.openSeveral(parts_.document->project()->directory(), kind, [picked](const std::vector<boost::filesystem::path>& chosen) {
        std::vector<boost::filesystem::path> files = chosen;
        std::ranges::sort(files);
        boost::json::array listed;
        for (const boost::filesystem::path& file : files) {
            listed.emplace_back(file.generic_string());
        }
        picked(listed);
    });
}

/**
 **/
document::Outcome FigureCommands::colour(const Change::Subject& subject, const script::Arguments& arguments) const {
    const std::optional<glm::vec4> given = colourOf(arguments, "color");
    if (!given) {
        return v3d::type::fail("color slot: a color of three numbers is given, or of four with its alpha");
    }
    return parts_.document->figure(command::figure::colourSlot(subject, *given));
}

/**
 **/
document::Outcome FigureCommands::putOn(const Change::Subject& subject, script::Arguments* arguments) const {
    return jointNamed(*parts_.document, arguments, "move slot").and_then([&](const boost::shared_ptr<scene::item::flat::Joint>& joint) {
        const bool keep = arguments->boolean("keep_place", []() { return false; });
        return parts_.document->figure(command::figure::moveSlot(subject, joint, keep));
    });
}

/**
 **/
document::Outcome FigureCommands::reorder(const Change::Subject& subject, script::Arguments* arguments) const {
    const int place = arguments->has("place") ? arguments->integer("place", []() { return 0; }) : -1;
    if (place < 0) {
        return v3d::type::fail("reorder slot: a place is given, from 0 for the back");
    }
    return parts_.document->figure(command::figure::reorderSlot(subject, static_cast<std::size_t>(place)));
}

/**
 **/
document::Outcome FigureCommands::blend(const Change::Subject& subject, script::Arguments* arguments) const {
    namespace flat = scene::item::flat;
    const std::string named = arguments->text("blend", []() { return std::string(flat::name(flat::Blend::Normal)); });
    const std::optional<flat::Blend> mode = flat::blendNamed(named);
    if (!mode) {
        std::string choices;
        for (const flat::Blend each : flat::BLENDS) {
            choices += (choices.empty() ? "" : ", ") + std::string(flat::name(each));
        }
        return v3d::type::fail("blend slot: " + named + " is not one of " + choices);
    }
    return parts_.document->figure(command::figure::blendSlot(subject, *mode));
}

/**
 **/
document::Outcome FigureCommands::place(const Change::Subject& subject, script::Arguments* arguments) const {
    command::figure::Placing placing{ .translation = pairOf(*arguments, "translation"), .scale = pairOf(*arguments, "scale"), .size = pairOf(*arguments, "size") };
    if (arguments->has("rotation")) {
        placing.rotation = static_cast<float>(arguments->number("rotation", []() { return 0.0; }));
    }
    if (!placing.translation && !placing.rotation && !placing.scale && !placing.size) {
        return v3d::type::fail("place region: give a translation, a rotation, a scale or a size");
    }
    return parts_.document->figure(command::figure::placeRegion(subject, placing));
}

/**
 **/
document::Outcome FigureCommands::images(const Change::Subject& subject, script::Arguments* arguments) const {
    document::Document::Shown shown{ .files = textsOf(arguments, "files"), .resize = arguments->boolean("resize", []() { return false; }) };
    if (arguments->has("shown")) {
        const int place = arguments->integer("shown", []() { return 0; });
        if (place < 0) {
            return v3d::type::fail("region images: the first image of a region is at place 0");
        }
        shown.shown = static_cast<std::size_t>(place);
    }
    if (shown.files.empty() && !shown.shown && !shown.resize) {
        return v3d::type::fail("region images: give the files, the place of the one shown, or resize");
    }
    return parts_.document->showImages(subject, shown);
}

};  // namespace v3d::editor::app::rig
