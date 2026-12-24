/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/brep/Slots.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Change.h>
#include <moya/libmoya/scene/Description.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/command/Pattern.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/render/Delegate.h>
#include <vertical3d/src/render/Layers.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/render/Process.h>
#include <vertical3d/src/render/RIBExportVisitor.h>
#include <vertical3d/src/render/SceneTranslator.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace moya = v3d::moya::scene;
namespace scene = v3d::editor::scene;
namespace material = v3d::material;
namespace render = v3d::editor::render;

/** A directory in the temporary directory, removed before and after the test. **/
class Scratch final {
 public:
    explicit Scratch(const std::string& name) : path_(boost::filesystem::temp_directory_path() / ("v3d_materials_" + name)) {
        boost::filesystem::remove_all(path_);
        boost::filesystem::create_directories(path_);
    }

    ~Scratch() {
        boost::system::error_code error;
        boost::filesystem::remove_all(path_, error);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    std::string file(const std::string& name) const {
        return (path_ / name).generic_string();
    }

    const boost::filesystem::path& path() const {
        return path_;
    }

 private:
    boost::filesystem::path path_;
};

/** One cube of one material, which is red unless it is given. **/
struct Dressed {
    Dressed();
    explicit Dressed(const material::Material& wearing);

    material::Material worn;
    scene::Scene editor;
    boost::shared_ptr<scene::item::Mesh> mesh;
};

/** The camera every case renders from: the front of a cube, a little to one side. **/
v3d::type::camera::Profile view() {
    v3d::type::camera::Profile profile("shot");
    profile.fov(50.0F);
    profile.clipping(glm::vec2(0.5F, 250.0F));
    profile.eye(glm::vec3(0.0F, 0.0F, -4.0F));
    return profile;
}

render::RIBExportVisitor::Output output(const std::string& materials = {}) {
    render::RIBExportVisitor::Output made;
    made.settings.size = glm::uvec2(64, 48);
    made.settings.samples = 2;
    made.materials = materials;
    return made;
}

/** The scene a translator makes of an editor's scene. **/
std::string translated(const scene::Scene& editor) {
    moya::Scene made(moya::kinds());
    render::SceneTranslator translator(&made);
    translator.update(editor, editor.evaluate(), view(), output());
    made.apply();
    BOOST_TEST(translator.faults().empty());
    return moya::describe(made);
}

/** The scene the RIB export makes of an editor's scene, through a file and moya's RIB client. **/
std::string exported(const scene::Scene& editor, const Scratch& scratch) {
    moya::Scene made(moya::kinds());
    v3d::moya::ri::SceneClient client(made, boost::make_shared<v3d::log::Logger>());
    client.frame([&made]() { made.apply(); });
    BOOST_REQUIRE(render::shoot(&client, editor, editor.evaluate(), view(), output(scratch.file("materials.mtlx"))).has_value());
    return moya::describe(made);
}

material::Constant number(float value) {
    return { .type = material::Type::Float, .value = value, .colourSpace = {} };
}

material::Constant colour(const glm::vec3& value, const std::string& space = {}) {
    return { .type = material::Type::Color3, .value = value, .colourSpace = space };
}

/** The inputs of a material's surface. **/
std::map<std::string, material::Input>& inputs(material::Material* made) {
    if (!made->surface) {
        throw std::logic_error("the material has no surface");
    }
    return made->surface->inputs;
}

/** A material of one base colour. **/
material::Material plain(const std::string& name, const glm::vec3& base) {
    material::Material made = material::Material::make(name);
    inputs(&made)["base_color"] = colour(base);
    return made;
}

/** A material whose inputs are fed in every way one can be, and that has every terminal. **/
material::Material everything() {
    material::Material made = material::Material::make("Every kind");
    material::Texture base;
    base.file = "textures/base.png";
    base.colourSpace = "srgb_rec709_scene";
    base.uvs = "decal uvs";
    base.wrapU = material::Texture::Wrap::Clamp;
    base.offset = glm::vec2(0.25F, -0.5F);
    base.rotation = 0.5F;
    base.uvScale = glm::vec2(2.0F, 3.0F);
    inputs(&made)["base_color"] = base;
    material::Texture packed;
    packed.file = "C:/textures/orm.png";
    packed.channel = material::Texture::Channel::Green;
    inputs(&made)["specular_roughness"] = packed;
    material::Texture normal;
    normal.file = "textures/normal.png";
    normal.green = material::Texture::Green::Down;
    inputs(&made)["geometry_normal"] = normal;
    inputs(&made)["base_weight"] = number(0.75F);
    inputs(&made)["coat_color"] = colour(glm::vec3(0.5F, 0.25F, 1.0F), "lin_ap1_scene");
    inputs(&made)["geometry_thin_walled"] = material::Constant{ .type = material::Type::Boolean, .value = true, .colourSpace = {} };
    inputs(&made)["specular_color"] = material::Attribute{ .name = "tint" };
    inputs(&made)["emission_color"] = material::Output{ .node = "noise", .output = {} };
    made.nodes["noise"] = material::Node{ .definition = "ND_noise3d_color3",
        .inputs = { { "amplitude", material::Constant{ .type = material::Type::Vector3, .value = glm::vec3(0.5F), .colourSpace = {} } },
            { "position", material::Output{ .node = "where", .output = {} } } } };
    made.nodes["where"] = material::Node{ .definition = "ND_position_vector3", .inputs = {} };
    made.nodes["height"] = material::Node{ .definition = "ND_noise3d_float", .inputs = { { "position", material::Output{ .node = "where", .output = {} } } } };
    made.displacement =
        material::Shader{ .definition = "ND_displacement_float", .version = {}, .inputs = { { "displacement", material::Output{ .node = "height", .output = {} } } } };
    made.volume = material::Shader{ .definition = "ND_volume", .version = {}, .inputs = {} };
    return made;
}

/** A cube with a slot for each name. The second holds the last face, and the first the others. **/
boost::shared_ptr<v3d::brep::BRep> slotted(const std::vector<std::string>& slots) {
    boost::shared_ptr<v3d::brep::BRep> box = v3d::brep::cube();
    for (const std::string& slot : slots) {
        BOOST_REQUIRE(v3d::brep::addSlot(*box, slot).has_value());
    }
    std::vector<v3d::brep::Index> faces;
    faces.reserve(box->faceCount());
    for (v3d::brep::Index face = 0; face < box->faceCount(); face++) {
        faces.push_back(face);
    }
    BOOST_REQUIRE(v3d::brep::setSlot(*box, faces, v3d::brep::Index{ 0 }).has_value());
    if (slots.size() > 1U) {
        BOOST_REQUIRE(v3d::brep::setSlot(*box, { faces.back() }, v3d::brep::Index{ 1 }).has_value());
    }
    return box;
}

Dressed::Dressed() : Dressed(plain("Red", glm::vec3(0.8F, 0.1F, 0.1F))) {
}

Dressed::Dressed(const material::Material& wearing) : worn(wearing), mesh(boost::make_shared<scene::item::Mesh>(slotted({ "all" }))) {
    editor.add(mesh);
    BOOST_REQUIRE(editor.add(worn));
    mesh->materials({ { "all", worn.id } });
    editor.timeline({ .start = 1, .end = 1, .frame = 1 });
}

/** The kind of each object that changed after a version, with what changed. **/
std::vector<std::string> changes(const moya::Scene& made, std::uint64_t since) {
    std::vector<std::string> found;
    for (const moya::Change& change : made.changes(since)) {
        std::string line = made.schema().kind(change.handle.kind).name;
        switch (change.what) {
            case moya::Change::What::Created: line += " created"; break;
            case moya::Change::What::Modified: line += " modified"; break;
            case moya::Change::What::Removed: line += " removed"; break;
        }
        for (const std::string& parameter : change.parameters) {
            line += " " + parameter;
        }
        found.push_back(line);
    }
    return found;
}

bool holds(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

BOOST_AUTO_TEST_CASE(materials_of_every_input_describe_as_the_rib_export_does_test) {
    const Scratch scratch("every");
    const Dressed one(everything());
    // the layers the material reads, one of a name RIB cannot hold and one of a face's colours
    v3d::brep::BRep& box = *one.mesh->geometry();
    BOOST_REQUIRE(box.attributes().add("decal uvs", v3d::brep::Domain::Corner, v3d::brep::Type::Uv, box.edgeCount()).has_value());
    BOOST_REQUIRE(box.attributes().add("tint", v3d::brep::Domain::Face, v3d::brep::Type::Color, box.faceCount()).has_value());
    BOOST_REQUIRE(box.attributes().add("unread", v3d::brep::Domain::Point, v3d::brep::Type::Float, box.vertexCount()).has_value());
    const std::string direct = translated(one.editor);
    BOOST_TEST(direct == exported(one.editor, scratch));
    BOOST_TEST_MESSAGE(direct);
    BOOST_TEST(holds(direct, "material \"Every kind\""));
    for (const char* terminal : { "surface", "displacement", "volume" }) {
        BOOST_TEST(holds(direct, terminal));
    }
    BOOST_TEST(holds(direct, "ND_open_pbr_surface_surfaceshader"));
    BOOST_TEST(holds(direct, "lin_ap1_scene"));
    BOOST_TEST(holds(direct, "srgb_rec709_scene"));
    BOOST_TEST(holds(direct, "    layer_decal_20uvs float2["));
    BOOST_TEST(holds(direct, "    tint colour["));
    BOOST_TEST(!holds(direct, "unread"));
    // a file is named from the working directory
    BOOST_TEST(holds(direct, boost::filesystem::absolute("textures/base.png").generic_string()));
}

BOOST_AUTO_TEST_CASE(materials_on_faces_and_shared_geometry_describe_as_the_rib_export_does_test) {
    const Scratch scratch("faces");
    scene::Scene editor;
    const material::Material red = plain("Red", glm::vec3(0.8F, 0.1F, 0.1F));
    const material::Material blue = plain("Blue", glm::vec3(0.1F, 0.1F, 0.8F));
    const material::Material idle = plain("Idle", glm::vec3(0.5F));
    for (const material::Material& each : { red, blue, idle }) {
        BOOST_REQUIRE(editor.add(each));
    }
    // four items of one geometry: two that wear materials, and two that wear none
    const boost::shared_ptr<v3d::brep::BRep> box = slotted({ "body", "cap", "empty" });
    BOOST_REQUIRE(v3d::brep::setColor(*box, v3d::brep::Domain::Point, { 0 }, glm::vec4(0.0F, 1.0F, 0.0F, 1.0F)).has_value());
    std::vector<boost::shared_ptr<scene::item::Mesh>> items;
    for (const char* name : { "Both", "Cap", "Bare", "Bare too" }) {
        items.push_back(boost::make_shared<scene::item::Mesh>(box));
        items.back()->name(name);
        items.back()->translation(glm::vec3(static_cast<float>(items.size()) * 2.0F, 0.0F, 0.0F));
        editor.add(items.back());
    }
    items[0]->materials({ { "body", red.id }, { "cap", blue.id }, { "empty", idle.id } });
    items[1]->materials({ { "cap", red.id } });
    // an item that wears nothing below one that does has no material of its parent's
    editor.parent(items[2]->id(), items[0]->id());

    const std::string direct = translated(editor);
    BOOST_TEST(direct == exported(editor, scratch));
    BOOST_TEST(holds(direct, "material \"Red\""));
    BOOST_TEST(holds(direct, "material \"Blue\""));
    // no face is in the third slot, so nothing wears its material
    BOOST_TEST(!holds(direct, "Idle"));

    // the dressed pair is one shape and the bare pair another, which alone has the colours
    moya::Scene made(moya::kinds());
    render::SceneTranslator translator(&made);
    translator.update(editor, editor.evaluate(), view(), output());
    made.apply();
    BOOST_TEST(made.objects("mesh").size() == 2U);
    BOOST_TEST(made.objects("group").size() == 2U);
    BOOST_TEST(direct.find("    Cs ") == direct.rfind("    Cs "));
}

BOOST_AUTO_TEST_CASE(materials_an_edit_changes_its_network_alone_test) {
    Dressed one;
    moya::Scene made(moya::kinds());
    render::SceneTranslator translator(&made);
    translator.update(one.editor, one.editor.evaluate(), view(), output());
    made.apply();
    std::uint64_t built = made.version();
    BOOST_TEST(!translator.update(one.editor, one.editor.evaluate(), view(), output()));

    inputs(&one.worn)["base_color"] = colour(glm::vec3(0.1F, 0.8F, 0.1F));
    BOOST_REQUIRE(one.editor.replace(one.worn));
    BOOST_TEST(translator.update(one.editor, one.editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(changes(made, built) == (std::vector<std::string>{ "shader modified base_color" }), boost::test_tools::per_element());
    BOOST_TEST(moya::describe(made) == translated(one.editor));
    built = made.version();

    // an input no longer set is gone, and one that reads a texture brings the nodes it needs
    inputs(&one.worn).erase("base_color");
    inputs(&one.worn)["specular_roughness"] = material::Texture{ .file = "C:/rough.png" };
    BOOST_REQUIRE(one.editor.replace(one.worn));
    BOOST_TEST(translator.update(one.editor, one.editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(moya::describe(made) == translated(one.editor));

    // and taken off, it leaves the scene of a cube that never had one
    one.mesh->materials({});
    BOOST_TEST(translator.update(one.editor, one.editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(moya::describe(made) == translated(one.editor));
    BOOST_TEST(made.objects("shader").empty());
    BOOST_TEST(made.objects("material").empty());
}

/** An edit of a pattern changes the one node it is on, and moving a node changes nothing. **/
BOOST_AUTO_TEST_CASE(materials_a_pattern_edit_reaches_the_scene_alone_test) {
    Dressed one(everything());
    moya::Scene made(moya::kinds());
    render::SceneTranslator translator(&made);
    translator.update(one.editor, one.editor.evaluate(), view(), output());
    made.apply();
    std::uint64_t built = made.version();
    const auto run = [](const v3d::editor::command::Material::Made& edit) {
        BOOST_REQUIRE_MESSAGE(edit.has_value(), (edit ? std::string() : edit.error().reason));
        (*edit)->redo();
    };
    using Owner = v3d::editor::command::Material::Address::Owner;
    const boost::shared_ptr<scene::Scene> held(&one.editor, [](scene::Scene*) {});
    run(v3d::editor::command::Material::set(held, one.worn.id, { .owner = Owner::Node, .node = "noise", .input = "pivot" }, number(0.5F)));
    BOOST_TEST(translator.update(one.editor, one.editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(changes(made, built) == (std::vector<std::string>{ "shader modified pivot" }), boost::test_tools::per_element());
    built = made.version();

    run(v3d::editor::command::Pattern::move(held, one.worn.id, { { .node = { .owner = Owner::Node, .node = "noise" }, .position = glm::vec2(2.0F) } }));
    std::ignore = translator.update(one.editor, one.editor.evaluate(), view(), output());
    made.apply();
    BOOST_TEST(changes(made, built).empty());

    run(v3d::editor::command::Pattern::remove(held, one.worn.id, { { .owner = Owner::Node, .node = "noise" } }));
    BOOST_TEST(translator.update(one.editor, one.editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(moya::describe(made) == translated(one.editor));
}

BOOST_AUTO_TEST_CASE(materials_that_cannot_be_written_are_faults_test) {
    const Scratch scratch("faults");
    material::Material wrong = plain("Wrong", glm::vec3(0.5F));
    inputs(&wrong)["specular_roughness"] = material::Output{ .node = "none", .output = {} };
    wrong.nodes["none"] = material::Node{ .definition = "ND_no_such_node", .inputs = {} };
    const Dressed one(wrong);
    moya::Scene made(moya::kinds());
    render::SceneTranslator translator(&made);
    translator.update(one.editor, one.editor.evaluate(), view(), output());
    made.apply();
    // the view renders the slot with no material and says why
    BOOST_REQUIRE_EQUAL(translator.faults().size(), 1U);
    BOOST_TEST(holds(translator.faults()[0], "Wrong"));
    BOOST_TEST(holds(translator.faults()[0], "ND_no_such_node"));
    BOOST_TEST(made.objects("material").empty());

    // an export, which nobody watches, is refused, as one with nowhere to put its document is
    std::ostringstream stream;
    BOOST_TEST(!render::writeShot(&stream, one.editor, one.editor.evaluate(), view(), output(scratch.file("wrong.mtlx"))).has_value());
    const Dressed right;
    BOOST_TEST(!render::writeShot(&stream, right.editor, right.editor.evaluate(), view(), output()).has_value());
    BOOST_TEST(!render::writeShot(&stream, right.editor, right.editor.evaluate(), view(), output(scratch.file("missing/a.mtlx"))).has_value());
    BOOST_TEST(render::writeShot(&stream, right.editor, right.editor.evaluate(), view(), output(scratch.file("right.mtlx"))).has_value());
    BOOST_TEST(boost::filesystem::exists(scratch.file("right.mtlx")));
}

BOOST_AUTO_TEST_CASE(materials_attribute_names_as_primvars_test) {
    // a plain name is kept
    BOOST_TEST(render::layerPrimvar("tint") == "tint");
    BOOST_TEST(render::layerPrimvar("stain") == "stain");
    // a name a renderer means something by, and one RIB cannot hold, are not
    BOOST_TEST(render::layerPrimvar("Cs") == "layer_Cs");
    BOOST_TEST(render::layerPrimvar("st1") == "layer_st1");
    BOOST_TEST(render::layerPrimvar("a b") == "layer_a_20b");

    material::Material made = material::Material::make("Reads");
    inputs(&made)["base_color"] = material::Texture{ .file = "a.png", .uvs = "second" };
    inputs(&made)["specular_color"] = material::Attribute{ .name = "st" };
    inputs(&made)["specular_roughness"] = material::Output{ .node = "reads", .output = {} };
    made.nodes["reads"] = material::Node{ .definition = "ND_geompropvalue_float",
        .inputs = { { "geomprop", material::Constant{ .type = material::Type::String, .value = std::string("wear"), .colourSpace = {} } } } };
    BOOST_TEST((render::layersRead(made) == std::set<std::string>{ "second", "st", "wear" }));
    BOOST_TEST((render::layersRead(render::readingPrimvars(made)) == std::set<std::string>{ "second", "layer_st", "wear" }));
}

/** Wait for a render to end, for as long as a small one could take on a slow machine. **/
boost::shared_ptr<v3d::image::Image> settled(const render::Delegate& delegate) {
    for (int attempt = 0; attempt < 3000 && delegate.status().state == render::Delegate::State::Rendering; attempt++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    BOOST_REQUIRE(delegate.status().state == render::Delegate::State::Finished);
    return delegate.picture(render::Delegate::Channel::Beauty);
}

/** The picture the render view makes of a scene. **/
boost::shared_ptr<v3d::image::Image> viewed(const scene::Scene& editor) {
    render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    delegate.render(editor, view(), output().settings);
    return settled(delegate);
}

/** The picture moya.exe makes of a scene's batch, written into a directory. **/
boost::shared_ptr<v3d::image::Image> batched(const scene::Scene& editor, const boost::filesystem::path& into) {
    render::Batch batch(boost::make_shared<v3d::log::Logger>(), boost::filesystem::path(V3D_MOYA));
    const std::vector<render::Batch::Job> jobs = batch.start(&editor, view(), output().settings, into).value_or(std::vector<render::Batch::Job>());
    BOOST_REQUIRE_EQUAL(jobs.size(), 1U);
    for (int attempt = 0; attempt < 3000 && batch.status().running; attempt++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    BOOST_REQUIRE_EQUAL(batch.status().failed, 0U);
    v3d::image::Factory factory;
    boost::shared_ptr<v3d::image::Image> picture = factory.read(jobs[0].picture.string()).value_or(nullptr);
    BOOST_REQUIRE(picture);
    return picture;
}

/** Whether two pictures hold the same bytes. **/
bool same(v3d::image::Image& one, v3d::image::Image& other) {
    if (one.width() != other.width() || one.height() != other.height() || one.bpp() != other.bpp()) {
        return false;
    }
    return std::memcmp(one.data(), other.data(), static_cast<std::size_t>(one.width()) * one.height() * (one.bpp() / 8U)) == 0;
}

/** Each channel of a pixel of an rgb picture. **/
glm::ivec3 pixel(const v3d::image::Image& image, unsigned int column, unsigned int row) {
    const unsigned int at = ((row * image.width()) + column) * 3U;
    return { image[at], image[at + 1U], image[at + 2U] };
}

/** Write a picture whose left half is red and whose right half is green. **/
void writeHalves(const std::string& path) {
    const boost::shared_ptr<v3d::image::Image> halves = boost::make_shared<v3d::image::Image>(glm::uvec2(8, 8), std::uint8_t{ 24 });
    for (unsigned int at = 0; at < 64U; at++) {
        const bool left = at % 8U < 4U;
        (*halves)[at * 3U] = left ? 255 : 0;
        (*halves)[(at * 3U) + 1U] = left ? 0 : 255;
        (*halves)[(at * 3U) + 2U] = 0;
    }
    v3d::image::Factory factory;
    const auto encoded = factory.encode(halves, "png");
    BOOST_REQUIRE(encoded.has_value());
    std::ofstream file(path, std::ios::binary);
    for (const auto byte : *encoded) {
        file.put(static_cast<char>(byte));
    }
}

// the view's picture of a textured cube is moya.exe's of the batch, byte for byte, and an edit
// made to it renders as the edited scene does from nothing
BOOST_AUTO_TEST_CASE(materials_a_textured_cube_renders_alike_in_the_view_and_a_batch_test) {
    const Scratch scratch("textured");
    writeHalves(scratch.file("halves.png"));
    material::Material halves = material::Material::make("Halves");
    inputs(&halves)["base_color"] = material::Texture{ .file = scratch.file("halves.png") };
    // the light shines straight at the face, whose highlight would hide the texture
    inputs(&halves)["specular_weight"] = number(0.0F);
    Dressed one(halves);

    render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    delegate.render(one.editor, view(), output().settings);
    const boost::shared_ptr<v3d::image::Image> textured = settled(delegate);
    BOOST_REQUIRE(textured);
    BOOST_TEST(same(*textured, *batched(one.editor, scratch.path() / "textured")));
    BOOST_TEST(boost::filesystem::exists(scratch.path() / "textured" / render::Batch::MATERIALS));

    // the texture's two colours are either side of the face's middle, red on the picture's left
    const glm::ivec3 left = pixel(*textured, 22, 24);
    const glm::ivec3 right = pixel(*textured, 42, 24);
    BOOST_TEST_MESSAGE("left " << left.x << " " << left.y << ", right " << right.x << " " << right.y);
    BOOST_TEST(left.x > left.y + 30);
    BOOST_TEST(right.y > right.x + 30);

    inputs(&one.worn)["base_color"] = colour(glm::vec3(0.1F, 0.1F, 0.8F));
    BOOST_REQUIRE(one.editor.replace(one.worn));
    BOOST_REQUIRE(delegate.update(one.editor, view(), output().settings));
    const boost::shared_ptr<v3d::image::Image> edited = settled(delegate);
    BOOST_TEST(same(*edited, *viewed(one.editor)));
    BOOST_TEST(same(*edited, *batched(one.editor, scratch.path() / "edited")));
    BOOST_TEST(pixel(*edited, 32, 24).z > pixel(*edited, 32, 24).x);
}

// an item of no material renders as RI's matte does, white, or in its colour layer
BOOST_AUTO_TEST_CASE(materials_an_item_of_none_renders_as_matte_test) {
    const Scratch scratch("none");
    const std::stop_source never;
    for (const bool painted : { false, true }) {
        scene::Scene editor;
        const boost::shared_ptr<v3d::brep::BRep> box = v3d::brep::cube();
        if (painted) {
            BOOST_REQUIRE(v3d::brep::setColor(*box, v3d::brep::Domain::Point, { 0, 1, 2 }, glm::vec4(0.9F, 0.2F, 0.1F, 1.0F)).has_value());
        }
        editor.add(boost::make_shared<scene::item::Mesh>(box));
        editor.timeline({ .start = 1, .end = 1, .frame = 1 });
        const boost::shared_ptr<v3d::image::Image> bare = viewed(editor);
        BOOST_REQUIRE(bare);

        // the same shot, with RI's surface in place of a list of no material
        const boost::filesystem::path picture = scratch.path() / "matte.png";
        render::RIBExportVisitor::Output into = output();
        into.file = picture.generic_string();
        std::ostringstream stream;
        BOOST_REQUIRE(render::writeShot(&stream, editor, editor.evaluate(), view(), into).has_value());
        std::string text = stream.str();
        const std::size_t begins = text.find("Attribute \"moya\"");
        BOOST_REQUIRE(begins != std::string::npos);
        text.replace(begins, text.find('\n', begins) - begins, "Surface \"matte\"");
        const std::string rib = scratch.file("matte.rib");
        std::ofstream(rib) << text;
        BOOST_REQUIRE_EQUAL(render::runProgram(boost::filesystem::path(V3D_MOYA), { "--silent", "--file", rib }, never.get_token()), 0);
        v3d::image::Factory factory;
        const boost::shared_ptr<v3d::image::Image> matte = factory.read(picture.string()).value_or(nullptr);
        BOOST_REQUIRE(matte);
        BOOST_TEST(same(*matte, *bare));
    }
}

};  // namespace
