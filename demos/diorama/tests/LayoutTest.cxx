/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/model/Model.h>
#include <api/render/realtime/resource/DecodedModel.h>
#include <demos/diorama/src/Layout.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <set>
#include <span>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

/**
 * Every model the village places is a glTF file in the data directory that the renderer can
 * read: it decodes into a model with at least one part, and every part has a material. The
 * decode makes no device call, so this reads the files exactly as MeshRegistry::load() would,
 * without uploading them.
 **/
BOOST_AUTO_TEST_CASE(every_placed_model_decodes) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager assets("data/", logger);
    v3d::asset::media::registerLoaders(assets, logger);

    std::set<std::string> models;
    for (const diorama::Placement& placement : diorama::layout()) {
        models.insert(placement.model);
    }
    BOOST_REQUIRE_EQUAL(models.size(), 5U);
    for (const std::string& model : models) {
        BOOST_TEST_CONTEXT(model) {
            const v3d::render::realtime::resource::DecodedModel decoded = v3d::render::realtime::resource::decodeModel(assets, model).value();
            BOOST_REQUIRE(decoded.model);
            BOOST_TEST(!decoded.model->parts().empty());
            BOOST_TEST(decoded.albedos.size() == decoded.model->materials().size());
        }
    }
}

/**
 * The robot the editor's example models and exports reads as the editor made it. Each normal is
 * of unit length, each UV is within the texture, and each triangle winds counter-clockwise seen
 * from the side its normals face, as glTF winds a front face. The robot faces +z, so its
 * frontmost triangle faces +z.
 **/
BOOST_AUTO_TEST_CASE(the_robot_reads_with_its_normals_and_uvs) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager assets("data/", logger);
    v3d::asset::media::registerLoaders(assets, logger);
    const v3d::render::realtime::resource::DecodedModel decoded = v3d::render::realtime::resource::decodeModel(assets, "models/robot.glb").value();
    BOOST_REQUIRE(decoded.model);
    const std::vector<v3d::model::Model::Vertex>& vertices = decoded.model->vertices();
    const std::vector<std::uint32_t>& indices = decoded.model->indices();
    BOOST_REQUIRE(!vertices.empty());
    BOOST_REQUIRE_EQUAL(indices.size() % 3U, 0U);

    for (const v3d::model::Model::Vertex& vertex : vertices) {
        BOOST_TEST(std::fabs(glm::length(vertex.normal) - 1.0F) < 1.0e-3F);
        BOOST_TEST((vertex.uv.x >= 0.0F && vertex.uv.x <= 1.0F && vertex.uv.y >= 0.0F && vertex.uv.y <= 1.0F));
    }
    std::size_t against = 0;
    float front = -std::numeric_limits<float>::infinity();
    glm::vec3 facing(0.0F);
    for (std::size_t corner = 0; corner < indices.size(); corner += 3) {
        const v3d::model::Model::Vertex& first = vertices.at(indices[corner]);
        const v3d::model::Model::Vertex& second = vertices.at(indices[corner + 1]);
        const v3d::model::Model::Vertex& third = vertices.at(indices[corner + 2]);
        const glm::vec3 wound = glm::cross(second.position - first.position, third.position - first.position);
        if (glm::dot(wound, first.normal + second.normal + third.normal) <= 0.0F) {
            against++;
        }
        const float depth = (first.position.z + second.position.z + third.position.z) / 3.0F;
        if (depth > front && glm::length(wound) > 0.0F) {
            front = depth;
            facing = glm::normalize(wound);
        }
    }
    BOOST_TEST(against == 0U, against << " triangles wind against their normals");
    BOOST_TEST(facing.z > 0.9F);
}

/**
 * The robot wears its texture set's base colour on its body and its arms. The model holds the
 * image, and it decodes to the texels of the set's own file. The four plain materials hold none.
 **/
BOOST_AUTO_TEST_CASE(the_robot_reads_with_its_base_colour) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager assets("data/", logger);
    v3d::asset::media::registerLoaders(assets, logger);
    const v3d::render::realtime::resource::DecodedModel decoded = v3d::render::realtime::resource::decodeModel(assets, "models/robot.glb").value();
    BOOST_REQUIRE_EQUAL(decoded.albedos.size(), 5U);
    const auto wears = [](const v3d::render::realtime::resource::DecodedModel::Albedo& albedo) { return !albedo.key.empty(); };
    BOOST_REQUIRE_EQUAL(std::ranges::count_if(decoded.albedos, wears), 1);
    const auto worn = std::ranges::find_if(decoded.albedos, wears);
    BOOST_REQUIRE_MESSAGE(worn->pixels, worn->missing);

    v3d::image::Factory factory;
    const boost::shared_ptr<v3d::image::Image> map = factory.read(V3D_ROBOT_BASE_COLOR).value_or(nullptr);
    BOOST_REQUIRE(map);
    BOOST_REQUIRE_EQUAL(worn->pixels->width(), map->width());
    BOOST_REQUIRE_EQUAL(worn->pixels->height(), map->height());
    const std::span<const std::uint8_t> ours = worn->pixels->values<std::uint8_t>();
    const std::span<const std::uint8_t> theirs = map->values<std::uint8_t>();
    const std::size_t pixels = static_cast<std::size_t>(map->width()) * map->height();
    const std::size_t held = ours.size() / pixels;
    BOOST_REQUIRE_EQUAL(theirs.size(), pixels * 3U);
    BOOST_REQUIRE_GE(held, 3U);
    std::size_t different = 0;
    for (std::size_t pixel = 0; pixel < pixels; pixel++) {
        if (!std::ranges::equal(ours.subspan(pixel * held, 3), theirs.subspan(pixel * 3U, 3))) {
            different++;
        }
    }
    BOOST_TEST(different == 0U);

    // the body and the arms are most of the robot's triangles
    const auto material = static_cast<std::size_t>(std::distance(decoded.albedos.begin(), worn));
    std::size_t textured = 0;
    for (const v3d::model::Model::Part& part : decoded.model->parts()) {
        textured += part.material == material ? part.indexCount : 0U;
    }
    BOOST_TEST(textured > decoded.model->indices().size() / 2U);
}

/**
 * The ground is the one placement that casts no shadow, so the shadow map is fitted around the
 * village and not the whole slab, and the well stands where its voice is placed.
 **/
BOOST_AUTO_TEST_CASE(the_ground_casts_nothing_and_the_well_is_where_it_sounds) {
    const std::vector<diorama::Placement> placed = diorama::layout();
    const auto castingNothing = std::ranges::count_if(placed, [](const diorama::Placement& placement) { return !placement.castsShadow; });
    BOOST_TEST(castingNothing == 1);
    BOOST_TEST((std::ranges::find_if(placed, [](const diorama::Placement& placement) {
        return !placement.castsShadow && placement.model == "models/ground.glb";
    }) != placed.end()));
    BOOST_TEST((std::ranges::find_if(placed, [](const diorama::Placement& placement) {
        return placement.model == "models/well.glb" && placement.position == diorama::WELL;
    }) != placed.end()));
}

/**
 * The sun stays above the horizon all day, and comes back to where it started after a day.
 **/
BOOST_AUTO_TEST_CASE(the_sun_never_sets) {
    for (int hour = 0; hour <= 24; hour++) {
        const float time = diorama::DAY * static_cast<float>(hour) / 24.0F;
        BOOST_TEST_CONTEXT("hour " << hour) {
            const glm::vec3 towards = diorama::sunlight(time);
            BOOST_TEST(towards.y > 0.5F);
            BOOST_TEST(std::abs(glm::length(towards) - 1.0F) < 0.0001F);
        }
    }
    BOOST_TEST(glm::length(diorama::sunlight(0.0F) - diorama::sunlight(diorama::DAY)) < 0.0001F);
    BOOST_TEST(glm::length(diorama::sunlight(0.0F) - diorama::sunlight(diorama::DAY / 2.0F)) > 1.0F);
}

};  // namespace
