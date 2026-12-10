/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/kernel/program/Instruction.h>
#include <moya/libmoya/material/internal/Network.h>
#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/texture/Request.h>
#include <MaterialXCore/Node.h>
#include <MaterialXCore/Value.h>

#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::material::internal {

/**
 * Compiles the nodes that feed a material's terminal into a program's instructions and the values
 * its registers start from. The values begin with the terminal's parameters, laid out as
 * kernel::program gives them, and each constant and each node's output takes registers of its
 * own after them. A node is compiled once, however many inputs it feeds, for each place a
 * heighttonormal node reads it at.
 *
 * The OSL nodes joined to one another with no MaterialX node between them are one group, which
 * one Osl instruction runs, as group() says.
 **/
class Emitter final {
 public:
    /**
     * A group of OSL nodes whose closures make a surface's BSDF, as closures() compiles it: the
     * group's number, and the first register and the count of the floats of its inputs.
     **/
    struct Closed {
        std::uint32_t group { 0 };
        std::uint32_t inputs { 0 };
        std::uint32_t count { 0 };
    };

    /**
     * @param primvars the name of each primvar a program reads, by its number, to which a name read
     *        first is added
     * @param parameters the registers the terminal's parameters take, before every other
     **/
    Emitter(Network & network, std::vector<std::string> & primvars, std::uint32_t parameters);

    /** Holds a constant in registers from a first. A colour's first is kept with its space. **/
    void constant(std::uint32_t at, const MaterialX::ConstValuePtr & value, const std::string & type, const std::string & space);

    /** Copies a value of some components from its first register into others. **/
    void copyValue(std::uint32_t from, std::uint32_t to, std::uint32_t width);

    /**
     * The first register of a node's output, compiling the node and every node it reads. A node
     * the program does not compile, or that reads its own output, gives its output's default and
     * is reported.
     **/
    std::uint32_t output(const MaterialX::NodePtr & node, const std::string & name);

    /**
     * The first register of a node's output's default, which a node left uncompiled gives. The
     * node is reported.
     **/
    std::uint32_t uncompiled(const MaterialX::NodePtr & node, const std::string & name);

    /**
     * Compiles the group of an OSL surface node and the OSL nodes joined to it, whose closures
     * make the surface's BSDF, as group() compiles a group but for its outputs. The group reads
     * its closures, and is run after the program, so no instruction runs it. The program gathers
     * each input a node outside the group feeds into registers of the group's own, one after
     * another.
     *
     * @return the group's number and its inputs' registers, or why it is not made
     **/
    std::expected<Closed, v3d::type::Failure> closures(const MaterialX::NodePtr & surface);

    /**
     * Compiles the group of an OSL displacement node and the OSL nodes joined to it into an Osl
     * instruction, as group() compiles a group but for its outputs. The instruction gives how the
     * group moves P, as three floats in world space, which are zero where the group does not run.
     *
     * @return the first of the three registers, or why the group is not made
     **/
    std::expected<std::uint32_t, v3d::type::Failure> displaced(const MaterialX::NodePtr & displacement);

    /** Whether the program needs more registers than a shading point holds. **/
    bool overflowed() const {
        return overflowed_;
    }

    const std::vector<kernel::program::Instruction> & instructions() const {
        return instructions_;
    }

    const std::vector<float> & values() const {
        return values_;
    }

    /** The first register of each colour constant, and the space each is in. **/
    const std::vector<std::uint32_t> & colours() const {
        return colours_;
    }

    const std::vector<std::string> & spaces() const {
        return spaces_;
    }

    /** Each image an image node reads, by the number its instruction names it with. **/
    const std::vector<texture::Request> & images() const {
        return images_;
    }

    /** Each group of OSL shaders an Osl instruction runs, by the number it names it with. **/
    const std::vector<boost::shared_ptr<const v3d::moya::osl::Group>> & groups() const {
        return groups_;
    }

 private:
    /**
     * The first register of an OSL node's output, compiling the group the node is one of. A node
     * whose group is not made, or that reads its own output, gives its output's default and is
     * reported.
     **/
    std::uint32_t oslOutput(const MaterialX::NodePtr & node, const std::string & name);

    /** Each node that reads an output of a node, once for each input it reads one through. **/
    static std::vector<MaterialX::NodePtr> readersOf(const MaterialX::NodePtr & node);

    /**
     * The OSL nodes joined to one, through connections between OSL nodes either way, by their
     * names, the node itself among them.
     **/
    std::map<std::string, MaterialX::NodePtr> reachedFrom(const MaterialX::NodePtr & node) const;

    /**
     * The OSL nodes reachedFrom() gives, each after every node of them that feeds it. Empty when
     * they feed one another in a loop.
     **/
    std::vector<MaterialX::NodePtr> joinedTo(const MaterialX::NodePtr & node) const;

    /**
     * Describes a group of OSL nodes, in the order joinedTo() gives them. Each node is a layer of
     * its values. An input another node of the group feeds is a link, and one a node outside it
     * feeds is an input of the group. An output a node outside it reads is an output of the
     * group. The layers name no shader yet.
     *
     * @return the node and the output each input of the group reads, in the inputs' order
     **/
    std::vector<std::pair<MaterialX::NodePtr, std::string>> layersOf(const std::vector<MaterialX::NodePtr> & nodes,
        v3d::moya::osl::Description & description) const;

    /**
     * The registers of each value a node outside a group feeds it, in the order layersOf() gives
     * them, compiled while the group's own nodes are being compiled, so a loop through them is
     * found.
     **/
    std::vector<std::uint32_t> gathered(const std::vector<MaterialX::NodePtr> & nodes, const std::vector<std::pair<MaterialX::NodePtr, std::string>> & fed);

    /**
     * The number of the group of OSL nodes of names, made through the shading system every
     * material shares the first time it is asked for, with each layer's shader loaded. A group
     * that reads its closures or its change to P is apart from one of the same nodes that does
     * not. Each
     * attribute the group reads of the point is read as a primvar, but those the services give
     * otherwise. Each texture it reads by a constant name is an image the program reads, as
     * osl::imageOf() gives it, and a gettextureinfo() of constant names reads the image's file as
     * the group is made. A group that names textures while it runs is reported.
     *
     * @return the group's number, or why it is not made
     **/
    std::expected<std::uint32_t, v3d::type::Failure> madeGroup(const std::vector<MaterialX::NodePtr> & nodes, v3d::moya::osl::Description & description,
        const std::string & names);

    /**
     * Places a made group's Osl instruction: its inputs copied from the registers of sources, in
     * the description's order, and its outputs' defaults. Keeps the first register of each output.
     **/
    void placeGroup(const std::vector<MaterialX::NodePtr> & nodes, const v3d::moya::osl::Description & description, std::uint32_t number,
        const std::vector<std::uint32_t> & sources);

    /**
     * Compiles a group of OSL nodes, in the order joinedTo() gives them, into an Osl instruction,
     * and keeps the first register of each output a node outside the group reads.
     *
     * Each layer is a node's shader with the values its primvars give. Each input an OSL node of
     * the group feeds is a link of the group. Each input another node feeds is an input of the
     * group, whose value the instruction gathers into registers of its own. The instruction's
     * defaults are each output's default as its shader declares it.
     *
     * The group is made once for each set of nodes, through the shading system every material
     * shares. Each attribute it reads of the point is read as a primvar, but those the services
     * give otherwise. A group that is not made is reported, and each of its outputs gives its
     * default.
     **/
    void group(const std::vector<MaterialX::NodePtr> & nodes);

    /** The first of a number of new registers. **/
    std::uint32_t allocate(std::uint32_t width);

    /** The first register of an input's value: the output that feeds it, or its constant. **/
    std::uint32_t operand(const MaterialX::NodePtr & node, const MaterialX::InputPtr & declared);

    /**
     * The instruction a node compiles to, without its output's registers, or nothing when it
     * cannot be compiled.
     **/
    std::optional<kernel::program::Instruction> instruction(const MaterialX::NodePtr & node);

    /**
     * The instruction a node that reads the shading point compiles to, or nothing when it is not
     * such a node or cannot be compiled.
     **/
    std::optional<kernel::program::Instruction> geometric(const MaterialX::NodePtr & node, std::uint32_t width);

    /**
     * The first register of the geometric property an input reads when it is given no value, such
     * as UV0 or Pobject, read once however many inputs read it. Nothing when the property is not
     * one a program reads.
     **/
    std::optional<std::uint32_t> geomprop(const MaterialX::InputPtr & declared);

    /**
     * The instruction an image node compiles to, or nothing when its output or texture coordinate
     * is not a shape the program reads. A node with no file reads no image, and gives its default.
     **/
    std::optional<kernel::program::Instruction> image(const MaterialX::NodePtr & node, std::uint32_t width);

    /**
     * The instruction a heighttonormal node compiles to, or nothing when its inputs are not the
     * shapes it reads or it feeds another one's height or texture coordinates. Its height and
     * texture coordinates are compiled three times: after a Shift along each axis of the
     * footprint, and after a Shift back to the shading point, which every instruction after it
     * reads. Each node they read is compiled again for them, apart from the same node read
     * anywhere else.
     **/
    std::optional<kernel::program::Instruction> heightToNormal(const MaterialX::NodePtr & node);

    /** The number of an image the program reads, added the first time it is read. **/
    std::uint32_t imageOf(const texture::Request & request);

    /** Adds a Shift along an axis, which the nodes compiled after it read. **/
    void shift(std::uint32_t axis);

    /** The first register of three values of a width, combined one after another. **/
    std::uint32_t combined(const std::uint32_t (&from)[3], std::uint32_t width);

    /**
     * What each output's name is kept under: the axis the point is shifted along, whether it is
     * read for a heighttonormal node's differences, then the name.
     **/
    std::string keyed(const std::string & name) const;

    /** The value a node's input holds, or its definition's, as text. **/
    static std::string textOf(const MaterialX::NodePtr & node, const std::string & name);

    /** The number of a primvar's name, given it the first time it is read. **/
    std::uint32_t primvar(const std::string & name);

    Network & network_;
    std::vector<std::string> & primvars_;
    std::vector<kernel::program::Instruction> instructions_;
    std::vector<float> values_;
    std::vector<std::uint32_t> colours_;
    std::vector<std::string> spaces_;
    std::vector<texture::Request> images_;
    std::vector<boost::shared_ptr<const v3d::moya::osl::Group>> groups_;

    /** The number of each group made, by the names of its nodes. **/
    std::map<std::string, std::uint32_t> made_;

    /** The first register of each output compiled, by its node's name and the output's. **/
    std::map<std::string, std::uint32_t> outputs_;

    /** The nodes whose operands are being compiled. **/
    std::set<std::string> visiting_;

    /** The axis the nodes being compiled read the shading point shifted along, or zero. **/
    std::uint32_t shift_ { 0 };

    /** Whether the nodes being compiled feed a heighttonormal node's differences. **/
    bool measuring_ { false };

    bool overflowed_ { false };
};

};  // namespace v3d::moya::material::internal
