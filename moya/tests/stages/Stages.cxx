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
#include <moya/tests/stages/Stages.h>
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
using v3d::moya::tracing::stages::Stage;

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
    const Run usd = moya("--file " + references::fileOf(stage.name, ".usda") + " --scene");
    BOOST_TEST_REQUIRE(usd.succeeded, usd.printed);
    const Run rib = moya("--file " + references::fileOf(stage.name, ".rib") + " --scene");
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
    const Run run = moya("--file " + references::fileOf(stage.name, ".usda") + " --output \"" + picture.string() + "\"");
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    const film::Snapshot rendered = references::pictureIn(picture.string());
    v3d::moya::device::CpuDevice cpu;
    const film::Snapshot reference = references::rendered(cpu, stage.name);
    const film::Furthest furthest = film::furthest(rendered, reference);
    const float apart = references::apart(rendered, reference);
    const bool alike = furthest.sigmas < references::kAllowed && furthest.unmeasured == 0U && apart < references::kAllowed;
    BOOST_TEST(alike, "pixel " << furthest.pixel.x << ", " << furthest.pixel.y << " lies " << furthest.sigmas << " errors away, and the picture " << apart
                               << ", from a render that printed: " << run.printed);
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
    const Run run = moya("--file " + references::fileOf(stage.name, ".usda"));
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

};  // namespace

namespace v3d::moya::tracing::stages {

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

};  // namespace v3d::moya::tracing::stages
