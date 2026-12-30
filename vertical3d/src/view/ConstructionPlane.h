/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/canvas/Line.h>
#include <api/type/camera/Camera.h>
#include <api/type/geometry/Plane.h>

#include <array>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view {

/**
 * The grid a viewport measures against, drawn as lines.
 *
 * A square of evenly spaced lines, with every nth one emphasised and the two through
 * the origin emphasised again. The emphasis is colour rather than width, because lines
 * are drawn one pixel wide.
 *
 * The plane the grid lies in follows the camera. An orthographic view looks along one axis,
 * so the grid lies in the plane of the other two, as in a drafting elevation. A perspective
 * view gets the ground plane.
 *
 * This belongs to the editor, not the api. canvas::Line offers primitives, and the size of a
 * grid, the spacing of its lines and the way it faces are editor choices.
 **/
class ConstructionPlane final {
 public:
    /**
     **/
    ConstructionPlane();

    /**
     * The world distance between adjacent lines.
     **/
    void spacing(float spacing) noexcept;

    /**
     * @return the world distance between adjacent lines
     **/
    float spacing() const noexcept;

    /**
     * How many lines apart the emphasised ones are.
     **/
    void intervals(unsigned int intervals) noexcept;

    /**
     * @return how many lines apart the emphasised ones are
     **/
    unsigned int intervals() const noexcept;

    /**
     * How many lines the grid is across.
     **/
    void lines(unsigned int lines) noexcept;

    /**
     * @return how many lines the grid is across
     **/
    unsigned int lines() const noexcept;

    /**
     * The colours the grid is drawn in.
     **/
    struct Colours final {
        glm::vec4 minor;                   /**< an ordinary line **/
        glm::vec4 major;                   /**< a line on an emphasised interval **/
        std::array<glm::vec4, 3> axes;     /**< a line through the origin, by the world axis it runs along: x, y and z **/
    };

    /**
     * Draw the grid in these colours.
     **/
    void colours(const Colours& colours) noexcept;

    /**
     * @return the colours the grid is drawn in
     **/
    const Colours& colours() const noexcept;

    /**
     * The plane a camera's grid lies in, which goes through the origin.
     **/
    static v3d::type::geometry::Plane plane(const v3d::type::camera::Camera& camera);

    /**
     * Append the grid to a canvas, in the plane chosen for the camera.
     *
     * @param camera the view the grid is being drawn for, which decides its plane
     * @param canvas where the segments are appended. Nothing is cleared
     **/
    void draw(const v3d::type::camera::Camera& camera, v3d::render::realtime::canvas::Line* canvas) const;

 private:
    /**
     * How many lines apart the emphasised ones are, and how many lines the grid is across.
     **/
    static constexpr unsigned int defaultIntervals = 10;
    static constexpr unsigned int defaultLines = 60;
    /**
     * The colours of an ordinary line, an emphasised line and the lines through the origin,
     * until the grid is given colours of its own.
     **/
    static constexpr glm::vec4 minorColour{ 0.30F, 0.30F, 0.30F, 1.0F };
    static constexpr glm::vec4 majorColour{ 0.42F, 0.42F, 0.52F, 1.0F };
    static constexpr glm::vec4 originColour{ 0.65F, 0.65F, 0.70F, 1.0F };

    /**
     * The two axes the grid is spanned by, which are the camera's own right and up under
     * an orthographic view and the ground plane under a perspective one.
     **/
    struct Axes {
        glm::vec3 right{1.0F, 0.0F, 0.0F};
        glm::vec3 up{0.0F, 0.0F, 1.0F};
    };

    static Axes axes(const v3d::type::camera::Camera& camera);

    float spacing_;
    unsigned int intervals_;
    unsigned int lines_;
    Colours colours_;
};

};  // namespace v3d::editor::view
