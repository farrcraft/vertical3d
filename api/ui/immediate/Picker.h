/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <api/ui/immediate/Id.h>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::ui::immediate {

/**
 * The colour picker that is open, and the edit it made on the frame before. Only one picker is
 * open at a time.
 *
 * The picker is drawn after every widget, when the swatch it belongs to has already returned, so
 * an edit is kept here and the swatch takes it on the next frame.
 **/
struct Picker final {
    /**
     * An edit the swatch has not taken yet.
     **/
    struct Edit final {
        Id id = 0;              /**< the swatch it belongs to, or nothing **/
        glm::vec3 colour{0.0F};
        bool finished = false;  /**< whether it ended the drag or the typing it is part of **/
    };

    Id id = 0;               /**< the swatch whose picker is open, or nothing **/
    Id wanted = 0;           /**< the swatch clicked this frame, whose picker opens or closes at end() **/
    bool asked = false;      /**< whether the swatch was drawn this frame, and can be used **/
    bool stale = false;      /**< whether hsv has to be read from the caller's colour again **/
    bool dismissed = false;  /**< whether an escape asked the picker to close **/
    bool editing = false;    /**< whether the colour changed since an edit last finished **/
    glm::vec2 boxMin{0.0F};  /**< the swatch's own box, where a press does not close the picker **/
    glm::vec2 boxMax{0.0F};
    glm::vec3 colour{0.0F};  /**< in the space the caller named **/
    glm::vec3 hsv{0.0F};     /**< the same colour, whose hue is kept while the colour is a grey **/
    Immediate::ColourLook look;
    Edit edit;

    /**
     * A colour's hue in degrees, saturation and value.
     *
     * @param colour red, green and blue. One below 0 gives a saturation above 1, which rgb() takes
     *        back to the same colour
     * @param before the hue and the saturation a colour that has none keeps
     **/
    static glm::vec3 toHsv(const glm::vec3& colour, const glm::vec3& before);

    /**
     * The colour of a hue in degrees, a saturation and a value.
     **/
    static glm::vec3 toRgb(const glm::vec3& hsv);

 private:
    /** How many degrees each of the six parts of the hue circle spans. **/
    static constexpr float SECTOR = 60.0F;
    /** How many parts the hue circle has. **/
    static constexpr float SECTORS = 6.0F;
    /** Where green and blue are on the circle, in parts from red. **/
    static constexpr float GREEN = 2.0F;
    static constexpr float BLUE = 4.0F;
};

};  // namespace v3d::ui::immediate
