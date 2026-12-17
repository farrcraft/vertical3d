/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/channel/Channels.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Picture.h>
#include <moya/libmoya/integrate/Pictures.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/integrate/Session.h>
#include <moya/libmoya/output/Png.h>
#include <moya/libmoya/channel/Raw.h>
#include <moya/libmoya/scene/Change.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <functional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec3.hpp>

#include "Sessions.h"
#include "Staged.h"
#include "Tracing.h"

namespace v3d::moya::tracing {
namespace {

namespace colour = v3d::moya::colour;
namespace film = v3d::moya::film;
namespace integrate = v3d::moya::integrate;
namespace output = v3d::moya::output;
namespace scene = v3d::moya::scene;

/** An edit of a scene whose objects have been applied. It commits nothing. **/
typedef std::function<void(Staged &)> Edit;

/**
 * Two quads of their own materials, red and blue, under a dome and a sphere light, in four passes.
 * Everything is committed and nothing applied.
 **/
void lit(Staged & staged) {
    const scene::Handle red = staged.material("red", { { "base_color", scene::Value::colour(glm::vec3 { 0.8F, 0.1F, 0.1F }) } });
    const scene::Handle blue = staged.material("blue", { { "base_color", scene::Value::colour(glm::vec3 { 0.1F, 0.1F, 0.8F }) } });
    staged.quad("left", { { -1.0F, -1.0F, 0.0F }, { 0.0F, -1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }, red);
    staged.quad("right", { { 0.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F } }, blue);
    staged.light("domeLight", "sky", "");
    const scene::Handle bulb = staged.light("sphereLight", "bulb", "");
    staged.made.set(bulb, "radius", scene::Value::number(0.25F));
    staged.made.set(bulb, "transform", scene::Value::matrix(moved(0.5F, 0.5F, -2.0F)));
    staged.made.commit();
}

/** A staged scene of three bounces and 64 samples, four passes of them. **/
Staged staged() {
    return Staged(3, 64);
}

/** The object of a kind with a name, which the scene holds. **/
scene::Handle found(const Staged & staged, const std::string & kind, const std::string & name) {
    return *staged.made.find(kind, name);
}

/**
 * The picture of the lit scene with every edit made, rendered from nothing. Each edit is applied
 * before the next, which may find what it made.
 **/
film::Snapshot fresh(device::Device & device, const std::vector<Edit> & edits) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    for (const Edit & edit : edits) {
        edit(made);
        made.made.commit();
        made.made.apply();
    }
    return integrate::render(device, made.made, {}, colour::Config()).value();
}

/** Whether two pictures hold the same samples and the same bytes in every channel. **/
bool sameBytes(const film::Snapshot & one, const film::Snapshot & other) {
    return one.values.size() == other.values.size() && one.samples == other.samples &&
        std::memcmp(one.values.data(), other.values.data(), one.values.size() * sizeof(float)) == 0;
}

/** The lit scene's first pass, from a render stopped after it. **/
film::Snapshot stoppedAfterOne(device::Device & device) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    return integrate::render(device, made.made, {}, colour::Config(), { .stop = [](std::uint32_t passes) { return passes == 1U; } }).value();
}

/**
 * The picture of a session over the lit scene that takes one pass, then the edits, each a batch
 * of its own, and samples to its end.
 **/
film::Snapshot edited(device::Device & device, const std::vector<Edit> & edits, bool * madeFilm = nullptr) {
    Staged made = staged();
    lit(made);
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST(session.passes() == 1U);
    for (const Edit & edit : edits) {
        edit(made);
        made.made.commit();
    }
    session.edited();
    while (session.advance().value()) {
    }
    BOOST_TEST(session.version() == made.made.version());
    if (madeFilm != nullptr) {
        *madeFilm = session.madeFilm();
    }
    return session.picture();
}

/**
 * The picture of a session over the lit scene with a base edit made, that takes one pass, then
 * an edit, and samples to its end.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the base, then the edit
film::Snapshot editedFrom(device::Device & device, const Edit & base, const Edit & edit) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    base(made);
    made.made.commit();
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    BOOST_TEST_REQUIRE(session.advance().value());
    edit(made);
    made.made.commit();
    session.edited();
    while (session.advance().value()) {
    }
    return session.picture();
}

/** Moves the camera to one side. **/
void cameraMoved(Staged & staged) {
    const scene::Handle camera = staged.made.value(staged.options, "camera").handleArray().front();
    staged.made.set(camera, "transform", scene::Value::matrix(moved(0.25F, 0.0F, -5.0F)));
}

/** Moves the left quad's instance. **/
void instanceMoved(Staged & staged) {
    staged.made.set(found(staged, "instance", "left"), "transform", scene::Value::matrix(moved(-0.25F, 0.25F, 0.0F)));
}

/** Makes the right quad's mesh a narrower one. **/
void geometryChanged(Staged & staged) {
    staged.made.set(found(staged, "mesh", "right"), "P",
        scene::Value::points({ { 0.0F, -1.0F, 0.0F }, { 0.5F, -1.0F, 0.0F }, { 0.5F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F } }));
}

/** Makes the red material green. **/
void materialChanged(Staged & staged) {
    staged.made.set(found(staged, "shader", "red"), "base_color", scene::Value::colour(glm::vec3 { 0.1F, 0.8F, 0.1F }));
}

/** Makes the sphere light brighter. **/
void lightChanged(Staged & staged) {
    staged.made.set(found(staged, "sphereLight", "bulb"), "intensity", scene::Value::number(4.0F));
}

/** Seeds the sampler from another frame. **/
void optionChanged(Staged & staged) {
    staged.made.set(staged.options, "frame", scene::Value::integer(2));
}

/** Writes the albedo beside the beauty. **/
void outputAdded(Staged & staged) {
    const scene::Handle albedo = staged.made.create("channel", "albedo");
    staged.made.set(albedo, "sourceType", scene::Value::string("raw"));
    staged.made.set(albedo, "sourceName", scene::Value::string("albedo"));
    staged.made.set(albedo, "components", scene::Value::integer(3));
    const scene::Handle out = staged.made.create("output", "picture");
    staged.made.set(out, "file", scene::Value::string("picture.exr"));
    staged.made.set(out, "channels", scene::Value::handles({ albedo }));
}

/** Places a third quad, of the blue material, in front of the two's upper half. **/
void objectCreated(Staged & staged) {
    staged.quad("front", { { -1.0F, 0.0F, -0.5F }, { 1.0F, 0.0F, -0.5F }, { 1.0F, 1.0F, -0.5F }, { -1.0F, 1.0F, -0.5F } }, found(staged, "material", "blue"));
}

/** Removes the right quad's instance. **/
void objectRemoved(Staged & staged) {
    staged.made.remove(found(staged, "instance", "right"));
}

/** Halves the picture's side. **/
void resolutionChanged(Staged & staged) {
    staged.made.set(staged.options, "resolution", scene::Value::integers({ Staged::kSide / 2, Staged::kSide / 2 }));
}

/**
 * Stops each pixel once its noise falls below a threshold some pixels reach before the end, checked
 * from four samples on, so that a check could come between the passes that grow.
 **/
void adaptive(Staged & staged) {
    staged.made.set(staged.options, "noiseThreshold", scene::Value::number(0.1F));
    staged.made.set(staged.options, "minSamples", scene::Value::integer(4));
}

/** A glass ball of a radius at a place, of a material. **/
scene::Handle ball(Staged & staged, const std::string & name, float radius, const glm::vec3 & centre, const scene::Handle & material) {
    const scene::Handle sphere = staged.made.create("sphere", name);
    staged.made.set(sphere, "radius", scene::Value::number(radius));
    staged.made.set(sphere, "zmin", scene::Value::number(-radius));
    staged.made.set(sphere, "zmax", scene::Value::number(radius));
    const scene::Handle out = instanced(staged.made, name, sphere, {}, moved(centre.x, centre.y, centre.z));
    staged.made.set(out, "material", scene::Value::handle(material));
    return out;
}

/**
 * Places a glass ball between the sphere light and the quads, marked as a caster, and a smaller
 * dispersive ball before the left quad's lower half. The render is guided and walks its caustics,
 * and its paths go deep enough for a walk through both of a ball's sides from the first bounce.
 **/
void caustic(Staged & staged) {
    const scene::Handle glass = staged.material("glass", { { "transmission_weight", scene::Value::number(1.0F) }, { "specular_ior", scene::Value::number(1.5F) },
        { "specular_roughness", scene::Value::number(0.0F) } });
    staged.made.set(ball(staged, "ball", 0.3F, { 0.25F, 0.25F, -1.0F }, glass), "caster", scene::Value::integer(1));
    const scene::Handle prism = staged.material("prism",
        { { "transmission_weight", scene::Value::number(1.0F) }, { "specular_ior", scene::Value::number(1.5F) },
            { "transmission_dispersion_scale", scene::Value::number(1.0F) }, { "transmission_dispersion_abbe_number", scene::Value::number(20.0F) } });
    ball(staged, "prism", 0.2F, { -0.5F, -0.5F, -1.0F }, prism);
    staged.made.set(staged.options, "guiding", scene::Value::integer(1));
    staged.made.set(staged.options, "mnee", scene::Value::integer(1));
    staged.made.set(staged.options, "maxDepth", scene::Value::integer(6));
    staged.made.set(staged.options, "rouletteDepth", scene::Value::integer(7));
}

/** Turns guiding off. **/
void unguided(Staged & staged) {
    staged.made.set(staged.options, "guiding", scene::Value::integer(0));
}

/** Freezes the guiding field after four samples a pixel. **/
void guidingLimited(Staged & staged) {
    staged.made.set(staged.options, "guidingLimit", scene::Value::integer(4));
}

/** Turns the caustics' walks off. **/
void unwalked(Staged & staged) {
    staged.made.set(staged.options, "mnee", scene::Value::integer(0));
}

/** Holds each walk to two of Newton's steps. **/
void walksShortened(Staged & staged) {
    staged.made.set(staged.options, "mneeIterations", scene::Value::integer(2));
}

/** Takes the glass ball's caster mark away. **/
void casterUnmarked(Staged & staged) {
    staged.made.set(found(staged, "instance", "ball"), "caster", scene::Value::integer(0));
}

/** Makes the dispersive ball's index of refraction the same at every wavelength. **/
void undispersed(Staged & staged) {
    staged.made.set(found(staged, "shader", "prism"), "transmission_dispersion_scale", scene::Value::number(0.0F));
}

/** Pictures into a list: coarse ones from blocks of four pixels, then one after every pass. **/
integrate::Pictures every(std::vector<integrate::Picture> & into) {
    return integrate::Pictures { .coarsest = 4, .shown = [&into](const integrate::Picture & picture) { into.push_back(picture); } };
}

/**
 * The lit scene rendered with one sample for each block of a side, as the display shows it, with
 * each block's colour given to every pixel in it.
 **/
std::vector<std::uint8_t> inBlocks(device::Device & device, std::uint32_t side) {
    const std::int32_t blocks = Staged::kSide / static_cast<std::int32_t>(side);
    const film::Snapshot small = fresh(device, { [blocks](Staged & staged) {
        staged.made.set(staged.options, "resolution", scene::Value::integers({ blocks, blocks }));
        staged.made.set(staged.options, "samples", scene::Value::integer(1));
    } });
    const colour::Config config;
    const std::string display = config.defaultDisplay();
    const std::vector<std::uint8_t> shown = output::displayed(small, config.display(display, config.defaultView(display)).value());
    const auto pixels = static_cast<std::size_t>(Staged::kSide);
    std::vector<std::uint8_t> out(pixels * pixels * 3U);
    for (std::size_t y = 0; y < pixels; ++y) {
        for (std::size_t x = 0; x < pixels; ++x) {
            const std::size_t from = (((y / side) * static_cast<std::size_t>(blocks)) + (x / side)) * 3U;
            std::copy_n(shown.begin() + static_cast<std::ptrdiff_t>(from), 3, out.begin() + static_cast<std::ptrdiff_t>(((y * pixels) + x) * 3U));
        }
    }
    return out;
}

/** Asks for the beauty denoised, which adds the albedo and normal that guide it. **/
void denoising(Staged & staged) {
    staged.made.set(staged.options, "denoise", scene::Value::integer(1));
}

/** Stops every pixel at the first check, after the first whole pass. **/
void settledEarly(Staged & staged) {
    staged.made.set(staged.options, "noiseThreshold", scene::Value::number(1000.0F));
}

/** Samples each pixel enough that it holds little noise. **/
void converged(Staged & staged) {
    staged.made.set(staged.options, "samples", scene::Value::integer(1024));
}

/** Pictures into a list, as every() makes them, denoised once their pixels hold some samples. **/
integrate::Pictures denoisedFrom(std::vector<integrate::Picture> & into, std::uint32_t samples) {
    integrate::Pictures out = every(into);
    out.denoised = true;
    out.denoiseFrom = samples;
    return out;
}

/** A snapshot's three floats at an offset of each pixel, as the default display shows them. **/
std::vector<std::uint8_t> shownAt(const film::Snapshot & snapshot, std::uint32_t offset) {
    film::Snapshot moved = snapshot;
    const std::size_t pixels = static_cast<std::size_t>(snapshot.resolution.x) * snapshot.resolution.y;
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        for (std::size_t i = 0; i < 3U; ++i) {
            moved.values[(pixel * snapshot.stride) + i] = snapshot.values[(pixel * snapshot.stride) + offset + i];
        }
    }
    const colour::Config config;
    const std::string display = config.defaultDisplay();
    return output::displayed(moved, config.display(display, config.defaultView(display)).value());
}

/** The mean distance of one picture's bytes from another's. **/
double distanceOf(const std::vector<std::uint8_t> & one, const std::vector<std::uint8_t> & other) {
    double sum = 0.0;
    for (std::size_t i = 0; i < one.size(); ++i) {
        sum += std::abs(static_cast<double>(one[i]) - static_cast<double>(other[i]));
    }
    return sum / static_cast<double>(one.size());
}

};  // namespace
};  // namespace v3d::moya::tracing

namespace v3d::moya::tracing::sessions {

void unedited(device::Device & device) {
    Staged made = staged();
    lit(made);
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    std::uint32_t ran = 0;
    while (session.advance().value()) {
        ++ran;
    }
    BOOST_TEST(ran == 4U);
    BOOST_TEST(session.passes() == 4U);
    BOOST_TEST(sameBytes(session.picture(), fresh(device, {})));
}

void eachKindOfEdit(device::Device & device) {
    const std::vector<std::pair<std::string, Edit>> kinds { { "a camera", cameraMoved }, { "an instance's transformation", instanceMoved },
        { "a geometry", geometryChanged }, { "a material", materialChanged }, { "a light", lightChanged }, { "an option", optionChanged },
        { "an output", outputAdded }, { "an object created", objectCreated }, { "an object removed", objectRemoved } };
    for (const auto & [name, edit] : kinds) {
        const film::Snapshot want = fresh(device, { edit });
        BOOST_TEST(!sameBytes(want, fresh(device, {})), name << " changes the picture");
        BOOST_TEST(sameBytes(edited(device, { edit }), want), name);
    }
}

void guidedWalkedDispersedEdited(device::Device & device) {
    const std::vector<std::pair<std::string, Edit>> kinds { { "a camera", cameraMoved }, { "an instance's transformation", instanceMoved },
        { "a material", materialChanged }, { "a light", lightChanged }, { "guiding off", unguided }, { "guiding's limit", guidingLimited },
        { "walks off", unwalked }, { "a walk's steps", walksShortened }, { "a caster's mark", casterUnmarked }, { "dispersion off", undispersed } };
    const film::Snapshot unedited = fresh(device, { caustic });
    BOOST_TEST(!sameBytes(unedited, fresh(device, {})), "the glass ball changes the picture");
    for (const auto & [name, edit] : kinds) {
        const film::Snapshot want = fresh(device, { caustic, edit });
        BOOST_TEST(!sameBytes(want, unedited), name << " changes the picture");
        BOOST_TEST(sameBytes(editedFrom(device, caustic, edit), want), name);
    }
}

void filmForNewPixelsOrChannels(device::Device & device) {
    bool madeFilm = true;
    BOOST_TEST(sameBytes(edited(device, { materialChanged }, &madeFilm), fresh(device, { materialChanged })));
    BOOST_TEST(!madeFilm);
    BOOST_TEST(sameBytes(edited(device, { resolutionChanged }, &madeFilm), fresh(device, { resolutionChanged })));
    BOOST_TEST(madeFilm);
    BOOST_TEST(sameBytes(edited(device, { outputAdded }, &madeFilm), fresh(device, { outputAdded })));
    BOOST_TEST(madeFilm);
}

void everyBatch(device::Device & device) {
    const std::vector<Edit> edits { cameraMoved, materialChanged, objectCreated, lightChanged };
    Staged made = staged();
    lit(made);
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    BOOST_TEST_REQUIRE(session.advance().value());
    const std::uint64_t before = session.version();
    for (const Edit & edit : edits) {
        edit(made);
        made.made.commit();
    }
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST(session.version() == before + edits.size());
    BOOST_TEST(session.passes() == 1U);
    while (session.advance().value()) {
    }
    BOOST_TEST(sameBytes(session.picture(), fresh(device, edits)));
}

void commitDuringAPass(device::Device & device) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    const scene::Handle red = found(made, "shader", "red");
    const colour::Config config;
    std::uint32_t asks = 0;
    // the stop is asked before the pass and then before its one block, where the edit is committed
    const integrate::Checkpoints checkpoints { .stop = [&](std::uint32_t) {
        if (++asks == 2U) {
            made.made.set(red, "base_color", scene::Value::colour(glm::vec3 { 0.1F, 0.8F, 0.1F }));
            made.made.commit();
        }
        return false;
    } };
    integrate::Session session(device, made.made, {}, config, checkpoints);
    const std::uint64_t before = made.made.version();
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST_REQUIRE(asks >= 2U);
    BOOST_TEST(session.passes() == 1U);
    BOOST_TEST(session.version() == before);
    // the first pass of the scene before the edit
    BOOST_TEST(sameBytes(session.picture(), stoppedAfterOne(device)));
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST(session.version() == before + 1U);
    while (session.advance().value()) {
    }
    BOOST_TEST(sameBytes(session.picture(), fresh(device, { materialChanged })));
}

void editDropsAPass(device::Device & device) {
    Staged made = staged();
    lit(made);
    const colour::Config config;
    made.made.apply();
    const scene::Handle red = found(made, "shader", "red");
    integrate::Session * held = nullptr;
    bool said = false;
    const integrate::Checkpoints checkpoints { .stop = [&](std::uint32_t passes) {
        if (passes == 1U && !said) {
            made.made.set(red, "base_color", scene::Value::colour(glm::vec3 { 0.1F, 0.8F, 0.1F }));
            made.made.commit();
            held->edited();
            said = true;
        }
        return false;
    } };
    integrate::Session session(device, made.made, {}, config, checkpoints);
    held = &session;
    BOOST_TEST_REQUIRE(session.advance().value());
    const std::uint64_t before = session.version();
    // the edit is said before the second pass, whose one block it then drops
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST(said);
    BOOST_TEST(session.passes() == 1U);
    BOOST_TEST(session.version() == before);
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST(session.version() == before + 1U);
    BOOST_TEST(session.passes() == 1U);
    while (session.advance().value()) {
    }
    BOOST_TEST(sameBytes(session.picture(), fresh(device, { materialChanged })));
}

void buildKeepsTheUntouched(device::Device & device) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    BOOST_TEST_REQUIRE(session.advance().value());
    const integrate::Built first = session.lastBuild();
    BOOST_TEST(first.geometries > 0U);
    BOOST_TEST(first.madeLights > 0U);
    BOOST_TEST(first.tree);
    BOOST_TEST(first.madeSurfaces);
    BOOST_TEST(first.madeFilter);
    BOOST_TEST(first.madeFilm);

    const auto after = [&](const Edit & edit) {
        while (session.advance().value()) {
        }
        edit(made);
        made.made.commit();
        session.edited();
        BOOST_TEST_REQUIRE(session.advance().value());
        return session.lastBuild();
    };
    const integrate::Built moved = after(cameraMoved);
    BOOST_TEST(moved.geometries == 0U);
    BOOST_TEST(moved.groups == 0U);
    BOOST_TEST(moved.compiled == 0U);
    BOOST_TEST(moved.madeLights == 0U);
    BOOST_TEST(!moved.tree);
    BOOST_TEST(!moved.madeSurfaces);
    BOOST_TEST(!moved.madeFilter);
    BOOST_TEST(!moved.madeFilm);

    const integrate::Built painted = after(materialChanged);
    BOOST_TEST(painted.compiled > 0U);
    BOOST_TEST(painted.madeSurfaces);
    BOOST_TEST(!painted.madeFilter);

    const integrate::Built filtered = after([](Staged & staged) { staged.made.set(staged.options, "filterWidth", scene::Value::floats({ 3.0F, 3.0F })); });
    BOOST_TEST(filtered.madeFilter);
    while (session.advance().value()) {
    }
    BOOST_TEST(sameBytes(session.picture(), fresh(device, { cameraMoved, materialChanged, [](Staged & staged) {
        staged.made.set(staged.options, "filterWidth", scene::Value::floats({ 3.0F, 3.0F }));
    } })));
}

void stoppedVersionResumes(device::Device & device) {
    for (const bool during : { false, true }) {
        Staged made = staged();
        lit(made);
        made.made.apply();
        const colour::Config config;
        bool halted = true;
        std::uint32_t asks = 0;
        // the second pass is stopped before it starts, or at its one block
        const integrate::Checkpoints checkpoints { .stop = [&](std::uint32_t passes) {
            if (!halted || passes != 1U) {
                return false;
            }
            return !during || ++asks == 2U;
        } };
        integrate::Session session(device, made.made, {}, config, checkpoints);
        BOOST_TEST_REQUIRE(session.advance().value());
        BOOST_TEST_REQUIRE(!session.advance().value());
        BOOST_TEST(session.passes() == 1U);
        BOOST_TEST(!session.advance().value(), "during " << during);

        halted = false;
        session.resume();
        while (session.advance().value()) {
        }
        BOOST_TEST(session.passes() > 1U);
        BOOST_TEST(sameBytes(session.picture(), fresh(device, {})), "during " << during);
    }
}

void editsFromAnotherThread(device::Device & device) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    const scene::Handle camera = made.made.value(made.options, "camera").handleArray().front();
    const scene::Handle right = found(made, "instance", "right");
    const scene::Handle bulb = found(made, "sphereLight", "bulb");
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    const auto rendered = [&session] {
        while (session.advance().value()) {
        }
    };
    std::thread rendering(rendered);
    made.made.set(camera, "transform", scene::Value::matrix(moved(0.25F, 0.0F, -5.0F)));
    made.made.commit();
    session.edited();
    made.made.remove(right);
    made.made.commit();
    session.edited();
    made.made.set(bulb, "intensity", scene::Value::number(4.0F));
    made.made.commit();
    session.edited();
    rendering.join();
    // an edit said after the thread's last pass is applied by the next advance
    rendered();
    BOOST_TEST(session.passes() == 4U);
    BOOST_TEST(sameBytes(session.picture(), fresh(device, { cameraMoved, objectRemoved, lightChanged })));
}

void adaptiveEdited(device::Device & device) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    adaptive(made);
    made.made.commit();
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST_REQUIRE(session.advance().value());
    const film::Snapshot before = session.picture();
    BOOST_TEST_REQUIRE(std::any_of(before.samples.begin(), before.samples.end(), [](std::uint32_t count) { return count < 32U; }));
    materialChanged(made);
    made.made.commit();
    session.edited();
    while (session.advance().value()) {
    }
    BOOST_TEST(sameBytes(session.picture(), fresh(device, { adaptive, materialChanged })));
}

void forgetsRemovals(device::Device & device) {
    Staged made = staged();
    lit(made);
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    BOOST_TEST_REQUIRE(session.advance().value());
    objectRemoved(made);
    made.made.commit();
    const std::uint64_t built = session.version();
    BOOST_TEST_REQUIRE(session.advance().value());
    const std::vector<scene::Change> changes = made.made.changes(built);
    BOOST_TEST(std::none_of(changes.begin(), changes.end(), [](const scene::Change & change) { return change.what == scene::Change::What::Removed; }));
}

void unreadableCheckpoint(device::Device & device) {
    const boost::filesystem::path path = boost::filesystem::temp_directory_path() / "v3d_session_missing.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(path, ignored);
    const integrate::Checkpoints checkpoints { .path = path.string(), .resume = true };
    const std::string want = "cannot read the checkpoint " + path.string();
    Staged made = staged();
    lit(made);
    made.made.apply();
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config, checkpoints);
    const std::expected<bool, v3d::type::Failure> advanced = session.advance();
    BOOST_TEST_REQUIRE(!advanced.has_value());
    BOOST_TEST(advanced.error().reason.starts_with(want), advanced.error().reason);
}



void picturesGrow(device::Device & device) {
    Staged made = staged();
    lit(made);
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    std::vector<integrate::Picture> pictures;
    BOOST_TEST_REQUIRE(session.show(every(pictures)).has_value());
    while (session.advance().value()) {
    }
    std::vector<std::uint32_t> blocks;
    std::vector<std::uint32_t> samples;
    for (const integrate::Picture & picture : pictures) {
        blocks.push_back(picture.block);
        samples.push_back(picture.samples);
        BOOST_TEST(picture.version == session.version());
        BOOST_TEST(picture.resolution.x == static_cast<std::uint32_t>(Staged::kSide));
        BOOST_TEST(picture.rgb.size() == static_cast<std::size_t>(Staged::kSide * Staged::kSide * 3));
    }
    const std::vector<std::uint32_t> wantBlocks { 4, 2, 1, 1, 1, 1, 1, 1, 1, 1 };
    const std::vector<std::uint32_t> wantSamples { 1, 1, 1, 2, 4, 8, 16, 32, 48, 64 };
    BOOST_TEST(blocks == wantBlocks, boost::test_tools::per_element());
    BOOST_TEST(samples == wantSamples, boost::test_tools::per_element());
    BOOST_TEST(session.passes() == 4U);
    BOOST_TEST_REQUIRE(pictures.size() >= 3U);
    // a coarse picture is a render of one sample a block
    BOOST_TEST((pictures[0].rgb == inBlocks(device, 4U)));
    BOOST_TEST((pictures[1].rgb == inBlocks(device, 2U)));
    BOOST_TEST((pictures[2].rgb != inBlocks(device, 2U)));
}

void picturesCountWholePasses(device::Device & device) {
    Staged made = staged();
    lit(made);
    const colour::Config config;
    std::vector<std::uint32_t> asked;
    const integrate::Checkpoints checkpoints { .stop = [&](std::uint32_t passes) {
        asked.push_back(passes);
        return false;
    } };
    integrate::Session session(device, made.made, {}, config, checkpoints);
    std::vector<integrate::Picture> pictures;
    BOOST_TEST_REQUIRE(session.show(every(pictures)).has_value());
    // two coarse passes, then passes of one, one, two and four samples
    for (std::uint32_t i = 0; i < 6U; ++i) {
        BOOST_TEST_REQUIRE(session.advance().value());
    }
    BOOST_TEST_REQUIRE(pictures.back().samples == 8U);
    BOOST_TEST(session.passes() == 0U);
    BOOST_TEST(std::all_of(asked.begin(), asked.end(), [](std::uint32_t passes) { return passes == 0U; }));
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST_REQUIRE(pictures.back().samples == 16U);
    BOOST_TEST(session.passes() == 1U);
}

void picturesAfterAnEdit(device::Device & device) {
    Staged made = staged();
    lit(made);
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    std::vector<integrate::Picture> pictures;
    BOOST_TEST_REQUIRE(session.show(every(pictures)).has_value());
    for (std::uint32_t i = 0; i < 4U; ++i) {
        BOOST_TEST_REQUIRE(session.advance().value());
    }
    const std::uint64_t before = session.version();
    BOOST_TEST_REQUIRE(!pictures.empty());
    BOOST_TEST(pictures.back().version == before);
    BOOST_TEST(pictures.back().samples == 2U);
    materialChanged(made);
    made.made.commit();
    session.edited();
    pictures.clear();
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST_REQUIRE(pictures.size() == 1U);
    BOOST_TEST(pictures.front().version == before + 1U);
    BOOST_TEST(pictures.front().block == 4U);
    while (session.advance().value()) {
    }
    BOOST_TEST(pictures.back().version == before + 1U);
    BOOST_TEST(pictures.back().samples == 64U);
    BOOST_TEST(sameBytes(session.picture(), fresh(device, { materialChanged })));
}

void editDropsACoarsePass(device::Device & device) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    const scene::Handle red = found(made, "shader", "red");
    const colour::Config config;
    integrate::Session * held = nullptr;
    bool said = false;
    // the stop is first asked before the first pass, which the edit then drops at its one block
    const integrate::Checkpoints checkpoints { .stop = [&](std::uint32_t) {
        if (!said) {
            made.made.set(red, "base_color", scene::Value::colour(glm::vec3 { 0.1F, 0.8F, 0.1F }));
            made.made.commit();
            held->edited();
            said = true;
        }
        return false;
    } };
    integrate::Session session(device, made.made, {}, config, checkpoints);
    held = &session;
    std::vector<integrate::Picture> pictures;
    BOOST_TEST_REQUIRE(session.show(every(pictures)).has_value());
    const std::uint64_t before = made.made.version();
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST(said);
    BOOST_TEST(pictures.empty());
    BOOST_TEST(session.version() == before);
    BOOST_TEST_REQUIRE(session.advance().value());
    BOOST_TEST_REQUIRE(pictures.size() == 1U);
    BOOST_TEST(pictures.front().version == before + 1U);
    BOOST_TEST(pictures.front().block == 4U);
    while (session.advance().value()) {
    }
    BOOST_TEST(sameBytes(session.picture(), fresh(device, { materialChanged })));
}

void picturesEndOnARender(device::Device & device) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    adaptive(made);
    made.made.commit();
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    std::vector<integrate::Picture> pictures;
    BOOST_TEST_REQUIRE(session.show(every(pictures)).has_value());
    while (session.advance().value()) {
    }
    const film::Snapshot want = fresh(device, { adaptive });
    BOOST_TEST(std::any_of(want.samples.begin(), want.samples.end(), [](std::uint32_t count) { return count < 64U; }));
    BOOST_TEST(std::any_of(want.samples.begin(), want.samples.end(), [](std::uint32_t count) { return count > 16U; }));
    BOOST_TEST(sameBytes(session.picture(), want));
    const std::string display = config.defaultDisplay();
    BOOST_TEST_REQUIRE(!pictures.empty());
    BOOST_TEST((pictures.back().rgb == output::displayed(want, config.display(display, config.defaultView(display)).value())));
}

void denoisedFromTheSamplesSet(device::Device & device) {
    std::vector<std::vector<integrate::Picture>> runs(2);
    for (std::size_t run = 0; run < runs.size(); ++run) {
        Staged made = staged();
        lit(made);
        made.made.apply();
        denoising(made);
        made.made.commit();
        const colour::Config config;
        integrate::Session session(device, made.made, {}, config);
        BOOST_TEST_REQUIRE(session.show(run == 0 ? every(runs[run]) : denoisedFrom(runs[run], 8U)).has_value());
        while (session.advance().value()) {
        }
    }
    const std::vector<integrate::Picture> & raw = runs[0];
    const std::vector<integrate::Picture> & denoised = runs[1];
    BOOST_TEST_REQUIRE(raw.size() == denoised.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
        BOOST_TEST((raw[i].rgb == denoised[i].rgb), "picture " << i);
        BOOST_TEST(raw[i].denoised.empty());
        const bool due = denoised[i].block == 1U && denoised[i].samples >= 8U;
        BOOST_TEST(denoised[i].denoised.empty() == !due, "picture " << i << " of " << denoised[i].samples << " samples");
        if (due) {
            BOOST_TEST(denoised[i].denoised.size() == denoised[i].rgb.size());
            BOOST_TEST((denoised[i].denoised != denoised[i].rgb));
        }
    }
}

void denoisedIsNearer(device::Device & device) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    denoising(made);
    made.made.commit();
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    std::vector<integrate::Picture> pictures;
    BOOST_TEST_REQUIRE(session.show(denoisedFrom(pictures, 4U)).has_value());
    while (session.advance().value()) {
    }
    const auto found = std::find_if(pictures.begin(), pictures.end(), [](const integrate::Picture & each) { return each.samples == 8U; });
    BOOST_TEST_REQUIRE((found != pictures.end()));
    const std::vector<std::uint8_t> reference = shownAt(fresh(device, { denoising, converged }), 0);
    const double before = distanceOf(found->rgb, reference);
    const double after = distanceOf(found->denoised, reference);
    BOOST_TEST_MESSAGE("raw " << before << ", denoised " << after);
    BOOST_TEST(after < before);
}

void lastDenoisedAsARender(device::Device & device) {
    for (const bool early : { false, true }) {
        Staged made = staged();
        lit(made);
        made.made.apply();
        denoising(made);
        if (early) {
            settledEarly(made);
        }
        made.made.commit();
        const colour::Config config;
        integrate::Session session(device, made.made, {}, config);
        std::vector<integrate::Picture> pictures;
        BOOST_TEST_REQUIRE(session.show(denoisedFrom(pictures, 1U)).has_value());
        while (session.advance().value()) {
        }
        const film::Snapshot want = early ? fresh(device, { denoising, settledEarly }) : fresh(device, { denoising });
        BOOST_TEST_REQUIRE(pictures.size() >= 2U);
        const integrate::Picture & last = pictures.back();
        BOOST_TEST(last.samples == (early ? 16U : 64U));
        BOOST_TEST((last.rgb == shownAt(want, 0)), "early " << early);
        BOOST_TEST((last.denoised == shownAt(want, want.offset(v3d::moya::channel::denoisedOf(std::string(v3d::moya::channel::kBeauty))))), "early " << early);
        BOOST_TEST((pictures[pictures.size() - 2U].denoised != last.denoised), "early " << early);
    }
}

void picturesShowTheGuides(device::Device & device) {
    for (const bool held : { true, false }) {
        std::vector<std::vector<integrate::Picture>> runs(2);
        for (std::size_t run = 0; run < runs.size(); ++run) {
            Staged made = staged();
            lit(made);
            made.made.apply();
            if (held) {
                denoising(made);
            }
            made.made.commit();
            const colour::Config config;
            integrate::Session session(device, made.made, {}, config);
            integrate::Pictures pictures = every(runs[run]);
            pictures.guides = run == 1;
            BOOST_TEST_REQUIRE(session.show(pictures).has_value());
            while (session.advance().value()) {
            }
        }
        const std::vector<integrate::Picture> & plain = runs[0];
        const std::vector<integrate::Picture> & guided = runs[1];
        BOOST_TEST_REQUIRE(plain.size() == guided.size());
        for (std::size_t i = 0; i < plain.size(); ++i) {
            BOOST_TEST((plain[i].rgb == guided[i].rgb), "picture " << i);
            BOOST_TEST(plain[i].albedo.empty());
            const bool due = held && guided[i].block == 1U;
            BOOST_TEST(guided[i].albedo.empty() == !due, "picture " << i << " held " << held);
            BOOST_TEST(guided[i].normal.empty() == !due, "picture " << i << " held " << held);
        }
        if (!held) {
            continue;
        }
        // the last shows the guides the film holds once it has every sample
        const film::Snapshot want = fresh(device, { denoising });
        const integrate::Picture & last = guided.back();
        BOOST_TEST((last.albedo == shownAt(want, want.offset(std::string(v3d::moya::channel::kDenoiseAlbedo)))));
        BOOST_TEST((last.normal == output::directions(want, want.offset(std::string(v3d::moya::channel::kDenoiseNormal)))));
        BOOST_TEST((last.albedo != last.rgb));
    }
}

void againShowsTheLatest(device::Device & device) {
    Staged made = staged();
    lit(made);
    made.made.apply();
    denoising(made);
    made.made.commit();
    const colour::Config config;
    integrate::Session session(device, made.made, {}, config);
    std::vector<integrate::Picture> pictures;
    BOOST_TEST_REQUIRE(session.show(every(pictures)).has_value());
    // nothing is made before a full pass
    session.again();
    BOOST_TEST(pictures.empty());
    while (session.advance().value()) {
    }
    BOOST_TEST_REQUIRE(!pictures.empty());
    const integrate::Picture ended = pictures.back();
    BOOST_TEST(ended.denoised.empty());

    integrate::Pictures asked = denoisedFrom(pictures, 1U);
    asked.guides = true;
    BOOST_TEST_REQUIRE(session.show(asked).has_value());
    const std::size_t before = pictures.size();
    session.again();
    BOOST_TEST_REQUIRE(pictures.size() == before + 1U);
    const integrate::Picture & again = pictures.back();
    const film::Snapshot want = fresh(device, { denoising });
    BOOST_TEST((again.rgb == ended.rgb));
    BOOST_TEST(again.samples == ended.samples);
    BOOST_TEST((again.denoised == shownAt(want, want.offset(v3d::moya::channel::denoisedOf(std::string(v3d::moya::channel::kBeauty))))));
    BOOST_TEST(!again.albedo.empty());
    BOOST_TEST(!session.advance().value());
}

void resumedFromACheckpoint(device::Device & device) {
    const colour::Config config;
    for (const bool during : { false, true }) {
        const boost::filesystem::path path = boost::filesystem::temp_directory_path() / (std::string("v3d_session_resumed_") + (during ? "during" : "before") + ".exr");
        boost::system::error_code ignored;
        boost::filesystem::remove(path, ignored);
        Staged made = staged();
        lit(made);
        made.made.apply();
        std::uint32_t asks = 0;
        // the third pass is stopped before it starts, or at its one block
        const integrate::Checkpoints stopping { .path = path.string(), .stop = [&](std::uint32_t passes) {
            return passes == 2U && (!during || ++asks == 2U);
        } };
        const film::Snapshot stopped = integrate::render(device, made.made, {}, config, stopping).value();
        BOOST_TEST(stopped.passes == 2U, "during " << during);
        const film::Snapshot resumed = integrate::render(device, made.made, {}, config, { .path = path.string(), .resume = true }).value();
        BOOST_TEST(resumed.passes == 4U, "during " << during);
        BOOST_TEST(sameBytes(resumed, fresh(device, {})), "during " << during);
        boost::filesystem::remove(path, ignored);
    }
}

};  // namespace v3d::moya::tracing::sessions
