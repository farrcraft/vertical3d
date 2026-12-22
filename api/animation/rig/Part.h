/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::rig {

struct Pose;
class Solved;

/**
 * Something to draw, or where clipping starts or ends.
 **/
struct Part final {
    enum class Kind : std::uint8_t {
        Region,     /**< four corners: bottom left, bottom right, top right, top left **/
        Mesh,       /**< a triangle list **/
        ClipStart,  /**< positions hold the polygon clipping the parts until the next ClipEnd **/
        ClipEnd
    };

    Kind kind{ Kind::Region };
    std::uint16_t slot{ 0 };
    std::uint32_t attachment{ 0 };  /**< an index into the rig's attachments **/
    std::uint32_t image{ 0 };       /**< an index into the rig's images **/

    std::vector<glm::vec2> positions;     /**< in the rig's space **/
    std::vector<glm::vec2> uvs;           /**< on the image's texture **/
    std::vector<std::uint16_t> indices;   /**< three a triangle, counter-clockwise **/

    glm::vec4 colour{ 1.0F };       /**< the slot's colour times the attachment's, straight **/
    std::optional<glm::vec3> dark;  /**< for a slot with a two-colour tint **/
    Slot::Blend blend{ Slot::Blend::Normal };
    bool outside{ false };          /**< for ClipStart, whether parts are kept outside the polygon **/
};

/**
 * The parts a posed figure shows, in draw order. A slot is skipped that shows nothing, shows an
 * attachment that is not drawn, or stands on a joint the skin leaves out. A clipping attachment
 * gives a ClipStart where its slot is drawn and a ClipEnd after its end slot or at the end of
 * the order. One clip is open at a time, and a second met while it is open is ignored.
 *
 * @param rig the slots and attachments
 * @param pose the joints, what each slot shows, and the order
 * @param skin an index into the rig's skins. A slot name the skin lacks is looked up in the
 *        default skin.
 * @param out resized to the parts, reusing what it held, so a caller can keep one across frames
 **/
void parts(const Rig& rig, const Pose& pose, std::size_t skin, std::vector<Part>* out);

/**
 * The parts a figure shows with its joints where its constraints put them.
 *
 * @param rig the slots and attachments
 * @param pose what each slot shows, and the order
 * @param solved the joints, from solve() with the same rig, pose and skin
 * @param skin as the form above takes it
 * @param out as the form above writes it
 * @throw std::invalid_argument for a solved pose with another number of joints than the rig
 **/
void parts(const Rig& rig, const Pose& pose, const Solved& solved, std::size_t skin, std::vector<Part>* out);

};  // namespace v3d::animation::rig
