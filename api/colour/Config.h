/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Transform.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <string_view>

#include <boost/shared_ptr.hpp>

/**
 * Colour spaces through OpenColorIO: a configuration, the spaces and displays it names, and the
 * conversions into and out of ACEScg.
 **/
namespace v3d::colour {

namespace internal {
class Configuration;
};  // namespace internal

/**
 * An OpenColorIO configuration: the colour spaces colours are named in, the working space, and the
 * displays a picture is viewed on.
 *
 * Every conversion is into or out of ACEScg, whatever the working space, so colours from any two
 * configurations meet there. The transforms reach ACEScg through the configuration's interchange
 * roles, aces_interchange or cie_xyz_d65_interchange, which OpenColorIO's ACES configurations have.
 *
 * A colour space is named by the configuration's own name, role or alias for it, or by its Color
 * Interop Forum ID, such as lin_rec709_scene, which means the same space in every configuration.
 * OpenColorIO refuses a configuration that gives a space an ID that is no space's name or alias, so
 * an ID is looked up as a name is.
 **/
class Config final {
 public:
    /** The configuration used when none is given: OpenColorIO's built-in ACES 2.0 CG one. **/
    static constexpr std::string_view kBuiltIn = "ocio://cg-config-v4.0.0_aces-v2.0_ocio-v2.5";

    /** The built-in configuration. **/
    Config();

    /**
     * A configuration from a file, or a built-in one by its ocio:// name.
     *
     * @param path the file, as UTF-8
     * @return the configuration, or OpenColorIO's reason it cannot be read or is not valid, or
     *         that its working space cannot reach ACEScg, through an interchange role or a space
     *         OpenColorIO recognises. The working space of a configuration that opens therefore
     *         always converts.
     **/
    [[nodiscard]] static std::expected<Config, v3d::type::Failure> open(const std::string & path);

    /** The configuration's name. **/
    std::string name() const;

    /** The working space: the colour space of the configuration's scene_linear role. **/
    std::string workingSpace() const;

    /** The working space's Color Interop Forum ID, such as lin_ap1_scene, or empty for none. **/
    std::string workingInteropId() const;

    /** The name of the space whose Color Interop Forum ID is given, or empty for none. **/
    std::string spaceOf(const std::string & interopId) const;

    /**
     * The space the configuration's file rules name for a file, by its Color Interop Forum ID, or
     * by its name when it has none. The rules read the path alone, and the file need not exist. A
     * built-in configuration names no space, since its rules are no choice of a studio's.
     *
     * @param file the file's path, as UTF-8, with forward slashes
     * @return the space, or empty for a built-in configuration, or when only the default rule
     *         matches, which every file does
     **/
    std::string ruledSpace(const std::string & file) const;

    /**
     * Whether a colour space holds data rather than colour, as Raw does, so no conversion
     * touches its values.
     *
     * @param space a colour space's name, role, alias or Color Interop Forum ID
     * @return whether it holds data, or that the configuration has no such space
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> data(const std::string & space) const;

    /**
     * Converts a colour named in a space into ACEScg. A colour that names no space is in the
     * working space.
     *
     * @param space a colour space's name, role, alias or Color Interop Forum ID, or empty for the
     *        working space
     * @return the conversion, or OpenColorIO's reason the configuration has no such space or
     *         cannot reach ACEScg from it
     **/
    [[nodiscard]] std::expected<Transform, v3d::type::Failure> input(const std::string & space) const;

    /** Converts a colour in the working space into ACEScg, which never fails once opened. **/
    Transform working() const;

    /** Converts ACEScg into the working space, which never fails once opened. **/
    Transform output() const;

    /**
     * Converts ACEScg into another space, such as the one a host's own pictures are in.
     *
     * @param space a colour space's name, role, alias or Color Interop Forum ID
     * @return the conversion, or OpenColorIO's reason the configuration has no such space or
     *         cannot reach it from ACEScg
     **/
    [[nodiscard]] std::expected<Transform, v3d::type::Failure> outputIn(const std::string & space) const;

    /** The display a picture is shown on when none is named. **/
    std::string defaultDisplay() const;

    /** The view of a display used when none is named. **/
    std::string defaultView(const std::string & display) const;

    /**
     * Converts ACEScg to what a display shows through one of its views, such as the sRGB
     * display through ACES 2.0's SDR view, for an 8-bit picture or the editor's render view.
     *
     * @return the conversion, or OpenColorIO's reason the configuration lacks the display or the
     *         view
     **/
    [[nodiscard]] std::expected<Transform, v3d::type::Failure> display(const std::string & display, const std::string & view) const;

 private:
    explicit Config(boost::shared_ptr<const internal::Configuration> config);

    /** The name ACEScg has in OpenColorIO's built-in configurations. **/
    static constexpr const char * kAcescg = "ACEScg";

    boost::shared_ptr<const internal::Configuration> config_;
};

};  // namespace v3d::colour
