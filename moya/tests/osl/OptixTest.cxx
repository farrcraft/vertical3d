/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/kernel/osl/Group.h>
#include <moya/libmoya/osl/Callables.h>
#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Program.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>
#include <moya/libmoya/osl/library/Shape.h>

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

namespace {

namespace kernel = v3d::moya::kernel;
namespace osl = v3d::moya::osl;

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
