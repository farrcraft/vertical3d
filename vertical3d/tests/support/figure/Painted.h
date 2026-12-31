/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/image/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/view/figure/Figures.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::test {

/**
 * A document of one figure, made from painted.psd or another file of its size and with a merged
 * picture that is what its layers show. A picture taken through view() has the canvas edge to edge,
 * and SIZE pixels of it a side.
 *
 * The project is in a directory of the temporary directory, whose name has a random part since two
 * suites can run at once. It is removed after the case.
 **/
struct Painted {
    /** How many pixels the canvas has a side. **/
    static constexpr unsigned int SIZE = 48;
    static constexpr float PIXELS_PER_UNIT = 12.0F;

    explicit Painted(const std::string& name = "painted.psd") :
        project(boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_painted_%%%%-%%%%-%%%%")),
        document(boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(), project)),
        figures(boost::make_shared<v3d::editor::view::figure::Figures>([this](const std::string& path) { return v3d::editor::store::fileOf(path, project); },
            [this](const std::string& message) { reports.push_back(message); })) {
        const v3d::editor::document::Outcome made = document->createFigureFrom(file(name).string(), "Figure", PIXELS_PER_UNIT);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        merged = mergedOf(file(name));
    }

    ~Painted() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Painted(const Painted&) = delete;
    Painted& operator=(const Painted&) = delete;

    /**
     * Have the figure's file be another, and read it again.
     **/
    void repaint(const std::string& name) {
        const v3d::editor::command::image::Change::Subject subject{ .scene = document->scene(), .project = document->project(),
            .image = document->scene()->images().front()->name };
        BOOST_REQUIRE(document->moveImage(subject, file(name).string()).has_value());
        const v3d::editor::document::Outcome made = document->readAgain(subject);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        merged = mergedOf(file(name));
    }

    static boost::filesystem::path file(const std::string& name = "painted.psd") {
        return boost::filesystem::path(V3D_PAINTED_DATA) / name;
    }

    /**
     * An orthographic view that the canvas fills.
     **/
    static v3d::type::camera::Profile view() {
        v3d::type::camera::Profile made("view");
        made.orthographic(true);
        made.orthoZoom(static_cast<float>(SIZE) / PIXELS_PER_UNIT / 2.0F);
        made.eye(glm::vec3(0.0F, 0.0F, 5.0F));
        made.lookat(glm::vec3(0.0F));
        made.clipping(glm::vec2(0.1F, 100.0F));
        made.size(glm::uvec2(SIZE, SIZE));
        made.pixelAspect(1.0F);
        return made;
    }

    /**
     * Hold each pixel of a picture taken through view() to the merged one.
     *
     * @param tolerance how far a channel may be from the merged picture's, out of 255
     **/
    void held(const v3d::image::Image& picture, int tolerance) const {
        alike(picture, *merged, tolerance);
    }

    /**
     * Hold each pixel of a picture to that of another of its size.
     *
     * @param tolerance how far a channel may be from the other's, out of 255
     **/
    static void alike(const v3d::image::Image& picture, const v3d::image::Image& wanted, int tolerance) {
        BOOST_REQUIRE_EQUAL(picture.width(), wanted.width());
        BOOST_REQUIRE_EQUAL(picture.height(), wanted.height());
        int furthest = 0;
        std::string where;
        for (int row = 0; row < static_cast<int>(wanted.height()); row++) {
            for (int column = 0; column < static_cast<int>(wanted.width()); column++) {
                const Color expected = colorAt(wanted, row, column);
                const Color given = colorAt(picture, row, column);
                for (std::size_t channel = 0; channel < expected.size(); channel++) {
                    if (const int off = std::abs(expected[channel] - given[channel]); off > furthest) {
                        furthest = off;
                        where = std::to_string(column) + ", " + std::to_string(row);
                    }
                }
            }
        }
        BOOST_CHECK_MESSAGE(furthest <= tolerance, "the pixel at " << where << " is off by " << furthest);
    }

    /**
     * Hold each area of one colour of the merged picture to the mean of a picture there. That is
     * for a renderer whose pixels are noisy. The pixels at the edge of an area are left out, since
     * a renderer that filters an image mixes them.
     *
     * @param count how many colours the merged picture has
     * @param tolerance how far a channel of a mean may be from the area's colour, out of 255
     **/
    void areasHeld(std::size_t count, const v3d::image::Image& picture, double tolerance) const {
        BOOST_REQUIRE_EQUAL(picture.width(), SIZE);
        BOOST_REQUIRE_EQUAL(picture.height(), SIZE);
        struct Area {
            std::array<int, 3> sum{};
            int pixels = 0;
        };
        std::map<Color, Area> areas;
        for (int row = 0; row < SIDE; row++) {
            for (int column = 0; column < SIDE; column++) {
                if (plain(row, column)) {
                    const Color given = colorAt(picture, row, column);
                    Area& area = areas[colorAt(*merged, row, column)];
                    area.pixels++;
                    for (std::size_t channel = 0; channel < given.size(); channel++) {
                        area.sum[channel] += given[channel];
                    }
                }
            }
        }
        BOOST_CHECK_EQUAL(areas.size(), count);
        for (const auto& [color, area] : areas) {
            for (std::size_t channel = 0; channel < color.size(); channel++) {
                const double mean = static_cast<double>(area.sum[channel]) / area.pixels;
                BOOST_CHECK_MESSAGE(std::abs(mean - color[channel]) <= tolerance, "channel " << channel << " of the area of " << color[0] << " " << color[1]
                    << " " << color[2] << ", which has " << area.pixels << " pixels, is " << mean);
            }
        }
    }

    /**
     * The merged picture of a PSD, which ends the file with one channel after another. OpenImageIO
     * opens no file that has a layer without a size, as a group's is.
     *
     * @param side how many pixels the canvas has a side
     **/
    static boost::shared_ptr<v3d::image::Image> mergedOf(const boost::filesystem::path& path, unsigned int side = SIZE) {
        const std::size_t pixels = static_cast<std::size_t>(side) * side;
        constexpr std::size_t channels = 3;
        std::ifstream stream(path.string(), std::ios::binary);
        const std::vector<char> bytes{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
        BOOST_REQUIRE_GT(bytes.size(), pixels * channels);
        const std::size_t start = bytes.size() - (pixels * channels);
        // the two bytes before it say that it is not compressed
        BOOST_REQUIRE(bytes[start - 2] == 0 && bytes[start - 1] == 0);
        const boost::shared_ptr<v3d::image::Image> made = boost::make_shared<v3d::image::Image>(glm::uvec2(side, side), v3d::image::Image::Format::RGB,
            v3d::image::Image::ChannelType::Integer8);
        for (std::size_t each = 0; each < pixels * channels; each++) {
            made->data()[((each % pixels) * channels) + (each / pixels)] = static_cast<std::uint8_t>(bytes[start + each]);
        }
        return made;
    }

    boost::filesystem::path project;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::image::Image> merged;
    std::vector<std::string> reports;   /**< what could not be drawn **/
    boost::shared_ptr<v3d::editor::view::figure::Figures> figures;

 private:
    static constexpr int SIDE = static_cast<int>(SIZE);

    /** The red, the green and the blue of a pixel. **/
    using Color = std::array<int, 3>;

    static Color colorAt(const v3d::image::Image& picture, int row, int column) {
        const std::size_t place = (static_cast<std::size_t>(row) * picture.width()) + static_cast<std::size_t>(column);
        const unsigned char* const pixel = picture.data() + (place * (picture.bpp() / 8U));
        return { pixel[0], pixel[1], pixel[2] };
    }

    /** Whether the pixels round one, and itself, are one colour in the merged picture. **/
    bool plain(int row, int column) const {
        const Color own = colorAt(*merged, row, column);
        for (int up = std::max(row - 1, 0); up <= std::min(row + 1, SIDE - 1); up++) {
            for (int across = std::max(column - 1, 0); across <= std::min(column + 1, SIDE - 1); across++) {
                if (colorAt(*merged, up, across) != own) {
                    return false;
                }
            }
        }
        return true;
    }
};

};  // namespace v3d::editor::test
