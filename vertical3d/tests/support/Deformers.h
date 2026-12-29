/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::test {

/** How far a weight of one of a raised() blend shape raises a point. **/
inline constexpr float RISE = 0.5F;

/**
 * A kind of deformer that adds to every point, or, with half on, only to those the item holds above
 * its middle.
 **/
class Offset final : public scene::deform::Kind {
 public:
    const std::string& name() const noexcept override {
        return name_;
    }

    const std::vector<Setting>& settings() const noexcept override {
        return settings_;
    }

    void apply(const Given& given, std::span<glm::vec3> points) const override {
        const glm::vec3 by(given.deformer.numbers.at("x"), given.deformer.numbers.at("y"), given.deformer.numbers.at("z"));
        for (std::size_t each = 0; each < points.size(); each++) {
            if (given.deformer.numbers.at("half") < 0.5F || given.geometry.vertex(static_cast<v3d::brep::Index>(each))->point().y > 0.0F) {
                points[each] += by;
            }
        }
    }

 private:
    const std::string name_ = "offset";
    const std::vector<Setting> settings_ = {
        { .name = "x", .initial = 1.0F, .minimum = -10.0F, .maximum = 10.0F },
        { .name = "y", .minimum = -10.0F, .maximum = 10.0F },
        { .name = "z", .minimum = -10.0F, .maximum = 10.0F },
        { .name = "half" } };
};

/**
 * A kind of deformer that turns every point about z, so it gives another result before an Offset
 * than after it.
 **/
class Turn final : public scene::deform::Kind {
 public:
    const std::string& name() const noexcept override {
        return name_;
    }

    const std::vector<Setting>& settings() const noexcept override {
        return settings_;
    }

    void apply(const Given& given, std::span<glm::vec3> points) const override {
        for (glm::vec3& point : points) {
            point = by(given.deformer.numbers.at("angle")) * point;
        }
    }

    static glm::quat by(float degrees) {
        return glm::angleAxis(glm::radians(degrees), glm::vec3(0.0F, 0.0F, 1.0F));
    }

 private:
    const std::string name_ = "turn";
    const std::vector<Setting> settings_ = { { .name = "angle", .initial = 90.0F, .minimum = -180.0F, .maximum = 180.0F } };
};

/**
 * A kind of deformer that bends a mesh sideways by the square of each point's height, so how far it
 * moves a point depends on where the deformers before it left it.
 **/
class Bow final : public scene::deform::Kind {
 public:
    const std::string& name() const noexcept override {
        return name_;
    }

    const std::vector<Setting>& settings() const noexcept override {
        return settings_;
    }

    void apply(const Given& given, std::span<glm::vec3> points) const override {
        for (glm::vec3& point : points) {
            point.x += given.deformer.numbers.at("amount") * point.y * point.y;
        }
    }

 private:
    const std::string name_ = "bow";
    const std::vector<Setting> settings_ = { { .name = "amount", .initial = 0.5F, .minimum = -10.0F, .maximum = 10.0F } };
};

/**
 * Give a scene the kinds the cases deform with.
 **/
inline void deformable(scene::Scene* scene) {
    scene->kinds().add(boost::make_shared<Offset>());
    scene->kinds().add(boost::make_shared<Turn>());
    scene->kinds().add(boost::make_shared<Bow>());
}

/**
 * A stack of one deformer that adds x to every point, called Offset.
 **/
inline scene::deform::Stack offset(std::int64_t id, float x) {
    scene::deform::Stack stack;
    stack.add({ .id = id, .name = "Offset", .kind = boost::make_shared<Offset>(), .numbers = { { "x", x } } });
    return stack;
}

/**
 * A blend shape that raises the points a geometry has above its middle, by a target of its own
 * name, which the geometry is given when it has none of that name.
 **/
inline scene::deform::Deformer raised(std::int64_t id, const std::string& name, float weight, v3d::brep::BRep* geometry) {
    if (scene::deform::targetNamed(geometry->attributes(), name) == nullptr) {
        scene::deform::PerPoint offsets = scene::deform::pointsOf(*geometry);
        for (glm::vec3& offset : offsets) {
            offset = glm::vec3(0.0F, offset.y > 0.0F ? RISE : 0.0F, 0.0F);
        }
        BOOST_REQUIRE(scene::deform::addTarget(geometry, name, offsets).has_value());
        geometry->touch();
    }
    return { .id = id, .name = name, .kind = boost::make_shared<scene::deform::Blend>(), .numbers = { { scene::deform::Blend::WEIGHT, weight } }, .target = name };
}

};  // namespace v3d::editor::test
