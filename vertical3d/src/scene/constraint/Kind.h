/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Solver.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

/**
 * The constraints of a scene, which pose items by others.
 **/
namespace v3d::editor::scene::constraint {

/**
 * One kind of constraint: what it is called, the numbers an artist sets on it, and which items it
 * can pose. Each kind is a class derived from this one, and never changes once it is made. A kind
 * holds no scene and no item.
 **/
class Kind {
 public:
    /**
     * One number a constraint of the kind holds, which a curve can drive.
     **/
    struct Setting final {
        std::string name;
        float initial = 0.0F;   /**< what a new constraint has **/
        float minimum = 0.0F;
        float maximum = 1.0F;
    };

    /**
     * The numbers a constraint holds, by their settings' names, with one for each setting.
     **/
    using Numbers = std::map<std::string, float>;

    /**
     * What one constraint joins, each item by the number of its joint in the engine's skeleton.
     **/
    struct Joined final {
        std::vector<std::uint16_t> joints{};    /**< what it poses. A chain's are in order from its start **/
        std::uint16_t target = 0;               /**< what those follow **/
        std::optional<std::uint16_t> pole{};    /**< nothing for a constraint with none **/
        glm::vec3 tip{ 0.0F };                  /**< where the last joint's bone ends, in its own space. Only a chain reads it **/

        bool operator==(const Joined& other) const = default;
    };

    Kind() = default;
    virtual ~Kind() = default;

    Kind(const Kind&) = delete;
    Kind& operator=(const Kind&) = delete;
    Kind(Kind&&) = delete;
    Kind& operator=(Kind&&) = delete;

    /**
     * The name a document and a script call the kind by, in lower case.
     **/
    virtual const std::string& name() const noexcept = 0;

    /**
     * What a person reads, which a constraint given no name is called.
     **/
    virtual const std::string& title() const noexcept = 0;

    /**
     * The settings of every constraint of the kind.
     **/
    virtual const std::vector<Setting>& settings() const noexcept = 0;

    /**
     * @return whether the items a constraint of the kind poses are a chain of joints, each beneath
     *         the one before it. A kind whose are not leaves this as it is
     **/
    virtual bool chains() const noexcept;

    /**
     * @return whether a constraint of the kind poses one item and no more. A kind that can pose
     *         several leaves this as it is
     **/
    virtual bool single() const noexcept;

    /**
     * @return whether a constraint of the kind can have a pole. A kind that reads none leaves this
     *         as it is
     **/
    virtual bool poled() const noexcept;

    /**
     * Make the engine's constraint that does what one of the kind does. It is on.
     *
     * @param numbers one for each setting of the kind
     **/
    virtual boost::shared_ptr<const v3d::animation::constraint::Solver> solver(const Joined& joined, const Numbers& numbers) const = 0;

 protected:
    /**
     * A setting from 0 to 1, such as a weight.
     **/
    static Setting share(const std::string& name, float initial);

    /**
     * A setting that can be any finite number.
     **/
    static Setting any(const std::string& name, float initial);

    /**
     * Three numbers of one group, those whose names end in .x, .y and .z.
     **/
    static glm::vec3 three(const Numbers& numbers, const std::string& group);
};

};  // namespace v3d::editor::scene::constraint
