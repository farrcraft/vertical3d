/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/rig/Fields.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>
#include <glm/glm.hpp>

#include "Joints.h"

namespace v3d::interchange::rig::constraint {

/**
 * The fields of one constraint in V3D_rig.
 *
 * Each read gives a value to go on with when its field is broken, and the first thing wrong is kept
 * for checked(). A constraint's settings can so be read one after another and refused once.
 **/
class Fields final {
 public:
    /**
     * @param object the constraint, which outlives this
     * @param joints what its joints can be, which outlive this
     * @param what names the constraint, for the reason it is refused
     **/
    Fields(const boost::json::object& object, const Joints& joints, const std::string& what);

    /**
     * A number, or the fallback when the key is absent.
     **/
    float number(std::string_view key, float fallback);

    /**
     * A number, or nothing when the key is absent.
     **/
    std::optional<float> numberIf(std::string_view key);

    /**
     * As many numbers as the vector holds, or the fallback when the key is absent.
     **/
    template <glm::length_t LENGTH>
    glm::vec<LENGTH, float> vector(std::string_view key, const glm::vec<LENGTH, float>& fallback) {
        const Read<std::optional<std::vector<float>>> read = rig::numbers(object_, key, LENGTH, what_);
        if (!read) {
            refuse(read.error());
            return fallback;
        }
        if (!*read) {
            return fallback;
        }
        glm::vec<LENGTH, float> found(0.0F);
        for (glm::length_t at = 0; at < LENGTH; at++) {
            found[at] = finite(key, (**read)[static_cast<std::size_t>(at)]);
        }
        return found;
    }

    bool flag(std::string_view key, bool fallback);

    /**
     * A string, or an empty one when the key is absent.
     **/
    std::string word(std::string_view key);

    /**
     * One of several words as what it stands for, or the fallback when the key is absent.
     **/
    template <typename T>
    T choice(std::string_view key, const std::map<std::string, T, std::less<>>& choices, T fallback) {
        if (!has(key)) {
            return fallback;
        }
        const std::string chosen = word(key);
        const auto found = choices.find(chosen);
        if (found == choices.end()) {
            refuse("'s " + std::string(key) + " is '" + chosen + "', which is not one it can be");
            return fallback;
        }
        return found->second;
    }

    /**
     * An index into something the file holds, which the key has to give.
     *
     * @param key the name of the field
     * @param count how many there are
     * @param held names one of them, such as "a slot"
     **/
    std::size_t index(std::string_view key, std::size_t count, std::string_view held);

    /**
     * A joint, which the key has to give.
     **/
    std::uint16_t joint(std::string_view key);

    /**
     * A joint, or nothing when the key is absent.
     **/
    std::optional<std::uint16_t> jointIf(std::string_view key);

    /**
     * A list of joints, at least one and each once.
     **/
    std::vector<std::uint16_t> joints(std::string_view key);

    /**
     * Refuse a joint that moves with one of those the constraint poses.
     **/
    void apart(std::string_view key, std::uint16_t joint, const std::vector<std::uint16_t>& posed);

    bool has(std::string_view key) const;

    /**
     * Refuse the constraint.
     *
     * @param reason follows the constraint's name
     **/
    void refuse(const std::string& reason);

    /**
     * @return nothing, or the first thing that was wrong
     **/
    std::expected<void, v3d::type::Failure> checked() const;

 private:
    void refuse(const v3d::type::Failure& failure);

    /**
     * A number, refused when it is one a float cannot hold.
     **/
    float finite(std::string_view key, float value);

    std::uint16_t jointOf(std::string_view key, const boost::json::value& value);

    const boost::json::object& object_;
    const Joints& joints_;
    std::string what_;
    std::optional<v3d::type::Failure> failure_;
};

};  // namespace v3d::interchange::rig::constraint
