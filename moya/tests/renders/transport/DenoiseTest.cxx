/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/channel/Channels.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/output/Outputs.h>
#include <moya/libmoya/output/Png.h>
#include <moya/libmoya/channel/Raw.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Staged.h>
#include <moya/tests/support/Tracing.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace film = v3d::moya::film;
namespace output = v3d::moya::output;
namespace scene = v3d::moya::scene;

constexpr std::uint32_t kSide = Staged::kSide;

/** A quarter turn, in radians. **/
constexpr float kQuarterTurn = 1.57079632679489661923F;

/** The samples of a noisy render, and of the converged one it is compared with. **/
constexpr std::int32_t kNoisy = 4;
constexpr std::int32_t kConverged = 1024;

/**
 * A grey floor and back wall under a rect light that camera rays pass through, and a red box
 * on the floor, rendered with samples. The options ask for the beauty denoised when denoising,
 * and a channel of every path's light is denoised beside it when channelled.
 **/
struct Lit {
    Staged staged;

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - whether denoising, then channelled
    Lit(std::int32_t samples, bool denoising, bool channelled) : staged(4, samples) {
        const scene::Handle grey = staged.material("grey", { { "base_color", scene::Value::colour(glm::vec3 { 0.6F }) }, { "specular_weight", scene::Value::number(0.0F) } });
        const scene::Handle red =
            staged.material("red", { { "base_color", scene::Value::colour(glm::vec3 { 0.7F, 0.15F, 0.1F }) }, { "specular_weight", scene::Value::number(0.0F) } });
        staged.quad("floor", { { -2.0F, -1.0F, -2.0F }, { 2.0F, -1.0F, -2.0F }, { 2.0F, -1.0F, 3.0F }, { -2.0F, -1.0F, 3.0F } }, grey);
        staged.quad("back", { { -2.0F, -1.0F, 2.0F }, { 2.0F, -1.0F, 2.0F }, { 2.0F, 2.0F, 2.0F }, { -2.0F, 2.0F, 2.0F } }, grey);
        staged.quad("front", { { -0.4F, -1.0F, 0.6F }, { 0.3F, -1.0F, 0.6F }, { 0.3F, -0.3F, 0.6F }, { -0.4F, -0.3F, 0.6F } }, red);
        const scene::Handle panel = staged.light("rectLight", "panel", "");
        staged.made.set(panel, "intensity", scene::Value::number(6.0F));
        staged.made.set(panel, "transform", scene::Value::matrix(glm::rotate(moved(0.0F, 1.2F, 0.5F), -kQuarterTurn, glm::vec3 { 1.0F, 0.0F, 0.0F })));
        staged.made.set(staged.options, "denoise", scene::Value::integer(denoising ? 1 : 0));
        std::vector<scene::Handle> channels;
        if (channelled) {
            const scene::Handle every = staged.made.create("channel", "every");
            staged.made.set(every, "sourceType", scene::Value::string("lpe"));
            staged.made.set(every, "sourceName", scene::Value::string("C.*"));
            staged.made.set(every, "denoise", scene::Value::integer(1));
            channels.push_back(every);
        }
        const scene::Handle out = staged.made.create("output", "picture");
        staged.made.set(out, "file", scene::Value::string("denoised.exr"));
        staged.made.set(out, "channels", scene::Value::handles(channels));
    }
};

/** The mean squared distance of a picture's three floats at an offset from another's beauty. **/
double distanceOf(const film::Snapshot & picture, std::uint32_t offset, const film::Snapshot & converged) {
    double sum = 0.0;
    for (std::uint32_t y = 0; y < kSide; ++y) {
        for (std::uint32_t x = 0; x < kSide; ++x) {
            for (std::uint32_t i = 0; i < 3U; ++i) {
                const double gap = static_cast<double>(picture.at(x, y, offset + i)) - static_cast<double>(converged.at(x, y, i));
                sum += gap * gap;
            }
        }
    }
    return sum / (3.0 * kSide * kSide);
}

/** The offset of the denoised beauty. **/
std::uint32_t denoisedBeauty(const film::Snapshot & picture) {
    return picture.offset(v3d::moya::channel::denoisedOf(std::string(v3d::moya::channel::kBeauty)));
}

// a render of a few samples, denoised, lies nearer the converged picture than the noisy beauty
// does, in each float's mean squared distance, and is neither the noisy picture nor black
BOOST_AUTO_TEST_CASE(moya_denoise_a_denoised_render_is_nearer_the_converged_one_test) {
    Lit noisy(kNoisy, true, false);
    const film::Snapshot picture = noisy.staged.render(nullptr);
    Lit converged(kConverged, false, false);
    const film::Snapshot reference = converged.staged.render(nullptr);
    const double before = distanceOf(picture, 0, reference);
    const double after = distanceOf(picture, denoisedBeauty(picture), reference);
    BOOST_TEST_MESSAGE("noisy " << before << ", denoised " << after);
    BOOST_TEST(after < 0.5 * before);
    BOOST_TEST(distanceOf(picture, denoisedBeauty(picture), picture) > 0.0);
}

// a marked channel of a light path expression is denoised beside itself, and lies nearer the
// converged picture than its noisy self does
BOOST_AUTO_TEST_CASE(moya_denoise_a_marked_channel_is_denoised_beside_itself_test) {
    Lit noisy(kNoisy, false, true);
    const film::Snapshot picture = noisy.staged.render(nullptr);
    Lit converged(kConverged, false, false);
    const film::Snapshot reference = converged.staged.render(nullptr);
    const double before = distanceOf(picture, picture.offset("every"), reference);
    const double after = distanceOf(picture, picture.offset(v3d::moya::channel::denoisedOf("every")), reference);
    BOOST_TEST(after < 0.5 * before);
}

// denoising a render twice gives the same floats, bit for bit
BOOST_AUTO_TEST_CASE(moya_denoise_a_render_denoised_twice_gives_the_same_bytes_test) {
    Lit first(kNoisy, true, false);
    Lit second(kNoisy, true, false);
    const film::Snapshot one = first.staged.render(nullptr);
    const film::Snapshot other = second.staged.render(nullptr);
    BOOST_TEST_REQUIRE(one.values.size() == other.values.size());
    BOOST_TEST(std::memcmp(one.values.data(), other.values.data(), one.values.size() * sizeof(float)) == 0);
}

// a render that denoises adds the albedo and normal that guide it when the scene names none. An
// EXR output of it starts with the denoised beauty and follows a marked channel by its copy
BOOST_AUTO_TEST_CASE(moya_denoise_a_render_that_denoises_adds_its_guides_test) {
    Lit lit(kNoisy, true, true);
    lit.staged.made.commit();
    lit.staged.made.apply();
    const std::vector<v3d::moya::channel::Channel> channels = v3d::moya::channel::channelsOf(lit.staged.made);
    const auto named = [&](const std::string & name) {
        return std::any_of(channels.begin(), channels.end(), [&](const v3d::moya::channel::Channel & each) { return each.film.name == name; });
    };
    BOOST_TEST(named(std::string(v3d::moya::channel::kDenoiseAlbedo)));
    BOOST_TEST(named(std::string(v3d::moya::channel::kDenoiseNormal)));
    const output::Output picture = output::outputsOf(lit.staged.made).front();
    BOOST_TEST((picture.channels == std::vector<std::string> { "beauty_denoised", "every", "every_denoised" }));
    Lit plain(kNoisy, false, false);
    plain.staged.made.commit();
    plain.staged.made.apply();
    BOOST_TEST(v3d::moya::channel::channelsOf(plain.staged.made).empty());
}

/** The bytes of the PNG file a picture is written to, red, green and blue for each pixel. **/
std::vector<std::uint8_t> writtenPng(const film::Snapshot & picture, const std::optional<glm::vec3> & background) {
    const boost::filesystem::path file = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_denoise_%%%%%%%%.png");
    output::Output png;
    png.file = file.string();
    png.format = output::Format::Png;
    png.background = background;
    png.backgroundSpace = "ACEScg";
    BOOST_TEST_REQUIRE(output::write(png, picture, v3d::colour::Config(), {}).has_value());
    const boost::shared_ptr<v3d::image::Image> read = v3d::image::Factory().read(file.string()).value_or(nullptr);
    boost::filesystem::remove(file);
    BOOST_TEST_REQUIRE(read != nullptr);
    BOOST_TEST_REQUIRE(read->bpp() == 24U);
    const std::size_t size = static_cast<std::size_t>(read->width()) * read->height() * 3U;
    return { read->data(), read->data() + size };
}

// a PNG of a render that denoises its beauty shows the denoised beauty, over the background when
// the output has one. A PNG of a render that does not shows the beauty
BOOST_AUTO_TEST_CASE(moya_denoise_a_png_holds_the_denoised_beauty_test) {
    const v3d::colour::Config config;
    const std::string display = config.defaultDisplay();
    const v3d::colour::Transform shown = config.display(display, config.defaultView(display)).value();
    Lit lit(kNoisy, true, false);
    const film::Snapshot picture = lit.staged.render(nullptr);
    const std::vector<std::uint8_t> clean = output::displayed(picture, denoisedBeauty(picture), shown);
    BOOST_TEST((clean != output::displayed(picture, shown)));
    BOOST_TEST((writtenPng(picture, std::nullopt) == clean));

    const glm::vec3 blue { 0.1F, 0.2F, 0.6F };
    const film::Snapshot over = output::composited(picture, blue);
    BOOST_TEST((writtenPng(picture, blue) == output::displayed(over, denoisedBeauty(over), shown)));

    Lit plain(kNoisy, false, false);
    const film::Snapshot noisy = plain.staged.render(nullptr);
    BOOST_TEST((writtenPng(noisy, std::nullopt) == output::displayed(noisy, shown)));
}

};  // namespace
};  // namespace v3d::moya::tracing
