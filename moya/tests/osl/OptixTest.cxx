/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Program.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>

#include <cstdint>
#include <cstdlib>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace {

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

// OSL's own operations are given as PTX, which ptxas assembles
BOOST_AUTO_TEST_CASE(moya_osl_optix_operations_test) {
    const osl::ShadingSystem system = optixSystem();
    const std::expected<std::string, v3d::type::Failure> operations = system.operations();
    BOOST_TEST_REQUIRE(operations.has_value(), (operations.has_value() ? std::string() : operations.error().reason));
    const Assembled ptx = assembled(*operations);
    BOOST_TEST(ptx.succeeded, ptx.printed);
}

// a group for OptiX does not run on the CPU, and a group for the CPU has no PTX, nor its shading
// system OSL's operations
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
}

};  // namespace
