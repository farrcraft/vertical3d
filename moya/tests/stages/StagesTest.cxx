/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/channel/Cryptomatte.h>
#include <moya/libmoya/channel/Raw.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/exr/Header.h>
#include <moya/libmoya/film/Channel.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/DeepSample.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/tests/support/References.h>
#include <moya/tests/support/Runs.h>
#include <Imath/ImathBox.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfDeepFrameBuffer.h>
#include <OpenEXR/ImfDeepScanLineInputFile.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfPixelType.h>
#include <OpenEXR/ImfStringAttribute.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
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

    /**
     * Each USD object's name and the RIB scene's name for the same object. A name of a kind, as
     * `meshLight "/glow"`, renames that object alone, where USD gives two objects one prim's path.
     **/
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

/** A text with each occurrence of one string replaced by another. **/
void replaceAll(std::string & text, const std::string & from, const std::string & to) {
    for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) {
        text.replace(at, from.size(), to);
    }
}

/**
 * A text with each quoted name in it replaced as the pairs say. A name of a kind is replaced
 * first, so that a name alone does not reach it.
 **/
std::string renamed(std::string text, const std::vector<std::pair<std::string, std::string>> & names) {
    for (const auto & [from, to] : names) {
        const std::size_t quote = from.find(" \"");
        if (quote != std::string::npos) {
            replaceAll(text, from, from.substr(0, quote) + " \"" + to + "\"");
        }
    }
    for (const auto & [from, to] : names) {
        if (from.find('"') == std::string::npos) {
            replaceAll(text, "\"" + from + "\"", "\"" + to + "\"");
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
        // its definition. RI's default surface is matte, which has the definition
        if (line.starts_with("shader ") && valueOf(parameters, "language") == "\"ri\"") {
            std::string shader = valueOf(parameters, "shader");
            shader = shader.substr(1, shader.size() - 2);
            if (shader == "defaultsurface") {
                shader = "matte";
            }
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
        // RIB's graphics state gives every RI surface a colour and an opacity, and a shader prim
        // gives only the inputs it sets. An input left unset renders as RI's default of 1 does
        const std::string shader = valueOf(parameters, "shader");
        if (line.starts_with("shader ") && shader.starts_with("\"ND_ri_") && shader.ends_with("_surfaceshader\"")) {
            for (const char * const input : { "Cs", "Os" }) {
                if (valueOf(parameters, input) == "(1, 1, 1)") {
                    parameters.erase(input);
                }
            }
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

/**
 * A stage's scene and its RIB file's make the same scene, but for the differences listed.
 *
 * @return the stage's objects, named as the RIB scene names them
 **/
Objects describedAlike(const Stage & stage) {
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
    return ours;
}

#ifndef MOYA_RGB

/**
 * A stage renders through moya.exe as its RIB file renders on the CPU: every pixel, and the
 * picture's mean, within kAllowed of the RIB render's errors. The two draw the same samples, so a
 * pixel lies far less than an error away unless the scenes differ. moya.exe writes no errors, so
 * the RIB render is the one rendered here, not the committed one. A render that differs is kept in
 * data_out/ as <name>-usd.exr.
 **/
void renderedAlike(const Stage & stage) {
    const boost::filesystem::path picture = boost::filesystem::temp_directory_path() / ("v3d_moya_stage_" + stage.name + ".exr");
    boost::system::error_code ignored;
    boost::filesystem::remove(picture, ignored);
    const Run run = moya("--file data/" + stage.name + ".usda --output \"" + picture.string() + "\"");
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    const film::Snapshot rendered = references::pictureIn(picture.string());
    v3d::moya::device::CpuDevice cpu;
    const film::Snapshot reference = references::rendered(cpu, stage.name);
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

/** Whether a data window starts at the image's top left, as moya writes one with no crop. **/
bool fromCorner(const Imath::Box2i & window) {
    return window.min.x == 0 && window.min.y == 0;
}

/**
 * Reads an EXR file moya wrote into a render laid out as the film: the beauty, each of the film's
 * channels the file holds, and each Cryptomatte layer's manifest. A channel of several floats is
 * named in the file with .R, .G, .B and .A after it.
 **/
void readFlat(const std::string & file, film::Snapshot & into) {
    Imf::InputFile input(file.c_str());
    const Imath::Box2i & window = input.header().dataWindow();
    BOOST_TEST_REQUIRE(fromCorner(window));
    const std::size_t width = into.resolution.x;
    char * const values = reinterpret_cast<char *>(into.values.data());
    Imf::FrameBuffer frame;
    const auto read = [&](const std::string & name, std::uint32_t offset) {
        if (input.header().channels().findChannel(name) != nullptr) {
            frame.insert(name, Imf::Slice(Imf::FLOAT, values + (offset * sizeof(float)), sizeof(float) * into.stride, sizeof(float) * into.stride * width));
        }
    };
    for (std::uint32_t i = 0; i < v3d::moya::exr::kRgba.size(); ++i) {
        read(v3d::moya::exr::kRgba.at(i), i);
    }
    for (std::size_t index = 0; index < into.channels.size(); ++index) {
        const film::Channel & channel = into.channels[index];
        for (std::uint32_t i = 0; i < channel.components; ++i) {
            read(channel.components == 1U ? channel.name : v3d::moya::exr::componentOf(channel.name, i), into.offsets[index] + i);
        }
    }
    input.setFrameBuffer(frame);
    input.readPixels(window.min.y, window.max.y);
    const std::string layers = "cryptomatte/";
    for (auto attribute = input.header().begin(); attribute != input.header().end(); ++attribute) {
        const std::string key = attribute.name();
        if (key.starts_with(layers) && key.ends_with("/name")) {
            const std::string prefix = key.substr(0, key.size() - std::string_view("name").size());
            const auto * name = input.header().findTypedAttribute<Imf::StringAttribute>(key);
            const auto * manifest = input.header().findTypedAttribute<Imf::StringAttribute>(prefix + "manifest");
            BOOST_TEST_REQUIRE((name != nullptr && manifest != nullptr), key);
            into.manifests[name->value()] = manifest->value();
        }
    }
}

/** Reads a deep EXR file moya wrote into a render's deep samples: each one's colour and alpha. **/
void readDeep(const std::string & file, film::Snapshot & into) {
    Imf::DeepScanLineInputFile input(file.c_str());
    const Imath::Box2i & window = input.header().dataWindow();
    BOOST_TEST_REQUIRE(fromCorner(window));
    const std::size_t width = into.resolution.x;
    const std::size_t pixels = width * into.resolution.y;
    std::vector<unsigned int> counts(pixels, 0U);
    std::array<std::vector<float *>, v3d::moya::exr::kRgba.size()> where;
    Imf::DeepFrameBuffer frame;
    frame.insertSampleCountSlice(Imf::Slice(Imf::UINT, reinterpret_cast<char *>(counts.data()), sizeof(unsigned int), sizeof(unsigned int) * width));
    for (std::size_t i = 0; i < where.size(); ++i) {
        where[i].assign(pixels, nullptr);
        frame.insert(v3d::moya::exr::kRgba.at(i),
            Imf::DeepSlice(Imf::FLOAT, reinterpret_cast<char *>(where[i].data()), sizeof(float *), sizeof(float *) * width, sizeof(float)));
    }
    input.setFrameBuffer(frame);
    input.readPixelSampleCounts(window.min.y, window.max.y);
    std::size_t total = 0;
    for (const unsigned int count : counts) {
        total += count;
    }
    std::array<std::vector<float>, v3d::moya::exr::kRgba.size()> floats;
    for (std::size_t i = 0; i < floats.size(); ++i) {
        floats[i].assign(total, 0.0F);
        std::size_t at = 0;
        for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
            where[i][pixel] = floats[i].data() + at;
            at += counts[pixel];
        }
    }
    input.readPixels(window.min.y, window.max.y);
    into.deep.assign(pixels, {});
    std::size_t at = 0;
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        for (std::size_t sample = at; sample < at + counts[pixel]; ++sample) {
            into.deep[pixel].push_back(film::DeepSample { .red = floats[0][sample], .green = floats[1][sample], .blue = floats[2][sample], .alpha = floats[3][sample] });
        }
        at += counts[pixel];
    }
}

/** The names a Cryptomatte manifest names: the first of each pair of its quoted strings. **/
std::vector<std::string> namesIn(const std::string & manifest) {
    std::vector<std::string> out;
    bool name = true;
    for (std::size_t open = manifest.find('"'); open != std::string::npos; open = manifest.find('"', open + 1)) {
        const std::size_t close = manifest.find('"', open + 1);
        if (close == std::string::npos) {
            break;
        }
        if (name) {
            out.push_back(manifest.substr(open + 1, close - open - 1));
        }
        name = !name;
        open = close;
    }
    return out;
}

/** Whether a film channel holds a Cryptomatte layer's ranks: the layer's name and two digits. **/
bool ranksOf(const std::string & layer, const std::string & channel) {
    return channel.size() == layer.size() + 2U && channel.starts_with(layer) && std::isdigit(static_cast<unsigned char>(channel[layer.size()])) != 0 &&
        std::isdigit(static_cast<unsigned char>(channel[layer.size() + 1U])) != 0;
}

/**
 * Where each of a pixel's ranks of a Cryptomatte layer sits, in the order of the layer's
 * channels. Each rank is an ID, then its coverage.
 **/
std::vector<std::size_t> rankPlaces(const film::Snapshot & render, const std::string & layer) {
    std::map<std::string, std::size_t> channels;
    for (std::size_t index = 0; index < render.channels.size(); ++index) {
        if (ranksOf(layer, render.channels[index].name)) {
            channels[render.channels[index].name] = index;
        }
    }
    std::vector<std::size_t> out;
    for (const auto & [name, index] : channels) {
        for (std::size_t rank = 0; rank < render.channels[index].components; rank += 2U) {
            out.push_back(render.offsets[index] + rank);
        }
    }
    return out;
}

/**
 * Gives each pixel's ranks at the places given the IDs the map names in place of their own. An ID
 * the map does not name is left as it is. The ranks are then put in moya's order again. The rank
 * of the most coverage is first, and ranks of equal coverage are ordered by ID, the least first.
 **/
void reranked(film::Snapshot & render, const std::vector<std::size_t> & places, const std::map<std::uint32_t, std::uint32_t> & ids) {
    std::vector<std::pair<std::uint32_t, float>> ranks(places.size());
    for (std::size_t pixel = 0; pixel < render.values.size(); pixel += render.stride) {
        for (std::size_t rank = 0; rank < places.size(); ++rank) {
            const auto id = std::bit_cast<std::uint32_t>(render.values[pixel + places[rank]]);
            const auto renamed = ids.find(id);
            ranks[rank] = { renamed == ids.end() ? id : renamed->second, render.values[pixel + places[rank] + 1U] };
        }
        std::ranges::sort(ranks, [](const auto & left, const auto & right) { return left.second != right.second ? left.second > right.second : left.first < right.first; });
        for (std::size_t rank = 0; rank < places.size(); ++rank) {
            render.values[pixel + places[rank]] = v3d::moya::channel::floatOf(ranks[rank].first);
            render.values[pixel + places[rank] + 1U] = ranks[rank].second;
        }
    }
}

/**
 * Names each Cryptomatte ID and manifest of a stage's render as the RIB scene names its object.
 * An ID is the hash of its object's name, and a stage names an object by its prim's path where
 * the RIB file names it otherwise. Ranks of equal coverage are ordered by ID, so a pixel's ranks
 * are put in order again.
 **/
void renamedIds(film::Snapshot & render, const Stage & stage) {
    for (auto & [layer, manifest] : render.manifests) {
        std::map<std::uint32_t, std::uint32_t> ids;
        std::vector<std::string> names;
        for (const std::string & name : namesIn(manifest)) {
            const auto pair = std::ranges::find_if(stage.names, [&name](const auto & each) { return each.first == name; });
            const std::string theirs = pair == stage.names.end() ? name : pair->second;
            ids[v3d::moya::channel::idOf(name)] = v3d::moya::channel::idOf(theirs);
            names.push_back(theirs);
        }
        manifest = v3d::moya::channel::manifestOf(names);
        reranked(render, rankPlaces(render, layer), ids);
    }
}

/**
 * Gives a render that denoises the guides of its RIB render. The film holds the albedo and the
 * normals that guide the denoiser, and no product writes them.
 **/
void guidesOf(film::Snapshot & render, const film::Snapshot & reference) {
    for (std::size_t index = 0; index < render.channels.size(); ++index) {
        const std::string & name = render.channels[index].name;
        const auto guides = [&name](const v3d::moya::channel::Raw & raw) {
            return !raw.guide.empty() && raw.guide == name;
        };
        if (std::ranges::none_of(v3d::moya::channel::kRaws, guides)) {
            continue;
        }
        for (std::size_t at = render.offsets[index]; at < render.values.size(); at += render.stride) {
            std::copy_n(reference.values.begin() + static_cast<std::ptrdiff_t>(at), render.channels[index].components, render.values.begin() + static_cast<std::ptrdiff_t>(at));
        }
    }
}

/**
 * Gives each pixel of a stage's render the instance's index the RIB render gives it, in each
 * channel of the raw value `instance`, where the two renders' indices map one to one. An index is
 * the instance's place among every object its scene made, and Hydra makes a stage's objects in an
 * order of its own, so the two scenes number the same instances differently.
 *
 * @return where a channel's indices first fail to map one to one, or empty
 **/
std::string renumbered(film::Snapshot & render, const film::Snapshot & reference, const Objects & described) {
    for (std::size_t index = 0; index < render.channels.size(); ++index) {
        const std::string & name = render.channels[index].name;
        const auto channel = described.find("channel \"" + name + "\"");
        if (channel == described.end() || valueOf(channel->second, "sourceName") != "\"instance\"") {
            continue;
        }
        std::map<float, float> ours;
        std::map<float, float> theirs;
        for (std::size_t at = render.offsets[index]; at < render.values.size(); at += render.stride) {
            const float one = render.values[at];
            const float other = reference.values[at];
            if (ours.try_emplace(one, other).first->second != other || theirs.try_emplace(other, one).first->second != one) {
                return name + " at pixel " + std::to_string(at / render.stride) + ", whose index " + std::to_string(one) + " and the RIB render's " +
                    std::to_string(other) + " map to others elsewhere";
            }
            render.values[at] = other;
        }
    }
    return {};
}

/** A quoted value of a description, without its quotes. **/
std::string unquoted(const std::string & value) {
    return value.size() >= 2U && value.front() == '"' && value.back() == '"' ? value.substr(1, value.size() - 2U) : value;
}

/**
 * A compositing stage's products hold what its RIB file's render on the CPU holds. moya.exe
 * writes them, and the case reads them back channel by channel. They are held by the bounds a
 * compositing render is held to its committed one: the beauty, every channel, each Cryptomatte
 * layer's IDs and manifest, and the deep samples. The products are written in floats, and
 * moya.exe writes them where it runs, in the suite's directory. A product that differs is kept in
 * data_out/ with -usd before its extension.
 **/
void writtenAlike(const Stage & stage, const Objects & described) {
    std::vector<std::pair<std::string, bool>> products;
    boost::system::error_code ignored;
    for (const auto & [line, parameters] : described) {
        if (line.starts_with("output ")) {
            products.emplace_back(unquoted(valueOf(parameters, "file")), valueOf(parameters, "format") == "\"deepexr\"");
            boost::filesystem::remove(products.back().first, ignored);
        }
    }
    BOOST_TEST_REQUIRE(!products.empty());
    const Run run = moya("--file data/" + stage.name + ".usda");
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    v3d::moya::device::CpuDevice cpu;
    const film::Snapshot reference = references::rendered(cpu, stage.name);
    film::Snapshot written = reference;
    std::ranges::fill(written.values, std::numeric_limits<float>::quiet_NaN());
    std::ranges::fill(written.errors, 0.0F);
    written.deep.clear();
    written.manifests.clear();
    for (const auto & [file, deep] : products) {
        BOOST_TEST_REQUIRE(boost::filesystem::exists(file), file << " was not written: " << run.printed);
        if (deep) {
            readDeep(file, written);
        } else {
            readFlat(file, written);
        }
    }
    renamedIds(written, stage);
    guidesOf(written, reference);
    const std::string unmapped = renumbered(written, reference, described);
    const std::string where = unmapped.empty() ? references::compositingDiffers(written, reference) : unmapped;
    BOOST_TEST(where.empty(), "the products differ from the RIB render at " << where);
    for (const auto & [file, deep] : products) {
        if (!where.empty()) {
            boost::filesystem::create_directories("data_out");
            const boost::filesystem::path path(file);
            boost::filesystem::copy_file(path, "data_out/" + path.stem().string() + "-usd" + path.extension().string(),
                boost::filesystem::copy_options::overwrite_existing);
        }
        boost::filesystem::remove(file, ignored);
    }
}

#endif

/**
 * Each stage makes the scene its RIB file makes. A stage of a path scene renders as its RIB file
 * does, and a stage of a compositing scene writes products that hold what its RIB file's render
 * holds.
 **/
void holdEach(const std::vector<Stage> & stages) {
    for (const Stage & stage : stages) {
        BOOST_TEST_CONTEXT(stage.name) {
            [[maybe_unused]] const Objects described = describedAlike(stage);
#ifndef MOYA_RGB
            if (std::ranges::find(references::pathScenes(), stage.name) != references::pathScenes().end()) {
                renderedAlike(stage);
            }
            if (std::ranges::find(references::compositingScenes(), stage.name) != references::compositingScenes().end()) {
                writtenAlike(stage, described);
            }
#endif
        }
    }
}

/**
 * The compositing scenes. Each product is written in floats, where RIB's display writes halves
 * unless it holds a Cryptomatte layer, so that the case reads back what the film held.
 **/
const std::vector<Stage> & compositingStages() {
    static const std::string kFloats = "the stage writes its product in floats, which the case reads back, where RIB's display writes halves";
    static const std::vector<Stage> stages {
        Stage { .name = "compositing-hits",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/panel", "light panel" }, { "/room/floor", "Polygon 1" }, { "/room/wall", "Polygon 2" },
                { "/spheres/left", "Sphere 1" }, { "/spheres/right", "Sphere 2" }, { "/Looks/floor", "material" }, { "/Looks/mirror", "material 2" },
                { "/Looks/glass", "material 3" }, { "/Looks/floor/surface", "floor" }, { "/Looks/mirror/surface", "mirror" },
                { "/Looks/glass/surface", "glass" }, { "/Render/hits", "compositing-hits.exr" } },
            .differences = { { "output \"compositing-hits.exr\" precision", kFloats } } },
        Stage { .name = "compositing-lpe",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/panel", "light panel" }, { "/room/floor", "Polygon 1" }, { "/room/wall", "Polygon 2" },
                { "/spheres/left", "Sphere 1" }, { "/spheres/right", "Sphere 2" }, { "/Looks/floor", "material" }, { "/Looks/mirror", "material 2" },
                { "/Looks/glass", "material 3" }, { "/Looks/floor/surface", "floor" }, { "/Looks/mirror/surface", "mirror" },
                { "/Looks/glass/surface", "glass" }, { "/Render/lpe", "compositing-lpe.exr" } },
            .differences = { { "output \"compositing-lpe.exr\" precision", kFloats } } },
        Stage { .name = "compositing-groups",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/warm", "light warm" }, { "/cool", "light cool" }, { "/floor", "Polygon 1" },
                { "/wall", "Polygon 2" }, { "/ball", "Sphere 1" }, { "/Looks/floor", "material" }, { "/Looks/grey", "material 2" },
                { "/Looks/floor/surface", "floor" }, { "/Looks/grey/surface", "grey" }, { "/Render/groups", "compositing-groups.exr" } },
            .differences = { { "output \"compositing-groups.exr\" precision", kFloats } } },
        Stage { .name = "compositing-crypto",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/floor/ground", "floor" }, { "/floor/wall", "floor 2" }, { "/left", "left" },
                { "/right", "right" }, { "/front", "front" }, { "/Looks/floor", "material" }, { "/Looks/red", "material 2" }, { "/Looks/blue", "material 3" },
                { "/Looks/floor/surface", "floor" }, { "/Looks/red/surface", "red" }, { "/Looks/blue/surface", "blue" },
                { "/Render/beauty", "compositing-crypto.exr" }, { "/Render/objects", "compositing-crypto-objects.exr" },
                { "/Render/materials", "compositing-crypto-materials.exr" } },
            .differences = { { "output \"compositing-crypto.exr\" precision", kFloats } } },
        Stage { .name = "compositing-deep",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/backdrop", "wall" }, { "/pane", "pane" }, { "/veil", "card" },
                { "/Looks/grey", "material" }, { "/Looks/glass", "material 2" }, { "/Looks/red", "material 3" }, { "/Looks/grey/surface", "grey" },
                { "/Looks/glass/surface", "glass" }, { "/Looks/red/surface", "red" }, { "/Render/flat", "compositing-deep.exr" },
                { "/Render/deep", "compositing-deep-samples.exr" } },
            .differences = { { "output \"compositing-deep.exr\" precision", kFloats }, { "output \"compositing-deep-samples.exr\" precision", kFloats } } },
        Stage { .name = "compositing-denoise",
            .names = { { "/camera", "camera" }, { "/panel", "light panel" }, { "/floor", "Polygon 1" }, { "/wall", "Polygon 2" }, { "/ball", "Sphere 1" },
                { "/Looks/floor", "material" }, { "/Looks/grey", "material 2" }, { "/Looks/floor/surface", "floor" }, { "/Looks/grey/surface", "grey" },
                { "/Render/denoise", "compositing-denoise.exr" } },
            .differences = { { "output \"compositing-denoise.exr\" precision", kFloats } } },
    };
    return stages;
}

/** The caustics scenes. **/
const std::vector<Stage> & causticsStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "caustics-ball",
            .names = { { "/camera", "camera" }, { "/point", "light 1" }, { "/sun", "light 2" }, { "/panel", "light panel" }, { "/floor", "Polygon 1" },
                { "/glass", "glass" }, { "/crystal", "crystal" }, { "/Looks/floor", "material" }, { "/Looks/glass", "material 2" },
                { "/Looks/crystal", "material 3" }, { "/Looks/floor/surface", "floor" }, { "/Looks/glass/surface", "glass" },
                { "/Looks/crystal/surface", "crystal" } } },
        Stage { .name = "caustics-pool",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light sun" }, { "/floor", "Polygon 1" }, { "/back", "Polygon 2" },
                { "/front", "Polygon 3" }, { "/left", "Polygon 4" }, { "/right", "Polygon 5" }, { "/water", "water" }, { "/Looks/tiles", "material" },
                { "/Looks/water", "material 2" }, { "/Looks/tiles/surface", "tiles" }, { "/Looks/water/surface", "water" } } },
        Stage { .name = "caustics-prism",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/lamp", "light lamp" }, { "/floor", "Polygon 1" }, { "/wall", "Polygon 2" },
                { "/prism", "prism" }, { "/Looks/floor", "material" }, { "/Looks/crystal", "material 2" }, { "/Looks/floor/surface", "floor" },
                { "/Looks/crystal/surface", "crystal" } } },
    };
    return stages;
}

/** The guiding scenes. **/
const std::vector<Stage> & guidingStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "guiding-room",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/back", "Polygon 1" }, { "/ceilingBack", "Polygon 2" },
                { "/ceilingFront", "Polygon 3" }, { "/ceilingLeft", "Polygon 4" }, { "/ceilingRight", "Polygon 5" }, { "/floor", "Polygon 6" },
                { "/front", "Polygon 7" }, { "/left", "Polygon 8" }, { "/right", "Polygon 9" }, { "/Looks/matte", "matte" },
                { "/Looks/matte/surface", "matte" } } },
    };
    return stages;
}

/** The materials scenes. **/
const std::vector<Stage> & materialsStages() {
    static const std::string kResolved = "USD resolves an OSL shader's file against its layer, and RIB names the file as it is given";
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
        Stage { .name = "materials-osl",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/banded", "Sphere 1" }, { "/glazed", "Sphere 2" }, { "/Looks/banded", "material" },
                { "/Looks/glazed", "material 2" }, { "/Looks/banded/surface", "banded" }, { "/Looks/banded/bands", "bands" },
                { "/Looks/glazed/surface", "glazed" }, { "/Looks/banded/surface.base_color", "bands to base_color of banded" } },
            .differences = { { "shader \"bands\" shader", kResolved }, { "shader \"glazed\" shader", kResolved } } },
        Stage { .name = "osl-patterns",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/rect", "light rect" }, { "/floor", "Polygon 1" }, { "/banded", "Sphere 1" },
                { "/mottled", "Sphere 2" }, { "/ringed", "Sphere 3" }, { "/Looks/floor", "material" }, { "/Looks/banded", "material 2" },
                { "/Looks/mottled", "material 3" }, { "/Looks/ringed", "material 4" }, { "/Looks/floor/squares", "squares" },
                { "/Looks/floor/surface", "floor" }, { "/Looks/banded/bands", "bands" }, { "/Looks/banded/surface", "banded" },
                { "/Looks/mottled/mottle", "mottle" }, { "/Looks/mottled/surface", "mottled" }, { "/Looks/ringed/where", "where" },
                { "/Looks/ringed/rings", "rings" }, { "/Looks/ringed/paint", "paint" }, { "/Looks/ringed/surface", "ringed" },
                { "/Looks/floor/surface.base_color", "squares to base_color of floor" }, { "/Looks/banded/surface.base_color", "bands to base_color of banded" },
                { "/Looks/mottled/surface.base_color", "mottle to base_color of mottled" },
                { "/Looks/mottled/surface.specular_roughness", "mottle to specular_roughness of mottled" },
                { "/Looks/ringed/rings.position", "where to position of rings" }, { "/Looks/ringed/paint.mix", "rings to mix of paint" },
                { "/Looks/ringed/surface.base_color", "paint to base_color of ringed" } },
            .differences = { { "shader \"squares\" shader", kResolved }, { "shader \"bands\" shader", kResolved }, { "shader \"mottle\" shader", kResolved },
                { "shader \"rings\" shader", kResolved } } },
        Stage { .name = "osl-surfaces",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/rect", "light rect" }, { "/floor", "Polygon 1" }, { "/gold", "Sphere 1" },
                { "/glass", "Sphere 2" }, { "/glazed", "Sphere 3" }, { "/sheened", "Sphere 4" }, { "/schlick", "Sphere 5" }, { "/Looks/floor", "material" },
                { "/Looks/gold", "material 2" }, { "/Looks/glass", "material 3" }, { "/Looks/glazed", "material 4" }, { "/Looks/sheened", "material 5" },
                { "/Looks/schlick", "material 6" }, { "/Looks/floor/surface", "floor" }, { "/Looks/gold/surface", "gold" }, { "/Looks/glass/surface", "glass" },
                { "/Looks/glazed/surface", "glazed" }, { "/Looks/sheened/surface", "sheened" }, { "/Looks/schlick/surface", "schlick" } },
            .differences = { { "shader \"floor\" shader", kResolved }, { "shader \"gold\" shader", kResolved }, { "shader \"glass\" shader", kResolved },
                { "shader \"glazed\" shader", kResolved }, { "shader \"sheened\" shader", kResolved }, { "shader \"schlick\" shader", kResolved } } },
    };
    return stages;
}

/** The paths scenes. **/
const std::vector<Stage> & pathsStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "paths-furnace",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sphere", "Sphere 1" }, { "/Looks/matte", "matte" },
                { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "paths-ies",
            .names = { { "/camera", "camera" }, { "/lamp", "light lamp" }, { "/floor", "Polygon 1" }, { "/wall", "Polygon 2" }, { "/Looks/matte", "matte" },
                { "/Looks/matte/surface", "matte" } },
            .differences = { { "sphereLight \"light lamp\" iesFile", "USD resolves the profile's path against its layer, and RIB names the file as it is given" } } },
        Stage { .name = "paths-linked",
            .names = { { "/camera", "camera" }, { "/warm", "light warm" }, { "/cool", "light cool" }, { "/floor", "Polygon 1" }, { "/left", "Sphere 1" },
                { "/right", "Sphere 2" }, { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "paths-mesh",
            .names = { { "/camera", "camera" }, { "meshLight \"/glow\"", "light glow" }, { "meshLight \"/area\"", "light 1" }, { "/glow", "Polygon 1" },
                { "/area", "Polygon 2" }, { "/floor", "Polygon 3" }, { "/ball", "Sphere 1" }, { "/Looks/defaultsurface", "defaultsurface" },
                { "/Looks/defaultsurface/surface", "defaultsurface" }, { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "paths-room",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/floor", "Polygon 1" }, { "/back", "Polygon 2" }, { "/left", "Polygon 3" },
                { "/right", "Polygon 4" }, { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "paths-shapes",
            .names = { { "/camera", "camera" }, { "/rect", "light rect" }, { "/disk", "light disk" }, { "/sphere", "light sphere" },
                { "/cylinder", "light cylinder" }, { "/floor", "Polygon 1" }, { "/ball", "Sphere 1" }, { "/Looks/matte", "matte" },
                { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "paths-standard",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/point", "light 2" }, { "/spot", "light 3" }, { "/floor", "Polygon 1" },
                { "/sphere", "Sphere 1" }, { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" } } },
    };
    return stages;
}

/** The raytrace scenes. **/
const std::vector<Stage> & raytraceStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "raytrace-lit-quad",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/quad", "Polygon 1" }, { "/Looks/matte", "matte" },
                { "/Looks/matte/surface", "matte" } } },
        Stage { .name = "raytrace-spheres",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "/sun", "light 1" }, { "/floor", "Polygon 1" }, { "/wall", "Polygon 2" },
                { "/metal", "Sphere 1" }, { "/glass", "Sphere 2" }, { "/Looks/checked", "checked" }, { "/Looks/matte", "matte" },
                { "/Looks/shinymetal", "shinymetal" }, { "/Looks/glass", "glass" }, { "/Looks/checked/surface", "checked" },
                { "/Looks/matte/surface", "matte" }, { "/Looks/shinymetal/surface", "shinymetal" }, { "/Looks/glass/surface", "glass" } } },
        Stage { .name = "raytrace-triangle",
            .names = { { "/camera", "camera" }, { "/triangle", "Polygon 1" }, { "/Looks/constant", "constant" },
                { "/Looks/constant/surface", "constant" } } },
    };
    return stages;
}

/** The reference scenes, the specification's cube and the textured quad. **/
const std::vector<Stage> & referenceStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "reference-area",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "meshLight \"/light\"", "light 1" }, { "/light", "Polygon 1" },
                { "/wall", "Polygon 2" }, { "/box/near", "Polygon 3" }, { "/box/far", "Polygon 4" }, { "/box/left", "Polygon 5" }, { "/box/right", "Polygon 6" },
                { "/box/top", "Polygon 7" }, { "/box/bottom", "Polygon 8" }, { "/Looks/constant", "constant" }, { "/Looks/constant/surface", "constant" },
                { "/Looks/wall", "matte" }, { "/Looks/wall/surface", "matte" }, { "/Looks/box", "matte 2" }, { "/Looks/box/surface", "matte 2" } } },
        Stage { .name = "reference-bump",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "/sun", "light 1" }, { "/plane", "Polygon 1" }, { "/Looks/bumpy", "bumpy" },
                { "/Looks/bumpy/surface", "bumpy" } } },
        Stage { .name = "reference-displaced",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "/sun", "light 1" }, { "/plane", "SubdivisionMesh 1" },
                { "/Looks/rippled", "material" }, { "/Looks/rippled/where", "where" }, { "/Looks/rippled/x", "x" }, { "/Looks/rippled/phase", "phase" },
                { "/Looks/rippled/wave", "wave" }, { "/Looks/rippled/ripple", "ripple" }, { "/Looks/rippled/lift", "lift" },
                { "/Looks/rippled/lifted", "lifted" }, { "/Looks/rippled/plain", "plain" }, { "/Looks/rippled/x.in", "where to in of x" },
                { "/Looks/rippled/phase.in1", "x to in1 of phase" }, { "/Looks/rippled/wave.in", "phase to in of wave" },
                { "/Looks/rippled/ripple.in1", "wave to in1 of ripple" }, { "/Looks/rippled/lift.in1", "ripple to in1 of lift" },
                { "/Looks/rippled/lifted.displacement", "lift to displacement of lifted" } } },
        Stage { .name = "reference-focus",
            .names = { { "/camera", "camera" }, { "/near", "Polygon 1" }, { "/far", "Polygon 2" }, { "/Looks/red", "constant" },
                { "/Looks/red/surface", "constant" }, { "/Looks/blue", "constant 2" }, { "/Looks/blue/surface", "constant 2" } } },
        Stage { .name = "reference-glass",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "/sun", "light 1" }, { "/plane", "Polygon 1" }, { "/veil", "Polygon 2" },
                { "/Looks/checked", "checked" }, { "/Looks/checked/surface", "checked" }, { "/Looks/tinted", "constant" },
                { "/Looks/tinted/surface", "constant" } } },
        Stage { .name = "reference-motion",
            .names = { { "/camera", "camera" }, { "/slide", "Polygon 1" }, { "/turn", "Polygon 2" }, { "/Looks/yellow", "constant" },
                { "/Looks/yellow/surface", "constant" }, { "/Looks/blue", "constant 2" }, { "/Looks/blue/surface", "constant 2" } } },
        Stage { .name = "reference-polygon",
            .names = { { "/camera", "camera" }, { "/quad", "Polygon 1" }, { "/Looks/constant", "constant" }, { "/Looks/constant/surface", "constant" } } },
        Stage { .name = "reference-shaded",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/point", "light 2" }, { "/left", "Polygon 1" }, { "/right", "Polygon 2" },
                { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" }, { "/Looks/plastic", "plastic" }, { "/Looks/plastic/surface", "plastic" } } },
        Stage { .name = "reference-shadow",
            .names = { { "/camera", "camera" }, { "/ambient", "light 0" }, { "/sun", "light 1" }, { "/point", "light 2" }, { "/floor", "Polygon 1" },
                { "/panel", "Polygon 2" }, { "/Looks/matte", "matte" }, { "/Looks/matte/surface", "matte" }, { "/Looks/plastic", "plastic" },
                { "/Looks/plastic/surface", "plastic" } } },
        Stage { .name = "spec-cube",
            .names = { { "/camera", "camera" }, { "/sun", "light 1" }, { "/unitcube/far", "unitcube" }, { "/unitcube/right", "unitcube 2" },
                { "/unitcube/near", "unitcube 3" }, { "/unitcube/left", "unitcube 4" }, { "/unitcube/bottom", "unitcube 5" },
                { "/unitcube/top", "unitcube 6" }, { "/Looks/defaultsurface", "defaultsurface" }, { "/Looks/defaultsurface/surface", "defaultsurface" } } },
        Stage { .name = "textured",
            .names = { { "/camera", "camera" }, { "/ambient", "light 1" }, { "/quad", "Polygon 1" }, { "/Looks/paintedplastic", "paintedplastic" },
                { "/Looks/paintedplastic/surface", "paintedplastic" } },
            .differences = { { "options \"options\" textureSearchPath", "RIB finds the texture on its search path" },
                { "shader \"paintedplastic\" texturename", "USD resolves the texture's path against its layer, and RIB names the file it searches for" } } },
    };
    return stages;
}

/** The volume scenes. **/
const std::vector<Stage> & volumesStages() {
    static const std::vector<Stage> stages {
        Stage { .name = "volumes-chromatic",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/floor", "Polygon 1" }, { "/even", "Sphere 1" },
                { "/forward", "Sphere 2" }, { "/Looks/floor", "material" }, { "/Looks/even", "material 2" }, { "/Looks/forward", "material 3" },
                { "/Looks/floor/surface", "floor" }, { "/Looks/even/medium", "even" }, { "/Looks/even/volume", "even volume" },
                { "/Looks/forward/medium", "forward" }, { "/Looks/forward/volume", "forward volume" }, { "/Looks/even/volume.vdf", "even to vdf" },
                { "/Looks/forward/volume.vdf", "forward to vdf" } } },
        Stage { .name = "volumes-fire",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/floor", "Polygon 1" }, { "/fire", "Volume 1" }, { "/fire/density", "density" },
                { "/fire/flame", "flame" }, { "/Looks/floor", "material" }, { "/Looks/burning", "material 2" }, { "/Looks/floor/surface", "floor" },
                { "/Looks/burning/density", "density" }, { "/Looks/burning/flame", "flame" }, { "/Looks/burning/soot", "soot" },
                { "/Looks/burning/haze", "haze" }, { "/Looks/burning/heated", "heated" }, { "/Looks/burning/kelvin", "kelvin" },
                { "/Looks/burning/hot", "hot" }, { "/Looks/burning/bright", "bright" }, { "/Looks/burning/glowing", "glowing" },
                { "/Looks/burning/smoky", "smoky" }, { "/Looks/burning/glow", "glow" }, { "/Looks/burning/fire", "fire" },
                { "/Looks/burning/soot.in2", "density to in2 of soot" }, { "/Looks/burning/haze.in2", "density to in2 of haze" },
                { "/Looks/burning/heated.in1", "flame to in1 of heated" }, { "/Looks/burning/kelvin.in1", "heated to in1 of kelvin" },
                { "/Looks/burning/hot.temperature", "kelvin to temperature of hot" }, { "/Looks/burning/bright.in1", "flame to in1 of bright" },
                { "/Looks/burning/glowing.in1", "hot to in1 of glowing" }, { "/Looks/burning/glowing.in2", "bright to in2 of glowing" },
                { "/Looks/burning/smoky.absorption", "soot to absorption of smoky" }, { "/Looks/burning/smoky.scattering", "haze to scattering of smoky" },
                { "/Looks/burning/glow.color", "glowing to color of glow" }, { "/Looks/burning/fire.vdf", "smoky to vdf of fire" },
                { "/Looks/burning/fire.edf", "glow to edf of fire" } },
            .differences = { { "openVDBAsset \"density\" filePath", "USD resolves the grid's path against its layer, and RIB names the file as it is given" },
                { "openVDBAsset \"flame\" filePath", "USD resolves the grid's path against its layer, and RIB names the file as it is given" } } },
        Stage { .name = "volumes-fog",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/spot", "light 1" }, { "/floor", "Polygon 1" }, { "/fog", "Sphere 1" },
                { "/Looks/floor", "material" }, { "/Looks/fog", "material 2" }, { "/Looks/floor/surface", "floor" }, { "/Looks/fog/medium", "fog" },
                { "/Looks/fog/volume", "fog volume" }, { "/Looks/fog/volume.vdf", "fog to vdf" } } },
        Stage { .name = "volumes-glass",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/floor", "Polygon 1" }, { "/wall", "Polygon 2" },
                { "/glass", "glass" }, { "/liquid", "liquid" }, { "/Looks/floor", "material" }, { "/Looks/wall", "material 2" },
                { "/Looks/glass", "material 3" }, { "/Looks/liquid", "material 4" }, { "/Looks/floor/surface", "floor" }, { "/Looks/wall/blocks", "blocks" },
                { "/Looks/wall/surface", "wall" }, { "/Looks/glass/surface", "glass" }, { "/Looks/liquid/surface", "water" }, { "/Looks/liquid/amber", "amber" },
                { "/Looks/liquid/volume", "amber volume" }, { "/Looks/liquid/volume.vdf", "amber to vdf" },
                { "/Looks/wall/surface.base_color", "blocks to base_color of wall" } },
            .differences = { { "options \"options\" textureSearchPath", "RIB finds the texture on its search path" },
                { "shader \"blocks\" file", "USD resolves the texture's path against its layer, and RIB names the file it searches for" } } },
        Stage { .name = "volumes-hair",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/key", "light 1" }, { "/behind", "light behind" }, { "/wall", "Polygon 1" },
                { "/lock", "Curves 1" }, { "/Looks/wall", "material" }, { "/Looks/hair", "material 2" }, { "/Looks/wall/surface", "wall" },
                { "/Looks/hair/melanin", "melanin" }, { "/Looks/hair/rough", "rough" }, { "/Looks/hair/bsdf", "hair" },
                { "/Looks/hair/surface", "hair surface" }, { "/Looks/hair/surface.bsdf", "hair to bsdf" },
                { "/Looks/hair/bsdf.absorption_coefficient", "melanin to absorption_coefficient of hair" },
                { "/Looks/hair/bsdf.roughness_R", "rough to roughness_R of hair" }, { "/Looks/hair/bsdf.roughness_TT", "rough to roughness_TT of hair" },
                { "/Looks/hair/bsdf.roughness_TRT", "rough to roughness_TRT of hair" } } },
        Stage { .name = "volumes-marble",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/behind", "light behind" }, { "/floor", "Polygon 1" },
                { "/ball", "Sphere 1" }, { "/slab", "Sphere 2" }, { "/Looks/floor", "material" }, { "/Looks/marble", "material 2" },
                { "/Looks/floor/surface", "floor" }, { "/Looks/marble/surface", "marble" } } },
        Stage { .name = "volumes-skin",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/key", "light key" }, { "/behind", "light behind" }, { "/floor", "Polygon 1" },
                { "/figure/body", "Sphere 1" }, { "/figure/head", "Sphere 2" }, { "/figure/left", "Sphere 3" }, { "/figure/right", "Sphere 4" },
                { "/Looks/floor", "material" }, { "/Looks/skin", "material 2" }, { "/Looks/floor/surface", "floor" }, { "/Looks/skin/surface", "skin" } } },
        Stage { .name = "volumes-smoke",
            .names = { { "/camera", "camera" }, { "/sky", "light sky" }, { "/sun", "light 1" }, { "/floor", "Polygon 1" }, { "/smoke", "Volume 1" },
                { "/smoke/density", "density" }, { "/Looks/floor", "material" }, { "/Looks/smoke", "material 2" }, { "/Looks/floor/surface", "floor" },
                { "/Looks/smoke/density", "density" }, { "/Looks/smoke/dark", "dark" }, { "/Looks/smoke/grey", "grey" }, { "/Looks/smoke/medium", "smoke" },
                { "/Looks/smoke/volume", "smoke volume" }, { "/Looks/smoke/dark.in2", "density to in2 of dark" },
                { "/Looks/smoke/grey.in2", "density to in2 of grey" }, { "/Looks/smoke/medium.absorption", "dark to absorption of smoke" },
                { "/Looks/smoke/medium.scattering", "grey to scattering of smoke" }, { "/Looks/smoke/volume.vdf", "smoke to vdf" } },
            .differences = { { "openVDBAsset \"density\" filePath", "USD resolves the grid's path against its layer, and RIB names the file as it is given" } } },
    };
    return stages;
}

/** Every stage of every case. **/
std::vector<const std::vector<Stage> *> everyFamily() {
    return { &causticsStages(), &compositingStages(), &guidingStages(), &materialsStages(), &pathsStages(), &raytraceStages(), &referenceStages(), &volumesStages() };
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
 * The caustics scenes in USD: guiding and manifold next event estimation turned on by the settings
 * prim, casters marked, a sun of an angle, rippled water whose normals the mesh gives, and
 * dispersive materials. USD has no term for a caster, so the glass and the water say
 * `primvars:moya:caster`.
 *
 * Fails before the change: the RIB client read neither the options nor the caster, so only the
 * stage turned guiding and walks on and marked the glass. The delegate already read both, as it
 * reads every setting and primvar in moya's namespace.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_caustics_scenes_agree_with_their_rib_files_test) {
    holdEach(causticsStages());
}

/**
 * The compositing scenes in USD: render products of channels of the first hit by every combine,
 * light path expressions, light groups, Cryptomatte layers, a deep file, and a denoised beauty.
 * A stage's object IDs hash its prims' paths, so the case reads each ID as the RIB file names its
 * object.
 *
 * Fails before the change: the deep scene's card kept other hits in the stage than in the RIB
 * file. Whether a ray keeps a hit on a translucent surface was hashed from the instance's index
 * among every object its scene made, and the two scenes make their objects in different orders.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_compositing_scenes_agree_with_their_rib_files_test) {
    holdEach(compositingStages());
}

/**
 * The guiding scenes in USD: a closed room lit through a gap, guided by the settings prim.
 *
 * Passes before the change: the stage is a fixture the change adds, and the delegate has read
 * everything it uses since earlier steps.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_guiding_scenes_agree_with_their_rib_files_test) {
    holdEach(guidingStages());
}

/**
 * The materials scenes in USD: OpenPBR surfaces, MaterialX networks, a displacement terminal, and
 * OSL shaders named by their files.
 *
 * Fails before the change: the delegate left out a node that names its OSL file by its source
 * asset, so materials-osl's stage held neither OSL shader, nor the connection from its pattern.
 * The case holds what the delegate reads to what the RIB client reads from the same scenes.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_materials_scenes_agree_with_their_rib_files_test) {
    holdEach(materialsStages());
}

/**
 * The paths scenes in USD: RI's matte surface under a dome, RI's standard lights, UsdLux's lights
 * of every shape, an IES profile, light linking and mesh lights.
 *
 * Passes before the change: the delegate has read every light the scenes use since it first read
 * lights. The case holds what it reads to what the RIB client reads from the same scenes.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_paths_scenes_agree_with_their_rib_files_test) {
    holdEach(pathsStages());
}

/**
 * The raytrace scenes in USD: an orthographic camera, a background, and RI's constant, matte,
 * shinymetal and glass surfaces. They hold a surface read from a document on the shader search
 * path, and RI's ambient light, a dome that casts no shadow and that the camera does not see.
 *
 * Fails before the change: the camera saw the ambient light's dome, since UsdLux has no term for
 * hiding it and the delegate read no light input in moya's namespace. The checked floor shaded as
 * matte, since only an RI node read its shader's document.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_raytrace_scenes_agree_with_their_rib_files_test) {
    holdEach(raytraceStages());
}

/**
 * The reference scenes in USD: an area light, a bump, a displacement, depth of field, motion over
 * the shutter, opacity, varying normals, a background, the specification's cube and a texture.
 *
 * Passes before the change: the stages are the fixtures the change adds, and the delegate has read
 * everything they use since earlier steps. The case holds what it reads to what the RIB client
 * reads from the same scenes. The glass scene fails with its translucent quad named to sort before
 * the plane, since the quad then takes another instance's index and keeps other hits.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_reference_scenes_agree_with_their_rib_files_test) {
    holdEach(referenceStages());
}

/**
 * The volume scenes in USD: media bounded by spheres, OpenVDB grids Blender simulated and a
 * network that reads them, a medium inside glass, scattering below a surface, and a lock of hair.
 * USD has no term for the liquid's priority over the glass, nor for RI's curves facing the ray, so
 * the liquid says `primvars:moya:priority` and the lock `primvars:moya:profile`.
 *
 * Fails before the change: the delegate read neither primvar, so the liquid took no priority and
 * the lock was round.
 **/
BOOST_AUTO_TEST_CASE(moya_stages_the_volume_scenes_agree_with_their_rib_files_test) {
    holdEach(volumesStages());
}

};  // namespace
