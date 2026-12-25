/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Heard.h>

#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

namespace scene = v3d::moya::scene;

/**
 * A scene read from a world of RIB requests through the client, after the options requests given,
 * and the warnings it heard.
 **/
class Read final {
 public:
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the requests, the warning, the options
    Read(const std::string & requests, const std::string & listen = {}, const std::string & options = {}) :
        scene_(scene::kinds()), logger_(boost::make_shared<v3d::log::Logger>()) {
        const v3d::moya::handling::Heard heard(logger_->get());
        v3d::moya::ri::SceneClient client(scene_, logger_);
        client.frame([this]() {
            scene_.apply();
        });
        std::istringstream stream(options + "WorldBegin\n" + requests + "WorldEnd\n");
        v3d::rib::Reader reader(logger_);
        BOOST_REQUIRE(reader.read(stream, &client).has_value());
        heard_ = !listen.empty() && heard.said(listen);
    }

    const scene::Scene & scene() const {
        return scene_;
    }

    bool heard() const {
        return heard_;
    }

    /** The surface node of the material the only instance names. **/
    scene::Handle surface() const {
        const std::vector<scene::Handle> instances = scene_.objects("instance");
        BOOST_TEST_REQUIRE(instances.size() == 1U);
        const scene::Handle material = scene_.value(instances.front(), "material").handleArray().front();
        return scene_.value(material, "surface").handleArray().front();
    }

    std::string text(const scene::Handle & object, const std::string & parameter) const {
        return scene_.value(object, parameter).stringArray().front();
    }

    /** The connection that feeds an input of a node, or none. **/
    std::optional<scene::Handle> feeding(const scene::Handle & node, const std::string & input) const {
        for (const scene::Handle & connection : scene_.objects("connection")) {
            if (scene_.value(connection, "to").handleArray().front() == node && text(connection, "input") == input) {
                return connection;
            }
        }
        return std::nullopt;
    }

 private:
    scene::Scene scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    bool heard_ { false };
};

/** A directory of empty files of the names given, for a shader search path to hold. **/
class Shaders final {
 public:
    explicit Shaders(const std::vector<std::string> & files) : directory_(boost::filesystem::temp_directory_path() / "v3d_scene_materials_shaders") {
        boost::filesystem::create_directories(directory_);
        for (const std::string & file : files) {
            const std::ofstream stream((directory_ / file).string(), std::ios::binary);
        }
    }

    ~Shaders() {
        boost::system::error_code ignored;
        boost::filesystem::remove_all(directory_, ignored);
    }

    Shaders(const Shaders &) = delete;
    Shaders & operator=(const Shaders &) = delete;

    /** The options request that puts the directory on the shader search path. **/
    std::string searched() const {
        return "Option \"searchpath\" \"string shader\" [\"" + directory_.generic_string() + "\"]\n";
    }

    /** A file of the directory, by its path. **/
    std::string path(const std::string & file) const {
        return (directory_ / file).generic_string();
    }

 private:
    boost::filesystem::path directory_;
};

/** Two triangles that share an edge, as a request's topology and points. **/
constexpr const char * kTriangles = "PointsPolygons [3 3] [0 1 2 0 2 3] \"P\" [0 0 0 1 0 0 1 1 0 0 1 0]";

/** A block that names a material of a plain OpenPBR surface. **/
std::string named(const std::string & name) {
    return "AttributeBegin\nBxdf \"ND_open_pbr_surface_surfaceshader\" \"" + name + "\"\nAttribute \"moya\" \"string materialName\" [\"" + name +
        "\"]\nAttributeEnd\n";
}

/** The names of the materials an instance lists, a slot with none as an empty name. **/
std::vector<std::string> listed(const scene::Scene & scene, const std::string & instance) {
    const std::optional<scene::Handle> found = scene.find("instance", instance);
    BOOST_TEST_REQUIRE(found.has_value());
    std::vector<std::string> names;
    for (const scene::Handle & material : scene.value(*found, "material").handleArray()) {
        names.push_back(material.valid() ? scene.name(material) : std::string());
    }
    return names;
}

/** The slot of each face of a mesh or a subdivision surface. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the object's kind, then its name
std::vector<std::int32_t> slotsOf(const scene::Scene & scene, const std::string & kind, const std::string & name) {
    const std::optional<scene::Handle> found = scene.find(kind, name);
    BOOST_TEST_REQUIRE(found.has_value());
    return scene.value(*found, "slot").integerArray();
}

/** What stopped a read of a world of RIB requests through the client, or nothing when none did. **/
std::string refused(const std::string & requests) {
    scene::Scene made(scene::kinds());
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::moya::ri::SceneClient client(made, logger);
    std::istringstream stream("WorldBegin\n" + requests + "WorldEnd\n");
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> read = reader.read(stream, &client, "refused.rib");
    return read ? std::string() : read.error().describe();
}

// a Bxdf makes the material's surface node, of the definition its type names, and a Pattern it
// references feeds the input the reference names, from the output the reference names
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_bxdf_and_a_pattern_make_a_network_test) {
    const Read read("Pattern \"ND_constant_color3\" \"tint\" \"color value\" [0.9 0.6 0.2]\n"
                    "Bxdf \"ND_open_pbr_surface_surfaceshader\" \"gold\" \"reference color base_color\" [\"tint:out\"] \"float base_metalness\" [1]\n"
                    "Sphere 1 -1 1 360\n");
    const scene::Handle surface = read.surface();
    BOOST_TEST(read.text(surface, "language") == "materialx");
    BOOST_TEST(read.text(surface, "shader") == "ND_open_pbr_surface_surfaceshader");
    BOOST_TEST(read.scene().value(surface, "base_metalness").floatArray().front() == 1.0F);
    const std::optional<scene::Handle> connection = read.feeding(surface, "base_color");
    BOOST_TEST_REQUIRE(connection.has_value());
    BOOST_TEST(read.text(*connection, "output") == "out");
    const scene::Handle tint = read.scene().value(*connection, "from").handleArray().front();
    BOOST_TEST(read.text(tint, "shader") == "ND_constant_color3");
    BOOST_TEST((read.scene().value(tint, "value").floatArray() == std::vector<float> { 0.9F, 0.6F, 0.2F }));

    // the network renders: the gathered material is OpenPBR's, a metal
    const v3d::moya::geometry::Prototypes prototypes = v3d::moya::geometry::gather(read.scene(), {});
    BOOST_TEST_REQUIRE(prototypes.materials.size() == 1U);
    BOOST_TEST(prototypes.materials.front().layered == 1U);
    BOOST_TEST(prototypes.materials.front().surface.baseMetalness == 1.0F);
}

// a reference to a handle no request before it has is heard, and its input keeps its value
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_reference_to_no_node_is_heard_test) {
    const Read read("Bxdf \"ND_open_pbr_surface_surfaceshader\" \"surface\" \"reference color base_color\" [\"missing:out\"]\nSphere 1 -1 1 360\n", "which no Pattern");
    BOOST_TEST(read.heard());
    BOOST_TEST(!read.feeding(read.surface(), "base_color").has_value());
}

/**
 * Attribute "moya" names the material in force and lists named materials for the instances that
 * follow, one for each slot, to the end of the attribute block. A mesh's slot gives each face's.
 **/
BOOST_AUTO_TEST_CASE(moya_scenematerials_an_instance_lists_named_materials_test) {
    const std::string mesh = kTriangles;
    const Read read(named("red") + named("blue") +
        "AttributeBegin\nAttribute \"moya\" \"string[3] materials\" [\"blue\" \"\" \"red\"]\n" + mesh + " \"uniform int slot\" [2 0]\n" +
        "AttributeBegin\nAttribute \"moya\" \"string[1] materials\" [\"red\"]\n" + mesh + "\nAttributeEnd\n" +
        "Attribute \"moya\" \"string materials\" []\n" + mesh + "\nAttributeEnd\n" + mesh + "\n", "slot");
    BOOST_TEST(!read.heard());
    BOOST_TEST((listed(read.scene(), "PointsPolygons 1") == std::vector<std::string> { "blue", "", "red" }));
    BOOST_TEST((listed(read.scene(), "PointsPolygons 2") == std::vector<std::string> { "red" }));
    // no names give the instance the state's own material back, as the end of the block does
    BOOST_TEST((listed(read.scene(), "PointsPolygons 3") == std::vector<std::string> { "defaultsurface" }));
    BOOST_TEST((listed(read.scene(), "PointsPolygons 4") == std::vector<std::string> { "defaultsurface" }));
    const std::vector<std::int32_t> slots { 2, 0 };
    BOOST_TEST(slotsOf(read.scene(), "mesh", "PointsPolygons 1") == slots, boost::test_tools::per_element());
    BOOST_TEST(slotsOf(read.scene(), "mesh", "PointsPolygons 2").empty());
}

/**
 * A polygon and a subdivision mesh take a slot too, and an object's faces take the list in force
 * where the object is placed. A name the state's geometry has used is that material's.
 **/
BOOST_AUTO_TEST_CASE(moya_scenematerials_every_surface_of_faces_takes_slots_test) {
    const Read read("Bxdf \"ND_open_pbr_surface_surfaceshader\" \"base\"\nPolygon \"P\" [0 0 0 1 0 0 1 1 0] \"uniform int slot\" 1\n"
        "Attribute \"moya\" \"string materialName\" [\"used\"]\n" + named("other") +
        "ObjectBegin 1\nSubdivisionMesh \"loop\" [3 3] [0 1 2 0 2 3] [] [] [] [] \"P\" [0 0 0 1 0 0 1 1 0 0 1 0] \"uniform int slot\" [0 1]\nObjectEnd\n"
        "Attribute \"moya\" \"string[2] materials\" [\"other\" \"used\"]\nObjectInstance 1\n");
    const scene::Scene & scene = read.scene();
    BOOST_TEST(slotsOf(scene, "mesh", "Polygon 1") == std::vector<std::int32_t> { 1 }, boost::test_tools::per_element());
    const std::vector<std::int32_t> slots { 0, 1 };
    BOOST_TEST(slotsOf(scene, "subdivision", "SubdivisionMesh 1") == slots, boost::test_tools::per_element());
    BOOST_TEST((listed(scene, "SubdivisionMesh 1") == std::vector<std::string> { "" }));
    const std::vector<std::string> used = listed(scene, "Polygon 1");
    BOOST_TEST((listed(scene, "object 1 1") == std::vector<std::string> { "other", used.front() }));
}

/**
 * A name no material has is heard, and leaves its slot with none. A slot of numbers that are not
 * integers is heard too, and every face is then in slot 0.
 **/
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_list_or_a_slot_that_cannot_be_used_is_heard_test) {
    const std::string mesh = kTriangles;
    const Read unnamed(named("red") + "Attribute \"moya\" \"string[2] materials\" [\"red\" \"lost\"]\n" + mesh + "\n", "no material is named \"lost\"");
    BOOST_TEST(unnamed.heard());
    BOOST_TEST((listed(unnamed.scene(), "PointsPolygons 1") == std::vector<std::string> { "red", "" }));
    const Read fractional(mesh + " \"uniform float slot\" [0 1]\n", "something other than integers");
    BOOST_TEST(fractional.heard());
    BOOST_TEST(slotsOf(fractional.scene(), "mesh", "PointsPolygons 1").empty());
    const Read outside(mesh + "\n", "a material named outside", "Attribute \"moya\" \"string materialName\" [\"early\"]\n");
    BOOST_TEST(outside.heard());
}

// a Surface after a Bxdf shades what follows it, and a Bxdf after a Surface does
/**
 * A Bxdf or a Pattern whose parameter a shader node cannot take as an input, such as one named
 * as the node's own shader, is refused where it is given. The read stops there and says why, at
 * the request's line.
 **/
BOOST_AUTO_TEST_CASE(moya_scenematerials_an_input_a_node_cannot_take_is_refused_test) {
    BOOST_TEST(refused("Bxdf \"ND_open_pbr_surface_surfaceshader\" \"gold\" \"string shader\" [\"x\"]\nSphere 1 -1 1 360\n") ==
        "refused.rib:2:1: Bxdf was refused - primvar shader is a parameter of a shader");
    BOOST_TEST(refused("Sphere 1 -1 1 360\nPattern \"ND_constant_color3\" \"tint\" \"string language\" [\"osl\"]\n") ==
        "refused.rib:3:1: Pattern was refused - primvar language is a parameter of a shader");
    BOOST_TEST(refused("Bxdf \"ND_open_pbr_surface_surfaceshader\" \"gold\" \"color base_color\" [1 0 0]\nSphere 1 -1 1 360\n").empty());
}

BOOST_AUTO_TEST_CASE(moya_scenematerials_the_later_of_surface_and_bxdf_shades_test) {
    const Read surfaced("Bxdf \"ND_open_pbr_surface_surfaceshader\" \"surface\"\nSurface \"plastic\"\nSphere 1 -1 1 360\n");
    BOOST_TEST(surfaced.text(surfaced.surface(), "language") == "ri");
    BOOST_TEST(surfaced.text(surfaced.surface(), "shader") == "plastic");
    const Read networked("Surface \"plastic\"\nBxdf \"ND_open_pbr_surface_surfaceshader\" \"surface\"\nSphere 1 -1 1 360\n");
    BOOST_TEST(networked.text(networked.surface(), "language") == "materialx");
}

// a Bxdf of type materialx gives the scene the nodes of the document's material, through its node
// graph, and its other parameters override the surface node's inputs
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_materialx_bxdf_reads_a_document_test) {
    const boost::filesystem::path file = boost::filesystem::temp_directory_path() / "v3d_scene_materials.mtlx";
    {
        std::ofstream stream(file.string(), std::ios::binary);
        stream << "<?xml version=\"1.0\"?>\n<materialx version=\"1.39\">\n"
                  "  <nodegraph name=\"pattern\">\n"
                  "    <constant name=\"tint\" type=\"color3\"><input name=\"value\" type=\"color3\" value=\"0.2, 0.4, 0.6\" /></constant>\n"
                  "    <output name=\"colour\" type=\"color3\" nodename=\"tint\" />\n"
                  "  </nodegraph>\n"
                  "  <open_pbr_surface name=\"shading\" type=\"surfaceshader\">\n"
                  "    <input name=\"base_color\" type=\"color3\" nodegraph=\"pattern\" output=\"colour\" />\n"
                  "    <input name=\"specular_roughness\" type=\"float\" value=\"0.1\" />\n"
                  "  </open_pbr_surface>\n"
                  "  <surfacematerial name=\"other\" type=\"material\"><input name=\"surfaceshader\" type=\"surfaceshader\" nodename=\"shading\" /></surfacematerial>\n"
                  "  <surfacematerial name=\"painted\" type=\"material\"><input name=\"surfaceshader\" type=\"surfaceshader\" nodename=\"shading\" /></surfacematerial>\n"
                  "</materialx>\n";
    }
    const Read read("Bxdf \"materialx\" \"painted\" \"string file\" [\"" + file.generic_string() +
        "\"] \"string material\" [\"painted\"] \"float specular_roughness\" [0.7]\nSphere 1 -1 1 360\n");
    boost::system::error_code ignored;
    boost::filesystem::remove(file, ignored);
    const scene::Handle surface = read.surface();
    BOOST_TEST(read.text(surface, "shader") == "ND_open_pbr_surface_surfaceshader");
    BOOST_TEST(read.scene().value(surface, "specular_roughness").floatArray().front() == 0.7F);
    const std::optional<scene::Handle> connection = read.feeding(surface, "base_color");
    BOOST_TEST_REQUIRE(connection.has_value());
    const scene::Handle tint = read.scene().value(*connection, "from").handleArray().front();
    BOOST_TEST(read.text(tint, "shader") == "ND_constant_color3");
    BOOST_TEST((read.scene().value(tint, "value").floatArray() == std::vector<float> { 0.2F, 0.4F, 0.6F }));
}

// the attribute blend marks the materials of a block's shading, before the shading or after it, and
// ends with the block. A document's own mark needs no attribute
BOOST_AUTO_TEST_CASE(moya_scenematerials_an_attribute_or_a_document_marks_a_blended_material_test) {
    const boost::filesystem::path file = boost::filesystem::temp_directory_path() / "v3d_scene_materials_blend.mtlx";
    {
        std::ofstream stream(file.string(), std::ios::binary);
        stream << "<?xml version=\"1.0\"?>\n<materialx version=\"1.39\">\n"
                  "  <open_pbr_surface name=\"shading\" type=\"surfaceshader\" />\n"
                  "  <surfacematerial name=\"marked\" type=\"material\" moyablend=\"true\">"
                  "<input name=\"surfaceshader\" type=\"surfaceshader\" nodename=\"shading\" /></surfacematerial>\n"
                  "  <surfacematerial name=\"plain\" type=\"material\"><input name=\"surfaceshader\" type=\"surfaceshader\" nodename=\"shading\" /></surfacematerial>\n"
                  "</materialx>\n";
    }
    const std::string bxdf = "Bxdf \"ND_open_pbr_surface_surfaceshader\" \"sheet\"\n";
    const std::string mark = "Attribute \"moya\" \"int blend\" [1]\n";
    const auto object = [](const std::string & name) {
        return "Attribute \"identifier\" \"name\" [\"" + name + "\"]\nSphere 1 -1 1 360\n";
    };
    const auto document = [&file](const std::string & name) {
        return "Bxdf \"materialx\" \"" + name + "\" \"string file\" [\"" + file.generic_string() + "\"] \"string material\" [\"" + name + "\"]\n";
    };
    const Read read("AttributeBegin\n" + mark + bxdf + object("before") + "AttributeEnd\nAttributeBegin\n" + bxdf + mark + object("after") +
        "Attribute \"moya\" \"int blend\" [0]\n" + object("unmarked") + "AttributeEnd\nAttributeBegin\n" + bxdf + object("outside") +
        "AttributeEnd\nAttributeBegin\nSurface \"glass\"\n" + mark + object("shader") + "AttributeEnd\n" + document("marked") + object("marked") +
        document("plain") + object("plain"));
    boost::system::error_code ignored;
    boost::filesystem::remove(file, ignored);
    for (const auto & [name, blend] : { std::pair { "before", 1 }, std::pair { "after", 1 }, std::pair { "unmarked", 0 }, std::pair { "outside", 0 },
             std::pair { "shader", 1 }, std::pair { "marked", 1 }, std::pair { "plain", 0 } }) {
        BOOST_TEST_CONTEXT(name) {
            const std::optional<scene::Handle> instance = read.scene().find("instance", name);
            BOOST_TEST_REQUIRE(instance.has_value());
            const scene::Handle material = read.scene().value(*instance, "material").handleArray().front();
            BOOST_TEST(read.scene().value(material, "blend").integerArray().front() == blend);
        }
    }
}

// a document's file input names the colour space of its image: its own colorspace, or else its
// document's
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_documents_file_keeps_its_colour_space_test) {
    const boost::filesystem::path file = boost::filesystem::temp_directory_path() / "v3d_scene_materials_spaces.mtlx";
    {
        std::ofstream stream(file.string(), std::ios::binary);
        stream << "<?xml version=\"1.0\"?>\n<materialx version=\"1.39\" colorspace=\"lin_rec709\">\n"
                  "  <image name=\"wood\" type=\"color3\"><input name=\"file\" type=\"filename\" value=\"wood.png\" colorspace=\"srgb_texture\" /></image>\n"
                  "  <image name=\"bumps\" type=\"color3\"><input name=\"file\" type=\"filename\" value=\"bumps.png\" /></image>\n"
                  "  <open_pbr_surface name=\"shading\" type=\"surfaceshader\">\n"
                  "    <input name=\"base_color\" type=\"color3\" nodename=\"wood\" />\n"
                  "    <input name=\"coat_color\" type=\"color3\" nodename=\"bumps\" />\n"
                  "  </open_pbr_surface>\n"
                  "  <surfacematerial name=\"painted\" type=\"material\"><input name=\"surfaceshader\" type=\"surfaceshader\" nodename=\"shading\" /></surfacematerial>\n"
                  "</materialx>\n";
    }
    const Read read("Bxdf \"materialx\" \"painted\" \"string file\" [\"" + file.generic_string() + "\"] \"string material\" [\"painted\"]\nSphere 1 -1 1 360\n");
    boost::system::error_code ignored;
    boost::filesystem::remove(file, ignored);
    const scene::Handle surface = read.surface();
    const std::optional<scene::Handle> base = read.feeding(surface, "base_color");
    const std::optional<scene::Handle> coat = read.feeding(surface, "coat_color");
    BOOST_TEST_REQUIRE(base.has_value());
    BOOST_TEST_REQUIRE(coat.has_value());
    const scene::Handle wood = read.scene().value(*base, "from").handleArray().front();
    const scene::Handle bumps = read.scene().value(*coat, "from").handleArray().front();
    BOOST_TEST(read.scene().value(wood, "file").space() == "srgb_texture");
    BOOST_TEST(read.scene().value(bumps, "file").space() == "lin_rec709");
}

// a document's material with a displacement shader gives the material that displacement, in
// place of the attribute state's Displacement, and one without keeps it
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_document_gives_its_displacement_test) {
    const Read displaced("Displacement \"bumpy\"\nBxdf \"materialx\" \"rough\" \"string file\" [\"data/materials/materials-patterns.mtlx\"] \"string material\" [\"rough\"]\n"
                         "Sphere 1 -1 1 360\n");
    const std::vector<scene::Handle> instances = displaced.scene().objects("instance");
    BOOST_TEST_REQUIRE(instances.size() == 1U);
    const scene::Handle material = displaced.scene().value(instances.front(), "material").handleArray().front();
    const scene::Handle displacement = displaced.scene().value(material, "displacement").handleArray().front();
    BOOST_TEST(displaced.text(displacement, "language") == "materialx");
    BOOST_TEST(displaced.text(displacement, "shader") == "ND_displacement_float");
    BOOST_TEST(displaced.feeding(displacement, "displacement").has_value());

    const Read kept("Displacement \"bumpy\"\nBxdf \"materialx\" \"bumped\" \"string file\" [\"data/materials/materials-patterns.mtlx\"] \"string material\" [\"bumped\"]\n"
                    "Sphere 1 -1 1 360\n");
    const scene::Handle held = kept.scene().value(kept.scene().objects("instance").front(), "material").handleArray().front();
    const scene::Handle ri = kept.scene().value(held, "displacement").handleArray().front();
    BOOST_TEST(kept.text(ri, "language") == "ri");
    BOOST_TEST(kept.text(ri, "shader") == "bumpy");
}

// a hair's Bxdf is a BSDF, so it is the material's surface through MaterialX's surface node, and
// the material renders as a hair's
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_hairs_bxdf_is_its_materials_surface_test) {
    const Read read("Bxdf \"ND_chiang_hair_bsdf\" \"hair\" \"color tint_R\" [0.8 0.6 0.4]\n"
                    "Curves \"linear\" [2] \"nonperiodic\" \"P\" [0 0 0 0 1 0] \"constantwidth\" [0.1]\n");
    const scene::Handle surface = read.surface();
    BOOST_TEST(read.text(surface, "shader") == "ND_surface");
    const std::optional<scene::Handle> connection = read.feeding(surface, "bsdf");
    BOOST_TEST_REQUIRE(connection.has_value());
    const scene::Handle hair = read.scene().value(*connection, "from").handleArray().front();
    BOOST_TEST(read.text(hair, "shader") == "ND_chiang_hair_bsdf");
    BOOST_TEST((read.scene().value(hair, "tint_R").floatArray() == std::vector<float> { 0.8F, 0.6F, 0.4F }));

    const v3d::moya::geometry::Prototypes prototypes = v3d::moya::geometry::gather(read.scene(), {});
    BOOST_TEST_REQUIRE(prototypes.materials.size() == 1U);
    BOOST_TEST(prototypes.materials.front().haired == 1U);
}

// a volume's Bxdf is a VDF, so it is the material's volume through MaterialX's volume node. With no
// surface's Bxdf the material has no surface, and is a boundary of the medium the VDF gives
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_volumes_bxdf_is_its_materials_volume_test) {
    const Read read("Bxdf \"ND_anisotropic_vdf\" \"fog\" \"vector absorption\" [0.5 0.5 0.5]\nSphere 1 -1 1 360\n");
    const std::vector<scene::Handle> instances = read.scene().objects("instance");
    BOOST_TEST_REQUIRE(instances.size() == 1U);
    const scene::Handle material = read.scene().value(instances.front(), "material").handleArray().front();
    BOOST_TEST(!read.scene().value(material, "surface").handleArray().front().valid());
    const scene::Handle volume = read.scene().value(material, "volume").handleArray().front();
    BOOST_TEST(read.text(volume, "shader") == "ND_volume");
    const std::optional<scene::Handle> connection = read.feeding(volume, "vdf");
    BOOST_TEST_REQUIRE(connection.has_value());
    BOOST_TEST(read.text(read.scene().value(*connection, "from").handleArray().front(), "shader") == "ND_anisotropic_vdf");

    const v3d::moya::geometry::Prototypes prototypes = v3d::moya::geometry::gather(read.scene(), {});
    BOOST_TEST_REQUIRE(prototypes.materials.size() == 1U);
    BOOST_TEST(prototypes.materials.front().boundary == 1U);
    BOOST_TEST(prototypes.materials.front().medium.absorption.x == 0.5F);
}

// a surface's Bxdf and a volume's both stand, so one material holds a glass and the liquid in it
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_surface_and_a_volume_share_a_material_test) {
    const Read read("Bxdf \"ND_open_pbr_surface_surfaceshader\" \"glass\" \"float transmission_weight\" [1]\n"
                    "Bxdf \"ND_anisotropic_vdf\" \"liquid\" \"vector absorption\" [0.25 0.5 1]\n"
                    "Sphere 1 -1 1 360\n");
    BOOST_TEST(read.text(read.surface(), "shader") == "ND_open_pbr_surface_surfaceshader");
    const scene::Handle material = read.scene().value(read.scene().objects("instance").front(), "material").handleArray().front();
    const scene::Handle volume = read.scene().value(material, "volume").handleArray().front();
    BOOST_TEST(read.text(volume, "shader") == "ND_volume");
    BOOST_TEST(read.feeding(volume, "vdf").has_value());

    const v3d::moya::geometry::Prototypes prototypes = v3d::moya::geometry::gather(read.scene(), {});
    BOOST_TEST_REQUIRE(prototypes.materials.size() == 1U);
    BOOST_TEST(prototypes.materials.front().layered == 1U);
    BOOST_TEST(prototypes.materials.front().boundary == 0U);
    BOOST_TEST(prototypes.materials.front().medium.absorption.z == 1.0F);
}

// a document's material of a volume shader alone gives the material that volume and no surface
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_document_gives_its_volume_test) {
    const boost::filesystem::path file = boost::filesystem::temp_directory_path() / "v3d_scene_materials_volume.mtlx";
    {
        std::ofstream stream(file.string(), std::ios::binary);
        stream << "<?xml version=\"1.0\"?>\n<materialx version=\"1.39\">\n"
                  "  <anisotropic_vdf name=\"murk\" type=\"VDF\"><input name=\"absorption\" type=\"vector3\" value=\"0.3, 0.3, 0.3\" /></anisotropic_vdf>\n"
                  "  <volume name=\"fog\" type=\"volumeshader\"><input name=\"vdf\" type=\"VDF\" nodename=\"murk\" /></volume>\n"
                  "  <volumematerial name=\"foggy\" type=\"material\"><input name=\"volumeshader\" type=\"volumeshader\" nodename=\"fog\" /></volumematerial>\n"
                  "</materialx>\n";
    }
    const Read read("Bxdf \"materialx\" \"foggy\" \"string file\" [\"" + file.generic_string() + "\"]\nSphere 1 -1 1 360\n");
    boost::system::error_code ignored;
    boost::filesystem::remove(file, ignored);
    const scene::Handle material = read.scene().value(read.scene().objects("instance").front(), "material").handleArray().front();
    BOOST_TEST(!read.scene().value(material, "surface").handleArray().front().valid());
    const scene::Handle volume = read.scene().value(material, "volume").handleArray().front();
    BOOST_TEST(read.text(volume, "shader") == "ND_volume");
    BOOST_TEST(read.feeding(volume, "vdf").has_value());
}

// a document that cannot be read is heard, and the surface is RI's in force
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_document_that_cannot_be_read_is_heard_test) {
    const Read read("Bxdf \"materialx\" \"none\" \"string file\" [\"no_such_document.mtlx\"]\nSphere 1 -1 1 360\n", "gives no material");
    BOOST_TEST(read.heard());
    BOOST_TEST(read.text(read.surface(), "language") == "ri");
}

// a document whose node has an input the scene would not take gives no material, and is heard
// with why. The input here is named as a shader node's own parameter
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_document_input_a_node_cannot_take_is_heard_test) {
    const boost::filesystem::path file = boost::filesystem::temp_directory_path() / "v3d_scene_materials_named.mtlx";
    {
        std::ofstream stream(file.string(), std::ios::binary);
        stream << "<?xml version=\"1.0\"?>\n<materialx version=\"1.39\">\n"
                  "  <open_pbr_surface name=\"shading\" type=\"surfaceshader\">\n"
                  "    <input name=\"shader\" type=\"string\" value=\"other\" />\n"
                  "  </open_pbr_surface>\n"
                  "  <surfacematerial name=\"named\" type=\"material\"><input name=\"surfaceshader\" type=\"surfaceshader\" nodename=\"shading\" /></surfacematerial>\n"
                  "</materialx>\n";
    }
    const Read read("Bxdf \"materialx\" \"named\" \"string file\" [\"" + file.generic_string() + "\"]\nSphere 1 -1 1 360\n",
        "its node shading has an input moya cannot hold: primvar shader is a parameter of a shader");
    boost::system::error_code ignored;
    boost::filesystem::remove(file, ignored);
    BOOST_TEST(read.heard());
    BOOST_TEST(read.text(read.surface(), "language") == "ri");
}

/** The declaration of a node's input. **/
scene::Declaration inputOf(const scene::Scene & scene, const scene::Handle & node, const std::string & input) {
    for (const scene::Declaration & declared : scene.primvars(node)) {
        if (declared.name == input) {
            return declared;
        }
    }
    BOOST_FAIL("the node declares no " + input);
    return {};
}

// a document and RIB give an input the same shape: a vector3 is one element of three floats, and
// a matrix44 one matrix
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_document_and_rib_shape_an_input_alike_test) {
    const boost::filesystem::path file = boost::filesystem::temp_directory_path() / "v3d_scene_materials_shaped.mtlx";
    {
        std::ofstream stream(file.string(), std::ios::binary);
        stream << "<?xml version=\"1.0\"?>\n<materialx version=\"1.39\">\n"
                  "  <transformmatrix name=\"turned\" type=\"vector3\">\n"
                  "    <input name=\"mat\" type=\"matrix44\" value=\"1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1\" />\n"
                  "  </transformmatrix>\n"
                  "  <open_pbr_surface name=\"shading\" type=\"surfaceshader\">\n"
                  "    <input name=\"geometry_tangent\" type=\"vector3\" value=\"1, 0, 0\" />\n"
                  "    <input name=\"geometry_coat_tangent\" type=\"vector3\" nodename=\"turned\" />\n"
                  "  </open_pbr_surface>\n"
                  "  <surfacematerial name=\"shaped\" type=\"material\"><input name=\"surfaceshader\" type=\"surfaceshader\" nodename=\"shading\" /></surfacematerial>\n"
                  "</materialx>\n";
    }
    const Read document("Bxdf \"materialx\" \"shaped\" \"string file\" [\"" + file.generic_string() + "\"]\nSphere 1 -1 1 360\n");
    boost::system::error_code ignored;
    boost::filesystem::remove(file, ignored);
    const Read rib("Pattern \"ND_transformmatrix_vector3M4\" \"turned\" \"matrix mat\" [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1]\n"
                   "Bxdf \"ND_open_pbr_surface_surfaceshader\" \"shading\" \"float[3] geometry_tangent\" [1 0 0] "
                   "\"reference vector geometry_coat_tangent\" [\"turned\"]\nSphere 1 -1 1 360\n");
    for (const Read * read : { &document, &rib }) {
        const scene::Handle surface = read->surface();
        const scene::Declaration tangent = inputOf(read->scene(), surface, "geometry_tangent");
        BOOST_TEST((tangent.type == scene::Type::Float));
        BOOST_TEST(tangent.count == 1U);
        BOOST_TEST(tangent.width == 3U);
        const std::optional<scene::Handle> feeding = read->feeding(surface, "geometry_coat_tangent");
        BOOST_TEST_REQUIRE(feeding.has_value());
        const scene::Declaration matrix = inputOf(read->scene(), read->scene().value(*feeding, "from").handleArray().front(), "mat");
        BOOST_TEST((matrix.type == scene::Type::Matrix));
        BOOST_TEST(matrix.count == 1U);
    }
}

// a Pattern or a Bxdf whose type MaterialX does not define, and that names an OSL shader on the
// shader search path or by its file, is a node of language osl of that shader. A Bxdf in OSL is
// the surface itself, and a reference connects OSL's outputs and inputs as it does MaterialX's
BOOST_AUTO_TEST_CASE(moya_scenematerials_a_type_naming_an_osl_shader_makes_an_osl_node_test) {
    const Shaders shaders({ "marble.oso", "veined.osl", "glazed.oso", "ND_constant_color3.oso" });
    const Read read("Pattern \"marble\" \"m1\" \"float scale\" [2]\n"
                    "Pattern \"veined\" \"m2\" \"reference color Cin\" [\"m1:Cout\"]\n"
                    "Pattern \"ND_constant_color3\" \"tint\" \"reference color value\" [\"m2:Cout\"]\n"
                    "Bxdf \"" + shaders.path("glazed.oso") + "\" \"glaze\" \"reference color base\" [\"tint:out\"] \"float roughness\" [0.25]\n"
                    "Sphere 1 -1 1 360\n",
        {}, shaders.searched());
    const scene::Handle surface = read.surface();
    BOOST_TEST(read.text(surface, "language") == "osl");
    BOOST_TEST(read.text(surface, "shader") == shaders.path("glazed.oso"));
    BOOST_TEST(read.scene().value(surface, "roughness").floatArray().front() == 0.25F);

    // a type MaterialX defines stays its node definition, though a shader of its name is there
    const std::optional<scene::Handle> base = read.feeding(surface, "base");
    BOOST_TEST_REQUIRE(base.has_value());
    const scene::Handle tint = read.scene().value(*base, "from").handleArray().front();
    BOOST_TEST(read.text(tint, "language") == "materialx");

    const std::optional<scene::Handle> value = read.feeding(tint, "value");
    BOOST_TEST_REQUIRE(value.has_value());
    BOOST_TEST(read.text(*value, "output") == "Cout");
    const scene::Handle veined = read.scene().value(*value, "from").handleArray().front();
    BOOST_TEST(read.text(veined, "language") == "osl");
    BOOST_TEST(read.text(veined, "shader") == "veined");

    const std::optional<scene::Handle> veining = read.feeding(veined, "Cin");
    BOOST_TEST_REQUIRE(veining.has_value());
    BOOST_TEST(read.text(*veining, "output") == "Cout");
    const scene::Handle marble = read.scene().value(*veining, "from").handleArray().front();
    BOOST_TEST(read.text(marble, "language") == "osl");
    BOOST_TEST(read.text(marble, "shader") == "marble");
    BOOST_TEST(read.scene().value(marble, "scale").floatArray().front() == 2.0F);

    // with no shader of its name on the path, a type is still a node definition
    const Read unfound("Pattern \"marble\" \"m1\"\nBxdf \"ND_open_pbr_surface_surfaceshader\" \"s\" \"reference color base_color\" [\"m1:Cout\"]\n"
                       "Sphere 1 -1 1 360\n");
    const std::optional<scene::Handle> feeding = unfound.feeding(unfound.surface(), "base_color");
    BOOST_TEST_REQUIRE(feeding.has_value());
    BOOST_TEST(unfound.text(unfound.scene().value(*feeding, "from").handleArray().front(), "language") == "materialx");
}

// RenderMan's older PxrOSL is heard and adds no node, so a reference to it reads nothing
BOOST_AUTO_TEST_CASE(moya_scenematerials_pxrosl_is_heard_and_adds_no_node_test) {
    const Read read("Pattern \"PxrOSL\" \"m1\" \"string shader\" [\"marble\"]\n"
                    "Bxdf \"ND_open_pbr_surface_surfaceshader\" \"s\" \"reference color base_color\" [\"m1:resultRGB\"]\nSphere 1 -1 1 360\n",
        "PxrOSL is RenderMan's older way");
    BOOST_TEST(read.heard());
    BOOST_TEST(!read.feeding(read.surface(), "base_color").has_value());
    BOOST_TEST(read.scene().objects("shader").size() == 1U);
}

};  // namespace
