/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/scene/Change.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <vertical3d/src/render/Delegate.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/render/RIBExportVisitor.h>
#include <vertical3d/src/render/SceneTranslator.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Hit.h>
#include <vertical3d/src/view/figure/Posed.h>
#include <vertical3d/tests/support/CutOut.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_precision.hpp>
#include <glm/mat2x2.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace moya = v3d::moya::scene;
namespace render = v3d::editor::render;
using v3d::editor::test::CutOut;
using v3d::editor::test::half;
using v3d::editor::test::plain;

constexpr glm::u8vec4 RED(220U, 40U, 30U, 255U);
constexpr glm::u8vec4 GREEN(30U, 180U, 60U, 255U);
constexpr glm::u8vec4 BLUE(20U, 40U, 220U, 255U);

/**
 * A figure of a red body, a green arm before it whose image is half clear, and a blue hand before
 * both. The arm and the hand are on a joint that is turned. The view looks along -z at the figure.
 **/
struct Doll : CutOut {
    explicit Doll(const std::string& name) :
        CutOut(name),
        arm(joint("arm", root)) {
        image("body.png", plain(RED));
        image("arm.png", half(GREEN));
        image("hand.png", plain(BLUE));
        arm->pose({ .own = { .translation = glm::vec2(0.4F, 0.3F), .rotation = 30.0F } });
        slot("body", *root, "body.png", { .size = glm::vec2(1.0F, 1.6F) });
        slot("arm", *arm, "arm.png", { .size = glm::vec2(1.2F, 0.8F) });
        slot("hand", *arm, "hand.png", { .translation = glm::vec2(0.4F, 0.1F), .size = glm::vec2(0.4F, 0.4F) });
        view.eye(glm::vec3(0.0F, 0.0F, 6.0F));
        view.lookat(glm::vec3(0.0F));
        view.fov(30.0F);
        view.clipping(glm::vec2(0.1F, 100.0F));
        settings.size = glm::uvec2(96U, 96U);
        settings.samples = 2;
    }

    /**
     * Finds the images as the views have them.
     **/
    v3d::editor::scene::figure::Surfaces::Locate images() const {
        return [held = figures](const std::string& path) { return held->images().picture(path); };
    }

    void change(const std::string& name, const std::function<void(flat::Slot* slot)>& edit) {
        flat::Setup setup = figure->setup();
        const auto found = std::ranges::find(setup.slots, name, &flat::Slot::name);
        BOOST_REQUIRE(found != setup.slots.end());
        edit(&*found);
        BOOST_REQUIRE(scene.setup(figure->id(), setup).has_value());
    }

    boost::shared_ptr<flat::Joint> arm;
    v3d::type::camera::Profile view{ "view" };
    v3d::editor::scene::RenderSettings settings;
};

/**
 * moya's scene of a figure, kept in step by a translator, with what each update changed.
 **/
struct Kept final {
    explicit Kept(const Doll& from) :
        doll(from),
        made(moya::kinds()),
        translator(&made, false, from.images()) {
        update();
    }

    /**
     * Update the scene.
     * @return each object that was created, removed or changed, with the parameters set
     **/
    std::vector<std::string> update() {
        const std::uint64_t before = made.version();
        const render::RIBExportVisitor::Output output{ .settings = doll.settings };
        translator.update(doll.scene, doll.scene.evaluate(), doll.view, output);
        made.apply();
        std::vector<std::string> found;
        for (const moya::Change& change : made.changes(before)) {
            std::string line = made.schema().kind(change.handle.kind).name;
            if (change.what != moya::Change::What::Modified) {
                line += change.what == moya::Change::What::Created ? " created" : " removed";
            } else {
                line += " " + made.name(change.handle);
            }
            for (const std::string& parameter : change.parameters) {
                line += change.what == moya::Change::What::Modified ? " " + parameter : "";
            }
            found.push_back(line);
        }
        return found;
    }

    /**
     * What an instance is marked with.
     **/
    struct Marks final {
        int figure = 0;
        int order = 0;
        int lightless = 0;
    };

    moya::Handle instance(const std::string& name) const {
        const std::optional<moya::Handle> found = made.find("instance", name);
        BOOST_REQUIRE_MESSAGE(found.has_value(), name);
        return found.value_or(moya::Handle());
    }

    Marks marks(const std::string& name) const {
        const moya::Handle held = instance(name);
        const auto whole = [&](const std::string& parameter) { return made.value(held, parameter).integerArray().front(); };
        return { .figure = whole("figure"), .order = whole("order"), .lightless = whole("lightless") };
    }

    /**
     * Whether the material of an instance has moya's mark for a blended one.
     **/
    bool blended(const std::string& name) const {
        const moya::Handle material = made.value(instance(name), "material").handleArray().front();
        BOOST_REQUIRE(material.valid());
        return made.value(material, "blend").integerArray().front() != 0;
    }

    const Doll& doll;
    moya::Scene made;
    render::SceneTranslator translator;
};

/**
 * Whether any line of some changes starts with a text.
 **/
bool any(const std::vector<std::string>& lines, const std::string& start) {
    return std::ranges::any_of(lines, [&start](const std::string& line) { return line.starts_with(start); });
}

/**
 * Wait for a render to end, for as long as a small one could take on a slow machine.
 **/
boost::shared_ptr<v3d::image::Image> ended(const render::Delegate& delegate) {
    constexpr std::chrono::milliseconds pause{ 10 };
    constexpr int tries = 6000;
    for (int attempt = 0; attempt < tries && delegate.status().state == render::Delegate::State::Rendering; attempt++) {
        std::this_thread::sleep_for(pause);
    }
    BOOST_REQUIRE(delegate.status().state == render::Delegate::State::Finished);
    const boost::shared_ptr<v3d::image::Image> picture = delegate.picture(render::Delegate::Channel::Beauty);
    BOOST_REQUIRE(picture);
    return picture;
}

/**
 * Render a scene from nothing.
 **/
boost::shared_ptr<v3d::image::Image> rendered(const Doll& doll) {
    render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>(), doll.images());
    delegate.render(doll.scene, doll.view, doll.settings);
    return ended(delegate);
}

bool same(v3d::image::Image& one, v3d::image::Image& other) {
    const std::size_t bytes = static_cast<std::size_t>(one.width()) * one.height() * (one.bpp() / 8U);
    return one.width() == other.width() && one.height() == other.height() && one.bpp() == other.bpp() && std::memcmp(one.data(), other.data(), bytes) == 0;
}

/**
 * What a picture shows where a point of the world is, by its strongest colour: a part's image, the
 * grey of a cube, or nothing. A point the picture does not reach is outside.
 **/
std::string shows(const v3d::image::Image& picture, const Doll& doll, const glm::vec3& point) {
    int viewport[4] = { 0, 0, static_cast<int>(doll.settings.size.x), static_cast<int>(doll.settings.size.y) };
    const v3d::type::camera::Camera camera = render::shotCamera(doll.view, doll.settings);
    const glm::vec3 place = camera.project(point, viewport);
    if (place.x < 0.0F || place.y < 0.0F || place.x >= static_cast<float>(viewport[2]) || place.y >= static_cast<float>(viewport[3])) {
        return "outside";
    }
    const std::size_t index = ((static_cast<std::size_t>(place.y) * picture.width()) + static_cast<std::size_t>(place.x)) * 3;
    const glm::ivec3 colour(picture.data()[index], picture.data()[index + 1], picture.data()[index + 2]);
    const int most = std::max({ colour.r, colour.g, colour.b });
    if (most < 10) {
        return "nothing";
    }
    // the cube's grey is noisy, and each image's weakest channel is under a fifth of its strongest
    if (std::min({ colour.r, colour.g, colour.b }) * 2 > most) {
        return "cube";
    }
    if (most == colour.r) {
        return "body.png";
    }
    return most == colour.g ? "arm.png" : "hand.png";
}

/**
 * The slot of the part that the view has in front at a point of the figure's plane, or -1 where no
 * part is. It is nothing near the edge of a part, where a pixel can show either side.
 **/
std::optional<int> slotAt(Doll* doll, const v3d::editor::view::figure::Posed& posed, const glm::vec2& point) {
    const auto front = [&](const glm::vec2& at) {
        const std::optional<std::size_t> part = v3d::editor::view::figure::partAt(posed, at, &doll->figures->images());
        return part ? static_cast<int>(posed.parts[*part].slot) : -1;
    };
    constexpr float MARGIN = 0.07F;
    const std::vector<glm::vec2> around{ { MARGIN, MARGIN }, { -MARGIN, MARGIN }, { MARGIN, -MARGIN }, { -MARGIN, -MARGIN } };
    const int slot = front(point);
    const bool inside = std::ranges::all_of(around, [&](const glm::vec2& off) { return front(point + off) == slot; });
    return inside ? std::optional<int>(slot) : std::nullopt;
}

/**
 * Hold a picture to the part the view has in front, at points of the figure's plane that are well
 * inside a part or well outside every one.
 * @param behind what a point shows that no part covers, or empty for one that is not checked
 * @return how many points each part was found at, in the order of the slots
 **/
std::vector<std::size_t> held(Doll* doll, const v3d::image::Image& picture, const std::function<std::string(const glm::vec3& point)>& behind = {}) {
    const v3d::editor::view::figure::Posed& posed = doll->figures->of(doll->scene).front();
    std::vector<std::size_t> found(posed.rig->rig.slots.size(), 0U);
    const auto check = [&](const glm::vec2& at) {
        const std::optional<int> slot = slotAt(doll, posed, at);
        const glm::vec3 point(posed.world * glm::vec4(at, 0.0F, 1.0F));
        const std::string given = shows(picture, *doll, point);
        if (!slot || given == "outside") {
            return;
        }
        if (*slot >= 0) {
            const std::size_t place = static_cast<std::size_t>(*slot);
            const std::string wanted = posed.rig->rig.slots[place].name + ".png";
            BOOST_CHECK_MESSAGE(given == wanted, "at " << at.x << ", " << at.y << " the render shows " << given << " and not " << wanted);
            found[place] += given == wanted ? 1U : 0U;
            return;
        }
        const std::string wanted = behind ? behind(point) : "nothing";
        BOOST_CHECK_MESSAGE(wanted.empty() || given == wanted, "at " << at.x << ", " << at.y << " the render shows " << given << " and not " << wanted);
    };
    constexpr float STEP = 0.09F;
    for (int up = -13; up < 14; up++) {
        for (int across = -13; across < 16; across++) {
            check(glm::vec2(STEP * static_cast<float>(across), STEP * static_cast<float>(up)));
        }
    }
    return found;
}

BOOST_AUTO_TEST_SUITE(figure_render_test)

/**
 * Each part is an instance of a mesh, marked with its figure and its place in the draw order. A
 * part in its own colours lights nothing, and one with a blend mode has a blended material.
 **/
BOOST_AUTO_TEST_CASE(a_part_is_marked_as_moya_needs_it) {
    Doll doll("render_marks");
    // a figure before it in the scene's order has another number
    const boost::shared_ptr<flat::Figure> other = boost::make_shared<flat::Figure>();
    other->name("Other");
    doll.scene.add(other, 0);
    doll.change("hand", [](flat::Slot* slot) { slot->blend = flat::Blend::Multiply; });
    doll.change("arm", [](flat::Slot* slot) { slot->blend = flat::Blend::Screen; });
    Kept kept(doll);
    BOOST_CHECK_EQUAL(kept.made.objects("instance").size(), 3U);
    int order = 0;
    for (const std::string name : { "Figure body", "Figure arm", "Figure hand" }) {
        BOOST_TEST_CONTEXT(name) {
            const Kept::Marks marks = kept.marks(name);
            BOOST_CHECK_EQUAL(marks.figure, 2);
            BOOST_CHECK_EQUAL(marks.order, order);
            BOOST_CHECK_EQUAL(marks.lightless, 1);
            BOOST_CHECK_EQUAL(kept.blended(name), order != 0);
        }
        order++;
    }

    // lit, only the part that adds light is still marked
    doll.figure->lit(true);
    kept.update();
    BOOST_CHECK_EQUAL(kept.marks("Figure body").lightless, 0);
    BOOST_CHECK_EQUAL(kept.marks("Figure hand").lightless, 0);
    BOOST_CHECK_EQUAL(kept.marks("Figure arm").lightless, 1);
    doll.change("arm", [](flat::Slot* slot) { slot->blend = flat::Blend::Normal; });
    kept.update();
    BOOST_CHECK(!kept.blended("Figure arm"));
    BOOST_CHECK(kept.translator.faults().empty());
}

/**
 * A joint that turns moves the points of the parts on it, and nothing else is sent. An update after
 * nothing sends nothing. A change of light makes the materials again and no mesh.
 **/
BOOST_AUTO_TEST_CASE(an_update_sends_only_what_changed) {
    Doll doll("render_updates");
    Kept kept(doll);
    BOOST_CHECK(kept.update().empty());

    doll.arm->pose({ .own = { .translation = glm::vec2(0.4F, 0.3F), .rotation = -20.0F } });
    std::vector<std::string> turned = kept.update();
    std::ranges::sort(turned);
    BOOST_TEST(turned == (std::vector<std::string>{ "mesh Figure arm P", "mesh Figure hand P" }), boost::test_tools::per_element());

    doll.change("hand", [](flat::Slot* slot) { slot->shows = {}; });
    const std::vector<std::string> gone = kept.update();
    BOOST_CHECK(any(gone, "instance removed"));
    BOOST_CHECK(any(gone, "mesh removed"));
    BOOST_CHECK(!any(gone, "mesh Figure"));
    doll.change("hand", [](flat::Slot* slot) { slot->shows = "hand"; });
    const std::vector<std::string> back = kept.update();
    BOOST_CHECK(any(back, "instance created"));
    BOOST_CHECK(!any(back, "mesh Figure"));

    doll.figure->lit(true);
    const std::vector<std::string> lit = kept.update();
    BOOST_CHECK(any(lit, "material created"));
    BOOST_CHECK(any(lit, "material removed"));
    BOOST_CHECK(!any(lit, "mesh"));
}

/**
 * What renders do not show is left out, whatever the views show: a joint with its parts, and a
 * whole figure.
 **/
BOOST_AUTO_TEST_CASE(what_renders_do_not_show_is_left_out) {
    const Doll doll("render_hidden");
    Kept kept(doll);
    doll.arm->shown({ .views = false });
    BOOST_CHECK(kept.update().empty());
    doll.arm->shown({ .renders = false });
    kept.update();
    BOOST_CHECK(kept.made.find("instance", "Figure body").has_value());
    BOOST_CHECK_EQUAL(kept.made.objects("instance").size(), 1U);
    doll.arm->shown({});
    doll.figure->shown({ .renders = false });
    kept.update();
    BOOST_CHECK(kept.made.objects("instance").empty());
    BOOST_CHECK(kept.made.objects("mesh").empty());
    BOOST_CHECK(kept.made.objects("material").empty());
}

/**
 * The render of a posed figure that is turned in the world shows the part the view has in front, at
 * each point well inside a part.
 **/
BOOST_AUTO_TEST_CASE(a_render_shows_the_part_the_view_does) {
    Doll doll("render_front");
    doll.figure->translation(glm::vec3(-0.2F, 0.1F, 0.3F));
    doll.figure->rotation(glm::quat(glm::radians(glm::vec3(10.0F, 25.0F, 5.0F))));
    for (const std::size_t count : held(&doll, *rendered(doll))) {
        BOOST_CHECK_GT(count, 3U);
    }
    // from behind, the same part is in front
    doll.view.eye(glm::vec3(0.0F, 0.0F, -6.0F));
    doll.view.lookat(glm::vec3(0.0F));
    for (const std::size_t count : held(&doll, *rendered(doll))) {
        BOOST_CHECK_GT(count, 3U);
    }
}

/**
 * A cube before the figure covers it, and one behind it shows past the parts and through the clear
 * half of the arm.
 **/
BOOST_AUTO_TEST_CASE(a_cube_covers_a_figure_and_is_covered) {
    Doll doll("render_cube");
    doll.view.orthographic(true);
    doll.view.orthoZoom(1.6F);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    doll.scene.add(cube);
    const float middle = 0.6F;
    const auto within = [middle](const glm::vec3& point, float side) { return std::max(std::abs(point.x - middle), std::abs(point.y)) < side; };
    const auto edge = [&within](const glm::vec3& point) { return within(point, 0.56F) && !within(point, 0.44F); };

    cube->translation(glm::vec3(middle, 0.0F, 2.0F));
    const boost::shared_ptr<v3d::image::Image> before = rendered(doll);
    BOOST_CHECK_EQUAL(shows(*before, doll, glm::vec3(middle, 0.0F, 0.0F)), "cube");
    BOOST_CHECK_EQUAL(shows(*before, doll, glm::vec3(-0.3F, 0.0F, 0.0F)), "body.png");

    cube->translation(glm::vec3(middle, 0.0F, -2.0F));
    const boost::shared_ptr<v3d::image::Image> after = rendered(doll);
    held(&doll, *after, [&](const glm::vec3& point) {
        if (edge(point)) {
            return std::string();
        }
        return std::string(within(point, 0.44F) ? "cube" : "nothing");
    });
    // the arm's clear half is before the cube there, and no other part is
    std::size_t through = 0;
    const v3d::editor::view::figure::Posed& posed = doll.figures->of(doll.scene).front();
    for (int step = 0; step < 15; step++) {
        const glm::vec3 point(0.55F + (0.03F * static_cast<float>(step)), 0.35F, 0.0F);
        through += !v3d::editor::view::figure::partAt(posed, glm::vec2(point), &doll.figures->images()) && shows(*after, doll, point) == "cube" ? 1U : 0U;
    }
    BOOST_CHECK_GT(through, 0U);
}

/**
 * A figure stands in a 3D scene, with a cube before it and a wall behind it. It casts its shadow on
 * the wall, and none from the clear half of its arm. In its own colours it shows in the dark and
 * lights nothing. Lit by the scene, it is dark without a light.
 *
 * Covers the base: cab471ba5 renders figures and has their light switch. Checked by leaving out the
 * lightless mark of an unlit part, which lights the wall in the dark.
 **/
BOOST_AUTO_TEST_CASE(a_figure_in_a_scene_casts_its_shadow_and_lights_nothing) {
    namespace item = v3d::editor::scene::item;
    Doll doll("render_stage");
    doll.view.orthographic(false);
    doll.view.fov(45.0F);
    doll.settings.samples = 6;
    const auto box = [&doll](const glm::vec3& at, const glm::vec3& size) {
        const boost::shared_ptr<item::Mesh> made = boost::make_shared<item::Mesh>(v3d::brep::cube());
        made->translation(at);
        made->scale(size);
        doll.scene.add(made);
    };
    // the wall's face, far enough back that the camera sees the shadow beside the figure
    constexpr float WALL = -1.6F;
    box(glm::vec3(0.0F, 0.0F, WALL - 0.5F), glm::vec3(20.0F, 20.0F, 1.0F));
    box(glm::vec3(-0.3F, -0.6F, 1.0F), glm::vec3(0.3F));
    // it shines straight back and to the left, so a shadow on the wall is as far left as it is back
    const boost::shared_ptr<item::Light> light = boost::make_shared<item::Light>();
    light->rotation(glm::angleAxis(glm::radians(-135.0F), glm::vec3(0.0F, 1.0F, 0.0F)));
    doll.scene.add(light);
    const auto shine = [&light](float intensity) { light->emission({ .type = item::Light::Type::Distant, .intensity = intensity }); };
    /** Where the shadow of a point of the figure's plane is on the wall. **/
    const auto shadowed = [](const glm::vec2& point) { return glm::vec3(point.x + WALL, point.y, WALL); };
    /** A point of the clear half of the arm, given from the joint it is on. **/
    const glm::vec2 clear = glm::vec2(0.4F, 0.3F) + (glm::mat2(glm::mat3_cast(glm::angleAxis(glm::radians(30.0F), glm::vec3(0.0F, 0.0F, 1.0F)))) * glm::vec2(0.35F, 0.32F));
    const glm::vec3 beside(1.2F, -1.2F, WALL);
    const glm::vec3 body(-0.3F, 0.4F, 0.0F);

    shine(3.0F);
    boost::shared_ptr<v3d::image::Image> picture = rendered(doll);
    BOOST_CHECK_EQUAL(shows(*picture, doll, body), "body.png");
    BOOST_CHECK_EQUAL(shows(*picture, doll, glm::vec3(-0.3F, -0.6F, 1.15F)), "cube");
    BOOST_CHECK_EQUAL(shows(*picture, doll, beside), "cube");
    BOOST_CHECK_EQUAL(shows(*picture, doll, shadowed(glm::vec2(-0.35F, 0.5F))), "nothing");
    BOOST_CHECK_EQUAL(shows(*picture, doll, shadowed(glm::vec2(-0.35F, -0.3F))), "nothing");
    BOOST_CHECK_EQUAL(shows(*picture, doll, shadowed(clear)), "cube");

    shine(0.0F);
    picture = rendered(doll);
    BOOST_CHECK_EQUAL(shows(*picture, doll, body), "body.png");
    for (const glm::vec3& point : { beside, glm::vec3(-0.85F, 0.0F, WALL), shadowed(clear) }) {
        BOOST_CHECK_EQUAL(shows(*picture, doll, point), "nothing");
    }

    doll.figure->lit(true);
    BOOST_CHECK_EQUAL(shows(*rendered(doll), doll, body), "nothing");
    shine(3.0F);
    BOOST_CHECK_EQUAL(shows(*rendered(doll), doll, body), "body.png");
}

/**
 * An edit reaches the render that is held, and its picture is the one a render from nothing makes.
 * The edits are a joint that turns, a slot that shows nothing, and a change of the light switch.
 **/
BOOST_AUTO_TEST_CASE(an_edited_render_is_the_one_made_from_nothing) {
    Doll doll("render_edits");
    render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>(), doll.images());
    delegate.render(doll.scene, doll.view, doll.settings);
    boost::shared_ptr<v3d::image::Image> last = ended(delegate);
    BOOST_CHECK(same(*last, *rendered(doll)));
    const auto check = [&](const std::string& what) {
        BOOST_TEST_CONTEXT(what) {
            BOOST_CHECK(delegate.update(doll.scene, doll.view, doll.settings));
            const boost::shared_ptr<v3d::image::Image> edited = ended(delegate);
            BOOST_CHECK(!same(*edited, *last));
            BOOST_CHECK(same(*edited, *rendered(doll)));
            last = edited;
        }
    };
    doll.arm->pose({ .own = { .translation = glm::vec2(0.4F, 0.3F), .rotation = -40.0F } });
    check("a joint turned");
    held(&doll, *last);
    doll.change("hand", [](flat::Slot* slot) { slot->shows = {}; });
    check("a slot that shows nothing");
    held(&doll, *last);
    doll.figure->lit(true);
    check("a figure that is lit");
}

/**
 * A part whose image cannot be read is rendered plain, in the colour of its slot. The file is
 * reported once, whatever reads it.
 **/
BOOST_AUTO_TEST_CASE(a_part_without_its_image_is_plain) {
    Doll doll("render_lost");
    doll.slot("lost", *doll.root, "lost.png", { .size = glm::vec2(2.0F, 2.0F) }, { .colour = glm::vec4(0.1F, 0.1F, 0.9F, 1.0F) });
    const boost::shared_ptr<v3d::image::Image> picture = rendered(doll);
    BOOST_CHECK_EQUAL(shows(*picture, doll, glm::vec3(0.0F)), "hand.png");
    BOOST_CHECK_EQUAL(shows(*picture, doll, glm::vec3(-0.8F, -0.8F, 0.0F)), "hand.png");
    BOOST_CHECK(same(*picture, *rendered(doll)));
    BOOST_REQUIRE_EQUAL(doll.reports.size(), 1U);
    BOOST_CHECK(doll.reports.front().contains("lost.png"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
