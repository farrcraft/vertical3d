/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include "Hosted.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::hydra {

namespace {

using hosted::Host;
using hosted::objectIn;
using hosted::stageOf;

/** The most samples a part has for a frame: the ends of the 32 steps its span can be cut into. **/
constexpr std::size_t kMost = 33;

/** How many times over the shutter the cases look at. **/
constexpr int kTimes = 64;

/** The marks that make a mesh a part of a figure. **/
const char * const kPart = "    int primvars:moya:figure = 1\n    int primvars:moya:order = 2\n";

/** A camera whose shutter is open for a frame. **/
const char * const kCamera = R"(def Camera "camera" {
    double shutter:open = 0
    double shutter:close = 1
}
)";

/** An instance's transform over the shutter, or a mesh's points, as a description writes them. **/
struct Samples {
    std::vector<float> times;
    std::vector<std::vector<float>> values;

    explicit Samples(const std::string & object) {
        const std::string parameter = object.starts_with("mesh") ? "P" : "transform";
        std::istringstream lines(object);
        for (std::string line; std::getline(lines, line);) {
            if (line.starts_with("    " + parameter + " ")) {
                read(line);
            }
        }
        BOOST_TEST_REQUIRE(times.size() == values.size(), object);
        BOOST_TEST_REQUIRE(times.size() > 1U, object);
        BOOST_TEST(std::ranges::is_sorted(times));
        BOOST_TEST(times.front() == 0.0F);
        BOOST_TEST(times.back() == 1.0F);
    }

    /** The sample a time falls after, and how far it is on the way to the next. **/
    std::size_t after(float time, float * along) const {
        std::size_t at = 0;
        while (at + 2 < times.size() && time >= times[at + 1]) {
            at++;
        }
        *along = (time - times[at]) / (times[at + 1] - times[at]);
        return at;
    }

    /** What moya turns a prim of no scale by at a time, the shortest way between two samples. **/
    glm::mat3 turnAt(float time) const {
        float along = 0.0F;
        const std::size_t at = after(time, &along);
        return glm::mat3_cast(glm::slerp(turnOf(values[at]), turnOf(values[at + 1]), along));
    }

    /** Where moya has the second point at a time, in a straight line between two samples. **/
    glm::vec3 secondAt(float time) const {
        float along = 0.0F;
        const std::size_t at = after(time, &along);
        return glm::mix(secondOf(values[at]), secondOf(values[at + 1]), along);
    }

 private:
    void read(std::string line) {
        const std::size_t first = line.find('@');
        line = first == std::string::npos ? std::string() : line.substr(first);
        std::ranges::replace_if(line, [](char at) { return std::string("()[],").contains(at); }, ' ');
        std::istringstream words(line);
        for (std::string word; words >> word;) {
            if (word == "@") {
                words >> times.emplace_back() >> word;
                values.emplace_back();
            } else if (!values.empty()) {
                values.back().push_back(std::stof(word));
            }
        }
    }

    static glm::quat turnOf(const std::vector<float> & matrix) {
        return glm::quat_cast(glm::mat3(matrix[0], matrix[1], matrix[2], matrix[4], matrix[5], matrix[6], matrix[8], matrix[9], matrix[10]));
    }

    static glm::vec3 secondOf(const std::vector<float> & points) {
        return { points[3], points[4], points[5] };
    }
};

/** A mesh of one square, turned about z from frame 0 to frame 1. **/
std::string square(const std::string & name, float degrees, const std::string & marks) {
    return "def Mesh \"" + name + "\" {\n" + marks + R"(    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    float3 xformOp:rotateXYZ.timeSamples = { 0: (0, 0, 0), 1: (0, 0, )" +
        std::to_string(degrees) + R"() }
    uniform token[] xformOpOrder = ["xformOp:rotateXYZ"]
}
)";
}

std::string described(const std::string & text) {
    Host host(stageOf(text + kCamera), 4, 2);
    host.choose("", "/camera");
    host.at(0.0);
    return host.describe();
}

/** The furthest a part's normal is from the way its figure faces, turning 30 degrees about y. **/
float leaning(const Samples & part) {
    float most = 0.0F;
    for (int at = 0; at <= kTimes; at++) {
        const float time = static_cast<float>(at) / kTimes;
        const float turned = glm::radians(30.0F * time);
        most = std::max(most, glm::distance(part.turnAt(time)[2], glm::vec3(std::sin(turned), 0.0F, std::cos(turned))));
    }
    return most;
}

BOOST_AUTO_TEST_SUITE(hydra_delegate)

// the parts of a figure that turns out of its plane while the shutter is open stay in that plane,
// each turning its own way in it. A mesh that is no part has the stage's own samples, and leaves it
BOOST_AUTO_TEST_CASE(hydra_a_figures_parts_stay_in_its_plane_over_the_shutter_test) {
    const std::string scene = described(R"(def Xform "Figure" {
    float3 xformOp:rotateXYZ.timeSamples = { 0: (0, 0, 0), 1: (0, 30, 0) }
    uniform token[] xformOpOrder = ["xformOp:rotateXYZ"]
)" + square("body", 10.0F, kPart) + square("arm", 60.0F, kPart) + square("card", 60.0F, "") + "}\n");
    const Samples card(objectIn(scene, "instance \"/Figure/card\""));
    BOOST_TEST(card.times.size() == 2U);
    BOOST_TEST(leaning(card) > 0.05F);
    for (const std::string name : { "body", "arm" }) {
        const Samples part(objectIn(scene, "instance \"/Figure/" + name + "\""));
        BOOST_TEST(part.times.size() <= kMost, name);
        BOOST_TEST(leaning(part) < 2.0e-3F, name << " leans " << leaning(part));
    }
}

// a part that turns further than half way round in a frame turns the way the stage turns it. One
// that turns in a still figure needs no samples but the stage's
BOOST_AUTO_TEST_CASE(hydra_a_part_turns_the_way_its_stage_does_test) {
    const std::string scene = described(square("spun", 270.0F, kPart) + square("swung", 60.0F, kPart));
    BOOST_TEST(Samples(objectIn(scene, "instance \"/swung\"")).times.size() == 2U);
    const Samples spun(objectIn(scene, "instance \"/spun\""));
    BOOST_TEST(spun.times.size() <= kMost);
    for (int at = 0; at <= kTimes; at++) {
        const float time = static_cast<float>(at) / kTimes;
        const float turned = glm::radians(270.0F * time);
        BOOST_TEST(glm::distance(spun.turnAt(time)[0], glm::vec3(std::cos(turned), std::sin(turned), 0.0F)) < 1.0e-3F, "at " << time);
    }
}

// a part a skeleton turns keeps its size through the turn, where a mesh that is no part has the
// stage's two samples and shrinks between them
BOOST_AUTO_TEST_CASE(hydra_a_skinned_part_keeps_its_size_through_a_turn_test) {
    const auto skinned = [](const std::string & marks) {
        return described(R"(def SkelRoot "Figure" (
    prepend apiSchemas = ["SkelBindingAPI"]
) {
    rel skel:skeleton = </Figure/Bones>
    rel skel:animationSource = </Figure/Bones/Play>
    def Skeleton "Bones" {
        uniform token[] joints = ["arm"]
        uniform matrix4d[] bindTransforms = [((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))]
        uniform matrix4d[] restTransforms = [((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))]
        def SkelAnimation "Play" {
            uniform token[] joints = ["arm"]
            float3[] translations = [(0, 0, 0)]
            quatf[] rotations.timeSamples = { 0: [(1, 0, 0, 0)], 1: [(0.70710677, 0, 0, 0.70710677)] }
            half3[] scales = [(1, 1, 1)]
        }
    }
    def Mesh "sleeve" (
        prepend apiSchemas = ["SkelBindingAPI"]
    ) {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(1, 0, 0), (2, 0, 0), (2, 1, 0)]
        int[] faceVertexCounts = [3]
        int[] faceVertexIndices = [0, 1, 2]
        int[] primvars:skel:jointIndices = [0, 0, 0] (
            elementSize = 1
            interpolation = "vertex"
        )
        float[] primvars:skel:jointWeights = [1, 1, 1] (
            elementSize = 1
            interpolation = "vertex"
        )
)" + marks + "    }\n}\n");
    };
    const Samples part(objectIn(skinned(kPart), "mesh \"/Figure/sleeve\""));
    BOOST_TEST(part.times.size() <= kMost);
    for (int at = 0; at <= kTimes; at++) {
        const float time = static_cast<float>(at) / kTimes;
        const float turned = glm::radians(90.0F * time);
        BOOST_TEST(glm::distance(part.secondAt(time), 2.0F * glm::vec3(std::cos(turned), std::sin(turned), 0.0F)) < 3.0e-3F, "at " << time);
    }
    const Samples loose(objectIn(skinned(""), "mesh \"/Figure/sleeve\""));
    BOOST_TEST(loose.times.size() == 2U);
    BOOST_TEST(glm::length(loose.secondAt(0.5F)) < 1.5F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
