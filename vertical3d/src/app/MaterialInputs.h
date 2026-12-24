/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/script/Arguments.h>

#include <expected>
#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::editor::app {

/**
 * What a script says of a material's input: which one it is, and what feeds it. A failure's reason
 * does not name the command.
 **/
class MaterialInputs final {
 public:
    using Address = command::Material::Address;

    template <typename T>
    using Read = std::expected<T, v3d::type::Failure>;

    /**
     * @param directory where a relative file is read from
     **/
    MaterialInputs(script::Arguments* arguments, const boost::filesystem::path& directory);

    /**
     * What "node" or "terminal" names, with the input "input" names, which may be left out. With
     * neither it is the surface.
     **/
    [[nodiscard]] Read<Address> address() const;

    /**
     * The constant or the attribute given for an input, by the one argument that suits its type. A
     * colour with no space is linear, with the primaries of an sRGB display.
     **/
    [[nodiscard]] Read<v3d::material::Input> value(const v3d::material::Material& material, const Address& address) const;

    /**
     * The texture given for an input. What is left out is as the input's texture has it, or as a
     * new texture does when the input has none.
     **/
    [[nodiscard]] Read<v3d::material::Input> texture(const v3d::material::Material& material, const Address& address) const;

    /**
     * Whether a material has an input: its definition has it, or it is set.
     **/
    [[nodiscard]] static Read<void> has(const v3d::material::Material& material, const Address& address);

    /**
     * A text given, or an empty one, which is not listed as given.
     **/
    std::string text(const char* name) const;

    /**
     * The file a text names, by its whole path.
     **/
    std::string file(const char* name) const;

 private:
    /**
     * What an input takes: its type, and whether it is one value over the surface.
     **/
    struct Taken final {
        v3d::material::Type type = v3d::material::Type::Float;
        bool uniform = false;

        /**
         * Whether the input can vary over the surface, as a texture or an attribute does.
         **/
        bool varies() const;
    };

    /**
     * What an input of a material takes, or why the material has no such input.
     **/
    [[nodiscard]] static Read<Taken> takenBy(const v3d::material::Material& material, const Address& address);

    /**
     * The choices of a texture that are given by name: its wraps, its filter, its channel and the
     * way its green points.
     **/
    [[nodiscard]] Read<void> choices(v3d::material::Texture* texture) const;

    /**
     * Where a texture lies on the UVs, and the numbers its components are scaled and moved by.
     **/
    void mapping(v3d::material::Texture* texture) const;

    script::Arguments* arguments_;
    boost::filesystem::path directory_;
};

};  // namespace v3d::editor::app
