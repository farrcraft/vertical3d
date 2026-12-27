/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>

namespace v3d::editor::script {

/**
 * What a parameter of a command takes. An integer is one an int holds, and a frame is one. A
 * vector is a list of three numbers, x, y and z, a pair is a list of two, and numbers are a list of
 * two, three or four. Pairs are a list of pairs of any length, vectors one of vectors, and integers
 * one of whole numbers.
 * Texts are a list of text of any length, such as one of files. An item is
 * named by its name, a part by the text form Part describes, and a key by the form keyNames()
 * writes.
 **/
enum class Type : std::uint8_t { Boolean, Number, Integer, Vector, Vectors, Pair, Pairs, Numbers, Integers, Text, Texts, Item, Items, Parts, Keys };

/**
 * One argument a command takes from a script, by name. Every parameter may be left out, and the
 * command then fills it from the editor's state, as it does for a menu or a key.
 **/
struct Parameter final {
    std::string name;
    Type type = Type::Boolean;
};

};  // namespace v3d::editor::script
