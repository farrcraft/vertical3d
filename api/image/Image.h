/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <stdint.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

#include <glm/vec2.hpp>

/**
 * Images in memory: the readers and writers for each format, cropping, comparison, the texture
 * atlas and sprite sheet packing.
 **/
namespace v3d::image {
/**
 * a simple image class. 
 **/
class Image {
 public:
        /**
         * The format of the image (the number of channels)
         *
         * The value is the channel count. Grey is one channel; a texture atlas packed at depth
         * 1 produces it.
         */
        enum class Format : std::uint8_t {
            Grey = 1,
            RGB = 3,
            RGBA = 4
        };

        /**
         * What every channel of an image is stored as, in the machine's byte order. A game's
         * image holds Integer8. An integer channel holds 0 to 1 as 0 to its largest value. A
         * half or a float holds the value itself, which may be above 1 or below 0.
         */
        enum class ChannelType : std::uint8_t {
            Integer8,
            Integer16,
            Half,
            Float
        };

        /**
         * How an image's colour channels stand to its alpha. A straight image keeps each colour
         * whole and its alpha beside it, as a png or a tga file does. A premultiplied image keeps
         * each colour already multiplied by its alpha, so a filter that mixes texels mixes them
         * as they are drawn. An image with no alpha channel is straight.
         */
        enum class Alpha : std::uint8_t {
            Straight,
            Premultiplied
        };

        Image();
        /**
         * An image of 8 bit channels, each zero.
         * @param dimensions image width and height
         * @param bitsPerPixel bits per pixel
         */
        Image(const glm::uvec2& dimensions, uint8_t bitsPerPixel);
        /**
         * An image of any channel type, with each channel zero.
         * @param dimensions image width and height
         * @param format how many channels a pixel has
         * @param type what each channel is stored as
         */
        Image(const glm::uvec2& dimensions, Format format, ChannelType type);
        virtual ~Image();

        /**
         * An image owns its buffer and frees it, so a copy would free it twice. Copying is
         * deleted, not made deep. A consumer holds a boost::shared_ptr<Image>, and crop()
         * copies a rectangle of one image into a new one.
         */
        Image(const Image &) = delete;
        Image & operator=(const Image &) = delete;

        /**
         * Get the image data
         * @return a pointer to the first byte of the image data, whatever the channel type
         */
        unsigned char * data();
        const unsigned char * data() const;

        /**
         * The channels in order, row by row from the top. The value type is std::uint8_t for
         * Integer8, std::uint16_t for Integer16 and Half, and float for Float. A half is given
         * as its bits, which glm::unpackHalf1x16 turns into a float.
         *
         * @return the channels, or an empty span when the image's channels are not that wide
         */
        template <typename Value>
        std::span<Value> values() {
            static_assert(HOLDS<Value>, "a channel is a std::uint8_t, a std::uint16_t or a float");
            if (sizeof(Value) != channelBytes()) {
                return {};
            }
            return {reinterpret_cast<Value*>(data_), size() / sizeof(Value)};
        }
        template <typename Value>
        std::span<const Value> values() const {
            static_assert(HOLDS<Value>, "a channel is a std::uint8_t, a std::uint16_t or a float");
            if (sizeof(Value) != channelBytes()) {
                return {};
            }
            return {reinterpret_cast<const Value*>(data_), size() / sizeof(Value)};
        }

        /**
         * Get the number of bits per pixel in the image, over all its channels. Two formats can
         * share a number: RGBA of 8 bits and grey of a float are both 32.
         * @return number of bits per pixel
         */
        uint8_t bpp() const;
        /**
         * Get the image width
         * @return the image width
         */
        uint32_t width() const;
        /**
         * Get the image height
         * @return the image height
         */
        uint32_t height() const;

        Format format() const;

        ChannelType channelType() const;

        /**
         * @return how many bytes one channel takes: 1, 2 or 4
         */
        std::size_t channelBytes() const;

        /**
         * @return how many bytes the image's data takes
         */
        std::size_t size() const;

        /**
         * @return whether the colour channels are multiplied by the alpha. Nothing reads it from a
         *         file, so an image is straight until it is marked
         */
        Alpha alpha() const;

        /**
         * Mark how the colour channels stand to the alpha, without changing a byte. premultiply()
         * changes the bytes and marks them.
         */
        void alpha(Alpha mark);

        /**
         * One byte of the data. A byte is a channel only when the channels are of 8 bits, and
         * values() gives the channels of any other type.
         */
        unsigned char & operator[] (unsigned int index);
        unsigned char operator[] (unsigned int index) const;

 private:
    /** Whether a channel of some type is read as this one. **/
    template <typename Value>
    static constexpr bool HOLDS = std::is_same_v<Value, std::uint8_t> || std::is_same_v<Value, std::uint16_t> || std::is_same_v<Value, float>;

    /**
     * Make the buffer the size and depth call for, zeroed.
     **/
    void allocate();

    /**
     * @return the format of that many bits per pixel, or RGB for a depth no format describes.
     *         RGB is then a defined value but not necessarily a correct one, so a writer checks
     *         the format it receives rather than assuming one
     **/
    static Image::Format formatOf(uint8_t bpp);

        unsigned char * data_;
        uint8_t bpp_;  // over all the channels, at most 128
        uint32_t width_;
        uint32_t height_;
        // every constructor also sets this. formatOf() gives RGB for a depth no format
        // describes, so the value is always one of the three
        Format format_ = Format::RGB;
        ChannelType type_ = ChannelType::Integer8;
        Alpha alpha_ = Alpha::Straight;
};

};  // namespace v3d::image
