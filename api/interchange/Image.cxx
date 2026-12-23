/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Image.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace v3d::interchange {

namespace {

/**
 * The extension of an image's format by the bytes it starts with, or none for one not known.
 **/
std::string_view extensionOf(std::string_view bytes) {
    using std::string_view_literals::operator""sv;
    if (bytes.starts_with("\x89PNG"sv)) {
        return ".png";
    }
    if (bytes.starts_with("\xFF\xD8\xFF"sv)) {
        return ".jpg";
    }
    if (bytes.starts_with("\x76\x2F\x31\x01"sv)) {
        return ".exr";
    }
    // a RIFF file starts with RIFF, its size and what it holds, each of four bytes
    constexpr std::size_t RIFF_HEADER = 12;
    if (bytes.starts_with("RIFF"sv) && bytes.substr(0, RIFF_HEADER).ends_with("WEBP"sv)) {
        return ".webp";
    }
    if (bytes.starts_with("II*\0"sv) || bytes.starts_with("MM\0*"sv)) {
        return ".tif";
    }
    return {};
}

std::string lowered(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
    return text;
}

};  // namespace

std::string addImage(std::vector<Image>* images, std::string_view name, std::string bytes) {
    std::string stem(name.empty() ? std::string_view("image") : name);
    for (char& character : stem) {
        const auto byte = static_cast<unsigned char>(character);
        const bool held = byte >= 0x80U || std::isalnum(byte) != 0 || character == '-' || character == '_' || character == '.' || character == ' ';
        if (!held) {
            character = '_';
        }
    }
    std::string extension(extensionOf(bytes));
    const std::size_t dot = stem.rfind('.');
    if (dot != std::string::npos && dot > 0) {
        const std::string own = lowered(stem.substr(dot));
        const bool same = own == extension || (extension == ".jpg" && own == ".jpeg") || (extension == ".tif" && own == ".tiff");
        if (extension.empty() || same) {
            extension = stem.substr(dot);
            stem.resize(dot);
        }
    }
    // two names that differ only in case are one file on Windows
    const auto taken = [images](const std::string& file) {
        return std::ranges::any_of(*images, [&file](const Image& image) { return lowered(image.name) == lowered(file); });
    };
    std::string file = stem + extension;
    for (int count = 1; taken(file); count++) {
        file = std::format("{}_{}{}", stem, count, extension);
    }
    images->push_back({ .name = file, .bytes = std::move(bytes) });
    return file;
}

};  // namespace v3d::interchange
