/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/Texture.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/render/DisplayColours.h>

#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "InputEdit.h"

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::shading {

/**
 * The inputs of a material's OpenPBR surface, drawn as rows under a heading for each lobe, and the
 * edits made to them.
 *
 * A number whose range has two ends is a slider, and any other number a field. A colour is a swatch
 * that opens a picker, and a flag a check box. Beside each is a button that chooses a texture for
 * the input, and one that clears the input to its default. An input that a texture feeds shows the
 * file, and under it how the file is read.
 **/
class InputRows final {
 public:
    /**
     * Asks the user for an image.
     * @param current the file the input reads now, or empty for none
     * @param chosen called with the file, once one is chosen
     **/
    using Browse = std::function<void(const boost::filesystem::path& current,
        const std::function<void(const boost::filesystem::path& file)>& chosen)>;

    /**
     * What an operation on the document did, for the editor to log and show.
     **/
    using Report = std::function<void(const document::Outcome& outcome)>;

    /**
     * What the rows act on and draw with.
     **/
    struct Parts final {
        boost::shared_ptr<document::Document> document;
        boost::shared_ptr<render::DisplayColours> colours;
        Report report;
        Browse browse;
        std::function<v3d::ui::Image(const std::string& source)> icons;
    };

    /**
     * The space of a colour that is set on an input that had none: linear, with the primaries of an
     * sRGB display, so the picker's range is what the display can show.
     **/
    static constexpr std::string_view COLOUR_SPACE = "lin_rec709_scene";

    /**
     * The lobes whose rows are shown until the user folds them.
     **/
    static const std::set<std::string>& unfolded();

    explicit InputRows(const Parts& parts);

    /**
     * Draw a material's inputs at the pen, and make the edits asked for. A surface that is not
     * OpenPBR Surface is named, with none of its inputs.
     *
     * @param open the lobes whose rows are shown, which a click on a heading changes
     **/
    void draw(v3d::ui::Immediate* ui, const v3d::material::Material& material, std::set<std::string>* open);

    /**
     * Record the edit under way as one change, as when its material stops being shown.
     **/
    void finish();

 private:
    /**
     * One input of the material being drawn, and what feeds it, or null when it is not set.
     **/
    struct Row final {
        v3d::ui::Immediate* ui = nullptr;
        v3d::material::Id material{};
        const v3d::material::Parameter* parameter = nullptr;
        const v3d::material::Input* input = nullptr;

        /**
         * @return what the row is called, without the name of the lobe its heading gives
         **/
        std::string label() const;
        command::Material::Address address() const;
    };

    /**
     * How far a pixel of drag moves a number, as a part of the range an artist usually sets it in.
     **/
    static constexpr float DRAG = 0.005F;

    /**
     * Draw an input's row: its value or what feeds it, then its buttons.
     **/
    void row(const Row& row);

    /**
     * Draw the widget that sets an input's constant.
     **/
    void constant(const Row& row, const v3d::material::Constant& shown);
    void number(const Row& row, float value);
    void colour(const Row& row, const v3d::material::Constant& shown);

    /**
     * Draw how a texture is read: the channel a number takes, the space of a colour, and the way a
     * normal map's green points.
     **/
    void mapping(const Row& row, const v3d::material::Texture& texture);

    /**
     * Draw a list of choices, and make the one chosen the texture's as one change.
     * @param chosen the index of the choice the texture has
     * @param with the texture with the choice of an index
     **/
    void choice(const Row& row, const std::string& label, int chosen, const std::vector<std::string>& names,
        const std::function<v3d::material::Texture(std::size_t index)>& with);

    /**
     * Draw a field that shows a label and what a value is, and holds no value of its own.
     * @return whether it was clicked
     **/
    static bool field(v3d::ui::Immediate* ui, const std::string& label, const std::string& value);

    /**
     * What a field says of an input that no widget sets: the file, the attribute or the pattern
     * that feeds it, or the numbers of a constant.
     **/
    static std::string described(const v3d::material::Input& input);

    /**
     * Ask for an image, and read the input from it as one change. An input that a texture feeds
     * already keeps how it is read.
     **/
    void browse(const Row& row) const;

    /**
     * Set an input or clear it as one change, and say what that did.
     **/
    void set(const Row& row, const std::optional<v3d::material::Input>& input);

    Parts parts_;
    InputEdit edit_;
};

};  // namespace v3d::editor::control::shading
