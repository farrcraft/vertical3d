/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <cstring>
#include <functional>
#include <ios>
#include <iterator>
#include <string>
#include <vector>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/test/unit_test.hpp>

namespace fixtures {

/** The name writeChanged() gives the file it writes. **/
inline const char* const CHANGED = "changed.glb";

/**
 * Write a .glb fixture with its JSON changed, as CHANGED in a directory, which is made if it is
 * not there.
 *
 * @param name the fixture's path from data/
 **/
inline void writeChanged(const char* name, const boost::filesystem::path& directory, const std::function<void(boost::json::object&)>& change) {
    boost::filesystem::ifstream in(boost::filesystem::path("data") / name, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    BOOST_REQUIRE(bytes.size() > 20);

    // a .glb is a header of twelve bytes, a chunk of JSON, and a chunk of binary
    std::uint32_t length = 0;
    std::memcpy(&length, bytes.data() + 12, sizeof(length));
    boost::json::value document = boost::json::parse(std::string(bytes.data() + 20, length));
    change(document.as_object());
    std::string json = boost::json::serialize(document);
    json.resize((json.size() + 3) / 4 * 4, ' ');

    std::vector<char> written(bytes.begin(), bytes.begin() + 12);
    const auto put = [&written](std::uint32_t value) {
        const char* at = reinterpret_cast<const char*>(&value);
        written.insert(written.end(), at, at + sizeof(value));
    };
    put(static_cast<std::uint32_t>(json.size()));
    written.insert(written.end(), bytes.begin() + 16, bytes.begin() + 20);
    written.insert(written.end(), json.begin(), json.end());
    written.insert(written.end(), bytes.begin() + 20 + length, bytes.end());
    const auto total = static_cast<std::uint32_t>(written.size());
    std::memcpy(written.data() + 8, &total, sizeof(total));

    boost::filesystem::create_directories(directory);
    boost::filesystem::ofstream out(directory / CHANGED, std::ios::binary | std::ios::trunc);
    out.write(written.data(), static_cast<std::streamsize>(written.size()));
}

};  // namespace fixtures
