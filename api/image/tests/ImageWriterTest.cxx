/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Compare.h>
#include <api/image/Factory.h>
#include <api/image/File.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/image/Writer.h>

// jpeglib.h names FILE in its stdio helpers without including stdio itself
#include <stdio.h>
#include <jpeglib.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <type_traits>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>
#include <boost/filesystem/operations.hpp>

namespace {
/**
 * Writes land in a directory of their own beside the executable, created here rather
 * than committed, so a run never depends on what the last one left behind.
 **/
struct OutputDirectory {
    OutputDirectory() {
        boost::filesystem::create_directory("data_out");
    }
};

/**
 * Encode an image in the format its file name names, and write it there.
 **/
bool write(v3d::image::Factory* factory, const std::string& filename, const boost::shared_ptr<v3d::image::Image>& image) {
    const v3d::image::Encoded encoded = factory->encode(image, v3d::image::Factory::kind(filename));
    if (!encoded) {
        return false;
    }
    std::ofstream file(filename, std::ios::binary);
    file.write(encoded->data(), static_cast<std::streamsize>(encoded->size()));
    return static_cast<bool>(file);
}

BOOST_FIXTURE_TEST_CASE(imagewriter_test, OutputDirectory) {
    const boost::shared_ptr<v3d::image::Image> img24 = boost::make_shared<v3d::image::Image>(glm::uvec2(2, 2), 24);
    for (unsigned int pixel = 0; pixel < 4; ++pixel) {
        (*img24)[(pixel * 3) + 0] = 0;
        (*img24)[(pixel * 3) + 1] = 0;
        (*img24)[(pixel * 3) + 2] = 0xff;
    }

    v3d::image::Factory factory;

    // each lossless format round trips exactly
    const char* lossless[] = { "data_out/test_write.bmp", "data_out/test_write.tga", "data_out/test_write.png" };
    for (const char* filename : lossless) {
        BOOST_TEST_CONTEXT(filename) {
            BOOST_CHECK_EQUAL(write(&factory, filename, img24), true);

            const boost::shared_ptr<v3d::image::Image> image = factory.read(filename).value_or(nullptr);
            BOOST_REQUIRE(image != nullptr);
            BOOST_CHECK_EQUAL(image->width(), 2U);
            BOOST_CHECK_EQUAL(image->height(), 2U);
            BOOST_CHECK_EQUAL(image->bpp(), 24U);
            BOOST_CHECK_EQUAL((*image)[0], 0);
            BOOST_CHECK_EQUAL((*image)[1], 0);
            BOOST_CHECK_EQUAL((*image)[2], 0xff);
        }
    }

    // jpeg is lossy, so the blue comes back a shade off
    const std::string jpgFilename("data_out/test_write.jpg");
    BOOST_CHECK_EQUAL(write(&factory, jpgFilename, img24), true);
    const boost::shared_ptr<v3d::image::Image> imageJpg = factory.read(jpgFilename).value_or(nullptr);
    BOOST_REQUIRE(imageJpg != nullptr);
    BOOST_CHECK_EQUAL(imageJpg->width(), 2U);
    BOOST_CHECK_EQUAL(imageJpg->height(), 2U);
    BOOST_CHECK_EQUAL(imageJpg->bpp(), 24U);
    BOOST_CHECK_EQUAL((*imageJpg)[0], 0);
    BOOST_CHECK_EQUAL((*imageJpg)[1], 0);
    BOOST_CHECK_GE((*imageJpg)[2], 0xfd);

    // an extension with no writer bound to it is refused rather than guessed at
    BOOST_CHECK(!factory.encode(img24, "qwe"));
}

/**
 * Which way up an image is, once it has been through a writer and a reader.
 *
 * v3d::image::Image holds its rows top down: row 0 is the top of the picture. A format stored
 * bottom up is flipped by both its reader and its writer, so that each agrees with Image and
 * not only with the other. The two rows differ in colour, because a flip leaves an image of
 * one colour unchanged.
 **/
BOOST_FIXTURE_TEST_CASE(imagewriter_orientation_test, OutputDirectory) {
    // two rows of one pixel: red on top, green below
    const boost::shared_ptr<v3d::image::Image> image = boost::make_shared<v3d::image::Image>(glm::uvec2(1, 2), 24);
    (*image)[0] = 0xff; (*image)[1] = 0; (*image)[2] = 0;
    (*image)[3] = 0; (*image)[4] = 0xff; (*image)[5] = 0;

    v3d::image::Factory factory;

    const char* lossless[] = { "data_out/test_orientation.tga", "data_out/test_orientation.png",
        "data_out/test_orientation.bmp" };
    for (const char* filename : lossless) {
        BOOST_TEST_CONTEXT(filename) {
            BOOST_REQUIRE_EQUAL(write(&factory, filename, image), true);

            const boost::shared_ptr<v3d::image::Image> read = factory.read(filename).value_or(nullptr);
            BOOST_REQUIRE(read != nullptr);
            BOOST_REQUIRE_EQUAL(read->height(), 2U);
            // the top row is still the red one
            BOOST_CHECK_EQUAL((*read)[0], 0xff);
            BOOST_CHECK_EQUAL((*read)[1], 0);
            BOOST_CHECK_EQUAL((*read)[4], 0xff);
        }
    }
}

/**
 * The jpeg reader and writer are each checked against libjpeg directly, not against each
 * other.
 *
 * A round trip cannot see an orientation fault, because a writer and a reader that both
 * reverse their rows return the image they were given. The test decodes the writer's file
 * with libjpeg, and gives the reader a file encoded with libjpeg.
 *
 * The image is two bands, not two rows. jpeg is lossy and its 8x8 blocks blur across a
 * boundary, so a band over each half of an 8 row image keeps the first and last scanlines
 * clear.
 **/
BOOST_FIXTURE_TEST_CASE(imagewriter_jpeg_orientation_test, OutputDirectory) {
    const unsigned int side = 8;
    const boost::shared_ptr<v3d::image::Image> image =
        boost::make_shared<v3d::image::Image>(glm::uvec2(side, side), 24);
    for (unsigned int row = 0; row < side; ++row) {
        for (unsigned int column = 0; column < side; ++column) {
            const unsigned int pixel = ((row * side) + column) * 3;
            // red over the top half, green over the bottom
            (*image)[pixel + 0] = static_cast<unsigned char>(row < side / 2 ? 0xff : 0);
            (*image)[pixel + 1] = static_cast<unsigned char>(row < side / 2 ? 0 : 0xff);
            (*image)[pixel + 2] = 0;
        }
    }

    v3d::image::Factory factory;

    const char* written = "data_out/test_orientation_written.jpg";
    BOOST_REQUIRE_EQUAL(write(&factory, written, image), true);

    // what the writer put in the file: scanline 0 has to be the red band
    {
        FILE* fp = v3d::image::openFile(written, "rb");
        BOOST_REQUIRE(fp != nullptr);
        jpeg_decompress_struct cinfo;
        jpeg_error_mgr jerr;
        cinfo.err = jpeg_std_error(&jerr);
        jpeg_create_decompress(&cinfo);
        jpeg_stdio_src(&cinfo, fp);
        jpeg_read_header(&cinfo, TRUE);
        jpeg_start_decompress(&cinfo);

        std::vector<unsigned char> scanline(static_cast<size_t>(cinfo.output_width) * cinfo.output_components);
        unsigned char* rows[1] = { scanline.data() };
        jpeg_read_scanlines(&cinfo, rows, 1);
        BOOST_CHECK_GT(scanline[0], scanline[1]);

        while (cinfo.output_scanline < cinfo.output_height) {
            jpeg_read_scanlines(&cinfo, rows, 1);
        }
        // and the last one the green band
        BOOST_CHECK_GT(scanline[1], scanline[0]);

        jpeg_finish_decompress(&cinfo);
        jpeg_destroy_decompress(&cinfo);
        fclose(fp);
    }

    // and what the reader makes of a file whose first scanline is red: row 0 of the buffer
    const char* encoded = "data_out/test_orientation_encoded.jpg";
    {
        FILE* fp = v3d::image::openFile(encoded, "wb");
        BOOST_REQUIRE(fp != nullptr);
        jpeg_compress_struct cinfo;
        jpeg_error_mgr jerr;
        cinfo.err = jpeg_std_error(&jerr);
        jpeg_create_compress(&cinfo);
        jpeg_stdio_dest(&cinfo, fp);
        cinfo.image_width = side;
        cinfo.image_height = side;
        cinfo.input_components = 3;
        cinfo.in_color_space = JCS_RGB;
        jpeg_set_defaults(&cinfo);
        jpeg_start_compress(&cinfo, TRUE);

        std::vector<unsigned char> scanline(static_cast<size_t>(side) * 3);
        while (cinfo.next_scanline < cinfo.image_height) {
            const bool top = cinfo.next_scanline < side / 2;
            for (unsigned int column = 0; column < side; ++column) {
                scanline[(column * 3) + 0] = static_cast<unsigned char>(top ? 0xff : 0);
                scanline[(column * 3) + 1] = static_cast<unsigned char>(top ? 0 : 0xff);
                scanline[(column * 3) + 2] = 0;
            }
            unsigned char* rows[1] = { scanline.data() };
            jpeg_write_scanlines(&cinfo, rows, 1);
        }
        jpeg_finish_compress(&cinfo);
        jpeg_destroy_compress(&cinfo);
        fclose(fp);
    }

    const boost::shared_ptr<v3d::image::Image> read = factory.read(encoded).value_or(nullptr);
    BOOST_REQUIRE(read != nullptr);
    BOOST_REQUIRE_EQUAL(read->height(), side);
    // row 0 is the top of the picture, which is the red band
    BOOST_CHECK_GT((*read)[0], (*read)[1]);
    const unsigned int last = (side - 1) * side * 3;
    BOOST_CHECK_GT((*read)[last + 1], (*read)[last]);
}

/**
 * A greyscale jpeg is decoded as RGB.
 *
 * The reader builds a 24 bit Image and copies three bytes a pixel, which is only true of the
 * scanline if the decoder was asked for RGB. Left in its own colour space a greyscale file
 * yields one component per pixel, and the third byte of the last pixel is off the end of the
 * row. The ramp makes that visible. Reading three bytes out of a single component row
 * takes the next two pixels' greys as green and blue, so the channels come apart.
 **/
BOOST_FIXTURE_TEST_CASE(imagereader_greyscale_jpeg_test, OutputDirectory) {
    const unsigned int side = 8;
    const char* greyscale = "data_out/test_greyscale.jpg";
    {
        FILE* fp = v3d::image::openFile(greyscale, "wb");
        BOOST_REQUIRE(fp != nullptr);
        jpeg_compress_struct cinfo;
        jpeg_error_mgr jerr;
        cinfo.err = jpeg_std_error(&jerr);
        jpeg_create_compress(&cinfo);
        jpeg_stdio_dest(&cinfo, fp);
        cinfo.image_width = side;
        cinfo.image_height = side;
        cinfo.input_components = 1;
        cinfo.in_color_space = JCS_GRAYSCALE;
        jpeg_set_defaults(&cinfo);
        // lossless enough that a channel that came from the wrong pixel cannot be mistaken
        // for compression noise
        jpeg_set_quality(&cinfo, 100, TRUE);
        jpeg_start_compress(&cinfo, TRUE);

        std::vector<unsigned char> scanline(side);
        while (cinfo.next_scanline < cinfo.image_height) {
            // a ramp across the row, so neighbouring pixels differ
            for (unsigned int column = 0; column < side; ++column) {
                scanline[column] = static_cast<unsigned char>(column * 0x20);
            }
            unsigned char* rows[1] = { scanline.data() };
            jpeg_write_scanlines(&cinfo, rows, 1);
        }
        jpeg_finish_compress(&cinfo);
        jpeg_destroy_compress(&cinfo);
        fclose(fp);
    }

    v3d::image::Factory factory;

    const boost::shared_ptr<v3d::image::Image> read = factory.read(greyscale).value_or(nullptr);
    BOOST_REQUIRE(read != nullptr);
    BOOST_REQUIRE_EQUAL(read->width(), side);
    BOOST_REQUIRE_EQUAL(read->height(), side);

    // grey replicated into all three channels, for every pixel including the last of a row
    for (unsigned int pixel = 0; pixel < side * side; ++pixel) {
        BOOST_TEST_CONTEXT("pixel " << pixel) {
            BOOST_CHECK_EQUAL((*read)[(pixel * 3) + 0], (*read)[(pixel * 3) + 1]);
            BOOST_CHECK_EQUAL((*read)[(pixel * 3) + 1], (*read)[(pixel * 3) + 2]);
        }
    }
}


/**
 * A one channel image goes out as the grey form of each format that has one, and the picture
 * survives being read back.
 *
 * **What comes back is not always grey, and the formats differ.** The png reader asks libpng
 * for gray_to_rgb, and the bmp reader resolves every index through the palette, so both return
 * RGB. The tga reader builds an image at the file's own depth and returns grey. The test
 * checks each format's result separately, because a caller may depend on it.
 *
 * The values are a ramp, so a stride or a palette index that is out by one shows up as a
 * shifted picture rather than as a plausible wrong colour.
 **/
BOOST_FIXTURE_TEST_CASE(imagewriter_grey_test, OutputDirectory) {
    const unsigned int side = 4;
    const boost::shared_ptr<v3d::image::Image> grey =
        boost::make_shared<v3d::image::Image>(glm::uvec2(side, side), 8);
    BOOST_REQUIRE((grey->format() == v3d::image::Image::Format::Grey));
    for (unsigned int i = 0; i < side * side; ++i) {
        (*grey)[i] = static_cast<unsigned char>(i * 16);
    }

    v3d::image::Factory factory;

    struct Expectation {
        const char* name;
        v3d::image::Image::Format format;
    };
    const Expectation lossless[] = {
        { "data_out/grey.png", v3d::image::Image::Format::RGB },
        { "data_out/grey.bmp", v3d::image::Image::Format::RGB },
        { "data_out/grey.tga", v3d::image::Image::Format::Grey }
    };

    for (const Expectation& expected : lossless) {
        BOOST_REQUIRE_EQUAL(write(&factory, expected.name, grey), true);

        const boost::shared_ptr<v3d::image::Image> back = factory.read(expected.name).value_or(nullptr);
        BOOST_REQUIRE(back);
        BOOST_CHECK_EQUAL(back->width(), side);
        BOOST_CHECK_EQUAL(back->height(), side);
        BOOST_CHECK((back->format() == expected.format));

        // every colour channel of a grey pixel is that grey, whether there is one of them
        // or three
        const unsigned int channels = static_cast<unsigned int>(back->format());
        for (unsigned int pixel = 0; pixel < side * side; ++pixel) {
            for (unsigned int channel = 0; channel < channels && channel < 3; ++channel) {
                BOOST_CHECK_EQUAL(static_cast<int>((*back)[(pixel * channels) + channel]),
                    static_cast<int>((*grey)[pixel]));
            }
        }
    }

    // jpeg is lossy, so this says the grey was encoded and decodes to the right shape rather
    // than to the right bytes
    BOOST_REQUIRE_EQUAL(write(&factory, "data_out/grey.jpg", grey), true);
    const boost::shared_ptr<v3d::image::Image> decoded = factory.read("data_out/grey.jpg").value_or(nullptr);
    BOOST_REQUIRE(decoded);
    BOOST_CHECK_EQUAL(decoded->width(), side);
    BOOST_CHECK_EQUAL(decoded->height(), side);
}

BOOST_FIXTURE_TEST_CASE(imagewriter_jpeg_takes_any_spelling_and_drops_alpha, OutputDirectory) {
    v3d::image::Factory factory;

    // red at half opacity: a jpeg has nowhere to put the alpha, and libjpeg's default
    // handler would end the process rather than refuse four components under JCS_RGB
    const boost::shared_ptr<v3d::image::Image> rgba = boost::make_shared<v3d::image::Image>(glm::uvec2(2, 2), 32);
    for (unsigned int pixel = 0; pixel < 4; ++pixel) {
        (*rgba)[(pixel * 4) + 0] = 0xff;
        (*rgba)[(pixel * 4) + 1] = 0;
        (*rgba)[(pixel * 4) + 2] = 0;
        (*rgba)[(pixel * 4) + 3] = 0x80;
    }

    const char* names[] = { "data_out/test_rgba.jpg", "data_out/test_rgba.JPEG" };
    for (const char* filename : names) {
        BOOST_TEST_CONTEXT(filename) {
            BOOST_REQUIRE_EQUAL(write(&factory, filename, rgba), true);
            const boost::shared_ptr<v3d::image::Image> read = factory.read(filename).value_or(nullptr);
            BOOST_REQUIRE(read != nullptr);
            BOOST_CHECK_EQUAL(read->bpp(), 24U);
            BOOST_CHECK_GE((*read)[0], 0xfd);
            BOOST_CHECK_LE((*read)[1], 2);
            BOOST_CHECK_LE((*read)[2], 2);
        }
    }
}

/**
 * A 32 bit image keeps its alpha through a TGA, which stores BGRA: the colour channels are
 * reordered and the alpha is carried across rather than left as the zero a fresh buffer holds.
 **/
BOOST_FIXTURE_TEST_CASE(imagewriter_tga_alpha_test, OutputDirectory) {
    const boost::shared_ptr<v3d::image::Image> img32 = boost::make_shared<v3d::image::Image>(glm::uvec2(2, 1), 32);
    for (unsigned int pixel = 0; pixel < 2; ++pixel) {
        (*img32)[(pixel * 4) + 0] = 0x10;
        (*img32)[(pixel * 4) + 1] = 0x20;
        (*img32)[(pixel * 4) + 2] = 0x30;
        (*img32)[(pixel * 4) + 3] = 0x80;
    }
    v3d::image::Factory factory;
    BOOST_REQUIRE(write(&factory, "data_out/alpha.tga", img32));

    const boost::shared_ptr<v3d::image::Image> image = factory.read("data_out/alpha.tga").value_or(nullptr);
    BOOST_REQUIRE(image != nullptr);
    BOOST_REQUIRE_EQUAL(image->bpp(), 32U);
    BOOST_CHECK_EQUAL((*image)[0], 0x10);
    BOOST_CHECK_EQUAL((*image)[2], 0x30);
    BOOST_CHECK_EQUAL((*image)[3], 0x80);
    BOOST_CHECK_EQUAL((*image)[7], 0x80);
}

/**
 * A picture wider than a TGA header can describe does not encode, rather than encoding with
 * its width cut to 16 bits.
 **/
BOOST_AUTO_TEST_CASE(imagewriter_tga_too_wide_does_not_encode_test) {
    v3d::image::Factory factory;

    // one row of one byte a pixel, so the picture is wide and still costs only 64 KiB
    const boost::shared_ptr<v3d::image::Image> wide = boost::make_shared<v3d::image::Image>(glm::uvec2(65536, 1), 8);
    BOOST_CHECK(!factory.encode(wide, "tga"));
    const boost::shared_ptr<v3d::image::Image> small = boost::make_shared<v3d::image::Image>(glm::uvec2(2, 1), 8);
    BOOST_CHECK(factory.encode(small, "tga"));
}

/**
 * A TGA 2.0 footer is 26 bytes: two 4-byte offsets, which a writer with no extension or
 * developer area leaves zero, the 16-byte signature, a '.' and a terminating zero. A 2 by 1 grey
 * picture is an 18-byte header, 2 bytes of pixels and the footer.
 **/
BOOST_FIXTURE_TEST_CASE(imagewriter_tga_footer_test, OutputDirectory) {
    const boost::shared_ptr<v3d::image::Image> grey = boost::make_shared<v3d::image::Image>(glm::uvec2(2, 1), 8);
    v3d::image::Factory factory;
    BOOST_REQUIRE(write(&factory, "data_out/footer.tga", grey));

    std::ifstream file("data_out/footer.tga", std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    BOOST_REQUIRE_EQUAL(bytes.size(), 18U + 2U + 26U);
    const std::vector<char> footer(bytes.end() - 26, bytes.end());
    for (std::size_t i = 0; i < 8; i++) {
        BOOST_CHECK_EQUAL(footer[i], 0);
    }
    BOOST_CHECK_EQUAL(std::string(footer.begin() + 8, footer.begin() + 24), "TRUEVISION-XFILE");
    BOOST_CHECK_EQUAL(footer[24], '.');
    BOOST_CHECK_EQUAL(footer[25], 0);
}

/**
 * A picture libpng refuses is reported as a failed encode, and the process carries on. libpng
 * refuses a width above its limit of a million pixels in png_set_IHDR, through png_error.
 **/
BOOST_FIXTURE_TEST_CASE(imagewriter_png_error_is_a_failed_encode_test, OutputDirectory) {
    // one row of one byte a pixel, so the picture is wide and still costs only 2 MB
    const boost::shared_ptr<v3d::image::Image> wide = boost::make_shared<v3d::image::Image>(glm::uvec2(2000000, 1), 8);
    v3d::image::Factory factory;
    BOOST_CHECK(!factory.encode(wide, "png"));
}

/**
 * Every format encodes to bytes that its reader decodes from memory, with no file between
 * them. The picture varies from pixel to pixel, so its jpeg is larger than the chunk the jpeg
 * writer fills at a time.
 **/
BOOST_AUTO_TEST_CASE(imagewriter_encodes_to_bytes_test) {
    const unsigned int side = 128;
    const boost::shared_ptr<v3d::image::Image> image = boost::make_shared<v3d::image::Image>(glm::uvec2(side, side), 24);
    for (unsigned int index = 0; index < side * side * 3; ++index) {
        (*image)[index] = static_cast<unsigned char>((index * 2654435761U) >> 24U);
    }

    v3d::image::Factory factory;
    for (const char* kind : {"png", "jpg", "tga", "bmp"}) {
        BOOST_TEST_CONTEXT(kind) {
            const v3d::image::Encoded encoded = factory.encode(image, kind);
            BOOST_REQUIRE(encoded);
            const boost::shared_ptr<v3d::image::Image> decoded = encoded
                ? factory.read(reinterpret_cast<const unsigned char*>(encoded->data()), encoded->size(), kind).value_or(nullptr)
                : boost::shared_ptr<v3d::image::Image>();
            BOOST_REQUIRE(decoded != nullptr);
            BOOST_CHECK_EQUAL(decoded->width(), side);
            BOOST_CHECK_EQUAL(decoded->height(), side);
        }
    }
    BOOST_CHECK_GT(factory.encode(image, "jpg").value_or(std::string()).size(), 4096U);
}

/** A png keeps 16 bits a channel, and its reader gives back every channel as it was. **/
BOOST_AUTO_TEST_CASE(imagewriter_png_keeps_16_bits_test) {
    using v3d::image::Image;
    v3d::image::Factory factory(v3d::image::Reader::Depth::Stored);
    for (const Image::Format format : { Image::Format::RGB, Image::Format::RGBA }) {
        const boost::shared_ptr<Image> image = boost::make_shared<Image>(glm::uvec2(5, 3), format, Image::ChannelType::Integer16);
        std::uint32_t next = 0;
        for (std::uint16_t& channel : image->values<std::uint16_t>()) {
            channel = static_cast<std::uint16_t>(next * 40503U);
            ++next;
        }
        const v3d::image::Encoded encoded = factory.encode(image, "png");
        BOOST_REQUIRE(encoded);
        const boost::shared_ptr<Image> back =
            factory.read(reinterpret_cast<const unsigned char*>(encoded->data()), encoded->size(), "png").value_or(nullptr);
        BOOST_REQUIRE(back);
        const v3d::image::Difference difference = v3d::image::compare(*image, *back, 0);
        BOOST_CHECK_MESSAGE(difference.match, difference.description());
    }
}

/** A format is not given channels it cannot hold, and the encode says so. **/
BOOST_AUTO_TEST_CASE(imagewriter_refuses_channels_a_format_lacks_test) {
    using v3d::image::Image;
    v3d::image::Factory factory;
    const auto made = [](Image::ChannelType type) {
        return boost::make_shared<Image>(glm::uvec2(2, 2), Image::Format::RGB, type);
    };
    for (const char* kind : { "bmp", "tga", "jpg" }) {
        BOOST_TEST_CONTEXT(kind) {
            BOOST_CHECK(factory.encode(made(Image::ChannelType::Integer8), kind).has_value());
            BOOST_CHECK(!factory.encode(made(Image::ChannelType::Integer16), kind).has_value());
            BOOST_CHECK(!factory.encode(made(Image::ChannelType::Float), kind).has_value());
        }
    }
    BOOST_CHECK(!factory.encode(made(Image::ChannelType::Half), "png").has_value());
    BOOST_CHECK(!factory.encode(made(Image::ChannelType::Float), "png").has_value());
}

/**
 * The base writer cannot be made, so a format cannot be registered that writes nothing and
 * reports success.
 **/
BOOST_AUTO_TEST_CASE(imagewriter_the_base_writer_is_abstract_test) {
    BOOST_TEST(std::is_abstract_v<v3d::image::Writer>);
}

};  // namespace
