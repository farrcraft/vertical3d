/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::node {

/**
 * Finds where constraints put the items of one group, by having the engine solve them in order.
 *
 * The items are joints of one animation::Skeleton, which is in the world's space. What no
 * constraint moves is a joint with nothing above it, at the world matrix another node found. Each
 * other one is beneath what it is beneath in the scene, and starts where its own values put it. No
 * item is folded into another.
 **/
class SolveNode final : public graph::Node {
 public:
    static constexpr const char* OUTPUT = "solved";     /**< the Places the node makes **/

    /**
     * Where one item was put.
     **/
    struct Place final {
        glm::mat4 local{ 1.0F };        /**< in its parent's space, with any shear **/
        glm::mat4 world{ 1.0F };
        v3d::type::Transform stands{};  /**< the local matrix without its shear **/
    };

    /**
     * Each item that a constraint with any weight posed, by its id.
     **/
    using Places = std::map<unsigned int, Place>;

    /**
     * An item that constraints move, or that stands beneath one they do and is read.
     **/
    struct Member final {
        unsigned int item = 0;
        std::optional<std::size_t> above{};     /**< the joint it is beneath, or nothing for an item with no parent **/

        bool operator==(const Member& other) const = default;
    };

    /**
     * One constraint, which is on.
     **/
    struct Bound final {
        boost::shared_ptr<const constraint::Kind> kind;
        constraint::Kind::Joined joined{};
        std::size_t holder = 0;                     /**< the place among the members of the item that holds its numbers **/
        std::map<std::string, std::string> paths{}; /**< the path of each number there, by its setting **/

        bool operator==(const Bound& other) const = default;
    };

    /**
     * What is solved together. The fixed items are the first joints, and the members follow them.
     **/
    struct Group final {
        std::vector<unsigned int> fixed{};      /**< the items read where they are, which nothing in the group moves **/
        std::vector<Member> members{};          /**< each after what it is beneath **/
        std::vector<Bound> constraints{};       /**< in the order they are solved **/

        bool operator==(const Group& other) const = default;
    };

    /**
     * @param id the item the result is named by
     **/
    SolveNode(unsigned int id, const Group& group);

    graph::Value compute(const graph::Reads& reads) const override;

 private:
    static graph::Declaration declare(unsigned int id, const Group& group);

    Group group_;
};

};  // namespace v3d::editor::scene::node
