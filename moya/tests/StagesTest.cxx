/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Snapshot.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <map>
#include <numbers>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/test/unit_test.hpp>

#include "References.h"
#include "Runs.h"

namespace {

using v3d::moya::tracing::runs::moya;
using v3d::moya::tracing::runs::Run;
namespace film = v3d::moya::film;
namespace references = v3d::moya::tracing::references;

/**
 * A reference scene written in USD, as data/<name>.usda beside data/<name>.rib, and how the scene
 * each makes differs.
 **/
struct Stage {
    std::string name;

    /** Each USD object's name and the RIB scene's name for the same object. **/
    std::vector<std::pair<std::string, std::string>> names;

    /**
     * Each difference and its reason, by the RIB scene's names. An object alone, as
     * `instance "Sphere 1"`, is one only one scene has. An object and a parameter, as
     * `instance "Sphere 1" doubleSided`, is a parameter the two give different values.
     **/
    std::map<std::string, std::string> differences;
};

/** A description's objects by the lines that name them, each holding its lines by parameter. **/
using Objects = std::map<std::string, std::map<std::string, std::string>>;

/** The indent of a parameter's line in a description. **/
constexpr std::string_view kIndent = "    ";

/** Whether a line names an object: a kind, then a quoted name, alone on the line. **/
bool namesObject(const std::string & line) {
    const std::size_t space = line.find(' ');
    if (space == std::string::npos || space == 0 || line.size() < space + 3 || line[space + 1] != '"' || line.back() != '"') {
        return false;
    }
    return std::all_of(line.begin(), line.begin() + static_cast<std::ptrdiff_t>(space), [](char letter) { return std::isalpha(static_cast<unsigned char>(letter)) != 0; });
}

/**
 * The objects of a description, as `scene::describe()` writes it. Any other line moya printed, as
 * its notice or a warning, ends the object before it and is left out.
 **/
Objects objectsOf(const std::string & text) {
    Objects out;
    std::istringstream lines(text);
    std::string line;
    std::map<std::string, std::string> * current = nullptr;
    while (std::getline(lines, line)) {
        std::erase(line, '\r');
        if (namesObject(line)) {
            current = &out[line];
        } else if (current != nullptr && line.starts_with(kIndent)) {
            const std::string parameter = line.substr(kIndent.size(), line.find(' ', kIndent.size()) - kIndent.size());
            (*current)[parameter] = line;
        } else {
            current = nullptr;
        }
    }
    return out;
}

/** A text with each quoted name in it replaced as the pairs say. **/
std::string renamed(std::string text, const std::vector<std::pair<std::string, std::string>> & names) {
    for (const auto & [from, to] : names) {
        const std::string quoted = "\"" + from + "\"";
        const std::string replacement = "\"" + to + "\"";
        for (std::size_t at = text.find(quoted); at != std::string::npos; at = text.find(quoted, at + replacement.size())) {
            text.replace(at, quoted.size(), replacement);
        }
    }
    return text;
}

/** The words of a parameter's line, split at spaces, commas and brackets, which are left out. **/
std::vector<std::string> wordsOf(const std::string & line) {
    std::vector<std::string> out;
    std::string word;
    for (const char letter : line) {
        if (letter == ' ' || letter == ',' || letter == '(' || letter == ')' || letter == '[' || letter == ']') {
            if (!word.empty()) {
                out.push_back(word);
            }
            word.clear();
        } else {
            word += letter;
        }
    }
    if (!word.empty()) {
        out.push_back(word);
    }
    return out;
}

/** A word read as a number, when the whole word is one. **/
bool numberOf(const std::string & word, double & value) {
    const char * const end = word.data() + word.size();
    const auto [stopped, error] = std::from_chars(word.data(), end, value);
    return error == std::errc() && stopped == end;
}

/**
 * Whether two lines of a parameter agree, word by word. A number agrees within the rounding of the
 * six digits a description writes. It also agrees within the rounding of RIB's float
 * transformations against OpenUSD's doubles: a quarter turn's cosine is -4e-8 from one and 6e-17
 * from the other.
 **/
bool agree(const std::string & left, const std::string & right) {
    const std::vector<std::string> lefts = wordsOf(left);
    const std::vector<std::string> rights = wordsOf(right);
    if (lefts.size() != rights.size()) {
        return false;
    }
    for (std::size_t i = 0; i < lefts.size(); ++i) {
        double one = 0.0;
        double other = 0.0;
        if (numberOf(lefts[i], one) && numberOf(rights[i], other)) {
            if (one != other && std::fabs(one - other) > 1.0e-6 + (1.0e-5 * std::fmax(std::fabs(one), std::fabs(other)))) {
                return false;
            }
        } else if (lefts[i] != rights[i]) {
            return false;
        }
    }
    return true;
}

/** A parameter's value, the words after its `=`, as one string. **/
std::string valueOf(const std::map<std::string, std::string> & object, const std::string & parameter) {
    const auto found = object.find(parameter);
    if (found == object.end()) {
        return {};
    }
    const std::size_t equals = found->second.find(" = ");
    return equals == std::string::npos ? std::string() : found->second.substr(equals + 3);
}

/** Sets a parameter's line, keeping its type, to a value. **/
void setValue(std::map<std::string, std::string> & object, const std::string & parameter, const std::string & type, const std::string & value) {
    object[parameter] = std::string(kIndent) + parameter + " " + type + " = " + value;
}

/** A number as a description writes it. **/
std::string written(double value) {
    std::ostringstream out;
    out << static_cast<float>(value);
    return out.str();
}

/**
 * The RIB scene's description as USD has to say the same scene, where the two say it in different
 * words. Each rewrite holds for every scene, and is why the two descriptions differ there.
 **/
void asUsdSays(Objects & rib) {
    const auto options = std::ranges::find_if(rib, [](const auto & object) { return object.first.starts_with("options "); });
    const std::vector<std::string> resolution = options == rib.end() ? std::vector<std::string>() : wordsOf(valueOf(options->second, "resolution"));
    for (auto & [line, parameters] : rib) {
        // RI's built-in surfaces are MaterialX definitions moya makes, and USD names a shader by
        // its definition
        if (line.starts_with("shader ") && valueOf(parameters, "language") == "\"ri\"") {
            std::string shader = valueOf(parameters, "shader");
            shader = shader.substr(1, shader.size() - 2);
            setValue(parameters, "language", "string", "\"materialx\"");
            setValue(parameters, "shader", "string", "\"ND_ri_" + shader + "_surfaceshader\"");
        }
        // RI gives a camera a field of view over the picture's shorter side. A USD camera gives an
        // aperture over its focal length, which is a screen at a field of view of 90 degrees
        double fov = 0.0;
        if (line.starts_with("camera ") && valueOf(parameters, "screen").empty() && numberOf(valueOf(parameters, "fov"), fov) && resolution.size() == 2U) {
            double width = 0.0;
            double height = 0.0;
            numberOf(resolution[0], width);
            numberOf(resolution[1], height);
            const double half = std::tan(fov * std::numbers::pi / 360.0);
            const double across = width >= height ? half * width / height : half;
            const double down = width >= height ? half : half * height / width;
            setValue(parameters, "fov", "float", "90");
            setValue(parameters, "screen", "float[4]", written(-across) + " " + written(across) + " " + written(-down) + " " + written(down));
        }
    }
}

/**
 * Leaves out of both descriptions what neither scene can say alike and nothing renders by. Each
 * holds for every scene.
 **/
void leftOut(Objects & objects) {
    for (auto & [line, parameters] : objects) {
        // a lens of infinite f-stop focuses nowhere, so its focal length and distance are unused;
        // RI gives none, and USD gives a camera a focal length to frame by
        if (line.starts_with("camera ") && valueOf(parameters, "fstop") == "inf") {
            parameters.erase("focalLength");
            parameters.erase("focalDistance");
        }
        // OpenUSD's scene index gives doubleSided to a mesh alone, and it decides only which faces
        // a material emits from
        const std::string prototype = valueOf(parameters, "prototype");
        if (line.starts_with("instance ") && !prototype.starts_with("mesh ") && !prototype.starts_with("subdivision ")) {
            parameters.erase("doubleSided");
        }
    }
}

/** The keys of two maps, together. **/
template <typename Value>
std::set<std::string> keysOf(const std::map<std::string, Value> & one, const std::map<std::string, Value> & other) {
    std::set<std::string> out;
    for (const auto * each : { &one, &other }) {
        for (const auto & entry : *each) {
            out.insert(entry.first);
        }
    }
    return out;
}

/** A parameter's line without its indent, or `none` when the object has no such parameter. **/
std::string lineOf(const std::map<std::string, std::string> & object, const std::string & parameter) {
    const auto found = object.find(parameter);
    return found == object.end() ? std::string("none") : found->second.substr(kIndent.size());
}

/** Adds each parameter that two descriptions of one object give differently, with both lines. **/
void parametersDiffer(const std::string & object, const std::map<std::string, std::string> & usd, const std::map<std::string, std::string> & rib,
    std::map<std::string, std::string> & out) {
    for (const std::string & parameter : keysOf(usd, rib)) {
        const std::string one = lineOf(usd, parameter);
        const std::string other = lineOf(rib, parameter);
        if (!usd.contains(parameter) || !rib.contains(parameter) || !agree(one, other)) {
            std::string lines = "USD's ";
            lines.append(one).append(" against RIB's ").append(other);
            std::string where = object;
            where.append(" ").append(parameter);
            out[where] = lines;
        }
    }
}

/** Each difference between two descriptions, named as Stage::differences names one. **/
std::map<std::string, std::string> differencesOf(const Objects & usd, const Objects & rib) {
    std::map<std::string, std::string> out;
    for (const std::string & object : keysOf(usd, rib)) {
        const auto ours = usd.find(object);
        const auto theirs = rib.find(object);
        if (ours == usd.end() || theirs == rib.end()) {
            out[object] = ours == usd.end() ? "only the RIB scene has it" : "only the USD scene has it";
        } else {
            parametersDiffer(object, ours->second, theirs->second, out);
        }
    }
    return out;
}

/** A stage's scene and its RIB file's make the same scene, but for the differences listed. **/
void describedAlike(const Stage & stage) {
    const Run usd = moya("--file data/" + stage.name + ".usda --scene");
    BOOST_TEST_REQUIRE(usd.succeeded, usd.printed);
    const Run rib = moya("--file data/" + stage.name + ".rib --scene");
    BOOST_TEST_REQUIRE(rib.succeeded, rib.printed);
    Objects ours = objectsOf(renamed(usd.printed, stage.names));
    Objects theirs = objectsOf(rib.printed);
    asUsdSays(theirs);
    leftOut(ours);
    leftOut(theirs);
    const std::map<std::string, std::string> found = differencesOf(ours, theirs);
    for (const auto & [where, lines] : found) {
        BOOST_TEST(stage.differences.contains(where), where << " differs: " << lines);
    }
    for (const auto & [where, reason] : stage.differences) {
        BOOST_TEST(found.contains(where), where << " is listed as differing, because " << reason << ", but the two agree");
    }
}

#ifndef MOYA_RGB

/**
 * A stage renders through moya.exe as its RIB file's committed render: every pixel, and the
 * picture's mean, within kAllowed of the committed errors. A render that differs is kept in
 * data_out/ as <name>-usd.exr.
 **/
void renderedAlike(const Stage & stage) {
    const boost::filesystem::path picture = boost::filesystem::temp_directory_path() / ("v3d_moya_stage_" + stage.name + ".exr");
    boost::system::error_code ignored;
    boost::filesystem::remove(picture, ignored);
    const Run run = moya("--file data/" + stage.name + ".usda --output \"" + picture.string() + "\"");
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    const film::Snapshot rendered = references::pictureIn(picture.string());
    const film::Snapshot reference = references::committed(stage.name);
    const film::Furthest furthest = film::furthest(rendered, reference);
    const float apart = references::apart(rendered, reference);
    const bool alike = furthest.sigmas < references::kAllowed && furthest.unmeasured == 0U && apart < references::kAllowed;
    BOOST_TEST(alike, "pixel " << furthest.pixel.x << ", " << furthest.pixel.y << " lies " << furthest.sigmas << " errors away, and the picture " << apart);
    if (!alike) {
        boost::filesystem::create_directories("data_out");
        boost::filesystem::copy_file(picture, "data_out/" + stage.name + "-usd.exr", boost::filesystem::copy_options::overwrite_existing);
    }
    boost::filesystem::remove(picture, ignored);
}

#endif

/**
 * Each stage makes the scene its RIB file makes, and a stage of a scene with a committed render
 * renders as it does.
 **/
void holdEach(const std::vector<Stage> & stages) {
    for (const Stage & stage : stages) {
        BOOST_TEST_CONTEXT(stage.name) {
            describedAlike(stage);
#ifndef MOYA_RGB
            if (std::ranges::find(references::pathScenes(), stage.name) != references::pathScenes().end()) {
                renderedAlike(stage);
            }
#endif
        }
    }
}

/** The materials scenes. **/
const std::vector<Stage> & materialsStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "materials-furnace",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/diffuse", "Sphere 1" }, { "/metal", "Sphere 2" }, { "/glass", "Sphere 3" },
                { "/coat", "Sphere 4" }, { "/fuzz", "Sphere 5" }, { "/film", "Sphere 6" }, { "/Looks/diffuse", "material" },
                { "/Looks/metal", "material 2" }, { "/Looks/glass", "material 3" }, { "/Looks/coat", "material 4" }, { "/Looks/fuzz", "material 5" },
                { "/Looks/film", "material 6" }, { "/Looks/diffuse/surface", "diffuse" }, { "/Looks/metal/surface", "metal" },
                { "/Looks/glass/surface", "glass" }, { "/Looks/coat/surface", "coat" }, { "/Looks/fuzz/surface", "fuzz" },
                { "/Looks/film/surface", "film" } } },
        Stage { .name = "materials-lobes",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/rect", "light rect" }, { "/floor", "Polygon 1" }, { "/gold", "Sphere 1" },
                { "/glass", "Sphere 2" }, { "/coated", "Sphere 3" }, { "/fuzzed", "Sphere 4" }, { "/film", "Sphere 5" }, { "/Looks/floor", "material" },
                { "/Looks/gold", "material 2" }, { "/Looks/glass", "material 3" }, { "/Looks/coated", "material 4" }, { "/Looks/fuzzed", "material 5" },
                { "/Looks/film", "material 6" }, { "/Looks/floor/surface", "floor" }, { "/Looks/gold/surface", "gold" }, { "/Looks/glass/surface", "glass" },
                { "/Looks/coated/surface", "coated" }, { "/Looks/fuzzed/surface", "fuzzed" }, { "/Looks/film/surface", "film" } } },
        Stage { .name = "materials-surfaces",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/floor", "Polygon 1" }, { "/painted", "Polygon 2" },
                { "/bumped", "Sphere 1" }, { "/cut", "Polygon 3" }, { "/Looks/floor", "material" }, { "/Looks/painted", "material 2" },
                { "/Looks/bumped", "material 3" }, { "/Looks/cut", "material 4" }, { "/Looks/floor/surface", "floor" }, { "/Looks/painted/blocks", "blocks" },
                { "/Looks/painted/surface", "painted" }, { "/Looks/bumped/where", "where" }, { "/Looks/bumped/finer", "finer" },
                { "/Looks/bumped/wobble", "wobble" }, { "/Looks/bumped/tilt", "tilt" }, { "/Looks/bumped/map", "map" }, { "/Looks/bumped/bumpy", "bumpy" },
                { "/Looks/cut/st", "st" }, { "/Looks/cut/tiles", "tiles" }, { "/Looks/cut/cell", "cell" }, { "/Looks/cut/kept", "kept" },
                { "/Looks/cut/card", "card" }, { "/Looks/painted/surface.base_color", "blocks to base_color of painted" },
                { "/Looks/bumped/finer.in1", "where to in1 of finer" }, { "/Looks/bumped/wobble.position", "finer to position of wobble" },
                { "/Looks/bumped/tilt.in1", "wobble to in1 of tilt" }, { "/Looks/bumped/map.in", "tilt to in of map" },
                { "/Looks/bumped/bumpy.geometry_normal", "map to geometry_normal of bumpy" }, { "/Looks/cut/tiles.in1", "st to in1 of tiles" },
                { "/Looks/cut/cell.texcoord", "tiles to texcoord of cell" }, { "/Looks/cut/kept.value1", "cell to value1 of kept" },
                { "/Looks/cut/card.geometry_opacity", "kept to geometry_opacity of card" } },
            .differences = { { "options \"options\" textureSearchPath", "RIB finds the texture on its search path" },
                { "shader \"blocks\" file", "USD resolves the texture's path against its layer, and RIB names the file it searches for" } } },
        Stage { .name = "materials-displaced",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/rect", "light rect" }, { "/floor", "Polygon 1" }, { "/cube", "SubdivisionMesh 1" },
                { "/Looks/floor", "material" }, { "/Looks/rough", "material 2" }, { "/Looks/floor/surface", "floor" }, { "/Looks/rough/where", "where" },
                { "/Looks/rough/finer", "finer" }, { "/Looks/rough/ridged", "ridged" }, { "/Looks/rough/raise", "raise" }, { "/Looks/rough/stone", "stone" },
                { "/Looks/rough/finer.in1", "where to in1 of finer" }, { "/Looks/rough/ridged.position", "finer to position of ridged" },
                { "/Looks/rough/raise.displacement", "ridged to displacement of raise" } } },
        Stage { .name = "materials-network",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/gold", "Sphere 1" }, { "/painted", "Sphere 2" }, { "/Looks/gold", "material" },
                { "/Looks/painted", "material 2" }, { "/Looks/gold/surface", "gold" }, { "/Looks/gold/tint", "tint" }, { "/Looks/painted/shading", "shading" },
                { "/Looks/painted/tint", "tint 2" }, { "/Looks/gold/surface.base_color", "tint to base_color of gold" },
                { "/Looks/painted/shading.base_color", "tint to base_color of shading" } } },
    };
    return stages;
}

/** Every stage of every case. **/
std::vector<const std::vector<Stage> *> everyFamily() {
    return { &materialsStages() };
}

/**
 * Every USD file in the suite's data is a stage of a case below, so that none goes unchecked.
 *
 * Passes before the change: the stages are new fixtures, and the case holds that each is checked.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_every_stage_is_held_to_its_rib_file_test) {
    std::set<std::string> held;
    for (const std::vector<Stage> * family : everyFamily()) {
        for (const Stage & stage : *family) {
            BOOST_TEST(held.insert(stage.name).second, stage.name << " is held twice");
            BOOST_TEST(boost::filesystem::exists("data/" + stage.name + ".rib"), stage.name << " has no RIB file");
        }
    }
    for (const boost::filesystem::directory_entry & entry : boost::filesystem::directory_iterator("data")) {
        if (entry.path().extension() == ".usda") {
            BOOST_TEST(held.contains(entry.path().stem().string()), entry.path().filename().string() << " is held to nothing");
        }
    }
}

/**
 * The materials scenes in USD: OpenPBR surfaces, MaterialX networks and a displacement terminal.
 *
 * Passes before the change: the delegate has read materials since it first read a material prim.
 * The case holds what it reads to what the RIB client reads from the same scenes.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_materials_scenes_agree_with_their_rib_files_test) {
    holdEach(materialsStages());
}

};  // namespace
