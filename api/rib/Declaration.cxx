/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Declaration.h"

#include "Words.h"

#include <array>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace v3d::rib {

namespace {

/** A word of a declaration, and what it means. **/
template <typename T>
using Word = std::pair<std::string_view, T>;

using Storage = Declaration::Storage;
using Type = Declaration::Type;

/** Each storage class's word. **/
constexpr std::array kStorages {
    Word<Storage> { "constant", Storage::CONSTANT },
    Word<Storage> { "uniform", Storage::UNIFORM },
    Word<Storage> { "varying", Storage::VARYING },
    Word<Storage> { "vertex", Storage::VERTEX },
    Word<Storage> { "facevarying", Storage::FACEVARYING },
};

/**
 * Each type's words. A type's first word is the one text() writes, and a later word of the same
 * type is another spelling that parse() reads.
 **/
constexpr std::array kTypes {
    Word<Type> { "float", Type::FLOAT },
    Word<Type> { "integer", Type::INTEGER },
    Word<Type> { "int", Type::INTEGER },
    Word<Type> { "string", Type::STRING },
    Word<Type> { "color", Type::COLOR },
    Word<Type> { "colour", Type::COLOR },
    Word<Type> { "point", Type::POINT },
    Word<Type> { "vector", Type::VECTOR },
    Word<Type> { "normal", Type::NORMAL },
    Word<Type> { "matrix", Type::MATRIX },
    Word<Type> { "hpoint", Type::HPOINT },
};

/** What a word means in a table, or nothing when the table does not hold it. **/
template <typename T, std::size_t N>
std::optional<T> meaning(const std::array<Word<T>, N> & table, std::string_view word) {
    for (const Word<T> & each : table) {
        if (each.first == word) {
            return each.second;
        }
    }
    return std::nullopt;
}

/** The first word a table holds for a value. **/
template <typename T, std::size_t N>
std::string_view wordFor(const std::array<Word<T>, N> & table, T value) {
    for (const Word<T> & each : table) {
        if (each.second == value) {
            return each.first;
        }
    }
    return {};
}

};  // namespace

unsigned int Declaration::arrayCount(std::string * word) {
    const std::string::size_type open = word->find('[');
    if (open == std::string::npos || word->back() != ']') {
        return 1;
    }
    const std::string digits = word->substr(open + 1, word->size() - open - 2);
    word->erase(open);
    const long count = std::strtol(digits.c_str(), nullptr, 10);  // NOLINT(runtime/int)
    return count > 0 ? static_cast<unsigned int>(count) : 1;
}

Declaration::Declaration() noexcept {
}

Declaration::Declaration(Storage storage, Type type, unsigned int count, bool reference) noexcept :
    storage_(storage),
    type_(type),
    count_(count),
    reference_(reference) {
}

bool Declaration::parse(const std::string & text, Declaration * declaration) {
    std::vector<std::string> parts = words(text);
    if (parts.empty()) {
        return false;
    }

    const std::optional<Storage> given = meaning(kStorages, parts[0]);
    const Storage storage = given.value_or(Storage::UNIFORM);
    const std::size_t index = given ? 1 : 0;
    const bool reference = index < parts.size() && parts[index] == "reference";
    const std::size_t at = reference ? index + 1 : index;
    if (at >= parts.size()) {
        return false;
    }

    std::string word = parts[at];
    const unsigned int count = arrayCount(&word);
    const std::optional<Type> type = meaning(kTypes, word);
    if (!type) {
        return false;
    }

    *declaration = Declaration(storage, *type, count, reference);
    return true;
}

Declaration::Storage Declaration::storage() const {
    return storage_;
}

Declaration::Type Declaration::type() const {
    return type_;
}

unsigned int Declaration::count() const {
    return count_;
}

bool Declaration::reference() const {
    return reference_;
}

bool Declaration::textual() const {
    return reference_ || type_ == Type::STRING;
}

unsigned int Declaration::floats() const {
    if (reference_) {
        return 0;
    }
    switch (type_) {
        case Type::STRING:
            return 0;
        case Type::COLOR:
        case Type::POINT:
        case Type::VECTOR:
        case Type::NORMAL:
            return 3;
        case Type::HPOINT:
            return 4;
        case Type::MATRIX:
            return 16;
        case Type::FLOAT:
        case Type::INTEGER:
            return 1;
    }
    return 1;
}

std::string Declaration::text() const {
    const std::string storage(wordFor(kStorages, storage_));
    std::string type(wordFor(kTypes, type_));
    if (count_ != 1) {
        type += "[" + std::to_string(count_) + "]";
    }
    return storage + (reference_ ? " reference " : " ") + type;
}

bool Declaration::operator==(const Declaration & other) const {
    return storage_ == other.storage_ && type_ == other.type_ && count_ == other.count_ && reference_ == other.reference_;
}

unsigned int Declaration::elements(unsigned int vertices) const {
    return elements(vertices, vertices);
}

unsigned int Declaration::elements(unsigned int vertices, unsigned int corners) const {
    switch (storage_) {
        case Storage::VARYING:
        case Storage::VERTEX:
            return vertices;
        case Storage::FACEVARYING:
            return corners;
        case Storage::CONSTANT:
        case Storage::UNIFORM:
            return 1;
    }
    return 1;
}

};  // namespace v3d::rib
