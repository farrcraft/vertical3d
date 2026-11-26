/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ThemeReader.h"

#include <api/asset/Json.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/ui/style/Button.h>
#include <api/ui/style/Property.h>
#include <api/ui/style/Selector.h>
#include <api/ui/style/Style.h>
#include <api/ui/style/Theme.h>
#include <api/ui/style/property/Color.h>
#include <api/ui/style/property/Image.h>
#include <api/ui/style/property/Number.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Members.h"

#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/value.hpp>
#include <boost/make_shared.hpp>
#include <glm/vec4.hpp>

namespace v3d::ui::loader {

ThemeReader::ThemeReader(const boost::shared_ptr<v3d::log::Logger>& logger) : logger_(logger) {
}

std::expected<void, v3d::type::Failure> ThemeReader::read(const boost::json::object& doc) {
    const std::expected<const boost::json::array*, v3d::type::Failure> themes = requiredArray(doc, "themes", "a ui document");
    if (!themes) {
        return std::unexpected(themes.error());
    }
    for (const boost::json::value& item : **themes) {
        const std::expected<const boost::json::object*, v3d::type::Failure> theme = requiredObject(item, "the themes");
        if (!theme) {
            return std::unexpected(theme.error());
        }
        if (std::expected<void, v3d::type::Failure> read = readTheme(**theme); !read) {
            return read;
        }
    }

    if (const std::optional<std::string> named = optionalString(*logger_, doc, "theme")) {
        active_ = *named;
        // Interface makes the named theme active. It is checked here, so that a document naming
        // a theme it does not carry is refused, not half loaded
        const bool known = std::any_of(themes_.begin(), themes_.end(),
            [this](const boost::shared_ptr<style::Theme>& theme) { return theme->name() == active_; });
        if (!known) {
            return v3d::type::fail("the document makes the theme \"" + active_ + "\" active, and holds no theme of that name");
        }
    }
    return {};
}

std::vector<boost::shared_ptr<style::Theme>>& ThemeReader::themes() noexcept {
    return themes_;
}

const std::string& ThemeReader::active() const noexcept {
    return active_;
}

std::expected<void, v3d::type::Failure> ThemeReader::readTheme(const boost::json::object& entry) {
    const std::expected<std::string, v3d::type::Failure> named = requiredString(entry, "name", "a theme");
    if (!named) {
        return std::unexpected(named.error());
    }
    const boost::shared_ptr<style::Theme> theme = boost::make_shared<style::Theme>(*named);

    // a theme with no styles in it is legal and draws in the defaults
    if (const boost::json::array* styles = optionalArray(*logger_, entry, "styles")) {
        for (const boost::json::value& item : *styles) {
            const std::expected<const boost::json::object*, v3d::type::Failure> style = requiredObject(item, "its styles");
            const std::expected<void, v3d::type::Failure> read = style ? readStyle(**style, theme) : std::unexpected(style.error());
            if (!read) {
                return within("the theme \"" + *named + "\"", read.error());
            }
        }
    }

    themes_.push_back(theme);
    return {};
}

std::expected<void, v3d::type::Failure> ThemeReader::readStyle(const boost::json::object& entry,
    const boost::shared_ptr<style::Theme>& theme) {
    const std::expected<std::string, v3d::type::Failure> className = requiredString(entry, "class", "a style");
    if (!className) {
        return std::unexpected(className.error());
    }
    const std::expected<std::string, v3d::type::Failure> styleName = requiredString(entry, "name", "a style");
    if (!styleName) {
        return std::unexpected(styleName.error());
    }

    boost::shared_ptr<style::Style> target;
    if (*className == "button") {
        // a button is drawn differently in each of its states, so its styles are told apart
        // by the state as well as by the name. "disabled" and "inactive" both name the look
        // of a component that is not enabled
        const style::Button::State state = optionalChoice(*logger_, entry, "state", {
            { "normal", style::Button::State::Normal },
            { "hover", style::Button::State::Hover },
            { "press", style::Button::State::Press },
            { "disabled", style::Button::State::Disabled },
            { "inactive", style::Button::State::Disabled } }, style::Button::State::Normal);
        target = boost::make_shared<style::Button>(*styleName, state);
    } else {
        target = boost::make_shared<style::Style>(style::Selector{.name = *styleName, .className = *className});
    }

    if (const std::expected<void, v3d::type::Failure> read = readProperties(entry, target); !read) {
        return within("the style \"" + *styleName + "\"", read.error());
    }
    theme->addStyle(target);
    return {};
}

std::expected<void, v3d::type::Failure> ThemeReader::readProperties(const boost::json::object& entry,
    const boost::shared_ptr<style::Style>& target) {
    // each array holds one property class, so the array a property is written in, not a
    // field on the property, decides what it is read as
    static const char* const sections[] = { "colors", "numbers", "images" };

    for (const char* const section : sections) {
        const boost::json::array* properties = optionalArray(*logger_, entry, section);
        if (properties == nullptr) {
            continue;
        }
        for (const boost::json::value& item : *properties) {
            const std::expected<const boost::json::object*, v3d::type::Failure> property = requiredObject(item, "its properties");
            if (!property) {
                return std::unexpected(property.error());
            }
            const std::expected<std::string, v3d::type::Failure> name = requiredString(**property, "name", "a style property");
            if (!name) {
                return std::unexpected(name.error());
            }
            std::string propertyClass;
            const std::expected<boost::shared_ptr<style::Property>, v3d::type::Failure> loaded =
                readProperty(section, **property, *name, &propertyClass);
            if (!loaded) {
                return std::unexpected(loaded.error());
            }
            target->addProperty(*loaded, propertyClass);
        }
    }
    return {};
}

std::expected<boost::shared_ptr<style::Property>, v3d::type::Failure> ThemeReader::readProperty(const std::string& section,
    const boost::json::object& property, const std::string& name, std::string* propertyClass) {
    if (section == "colors") {
        const std::optional<glm::vec4> value = colour(property);
        if (!value) {
            return v3d::type::fail("the colour \"" + name + "\" needs a value of four numbers");
        }
        *propertyClass = "color";
        return boost::make_shared<style::property::Color>(name, *value);
    }
    if (section == "numbers") {
        const std::optional<double> value = v3d::asset::readNumber(property, "value");
        if (!value) {
            return v3d::type::fail("the number \"" + name + "\" needs a value that is a number");
        }
        *propertyClass = "number";
        return boost::make_shared<style::property::Number>(name, static_cast<float>(*value));
    }
    const std::expected<std::string, v3d::type::Failure> source = requiredString(property, "source", "the image \"" + name + "\"");
    if (!source) {
        return std::unexpected(source.error());
    }
    *propertyClass = "image";
    return boost::make_shared<style::property::Image>(style::property::Image::Named{.name = name, .source = *source});
}

std::optional<glm::vec4> ThemeReader::colour(const boost::json::object& property) {
    const boost::json::array* values = v3d::asset::readArray(property, "value");
    if (values == nullptr || values->size() != 4) {
        return std::nullopt;
    }
    glm::vec4 result(0.0F);
    for (std::size_t index = 0; index < values->size(); index++) {
        const boost::json::value& value = (*values)[index];
        if (!value.is_number()) {
            return std::nullopt;
        }
        result[static_cast<glm::vec4::length_type>(index)] = static_cast<float>(value.to_number<double>());
    }
    return result;
}

};  // namespace v3d::ui::loader
