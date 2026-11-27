/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Writer.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <expected>
#include <fstream>
#include <ios>
#include <limits>
#include <string>
#include <system_error>

#include <boost/filesystem/operations.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::asset {

namespace {

void print(std::string* out, const boost::json::value& value, int depth);

/**
 **/
bool scalar(const boost::json::value& value) {
    return !value.is_object() && !value.is_array();
}

/**
 * Whether a value is an array of scalars, such as a point, a vector or a quaternion.
 **/
bool scalarArray(const boost::json::value& value) {
    if (!value.is_array()) {
        return false;
    }
    return std::ranges::all_of(value.as_array(), scalar);
}

/**
 * Whether a value is kept on one line: a scalar, an array of scalars, or an object whose
 * members are those, such as an edge or a face. A mesh printed one number to a line would be
 * unreadable, and its diff would be noise.
 **/
bool compact(const boost::json::value& value) {
    if (scalar(value) || scalarArray(value)) {
        return true;
    }
    if (!value.is_object()) {
        return false;
    }
    return std::ranges::all_of(value.as_object(), [](const auto& entry) {
        return scalar(entry.value()) || scalarArray(entry.value());
    });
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
    const bool oneLine = scalarArray(boost::json::value(values));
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
    const bool oneLine = compact(boost::json::value(entries));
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
    // rename() replaces the target in one step, so a reader sees the old document or the new
    // one. Removing the target first would leave a moment with no file
    boost::filesystem::rename(temporary, path, error);
    if (error) {
        boost::system::error_code ignored;
        boost::filesystem::remove(temporary, ignored);
        return v3d::type::fail(temporary.string() + " cannot replace " + path.string() + ": " + error.message());
    }
    return {};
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
