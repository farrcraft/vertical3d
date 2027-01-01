/*
 * Vertical3D
 * Copyright(c) 2027 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/production/layer/Locate.h>
#include <api/image/production/layer/Section.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

namespace layer = v3d::image::production::layer;

/** What a fixture's section says, and how many bytes its merged picture's samples take. **/
struct Expected {
    std::string file;
    std::uint16_t bits { 8 };
    bool wide { false };
    bool alpha { false };
    std::size_t samples { 0 };
};

std::vector<std::uint8_t> bytesOf(const std::string & name) {
    std::ifstream file("production/layers/" + name, std::ios::binary);
    return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
}

std::optional<layer::Section> locateIn(std::span<const std::uint8_t> bytes) {
    const auto read = [bytes](std::uint64_t offset, std::size_t count) {
        const std::span<const std::uint8_t> rest = bytes.subspan(static_cast<std::size_t>(std::min<std::uint64_t>(offset, bytes.size())));
        const std::span<const std::uint8_t> held = rest.first(std::min(count, rest.size()));
        return std::vector<std::uint8_t>(held.begin(), held.end());
    };
    return layer::locate(read, bytes.size());
}

/** The section of a file that has one. **/
layer::Section sectionOf(std::span<const std::uint8_t> bytes) {
    const std::optional<layer::Section> section = locateIn(bytes);
    if (!section) {
        throw std::runtime_error("the file has no section of layers");
    }
    return *section;
}

BOOST_AUTO_TEST_CASE(the_section_ends_where_the_merged_picture_starts_test) {
    constexpr std::size_t texels = 48;
    const std::vector<Expected> files = {
        { .file = "merged8.psd", .samples = texels * 3 },
        { .file = "merged16.psb", .bits = 16, .wide = true, .samples = texels * 6 },
        { .file = "merged_alpha8.psb", .wide = true, .alpha = true, .samples = texels * 4 },
        { .file = "merged_alpha16.psd", .bits = 16, .alpha = true, .samples = texels * 8 },
        { .file = "merged_alpha32.psb", .bits = 32, .wide = true, .alpha = true, .samples = texels * 16 },
    };
    for (const Expected & expected : files) {
        BOOST_TEST_CONTEXT(expected.file) {
            const std::vector<std::uint8_t> bytes = bytesOf(expected.file);
            const layer::Section section = sectionOf(bytes);
            // the header, and the lengths of the colour table and the resources, which are empty
            BOOST_TEST(section.begin == 34U);
            // the picture's samples follow its compression
            BOOST_TEST(section.end == bytes.size() - expected.samples - 2);
            BOOST_TEST(section.bits == expected.bits);
            BOOST_TEST(section.wide == expected.wide);
            BOOST_TEST(section.alpha == expected.alpha);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_section_that_is_cut_short_is_not_found_test) {
    for (const char* const name : { "merged_alpha8.psb", "merged_alpha16.psd" }) {
        const std::vector<std::uint8_t> bytes = bytesOf(name);
        const layer::Section whole = sectionOf(bytes);
        std::size_t found = 0;
        for (std::size_t length = 0; length < whole.end; ++length) {
            found += locateIn(std::span(bytes).first(length)).has_value() ? 1U : 0U;
        }
        BOOST_TEST(found == 0U, name);
        BOOST_TEST(locateIn(std::span(bytes).first(static_cast<std::size_t>(whole.end))).has_value());
    }
}

BOOST_AUTO_TEST_CASE(a_file_of_another_kind_has_no_section_test) {
    std::vector<std::uint8_t> bytes = bytesOf("merged8.psd");
    bytes[0] = 'G';
    BOOST_TEST(!locateIn(bytes).has_value());
}

};  // namespace
