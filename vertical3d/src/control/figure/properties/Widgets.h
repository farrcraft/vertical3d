/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/control/figure/LiveChange.h>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::figure::properties {

/**
 * The widgets that show and change the values of one record, whose edits a LiveChange follows.
 **/
class Widgets final {
 public:
    /**
     * How far a pixel of drag moves a value, and what is written after it.
     **/
    struct Look final {
        static constexpr float FINE = 0.01F;    /**< a hundredth to a pixel **/

        float speed = FINE;
        std::string unit{};
    };

    /**
     * How a distance, an angle in degrees and a number with no unit are dragged.
     * @param unit the scene's unit of length, as its symbol
     **/
    static Look distance(std::string_view unit);
    static Look angle();
    static Look plain();

    /**
     * Makes a step from the value a widget is set to.
     **/
    template <typename T>
    using Set = std::function<std::optional<LiveChange::Step>(const T& value)>;

    /**
     * @param record names the record the values are of, as no other record is named
     **/
    Widgets(v3d::ui::Immediate* ui, const boost::shared_ptr<LiveChange>& live, const std::string& record);

    /**
     * Draw a number.
     **/
    void number(const std::string& label, float value, const Look& look, const Set<float>& set) const;

    /**
     * Draw a number along x and one along y on one row, under a line that names them. Each is edged
     * in its axis's colour.
     **/
    void pair(const std::string& group, const glm::vec2& value, const Look& look, const Set<glm::vec2>& set) const;

    /**
     * Draw a number along each of x, y and z, as pair() draws two.
     **/
    void triple(const std::string& group, const glm::vec3& value, const Look& look, const Set<glm::vec3>& set) const;

    /**
     * Draw a colour as a swatch that opens a picker, and its alpha as a slider under it. It is held
     * as a display shows it.
     **/
    void colour(const glm::vec4& value, const Set<glm::vec4>& set) const;

    /**
     * Draw a colour with no alpha.
     **/
    void swatch(const std::string& label, const glm::vec3& value, const Set<glm::vec3>& set) const;

    /**
     * Draw a list of names with one chosen.
     *
     * @param chosen the index of the name shown
     * @return the index of another name, on the frame it is chosen
     **/
    std::optional<std::size_t> choice(const std::string& label, std::size_t chosen, const std::vector<std::string>& names) const;

    /**
     * Draw a check box.
     * @return its new state, on the frame it is clicked
     **/
    std::optional<bool> flag(const std::string& label, bool value) const;

    /**
     * Draw a line of text, for a value that is shown and not changed here.
     **/
    void says(const std::string& line) const;

    /**
     * A word a script names a choice by as a list shows it, such as "No Scale" for "no_scale".
     **/
    static std::string titled(std::string_view word);

 private:
    /**
     * Follow the widget just drawn.
     * @param field names it among the record's
     **/
    void follow(const std::string& field, bool changed, const LiveChange::Make& make) const;

    /**
     * Draw a number along each axis a vector has, on one row.
     **/
    template <typename Vector>
    void row(const std::string& group, const Vector& value, const Look& look, const Set<Vector>& set) const;

    v3d::ui::Immediate* ui_;
    boost::shared_ptr<LiveChange> live_;
    std::string record_;
};

};  // namespace v3d::editor::control::figure::properties
