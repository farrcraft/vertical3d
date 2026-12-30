/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/asset/Manager.h>
#include <api/asset/media/kind/Rig.h>
#include <api/asset/media/Loaders.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/gltf/tests/SameRig.h>
#include <api/interchange/Image.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/tests/Validate.h>
#include <api/interchange/usd/Usd.h>
#include <api/log/Logger.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>

namespace {

namespace interchange = v3d::interchange;
namespace rig = v3d::animation::rig;
using v3d::editor::document::Document;
using v3d::editor::document::Outcome;

/**
 * A document of its own in the temporary directory, which is removed before and after the case.
 **/
struct Desk {
    explicit Desk(const std::string& name) :
        project(boost::filesystem::temp_directory_path() / ("v3d_document_export_figures_" + name)) {
        boost::filesystem::remove_all(project);
        document = boost::make_shared<Document>(boost::make_shared<v3d::log::Logger>(), project);
    }

    ~Desk() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    /** Import a file, which has to succeed. **/
    void take(const boost::filesystem::path& file) const {
        const Outcome imported = document->importScene(file);
        BOOST_REQUIRE_MESSAGE(imported.has_value(), (imported ? std::string() : imported.error().reason));
    }

    boost::filesystem::path project;
    boost::shared_ptr<Document> document;
};

boost::filesystem::path fixture(const std::string& name) {
    return boost::filesystem::path(V3D_RIG_DATA) / name;
}

interchange::Scene readFile(const boost::filesystem::path& file) {
    const interchange::Read read = interchange::gltf::read(file.string(), {});
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
    BOOST_REQUIRE_EQUAL(read->scene.figures.size(), 1U);
    return read->scene;
}

/**
 * A fixture's figure with the one clip the editor makes of its first: the keys of its joints.
 **/
interchange::figure::Figure kept(interchange::figure::Figure figure) {
    const rig::Clip& clip = figure.clips.front();
    figure.clips = { { .name = "animation", .duration = clip.duration, .joints = clip.joints } };
    return figure;
}

/**
 * Whether a triangle of a part is where another has it and shows the same of the image. Its corners
 * can start elsewhere in the loop.
 **/
bool sameTriangle(std::size_t at, const rig::Part& part, const rig::Part& wanted) {
    for (std::size_t start = 0; start < 3; start++) {
        bool same = true;
        for (std::size_t corner = 0; corner < 3; corner++) {
            const std::uint32_t one = part.indices[at + ((start + corner) % 3)];
            const std::uint32_t other = wanted.indices[at + corner];
            same = same && glm::distance(part.positions[one], wanted.positions[other]) < 2e-4F && glm::distance(part.uvs[one], wanted.uvs[other]) < 1e-4F;
        }
        if (same) {
            return true;
        }
    }
    return false;
}

/**
 * Check that two figures draw the same through their clips, in each skin.
 **/
void sameDrawn(const interchange::figure::Figure& made, const interchange::figure::Figure& source) {
    for (const float share : { 0.0F, 0.13F, 0.5F, 0.77F, 1.0F }) {
        const float time = source.clips.front().duration * share;
        for (std::size_t skin = 0; skin < source.rig.skins.size(); skin++) {
            BOOST_TEST_CONTEXT("skin " << skin << " at " << time) {
                std::vector<rig::Part> found;
                std::vector<rig::Part> wanted;
                rig::Pose pose = rig::rest(made.rig);
                rig::sample(made.rig, made.clips.front(), time, &pose);
                rig::parts(made.rig, pose, skin, &found);
                pose = rig::rest(source.rig);
                rig::sample(source.rig, source.clips.front(), time, &pose);
                rig::parts(source.rig, pose, skin, &wanted);
                BOOST_REQUIRE_EQUAL(found.size(), wanted.size());
                for (std::size_t each = 0; each < wanted.size(); each++) {
                    BOOST_CHECK(found[each].kind == wanted[each].kind);
                    BOOST_REQUIRE_EQUAL(found[each].indices.size(), wanted[each].indices.size());
                    for (std::size_t at = 0; at < wanted[each].indices.size(); at += 3) {
                        BOOST_CHECK_MESSAGE(sameTriangle(at, found[each], wanted[each]), "part " << each << ", corner " << at);
                    }
                }
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE(document_export_figures_test)

/**
 * A fixture Blender made comes out of the editor as the rig that went in, in the same order, and
 * draws the same through its clip in every skin. A second pass gives the same again. A `.glb`
 * holds the image, which the document names from its project.
 **/
BOOST_AUTO_TEST_CASE(a_rig_goes_through_the_editor) {
    for (const std::string name : { "figure.glb", "effects.glb" }) {
        BOOST_TEST_CONTEXT(name) {
            const boost::filesystem::path file = boost::filesystem::path("written") / name;
            const Desk desk("through");
            desk.take(fixture(name));
            const Outcome exported = desk.document->exportScene(file);
            BOOST_REQUIRE_MESSAGE(exported.has_value(), (exported ? std::string() : exported.error().reason));
            BOOST_CHECK_MESSAGE(!exported->message.contains("left out"), exported->message);
            const interchange::figure::Figure source = kept(readFile(fixture(name)).figures.front());
            const interchange::Scene read = readFile(file);
            const interchange::figure::Figure& made = read.figures.front();
            BOOST_REQUIRE_EQUAL(read.images.size(), 1U);
            BOOST_CHECK(read.images.front().bytes == readFile(fixture(name)).images.front().bytes);
            fixtures::sameJointsAndSlots(made.rig, source.rig);
            BOOST_REQUIRE_EQUAL(made.rig.skins.size(), source.rig.skins.size());
            for (std::size_t skin = 0; skin < source.rig.skins.size(); skin++) {
                BOOST_CHECK_EQUAL(made.rig.skins[skin].name, source.rig.skins[skin].name);
                BOOST_CHECK(made.rig.skins[skin].attachments == source.rig.skins[skin].attachments);
                BOOST_CHECK(made.rig.skins[skin].joints == source.rig.skins[skin].joints);
            }
            // a point of a mesh that follows several joints is in another space than in the file
            BOOST_REQUIRE_EQUAL(made.rig.attachments.size(), source.rig.attachments.size());
            for (std::size_t each = 0; each < source.rig.attachments.size(); each++) {
                BOOST_CHECK_EQUAL(made.rig.attachments[each].index(), source.rig.attachments[each].index());
            }
            sameDrawn(made, source);
            BOOST_REQUIRE_EQUAL(made.clips.size(), 1U);
            fixtures::sameClip(made.rig, made.clips.front(), source.rig, source.clips.front());

            const Desk second("again");
            second.take(file);
            BOOST_REQUIRE(second.document->exportScene(boost::filesystem::path("written") / ("again_" + name)).has_value());
            const interchange::figure::Figure again = readFile(boost::filesystem::path("written") / ("again_" + name)).figures.front();
            fixtures::sameRig(again.rig, made.rig);
            BOOST_REQUIRE_EQUAL(again.clips.size(), 1U);
            fixtures::sameClip(again.rig, again.clips.front(), made.rig, made.clips.front());
        }
    }
}

/**
 * A game loads an exported figure, with its image and its clip.
 **/
BOOST_AUTO_TEST_CASE(a_game_loads_an_exported_rig) {
    const Desk desk("game");
    desk.take(fixture("figure.glb"));
    BOOST_REQUIRE(desk.document->exportScene(desk.project / "game.glb").has_value());
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager assets(desk.project.string(), logger);
    v3d::asset::media::registerLoaders(assets, logger);
    const boost::shared_ptr<v3d::asset::media::kind::Rig> loaded = assets.load<v3d::asset::media::kind::Rig>("game.glb").value_or(nullptr);
    BOOST_REQUIRE(loaded);
    BOOST_REQUIRE_EQUAL(loaded->figures().size(), 1U);
    BOOST_CHECK_EQUAL(loaded->figures().front().clips.size(), 1U);
    BOOST_CHECK_EQUAL(loaded->figures().front().rig->slots.size(), 6U);
}

/**
 * An export to USD has the figure as meshes that show its image, and counts one thing left out. One
 * to RIB has it whole, and leaves out only an image that cannot be read.
 **/
BOOST_AUTO_TEST_CASE(another_format_says_what_it_leaves_out) {
    const Desk desk("formats");
    desk.take(fixture("figure.glb"));
    const Outcome usd = desk.document->exportScene(desk.project / "figure.usda");
    BOOST_REQUIRE_MESSAGE(usd.has_value(), (usd ? std::string() : usd.error().reason));
    BOOST_CHECK_MESSAGE(usd->message.ends_with(" - 1 thing left out, which the log lists"), usd->message);
    v3d::interchange::usd::test::validate((desk.project / "figure.usda").string());
    const interchange::Read read = interchange::usd::read((desk.project / "figure.usda").string(), {});
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
    BOOST_CHECK(!read->scene.meshes.empty());
    BOOST_CHECK(boost::filesystem::exists(desk.project / "figure_textures"));
    const auto rib = [&desk]() {
        const Outcome made =
            desk.document->exportRib(desk.project / "figure.rib", v3d::type::camera::Profile("persp"), (desk.project / "figure.png").generic_string());
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        return made->message;
    };
    BOOST_CHECK_MESSAGE(rib().ends_with("figure.rib"), rib());
    BOOST_CHECK(boost::filesystem::exists(desk.project / "figure.mtlx"));

    // the file the figure's image is in, which the import put into the project
    const std::string image = desk.document->scene()->images().front()->path;
    BOOST_REQUIRE(boost::filesystem::remove(desk.project / image));
    BOOST_CHECK_MESSAGE(rib().ends_with(" - 1 thing left out, which the log lists"), rib());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
