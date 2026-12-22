/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/internal/Names.h>

#include <api/material/Input.h>
#include <api/material/Texture.h>
#include <api/material/textures/Preset.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace v3d::material::textures::internal {

namespace {

/** The words that name a normal map's convention. **/
constexpr std::array<std::pair<std::string_view, Texture::Green>, 5> CONVENTIONS { {
    { "dx", Texture::Green::Down },
    { "directx", Texture::Green::Down },
    { "gl", Texture::Green::Up },
    { "ogl", Texture::Green::Up },
    { "opengl", Texture::Green::Up },
} };

};  // namespace

std::string lowered(std::string_view text) {
    std::string made(text);
    std::ranges::transform(made, made.begin(), [](char letter) { return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter; });
    return made;
}

std::string replaced(std::string name, std::string_view what, const std::string& with) {
    for (std::size_t at = name.find(what); at != std::string::npos; at = name.find(what, at + with.size())) {
        name.replace(at, what.size(), with);
    }
    return name;
}

std::string fileNameOf(const Preset& preset, const Preset::Image& image, const std::string& set, int tile) {
    std::string name = replaced(tile == 0 ? preset.file : preset.tiled, SET, set);
    name = replaced(name, IMAGE, image.name);
    return replaced(name, UDIM, std::to_string(tile)) + "." + preset.type;
}

Names::Names(const Preset& preset) {
    for (std::size_t index = 0; index < preset.images.size(); index++) {
        const Preset::Image& image = preset.images[index];
        const bool normal = std::ranges::any_of(image.channels, [](const Preset::Channel& channel) { return isNormal(channel.input); });
        normals_.push_back(normal);
        std::vector<std::string> names = image.tags;
        names.push_back(image.name);
        for (const std::string& name : names) {
            std::string tag;
            for (const Word& word : wordsOf(name)) {
                tag += word.text;
            }
            if (tag.empty()) {
                continue;
            }
            // the first image to have a tag keeps it
            tags_.try_emplace(tag, Tag { .image = index });
            if (normal) {
                for (const auto& [word, green] : CONVENTIONS) {
                    tags_.try_emplace(tag + std::string(word), Tag { .image = index, .green = green });
                }
            }
        }
    }
}

std::vector<Names::Word> Names::wordsOf(std::string_view name) {
    std::vector<Word> words;
    std::size_t at = name.find_first_not_of(PARTING);
    while (at != std::string_view::npos) {
        const std::size_t end = std::min(name.find_first_of(PARTING, at), name.size());
        words.push_back({ .text = lowered(name.substr(at, end - at)), .at = at });
        at = name.find_first_not_of(PARTING, end);
    }
    return words;
}

std::optional<int> Names::tileOf(const std::string& word) {
    int number = 0;
    const char* const end = word.data() + word.size();
    const auto [read, error] = std::from_chars(word.data(), end, number);
    if (error != std::errc() || read != end || number < FIRST_TILE || number > LAST_TILE) {
        return std::nullopt;
    }
    return number;
}

std::optional<Texture::Green> Names::greenOf(std::string_view word) {
    const auto found = std::ranges::find(CONVENTIONS, word, &std::pair<std::string_view, Texture::Green>::first);
    return found == CONVENTIONS.end() ? std::nullopt : std::optional(found->second);
}

std::optional<Names::Place> Names::place(const std::string& filename) const {
    const std::string stem = filename.substr(0, filename.rfind('.'));
    std::vector<Word> words = wordsOf(stem);
    Place place { .pattern = filename };

    const auto tile = std::ranges::find_if(std::views::reverse(words), [](const Word& word) { return tileOf(word.text).has_value(); });
    if (tile != words.rend()) {
        place.tile = tileOf(tile->text);
        place.pattern.replace(tile->at, tile->text.size(), UDIM);
        words.erase(std::next(tile).base());
    }

    const std::optional<Run> run = imageIn(words);
    if (!run) {
        return std::nullopt;
    }
    place.image = run->tag.image;
    place.green = run->tag.green;
    for (std::size_t word = 0; word < words.size(); word++) {
        if (word >= run->start && word < run->end) {
            continue;
        }
        if (const std::optional<Texture::Green> green = greenOf(words[word].text)) {
            place.green = place.green ? place.green : green;
            continue;
        }
        place.set += (place.set.empty() ? "" : "_") + stem.substr(words[word].at, words[word].text.size());
    }
    if (!normals_[place.image]) {
        place.green.reset();
    }
    return place;
}

std::optional<Names::Run> Names::imageIn(const std::vector<Word>& words) const {
    for (std::size_t end = words.size(); end > 0; end--) {
        for (std::size_t start = 0; start < end; start++) {
            std::string text;
            for (std::size_t word = start; word < end; word++) {
                text += words[word].text;
            }
            if (const auto found = tags_.find(text); found != tags_.end()) {
                return Run { .start = start, .end = end, .tag = found->second };
            }
        }
    }
    return std::nullopt;
}

};  // namespace v3d::material::textures::internal
