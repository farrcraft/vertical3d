/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Parameter.h"

#include <boost/json.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::script {

/**
 * @return the double that a float's shortest decimal reads as. A value filled from a float is
 *         kept as this, so its line lists the float as it would be typed, and reads back as the
 *         same float
 **/
double decimal(float value);

/**
 * The arguments one run of a command had: those a script gave, and those the command filled
 * from the editor's state. The values are kept by name in the form a script writes them, so a
 * run can be listed as a line that runs it again.
 **/
class Arguments final {
 public:
    Arguments() = default;

    /**
     * @param given the values a script gave, which check() has passed
     **/
    explicit Arguments(boost::json::object given);

    /**
     * @return why the values given do not suit the parameters, or nothing when they do. A name
     *         no parameter has, and a value of the wrong type, are each refused
     **/
    static std::optional<std::string> check(const boost::json::object& given, const std::vector<Parameter>& parameters);

    /**
     * The value given for a parameter, or the one fill makes, which is kept as if given.
     **/
    bool boolean(std::string_view name, const std::function<bool()>& fill);
    double number(std::string_view name, const std::function<double()>& fill);
    int integer(std::string_view name, const std::function<int()>& fill);
    std::string text(std::string_view name, const std::function<std::string()>& fill);

    /**
     * The vector given for a parameter, or the one fill makes. Each number is kept as the
     * shortest decimal that reads back as the same float.
     **/
    glm::vec3 vector(std::string_view name, const std::function<glm::vec3()>& fill);

    /**
     * The numbers given for a parameter that takes a list of them, or none when it was left out,
     * which fills nothing.
     **/
    std::vector<float> numbers(std::string_view name) const;

    /**
     * The whole numbers, the pairs or the vectors given for a parameter that takes a list of them,
     * or none when it was left out, which fills nothing.
     **/
    std::vector<int> integers(std::string_view name) const;
    std::vector<glm::vec2> pairs(std::string_view name) const;
    std::vector<glm::vec3> vectors(std::string_view name) const;

    /**
     * The whole numbers given for a parameter that takes a list of them, or those fill makes.
     **/
    std::vector<int> integers(std::string_view name, const std::function<std::vector<int>()>& fill);

    /**
     * The strings given for a parameter of texts, items, parts or keys, or those fill makes.
     **/
    std::vector<std::string> names(std::string_view name, const std::function<std::vector<std::string>()>& fill);

    /**
     * @return whether a script gave the parameter, or a command has filled it
     **/
    bool has(std::string_view name) const;

    /**
     * @return every value given or filled, by name
     **/
    const boost::json::object& values() const noexcept;

 private:
    boost::json::object values_;
};

};  // namespace v3d::editor::script
