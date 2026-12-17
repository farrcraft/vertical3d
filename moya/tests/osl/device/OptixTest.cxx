/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/camera/Camera.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/kernel/osl/Group.h>
#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/kernel/osl/Scene.h>
#include <moya/libmoya/kernel/osl/Space.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/Callables.h>
#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/DeviceGroups.h>
#include <moya/libmoya/osl/GpuGroups.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Program.h>
#include <moya/libmoya/osl/Services.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>
#include <moya/libmoya/osl/library/Shape.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/texture/Cache.h>
#include <moya/libmoya/texture/Options.h>
#include <moya/libmoya/texture/Request.h>
#include <moya/libmoya/texture/Textures.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfOutputFile.h>
#include <OpenEXR/ImfPixelType.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <fstream>
#include <initializer_list>
#include <ios>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace kernel = v3d::moya::kernel;
namespace osl = v3d::moya::osl;
namespace scene = v3d::moya::scene;
namespace texture = v3d::moya::texture;

/** What ptxas printed of a PTX, and whether it assembled it. **/
struct Assembled {
    bool succeeded { false };
    std::string printed;
};

/**
 * Assembles a PTX with the CUDA toolkit's ptxas for the oldest architecture moya's programs are
 * compiled for, as a module whose functions may call functions of another, as OptiX links them.
 * ptxas needs no GPU.
 **/
Assembled assembled(const std::string & ptx) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_ptx_%%%%%%%%");
    boost::filesystem::create_directories(directory);
    const boost::filesystem::path source = directory / "group.ptx";
    const boost::filesystem::path printed = directory / "printed.txt";
    {
        std::ofstream stream(source.string(), std::ios::binary);
        stream << ptx;
    }
    std::string command = "\"" + std::string(V3D_MOYA_PTXAS) + "\" -arch=sm_75 --compile-only -o \"" + (directory / "group.cubin").string() + "\" \"" +
        source.string() + "\" > \"" + printed.string() + "\" 2>&1";
#ifdef _WIN32
    // cmd.exe drops the first and last quote of a command that starts with one
    command = "\"" + command + "\"";
#endif
    Assembled out;
    // NOLINTNEXTLINE(bugprone-command-processor) - the case runs the toolkit's own assembler
    out.succeeded = std::system(command.c_str()) == 0;
    std::ifstream stream(printed.string(), std::ios::binary);
    out.printed.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    stream.close();
    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
    return out;
}

/**
 * The names of the functions a PTX defines visibly, or declares as defined elsewhere, after the
 * directive that starts the line: `.visible .func` or `.extern .func`. A function that returns
 * a value names its result in parentheses before its own name.
 **/
std::set<std::string> functions(const std::string & ptx, std::string_view directive) {
    std::set<std::string> out;
    const std::string start = "\n" + std::string(directive);
    for (std::size_t at = ptx.find(start); at != std::string::npos; at = ptx.find(start, at + 1)) {
        std::size_t name = at + start.size();
        const auto blanks = [&] {
            while (name < ptx.size() && (ptx[name] == ' ' || ptx[name] == '\t' || ptx[name] == '\n' || ptx[name] == '\r')) {
                ++name;
            }
        };
        blanks();
        if (name < ptx.size() && ptx[name] == '(') {
            name = ptx.find(')', name) + 1;
            blanks();
        }
        std::size_t end = name;
        while (end < ptx.size() && (std::isalnum(static_cast<unsigned char>(ptx[end])) != 0 || ptx[end] == '_' || ptx[end] == '$')) {
            ++end;
        }
        out.insert(ptx.substr(name, end - name));
    }
    return out;
}

/** Whether a PTX declares a variable of global or constant memory, of its own or another's. **/
bool declaresVariables(const std::string & ptx) {
    const std::initializer_list<std::string_view> directives { "\n.global", "\n.const", "\n.visible .global", "\n.visible .const", "\n.extern .global",
        "\n.extern .const" };
    return std::ranges::any_of(directives, [&](std::string_view directive) { return ptx.find(directive) != std::string::npos; });
}

/** The functions of the first set that the second lacks. **/
std::set<std::string> missing(const std::set<std::string> & wanted, const std::set<std::string> & defined) {
    std::set<std::string> out;
    std::ranges::set_difference(wanted, defined, std::inserter(out, out.begin()));
    return out;
}

/** The names in a set, one after another, for a failure's message. **/
std::string listed(const std::set<std::string> & names) {
    std::string out;
    for (const std::string & name : names) {
        out += name + " ";
    }
    return out;
}

/** A shading system for OptiX of the installed library, which has loaded tint.osl and ramp.osl. **/
osl::ShadingSystem optixSystem() {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value(), (library.has_value() ? std::string() : library.error().reason));
    std::expected<osl::ShadingSystem, v3d::type::Failure> system = osl::ShadingSystem::makeOptix(*library);
    BOOST_TEST_REQUIRE(system.has_value(), (system.has_value() ? std::string() : system.error().reason));
    for (const auto & [name, oso] : { std::pair { "tint", V3D_MOYA_OSL_TINT }, std::pair { "ramp", V3D_MOYA_OSL_RAMP } }) {
        const std::expected<void, v3d::type::Failure> loaded = system->load(name, oso);
        BOOST_TEST_REQUIRE(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
    }
    return std::move(*system);
}

/** A group of ramp feeding tint, whose Cin is the link and whose by is an input at each point. **/
osl::Description fed() {
    osl::Description out;
    out.layers.push_back(osl::Description::Layer { .shader = "ramp", .name = "ramp", .values = {} });
    out.layers.push_back(osl::Description::Layer { .shader = "tint", .name = "tint", .values = {} });
    out.links.push_back(osl::Description::Link { .from = 0, .output = "Cout", .to = 1, .input = "Cin" });
    out.inputs.push_back(osl::Description::Input { .layer = 1, .parameter = "by", .type = "color" });
    out.outputs.push_back(osl::Description::Output { .layer = 1, .parameter = "Cout" });
    out.outputs.push_back(osl::Description::Output { .layer = 0, .parameter = "height" });
    return out;
}

// a group of a shading system for OptiX compiles to PTX that names its direct callable, which
// ptxas assembles
BOOST_AUTO_TEST_CASE(moya_osl_optix_group_compiles_to_ptx_test) {
    osl::ShadingSystem system = optixSystem();
    const std::expected<osl::Group, v3d::type::Failure> group = system.group(fed());
    BOOST_TEST_REQUIRE(group.has_value(), (group.has_value() ? std::string() : group.error().reason));
    BOOST_TEST(group->floats() == (std::vector<std::uint32_t> { 3U, 1U }), boost::test_tools::per_element());
    const std::expected<osl::Program, v3d::type::Failure> program = group->program();
    BOOST_TEST_REQUIRE(program.has_value(), (program.has_value() ? std::string() : program.error().reason));
    BOOST_TEST(program->entry.starts_with("__direct_callable__"), program->entry);
    BOOST_TEST(program->ptx.find(".func " + program->entry + "(") != std::string::npos);
    // the callable writes its outputs through its fourth argument, read only to write them
    BOOST_TEST(program->ptx.find("[" + program->entry + "_param_3]") != std::string::npos);
    const Assembled ptx = assembled(program->ptx);
    BOOST_TEST(ptx.succeeded, ptx.printed);
}

// each group for OptiX names its direct callable apart, though two groups end in layers of one name
BOOST_AUTO_TEST_CASE(moya_osl_optix_groups_named_apart_test) {
    osl::ShadingSystem system = optixSystem();
    const std::expected<osl::Group, v3d::type::Failure> first = system.group(fed());
    const std::expected<osl::Group, v3d::type::Failure> second = system.group(fed());
    BOOST_TEST_REQUIRE(first.has_value(), (first.has_value() ? std::string() : first.error().reason));
    BOOST_TEST_REQUIRE(second.has_value(), (second.has_value() ? std::string() : second.error().reason));
    const std::expected<osl::Program, v3d::type::Failure> one = first->program();
    const std::expected<osl::Program, v3d::type::Failure> other = second->program();
    BOOST_TEST_REQUIRE(one.has_value());
    BOOST_TEST_REQUIRE(other.has_value());
    BOOST_TEST(one->entry != other->entry, one->entry);
}

// moya's services for the CUDA device are given as PTX, which ptxas assembles. The PTX defines
// every function OSL's operations leave to the renderer, the direct callable that makes a point's
// globals and the one that flattens a group's closures, and calls none of its own. It holds no
// variable, since OSL declares each variable of the bitcode a group links in as another module's
BOOST_AUTO_TEST_CASE(moya_osl_optix_services_test) {
    const osl::ShadingSystem system = optixSystem();
    const std::expected<std::string, v3d::type::Failure> services = system.services();
    BOOST_TEST_REQUIRE(services.has_value(), (services.has_value() ? std::string() : services.error().reason));
    const Assembled ptx = assembled(*services);
    BOOST_TEST(ptx.succeeded, ptx.printed);
    const std::expected<std::string, v3d::type::Failure> operations = system.operations();
    BOOST_TEST_REQUIRE(operations.has_value());
    const std::set<std::string> defined = functions(*services, ".visible .func");
    const std::set<std::string> unmet = missing(functions(*operations, ".extern .func"), defined);
    BOOST_TEST(unmet.empty(), listed(unmet));
    BOOST_TEST(defined.contains("osl_get_attribute"));
    BOOST_TEST(defined.contains("osl_getmessage"));
    BOOST_TEST(defined.contains("__direct_callable__moya_globals"));
    BOOST_TEST(defined.contains("__direct_callable__moya_flatten"));
    BOOST_TEST(functions(*services, ".extern .func").empty(), listed(functions(*services, ".extern .func")));
    BOOST_TEST(!declaresVariables(*services));
}

// a group of each kind of call the services answer compiles to PTX whose every outside function
// OSL's operations or the services define
BOOST_AUTO_TEST_CASE(moya_osl_optix_groups_linked_test) {
    osl::ShadingSystem system = optixSystem();
    const std::pair<const char *, const char *> shaders[] { { "attributes", V3D_MOYA_OSL_ATTRIBUTES }, { "globals", V3D_MOYA_OSL_GLOBALS },
        { "textured", V3D_MOYA_OSL_TEXTURED }, { "sized", V3D_MOYA_OSL_SIZED }, { "traced", V3D_MOYA_OSL_TRACED }, { "messages", V3D_MOYA_OSL_MESSAGES },
        { "closures", V3D_MOYA_OSL_CLOSURES } };
    const std::vector<std::vector<std::string>> outputs { { "named", "resolution", "location", "colour", "unknown" },
        { "position", "worldToRaster", "lampToWorld", "inLamp", "objectToWorld" }, { "Cout", "alpha" }, { "exists", "placed" }, { "hit", "distance", "named" },
        { "got", "found" }, {} };
    const std::expected<std::string, v3d::type::Failure> operations = system.operations();
    const std::expected<std::string, v3d::type::Failure> services = system.services();
    BOOST_TEST_REQUIRE(operations.has_value());
    BOOST_TEST_REQUIRE(services.has_value());
    std::set<std::string> defined = functions(*operations, ".visible .func");
    defined.merge(functions(*services, ".visible .func"));
    for (std::size_t i = 0; i < std::size(shaders); ++i) {
        const auto & [name, oso] = shaders[i];
        BOOST_TEST_CONTEXT(name) {
            const std::expected<void, v3d::type::Failure> loaded = system.load(name, oso);
            BOOST_TEST_REQUIRE(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
            osl::Description description;
            description.layers.push_back(osl::Description::Layer { .shader = name, .name = name, .values = {} });
            for (const std::string & output : outputs[i]) {
                description.outputs.push_back(osl::Description::Output { .layer = 0, .parameter = output });
            }
            description.closures = outputs[i].empty();
            const std::expected<osl::Group, v3d::type::Failure> group = system.group(description);
            BOOST_TEST_REQUIRE(group.has_value(), (group.has_value() ? std::string() : group.error().reason));
            const std::expected<osl::Program, v3d::type::Failure> program = group->program();
            BOOST_TEST_REQUIRE(program.has_value(), (program.has_value() ? std::string() : program.error().reason));
            const std::set<std::string> unmet = missing(functions(program->ptx, ".extern .func"), defined);
            BOOST_TEST(unmet.empty(), listed(unmet));
            const Assembled ptx = assembled(program->ptx);
            BOOST_TEST(ptx.succeeded, ptx.printed);
        }
    }
}

// OSL's own operations are given as PTX, which ptxas assembles
BOOST_AUTO_TEST_CASE(moya_osl_optix_operations_test) {
    const osl::ShadingSystem system = optixSystem();
    const std::expected<std::string, v3d::type::Failure> operations = system.operations();
    BOOST_TEST_REQUIRE(operations.has_value(), (operations.has_value() ? std::string() : operations.error().reason));
    const Assembled ptx = assembled(*operations);
    BOOST_TEST(ptx.succeeded, ptx.printed);
}

/** A shading system for the CPU of the installed library, which has loaded the shaders given. **/
boost::shared_ptr<osl::ShadingSystem> cpuSystem(std::initializer_list<std::pair<const char *, const char *>> shaders) {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value(), (library.has_value() ? std::string() : library.error().reason));
    std::expected<osl::ShadingSystem, v3d::type::Failure> system = osl::ShadingSystem::make(*library);
    BOOST_TEST_REQUIRE(system.has_value(), (system.has_value() ? std::string() : system.error().reason));
    for (const auto & [name, oso] : shaders) {
        const std::expected<void, v3d::type::Failure> loaded = system->load(name, oso);
        BOOST_TEST_REQUIRE(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
    }
    return boost::make_shared<osl::ShadingSystem>(std::move(*system));
}

/** A group a shading system makes of a description, which holds the shading system. **/
boost::shared_ptr<const osl::Group> groupOf(const boost::shared_ptr<osl::ShadingSystem> & system, const osl::Description & description,
    const osl::Shaper & shaper = {}) {
    std::expected<boost::shared_ptr<const osl::Group>, v3d::type::Failure> group = osl::ShadingSystem::made(system, description, shaper);
    BOOST_TEST_REQUIRE(group.has_value(), (group.has_value() ? std::string() : group.error().reason));
    return *group;
}

/** A description of one layer of a shader, with the inputs and outputs given. **/
osl::Description oneLayer(const std::string & shader, const std::vector<osl::Description::Input> & inputs, const std::vector<std::string> & outputs) {
    osl::Description out;
    out.layers.push_back(osl::Description::Layer { .shader = shader, .name = shader, .values = {} });
    out.inputs = inputs;
    for (const std::string & output : outputs) {
        out.outputs.push_back(osl::Description::Output { .layer = 0, .parameter = output });
    }
    return out;
}

// a group for the CPU is made again for OptiX, of its shaders' texts and its description, with
// the shapes of textures its optimiser was given, and compiles to PTX ptxas assembles
BOOST_AUTO_TEST_CASE(moya_osl_optix_made_again_test) {
    const boost::shared_ptr<osl::ShadingSystem> cpu = cpuSystem({ { "ramp", V3D_MOYA_OSL_RAMP }, { "tint", V3D_MOYA_OSL_TINT }, { "sized", V3D_MOYA_OSL_SIZED } });
    const boost::shared_ptr<osl::ShadingSystem> optix = boost::make_shared<osl::ShadingSystem>(optixSystem());
    const boost::shared_ptr<const osl::Group> group = groupOf(cpu, fed());
    const std::expected<boost::shared_ptr<const osl::Group>, v3d::type::Failure> again = osl::ShadingSystem::again(optix, *group);
    BOOST_TEST_REQUIRE(again.has_value(), (again.has_value() ? std::string() : again.error().reason));
    BOOST_TEST((*again)->floats() == group->floats(), boost::test_tools::per_element());
    BOOST_TEST((*again)->inputs() == group->inputs());
    const std::expected<osl::Program, v3d::type::Failure> program = (*again)->program();
    BOOST_TEST_REQUIRE(program.has_value(), (program.has_value() ? std::string() : program.error().reason));
    const Assembled ptx = assembled(program->ptx);
    BOOST_TEST(ptx.succeeded, ptx.printed);

    const osl::Shaper shaper = [](const std::string &) -> std::optional<osl::library::Shape> {
        return osl::library::Shape { .width = 8U, .height = 4U, .channels = 3U, .udim = 0U };
    };
    osl::Description sized = oneLayer("sized", {}, { "exists", "channels" });
    sized.layers[0].values.push_back(osl::Description::Value { .name = "file", .type = "string", .length = 0, .floats = {}, .integers = {}, .strings = { "a.exr" } });
    const boost::shared_ptr<const osl::Group> shaped = groupOf(cpu, sized, shaper);
    const std::expected<boost::shared_ptr<const osl::Group>, v3d::type::Failure> reshaped = osl::ShadingSystem::again(optix, *shaped);
    BOOST_TEST_REQUIRE(reshaped.has_value(), (reshaped.has_value() ? std::string() : reshaped.error().reason));
    BOOST_TEST_REQUIRE((*reshaped)->origin() != nullptr);
    BOOST_TEST_REQUIRE((*reshaped)->origin()->shapes.contains("a.exr"));
    BOOST_TEST((*reshaped)->origin()->shapes.at("a.exr").has_value());
    BOOST_TEST((*reshaped)->integers() == shaped->integers(), boost::test_tools::per_element());
}

// a render's groups made again for OptiX are the pipeline's callables after the services' two, in
// the order of their numbers, with their inputs' and outputs' flags. A group not made, and a
// displacement's group, which the host runs, have no callable, and only the first is reported. A
// build that keeps a group keeps what it was made again as
BOOST_AUTO_TEST_CASE(moya_osl_optix_callables_test) {
    const boost::shared_ptr<osl::ShadingSystem> cpu = cpuSystem({ { "ramp", V3D_MOYA_OSL_RAMP }, { "tint", V3D_MOYA_OSL_TINT },
        { "kinds", V3D_MOYA_OSL_KINDS }, { "closures", V3D_MOYA_OSL_CLOSURES }, { "swell", V3D_MOYA_OSL_SWELL } });
    const boost::shared_ptr<osl::ShadingSystem> optix = boost::make_shared<osl::ShadingSystem>(optixSystem());
    osl::Description closures = oneLayer("closures", {}, {});
    closures.closures = true;
    osl::Description swell = oneLayer("swell", {}, {});
    swell.displaces = true;
    const std::vector<boost::shared_ptr<const osl::Group>> groups { groupOf(cpu, fed()), nullptr,
        groupOf(cpu, oneLayer("kinds", { osl::Description::Input { .layer = 0, .parameter = "i", .type = "int" } }, { "Cout" })), groupOf(cpu, closures),
        groupOf(cpu, swell) };
    const std::expected<osl::Callables, v3d::type::Failure> made = osl::Callables::make(optix, groups);
    BOOST_TEST_REQUIRE(made.has_value(), (made.has_value() ? std::string() : made.error().reason));
    BOOST_TEST(!made->operations().empty());
    BOOST_TEST(!made->services().empty());
    BOOST_TEST_REQUIRE(made->programs().size() == 3U);
    BOOST_TEST_REQUIRE(made->groups().size() == groups.size());
    const std::vector<kernel::osl::Group> & held = made->groups();
    BOOST_TEST(held[0].callable == kernel::osl::kFirstGroupCallable);
    BOOST_TEST(held[1].callable == 0U);
    BOOST_TEST(held[2].callable == kernel::osl::kFirstGroupCallable + 1U);
    BOOST_TEST(held[3].callable == kernel::osl::kFirstGroupCallable + 2U);
    BOOST_TEST(held[4].callable == 0U);
    BOOST_TEST(held[3].closures == 1U);
    BOOST_TEST(held[3].outputCount == 0U);
    BOOST_TEST(held[0].inputCount == 3U);
    BOOST_TEST(held[2].inputCount == 1U);
    BOOST_TEST(made->integerInputs()[held[0].inputs] == 0U);
    BOOST_TEST(made->integerInputs()[held[2].inputs] == 1U);
    BOOST_TEST_REQUIRE(held[0].outputCount == 2U);
    BOOST_TEST(made->outputs()[held[0].outputs].floats == 3U);
    BOOST_TEST(made->outputs()[held[0].outputs + 1U].floats == 1U);
    BOOST_TEST(made->outputs()[held[2].outputs].integer == 0U);
    for (const kernel::osl::Group & group : held) {
        BOOST_TEST(group.groupdata <= kernel::osl::kGroupDataBytes);
    }
    BOOST_TEST_REQUIRE(made->unrun().size() == 1U);
    BOOST_TEST(made->unrun()[0].group == 1U);
    for (const osl::Program & program : made->programs()) {
        const Assembled ptx = assembled(program.ptx);
        BOOST_TEST(ptx.succeeded, ptx.printed);
    }

    const std::expected<osl::Callables, v3d::type::Failure> kept = osl::Callables::make(optix, groups, &*made);
    BOOST_TEST_REQUIRE(kept.has_value());
    BOOST_TEST_REQUIRE(kept->programs().size() == 3U);
    for (std::size_t i = 0; i < kept->programs().size(); ++i) {
        BOOST_TEST(kept->programs()[i].entry == made->programs()[i].entry);
    }
    const std::expected<osl::Callables, v3d::type::Failure> again = osl::Callables::make(optix, groups);
    BOOST_TEST_REQUIRE(again.has_value());
    BOOST_TEST(again->programs()[0].entry != made->programs()[0].entry);
}

// a name is hashed as OSL hashes a string: a group for OptiX that names a coordinate system holds
// its hash, and an empty name's hash is 0
BOOST_AUTO_TEST_CASE(moya_osl_optix_hash_test) {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value());
    const boost::shared_ptr<osl::ShadingSystem> optix = boost::make_shared<osl::ShadingSystem>(optixSystem());
    const std::expected<void, v3d::type::Failure> loaded = optix->load("globals", V3D_MOYA_OSL_GLOBALS);
    BOOST_TEST_REQUIRE(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
    const std::expected<osl::Group, v3d::type::Failure> group = optix->group("globals", { "inLamp" });
    BOOST_TEST_REQUIRE(group.has_value(), (group.has_value() ? std::string() : group.error().reason));
    const std::expected<osl::Program, v3d::type::Failure> program = group->program();
    BOOST_TEST_REQUIRE(program.has_value(), (program.has_value() ? std::string() : program.error().reason));
    const std::uint64_t lamp = library->hash("lamp");
    const std::string asSigned = std::to_string(static_cast<std::int64_t>(lamp));
    const std::string asUnsigned = std::to_string(lamp);
    BOOST_TEST((program->ptx.find(asSigned) != std::string::npos || program->ptx.find(asUnsigned) != std::string::npos));
    BOOST_TEST(library->hash("lamp") == lamp);
    BOOST_TEST(library->hash("lamps") != lamp);
    BOOST_TEST(library->hash("") == 0U);
}

/**
 * A scene of a camera of 64 by 48 pixels, a coordinate system still at y = 5 and one moving from
 * the origin to x = 4 over the shutter, and two instances.
 **/
scene::Scene & placedScene(scene::Scene & scene) {
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(camera, "projection", scene::Value::string("perspective"));
    const scene::Handle options = scene.create("options", "options");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ 64, 48 }));
    scene.set(options, "pixelAspect", scene::Value::number(2.0F));
    const scene::Handle still = scene.create("coordinateSystem", "still");
    scene.set(still, "transform", scene::Value::matrix(glm::translate(glm::mat4(1.0F), glm::vec3 { 0.0F, 5.0F, 0.0F })));
    const scene::Handle moving = scene.create("coordinateSystem", "moving");
    scene.set(moving, "transform", { 0.0F, 1.0F },
        { scene::Value::matrix(glm::mat4(1.0F)), scene::Value::matrix(glm::translate(glm::mat4(1.0F), glm::vec3 { 4.0F, 0.0F, 0.0F })) });
    scene.create("instance", "first");
    scene.create("instance", "second");
    scene.commit();
    scene.apply();
    return scene;
}

// a render's groups are placed in a device's memory with the tables of their callables and the
// scene the services read. The scene holds the camera and the surfaces, and the coordinate
// systems, the instances, the primvars and the labels by the hashes of their names. Labels given
// again replace those given before
BOOST_AUTO_TEST_CASE(moya_osl_optix_device_groups_test) {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value());
    const boost::shared_ptr<osl::ShadingSystem> cpu = cpuSystem({ { "ramp", V3D_MOYA_OSL_RAMP }, { "tint", V3D_MOYA_OSL_TINT } });
    const boost::shared_ptr<osl::ShadingSystem> optix = boost::make_shared<osl::ShadingSystem>(optixSystem());
    const std::vector<boost::shared_ptr<const osl::Group>> groups { nullptr, groupOf(cpu, fed()) };
    const std::expected<osl::Callables, v3d::type::Failure> made = osl::Callables::make(optix, groups);
    BOOST_TEST_REQUIRE(made.has_value(), (made.has_value() ? std::string() : made.error().reason));
    scene::Scene scene(scene::kinds());
    v3d::moya::device::CpuDevice device;
    kernel::surface::Surfaces surfaces {};
    surfaces.materials.size = 3U;
    osl::DeviceGroups placed(device, *library, *made, placedScene(scene), surfaces, { "Cs", "st" });
    placed.label({ "a", "b" });

    const kernel::osl::Groups * held = placed.groups();
    BOOST_TEST_REQUIRE(held != nullptr);
    BOOST_TEST_REQUIRE(held->groups.size == 2U);
    BOOST_TEST(held->groups[0].callable == 0U);
    BOOST_TEST(held->groups[1].callable == kernel::osl::kFirstGroupCallable);
    BOOST_TEST(held->groups[1].inputCount == made->groups()[1].inputCount);
    BOOST_TEST_REQUIRE(held->integerInputs.size == made->integerInputs().size());
    BOOST_TEST_REQUIRE(held->outputs.size == made->outputs().size());
    BOOST_TEST(held->outputs[held->groups[1].outputs].floats == 3U);
    BOOST_TEST(held->runnable(1U, 3U, 4U) != nullptr);

    BOOST_TEST(held->scene.camera.resolution.x == v3d::moya::camera::fromScene(scene).resolution.x);
    BOOST_TEST(held->scene.pixelAspect == 2.0F);
    const kernel::osl::Space * still = held->scene.space(library->hash("still"));
    BOOST_TEST_REQUIRE(still != nullptr);
    BOOST_TEST(kernel::osl::spaceAt(*still, held->scene.keys.data, 0.5F, false)[3].y == 5.0F);
    const kernel::osl::Space * moving = held->scene.space(library->hash("moving"));
    BOOST_TEST_REQUIRE(moving != nullptr);
    BOOST_TEST(moving->keyCount == 2U);
    BOOST_TEST(kernel::osl::spaceAt(*moving, held->scene.keys.data, 0.5F, false)[3].x == 2.0F, boost::test_tools::tolerance(1.0e-6F));
    BOOST_TEST(held->scene.space(library->hash("lamp")) == nullptr);
    for (const scene::Handle & handle : scene.objects("instance")) {
        BOOST_TEST(held->scene.instanceName(handle.index) == library->hash(scene.name(handle)));
    }
    BOOST_TEST(held->scene.instanceName(0U) == 0U);
    std::uint32_t primvar = 99U;
    BOOST_TEST(held->scene.primvar(library->hash("st"), primvar));
    BOOST_TEST(primvar == 1U);
    BOOST_TEST(held->scene.label(library->hash("b")) == 2U);
    BOOST_TEST_REQUIRE(held->scene.surfaces != nullptr);
    BOOST_TEST(held->scene.surfaces->materials.size == 3U);

    placed.label({ "b" });
    BOOST_TEST(placed.groups()->scene.label(library->hash("b")) == 1U);
    BOOST_TEST(placed.groups()->scene.label(library->hash("a")) == 0U);
    placed.label({});
    BOOST_TEST(placed.groups()->scene.labels.size == 0U);
}

/** Writes a scanline EXR of 4 by 4 texels of the channels named, each holding 0.5. **/
void writeFlat(const std::string & path, const std::vector<std::string> & names) {
    constexpr int kSide = 4;
    std::vector<float> values(static_cast<std::size_t>(kSide * kSide) * names.size(), 0.5F);
    Imf::Header header(kSide, kSide);
    Imf::FrameBuffer buffer;
    const std::size_t stride = sizeof(float) * names.size();
    for (std::size_t i = 0; i < names.size(); ++i) {
        header.channels().insert(names[i], Imf::Channel(Imf::FLOAT));
        buffer.insert(names[i], Imf::Slice(Imf::FLOAT, reinterpret_cast<char *>(values.data() + i), stride, stride * kSide));
    }
    Imf::OutputFile file(path.c_str(), header);
    file.setFrameBuffer(buffer);
    file.writePixels(kSide);
}

// the groups placed hold each file a shader's texture() reads, by its name's hash, as the first
// image that reads it as a colour in its own space, and how many channels each texture holds.
// Groups placed without textures hold neither
BOOST_AUTO_TEST_CASE(moya_osl_optix_device_groups_textures_test) {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value());
    const boost::shared_ptr<osl::ShadingSystem> cpu = cpuSystem({ { "ramp", V3D_MOYA_OSL_RAMP }, { "tint", V3D_MOYA_OSL_TINT } });
    const boost::shared_ptr<osl::ShadingSystem> optix = boost::make_shared<osl::ShadingSystem>(optixSystem());
    const std::expected<osl::Callables, v3d::type::Failure> made = osl::Callables::make(optix, { groupOf(cpu, fed()) });
    BOOST_TEST_REQUIRE(made.has_value(), (made.has_value() ? std::string() : made.error().reason));

    const boost::filesystem::path folder = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_optix_files_%%%%%%%%");
    boost::filesystem::create_directories(folder);
    const std::string rgb = (folder / "rgb.exr").string();
    const std::string grey = (folder / "grey.exr").string();
    writeFlat(rgb, { "R", "G", "B" });
    writeFlat(grey, { "A", "Y" });
    // a node that reads the file as data is not what a shader reads, and a file is held once
    const std::vector<texture::Request> images { texture::Request { .file = rgb, .colourSpace = {}, .colour = false }, osl::imageOf(rgb),
        osl::imageOf(grey), osl::imageOf(rgb) };
    v3d::moya::device::CpuDevice device;
    texture::Options options;
    options.directory = (folder / "made").string();
    std::optional<texture::Textures> textures;
    textures.emplace(device, images, options, v3d::moya::colour::Config(), boost::make_shared<v3d::log::Logger>());
    scene::Scene scene(scene::kinds());
    placedScene(scene);
    {
        const osl::DeviceGroups placed(device, *library, *made, scene, kernel::surface::Surfaces {}, {}, &*textures, images);
        const kernel::osl::Scene & held = placed.groups()->scene;
        BOOST_TEST(held.files.size == 2U);
        std::uint32_t image = 99U;
        BOOST_TEST(held.image(library->hash(rgb), image));
        BOOST_TEST(image == 1U);
        BOOST_TEST(held.image(library->hash(grey), image));
        BOOST_TEST(image == 2U);
        BOOST_TEST(!held.image(library->hash((folder / "nowhere.exr").string()), image));
        BOOST_TEST_REQUIRE(held.channels.size == textures->cache().textures().size());
        for (std::uint32_t i = 0; i < held.channels.size; ++i) {
            BOOST_TEST(held.channelsOf(i) == textures->cache().channels(i), "texture " << i);
            BOOST_TEST(held.channelsOf(i) != 0U, "texture " << i);
        }
    }
    const osl::DeviceGroups untextured(device, *library, *made, scene, kernel::surface::Surfaces {}, {});
    BOOST_TEST(untextured.groups()->scene.files.size == 0U);
    BOOST_TEST(untextured.groups()->scene.channels.size == 0U);
    textures.reset();
    boost::system::error_code ignored;
    boost::filesystem::remove_all(folder, ignored);
}

// a render's groups are made again, linked as the services' modules, the groups' and the
// operations' in that order, with the services' two callables first, and placed. The host runs
// only the groups the GPU runs, as the CPU made them. A build keeps the groups the build before
// made again. A link that fails places nothing, and a build of no groups takes the callables away
BOOST_AUTO_TEST_CASE(moya_osl_optix_gpu_groups_test) {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value());
    const boost::shared_ptr<osl::ShadingSystem> cpu =
        cpuSystem({ { "ramp", V3D_MOYA_OSL_RAMP }, { "tint", V3D_MOYA_OSL_TINT }, { "swell", V3D_MOYA_OSL_SWELL } });
    osl::Description swell = oneLayer("swell", {}, {});
    swell.displaces = true;
    const std::vector<boost::shared_ptr<const osl::Group>> groups { nullptr, groupOf(cpu, fed()), groupOf(cpu, swell) };
    scene::Scene scene(scene::kinds());
    placedScene(scene);
    v3d::moya::device::CpuDevice device;
    std::vector<v3d::moya::device::cuda::CallablesInput> linked;
    bool fails = false;
    osl::GpuGroups gpu(device, *library, boost::make_shared<osl::ShadingSystem>(optixSystem()),
        [&](const v3d::moya::device::cuda::CallablesInput & input) -> std::expected<void, v3d::type::Failure> {
            linked.push_back(input);
            if (fails) {
                return std::unexpected(v3d::type::Failure { .reason = "refused" });
            }
            return {};
        });
    BOOST_TEST(gpu.groups() == nullptr);
    BOOST_TEST(gpu.runs().empty());
    const std::expected<void, v3d::type::Failure> built = gpu.build(groups, scene, kernel::surface::Surfaces {}, {});
    BOOST_TEST_REQUIRE(built.has_value(), (built.has_value() ? std::string() : built.error().reason));
    BOOST_TEST_REQUIRE(linked.size() == 1U);
    const v3d::moya::device::cuda::CallablesInput input = linked[0];
    BOOST_TEST_REQUIRE(input.modules.size() == 3U);
    BOOST_TEST_REQUIRE(input.callables.size() == 4U);
    BOOST_TEST(input.callables[kernel::osl::kGlobalsCallable].module == 0U);
    BOOST_TEST(input.callables[kernel::osl::kGlobalsCallable].function == "__direct_callable__moya_globals");
    BOOST_TEST(input.callables[kernel::osl::kFlattenCallable].module == 0U);
    BOOST_TEST(input.callables[kernel::osl::kFlattenCallable].function == "__direct_callable__moya_flatten");
    BOOST_TEST(functions(input.modules[0], ".visible .func").contains("__direct_callable__moya_globals"));
    const v3d::moya::device::cuda::CallablesInput::Callable group = input.callables[kernel::osl::kFirstGroupCallable];
    BOOST_TEST_REQUIRE(group.module == 2U);
    BOOST_TEST(input.modules[2].find(group.function) != std::string::npos);
    BOOST_TEST(input.callables[3].module == 1U);
    BOOST_TEST(functions(input.modules[1], ".visible .entry").contains(input.callables[3].function));
    BOOST_TEST_REQUIRE(gpu.unrun().size() == 1U);
    BOOST_TEST(gpu.unrun()[0].group == 0U);
    BOOST_TEST_REQUIRE(gpu.groups() != nullptr);
    BOOST_TEST(gpu.groups()->groups[1].callable == kernel::osl::kFirstGroupCallable);
    gpu.label({ "a" });
    BOOST_TEST(gpu.groups()->scene.label(library->hash("a")) == 1U);
    const std::vector<boost::shared_ptr<const osl::Group>> runs = gpu.runs();
    BOOST_TEST_REQUIRE(runs.size() == groups.size());
    BOOST_TEST(runs[0] == nullptr);
    BOOST_TEST(runs[1] == groups[1]);
    BOOST_TEST(runs[2] == nullptr);

    gpu.release();
    BOOST_TEST(gpu.groups() == nullptr);
    BOOST_TEST(gpu.runs().empty());
    const std::expected<void, v3d::type::Failure> kept = gpu.build(groups, scene, kernel::surface::Surfaces {}, {});
    BOOST_TEST_REQUIRE(kept.has_value());
    BOOST_TEST_REQUIRE(linked.size() == 2U);
    BOOST_TEST(linked[1].callables[kernel::osl::kFirstGroupCallable].function == group.function);
    BOOST_TEST(linked[1].modules[2] == input.modules[2]);

    BOOST_TEST(gpu.runs().size() == groups.size());
    fails = true;
    BOOST_TEST(!gpu.build(groups, scene, kernel::surface::Surfaces {}, {}).has_value());
    BOOST_TEST(gpu.groups() == nullptr);
    BOOST_TEST(gpu.runs().empty());
    fails = false;
    const std::expected<void, v3d::type::Failure> none = gpu.build({}, scene, kernel::surface::Surfaces {}, {});
    BOOST_TEST_REQUIRE(none.has_value());
    BOOST_TEST_REQUIRE(linked.size() == 4U);
    BOOST_TEST(linked[3].modules.empty());
    BOOST_TEST(linked[3].callables.empty());
    BOOST_TEST(gpu.groups() == nullptr);
    BOOST_TEST(gpu.unrun().empty());
    BOOST_TEST(gpu.runs().empty());
}

// a group for OptiX does not run on the CPU, and a group for the CPU has no PTX, nor its shading
// system OSL's operations or moya's services
BOOST_AUTO_TEST_CASE(moya_osl_optix_apart_from_cpu_test) {
    osl::ShadingSystem system = optixSystem();
    const std::expected<osl::Group, v3d::type::Failure> group = system.group(fed());
    BOOST_TEST_REQUIRE(group.has_value(), (group.has_value() ? std::string() : group.error().reason));
    const std::vector<float> by { 1.0F, 1.0F, 1.0F };
    BOOST_TEST(!group->run(osl::library::Point {}, osl::library::Services {}, by).has_value());

    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value());
    std::expected<osl::ShadingSystem, v3d::type::Failure> cpu = osl::ShadingSystem::make(*library);
    BOOST_TEST_REQUIRE(cpu.has_value(), (cpu.has_value() ? std::string() : cpu.error().reason));
    const std::expected<void, v3d::type::Failure> loaded = cpu->load("tint", V3D_MOYA_OSL_TINT);
    BOOST_TEST_REQUIRE(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
    const std::expected<osl::Group, v3d::type::Failure> onCpu = cpu->group("tint", { "Cout" });
    BOOST_TEST_REQUIRE(onCpu.has_value(), (onCpu.has_value() ? std::string() : onCpu.error().reason));
    BOOST_TEST(!onCpu->program().has_value());
    BOOST_TEST(!cpu->operations().has_value());
    BOOST_TEST(!cpu->services().has_value());
}

};  // namespace
