/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/colour/Transform.h>

#include <expected>
#include <string>
#include <string_view>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::colour {

namespace internal {
class Configuration;
};  // namespace internal

/**
 * An OpenColorIO configuration: the colour spaces colours are named in, the working space, and the
 * displays a picture is viewed on.
 *
 * The film holds the beauty in ACEScg, and RGB-to-spectrum lookups take ACEScg, whatever the
 * working space. The transforms here reach ACEScg through the configuration's interchange roles,
 * aces_interchange or cie_xyz_d65_interchange, which OpenColorIO's ACES configurations have.
 **/
class Config final {
 public:
    /** The configuration moya uses when given none: OpenColorIO's built-in ACES 2.0 CG one. **/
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
     * Whether a colour space holds data rather than colour, as Raw does, so no conversion
     * touches its values.
     *
     * @param space a colour space's name or role
     * @return whether it holds data, or that the configuration has no such space
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> data(const std::string & space) const;

    /**
     * Converts a colour named in a space into ACEScg, for the spectrum table. A colour that names
     * no space is in the working space.
     *
     * @param space a colour space's name or role, or empty for the working space
     * @return the conversion, or OpenColorIO's reason the configuration has no such space or
     *         cannot reach ACEScg from it
     **/
    [[nodiscard]] std::expected<Transform, v3d::type::Failure> input(const std::string & space) const;

    /** Converts a colour in the working space into ACEScg, which never fails once opened. **/
    Transform working() const;

    /** Converts the film's ACEScg into the working space, which outputs are written in. **/
    Transform output() const;

    /**
     * Converts the film's ACEScg into another linear space, such as the one a host's own
     * pictures are in.
     *
     * @param space a colour space's Color Interop Forum ID, such as lin_rec709_scene, or its
     *        name or role
     * @return the conversion, or OpenColorIO's reason the configuration has no such space or
     *         cannot reach it from ACEScg
     **/
    [[nodiscard]] std::expected<Transform, v3d::type::Failure> outputIn(const std::string & space) const;

    /** The display a picture is shown on when none is named. **/
    std::string defaultDisplay() const;

    /** The view of a display used when none is named. **/
    std::string defaultView(const std::string & display) const;

    /**
     * Converts the film's ACEScg to what a display shows through one of its views, such as the sRGB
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

};  // namespace v3d::moya::colour
