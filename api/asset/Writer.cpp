/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Writer.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <expected>
#include <fstream>
#include <ios>
#include <limits>
#include <string>
#include <system_error>
#include <thread>

#include <boost/filesystem/operations.hpp>
#include <boost/system/errc.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::asset {

namespace {

/** How long replaceFile() waits for a file that another program holds. **/
constexpr std::chrono::milliseconds PATIENCE{ 2000 };

/** The first and the longest pause between two tries. Each pause is twice the one before. **/
constexpr std::chrono::milliseconds SHORTEST_PAUSE{ 1 };
constexpr std::chrono::milliseconds LONGEST_PAUSE{ 100 };

void print(std::string* out, const boost::json::value& value, int depth);

/**
 **/
bool scalar(const boost::json::value& value) {
    return !value.is_object() && !value.is_array();
}

/**
 * Whether every item of an array is a scalar, as in a point, a vector or a quaternion.
 **/
bool scalarArray(const boost::json::array& values) {
    return std::ranges::all_of(values, scalar);
}

/**
 * Whether a value is a scalar or an array of scalars.
 **/
bool flat(const boost::json::value& value) {
    return scalar(value) || (value.is_array() && scalarArray(value.as_array()));
}

/**
 * Whether an object is kept on one line: each of its members is a scalar or an array of
 * scalars, as in an edge or a face. A mesh printed one number to a line would be unreadable,
 * and its diff would be noise. Arrays of scalars stay on one line for the same reason.
 **/
bool compact(const boost::json::object& entries) {
    return std::ranges::all_of(entries, [](const auto& entry) { return flat(entry.value()); });
}

/**
 **/
void indent(std::string* out, int depth) {
    out->append(static_cast<std::size_t>(depth) * 2, ' ');
}

/**
 * Write a double in its shortest form, as a float when it was widened from one.
 *
 * boost::json serializes a double as 0E0 rather than as 0, a form that is valid but hard to
 * read and to edit by hand. A double widened from a float prints every digit of the double
 * unless it is narrowed back first.
 *
 * Only a double that a float holds exactly is narrowed, so the narrowing never changes the
 * value. Any other double is printed as a double. The range is checked before the cast, because
 * casting a double beyond the range of a float is undefined.
 **/
void printNumber(std::string* out, const boost::json::value& value) {
    if (!value.is_double()) {
        out->append(boost::json::serialize(value));
        return;
    }
    const double number = value.as_double();
    char buffer[32];
    const bool widened = std::isfinite(number) && std::fabs(number) <= std::numeric_limits<float>::max() &&
        static_cast<double>(static_cast<float>(number)) == number;
    const std::to_chars_result result = widened ?
        std::to_chars(buffer, buffer + sizeof(buffer), static_cast<float>(number)) :
        std::to_chars(buffer, buffer + sizeof(buffer), number);
    if (result.ec != std::errc()) {
        out->append(boost::json::serialize(value));
        return;
    }
    out->append(buffer, static_cast<std::size_t>(result.ptr - buffer));
}

/**
 **/
void printArray(std::string* out, const boost::json::array& values, int depth) {
    if (values.empty()) {
        out->append("[]");
        return;
    }
    const bool oneLine = scalarArray(values);
    out->append("[");
    for (std::size_t item = 0; item < values.size(); item++) {
        if (item > 0) {
            out->append(oneLine ? ", " : ",");
        }
        if (!oneLine) {
            out->append("\n");
            indent(out, depth + 1);
        }
        print(out, values[item], depth + 1);
    }
    if (!oneLine) {
        out->append("\n");
        indent(out, depth);
    }
    out->append("]");
}

/**
 **/
void printObject(std::string* out, const boost::json::object& entries, int depth) {
    if (entries.empty()) {
        out->append("{}");
        return;
    }
    const bool oneLine = compact(entries);
    out->append("{");
    std::size_t item = 0;
    for (const auto& entry : entries) {
        if (item++ > 0) {
            out->append(",");
        }
        if (oneLine) {
            out->append(" ");
        } else {
            out->append("\n");
            indent(out, depth + 1);
        }
        out->append(boost::json::serialize(boost::json::value(entry.key())));
        out->append(": ");
        print(out, entry.value(), depth + 1);
    }
    if (oneLine) {
        out->append(" ");
    } else {
        out->append("\n");
        indent(out, depth);
    }
    out->append("}");
}

/**
 **/
void print(std::string* out, const boost::json::value& value, int depth) {
    if (value.is_object()) {
        printObject(out, value.as_object(), depth);
    } else if (value.is_array()) {
        printArray(out, value.as_array(), depth);
    } else {
        printNumber(out, value);
    }
}

/**
 * Whether every number in a value is finite. JSON has no form for infinity or NaN.
 **/
bool allFinite(const boost::json::value& value) {
    if (value.is_double()) {
        return std::isfinite(value.as_double());
    }
    if (value.is_array()) {
        return std::ranges::all_of(value.as_array(), allFinite);
    }
    if (value.is_object()) {
        return std::ranges::all_of(value.as_object(), [](const auto& entry) {
            return allFinite(entry.value());
        });
    }
    return true;
}

/**
 * The sibling the bytes are written to before the rename. Named from the target rather than
 * uniquely, so one left behind by a killed process is overwritten by the next write to that
 * path instead of accumulating.
 **/
boost::filesystem::path temporaryFor(const boost::filesystem::path& path) {
    boost::filesystem::path temporary(path);
    temporary += ".tmp";
    return temporary;
}

/**
 * Whether a rename may have failed only because another program holds one of the files open.
 * Windows reports that as a refused permission. Other systems rename a file that is open, so there
 * a refusal is final. A directory is never replaced, however long the wait.
 **/
bool mayBeHeld([[maybe_unused]] const boost::system::error_code& error, [[maybe_unused]] const boost::filesystem::path& to) {
#ifdef _WIN32
    boost::system::error_code ignored;
    return error == boost::system::errc::permission_denied && !boost::filesystem::is_directory(to, ignored);
#else
    return false;
#endif
}

};  // namespace

/**
 **/
std::string serializeDocument(const boost::json::value& document) {
    std::string text;
    print(&text, document, 0);
    return text;
}

/**
 **/
std::expected<void, v3d::type::Failure> replaceFile(const boost::filesystem::path& from, const boost::filesystem::path& to) {
    const std::chrono::steady_clock::time_point deadline = std::chrono::steady_clock::now() + PATIENCE;
    std::chrono::milliseconds pause = SHORTEST_PAUSE;
    boost::system::error_code error;
    // rename() replaces the target in one step, so a reader sees the old file or the new one.
    // Removing the target first would leave a moment with no file
    boost::filesystem::rename(from, to, error);
    while (error && mayBeHeld(error, to) && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(pause);
        pause = std::min(pause * 2, LONGEST_PAUSE);
        boost::filesystem::rename(from, to, error);
    }
    if (error) {
        return v3d::type::fail(from.string() + " cannot replace " + to.string() + ": " + error.message());
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> writeFile(const boost::filesystem::path& path, const std::string& bytes) {
    const boost::filesystem::path temporary = temporaryFor(path);
    boost::system::error_code error;
    {
        std::ofstream file(temporary.c_str(), std::ios::binary | std::ios::trunc);
        if (!file) {
            return v3d::type::fail("the temporary file " + temporary.string() + " cannot be opened");
        }
        file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        file.close();
        if (!file) {
            boost::filesystem::remove(temporary, error);
            return v3d::type::fail("the temporary file " + temporary.string() + " could not take every byte");
        }
    }
    std::expected<void, v3d::type::Failure> replaced = replaceFile(temporary, path);
    if (!replaced) {
        boost::filesystem::remove(temporary, error);
    }
    return replaced;
}

/**
 **/
std::expected<void, v3d::type::Failure> writeDocument(const boost::filesystem::path& path, const boost::json::value& document) {
    // a document holding inf or nan would be written as text no JSON parser reads back
    if (!allFinite(document)) {
        return v3d::type::fail("the document for " + path.string() + " holds a number that is infinite or not a number");
    }
    return writeFile(path, serializeDocument(document) + "\n");
}

};  // namespace v3d::asset
