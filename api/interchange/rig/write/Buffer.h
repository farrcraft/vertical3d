/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>
#include <glm/mat4x4.hpp>

/**
 * Writes cut-out figures into a glTF document that something else makes the rest of, and holds what
 * the two write alike: the buffer, a skin and the influences of its points.
 **/
namespace v3d::interchange::rig::write {

/**
 * The one buffer of a glTF document, and the views and accessors that read it. Each is added to the
 * document's bufferViews and accessors as it is made.
 **/
class Buffer final {
 public:
    /** The number glTF gives a view that holds a mesh's attributes. **/
    static constexpr std::int64_t ARRAY_BUFFER = 34962;

    /**
     * @param document the document to add to, which outlives the buffer
     **/
    explicit Buffer(boost::json::object* document);

    /**
     * Append bytes to the buffer, at a multiple of four, as a view of their own.
     *
     * @param data the bytes, which are copied
     * @param target the kind of data the view holds, as glTF numbers it, when it is a mesh's
     * @return the view's index
     **/
    std::size_t addView(std::string_view data, std::optional<std::int64_t> target);

    /**
     * Add an accessor of floats, width to an element.
     *
     * @param values the numbers of each element, one element after another
     * @param width how many numbers an element has, from 1 to 4
     * @param target the kind of data the accessor's view holds, as addView() takes it
     * @param bounds whether to give the least and greatest of each number, which a position
     *        and an animation's times require
     * @return the accessor's index
     **/
    std::size_t addFloats(const std::vector<float>& values, std::size_t width, std::optional<std::int64_t> target, bool bounds);

    /**
     * Add an accessor of the indices of a primitive's triangles.
     **/
    std::size_t addIndices(const std::vector<std::uint32_t>& indices);

    /**
     * Add an accessor of four joints to a point, each a whole number that a short holds.
     **/
    std::size_t addJoints(const std::vector<float>& joints);

    /**
     * Add an accessor of whole numbers, one to an element. It is of bytes when each fits in one,
     * and of shorts otherwise.
     **/
    std::size_t addWholes(const std::vector<std::uint16_t>& values);

    /**
     * Add an accessor of matrices that move, turn and scale, as a skin's are.
     **/
    std::size_t addMatrices(const std::vector<glm::mat4>& matrices);

    /**
     * Pad the buffer to a multiple of four bytes and add it to the document, when it holds any.
     **/
    void finish();

    const std::string& bytes() const;

 private:
    /**
     * Add an object to one of the document's lists, which is made for the first.
     *
     * @return its index
     **/
    std::size_t add(std::string_view list, boost::json::object made);

    boost::json::object* document_;
    std::string bytes_;
};

};  // namespace v3d::interchange::rig::write
