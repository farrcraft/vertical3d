/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <vector>

namespace v3d::animation {

/**
 * One number keyed on frames, which an animator shapes key by key.
 *
 * Each key says how the curve leaves it for the next key. It is held until the next key, drawn
 * as a straight line, or drawn as a cubic. The cubic's slopes at its two ends are the first
 * key's out slope and the second key's in slope. A slope is in value per frame. Before the first
 * key the curve holds the first key's value, and after the last key it holds the last key's.
 *
 * An automatic key has its slopes worked out again whenever the keys change. Its slope is that
 * of the line through the keys either side of it, held to at most three times the slope of the
 * flatter of the two lines from the key to them. It is flat at a peak, a trough, the first key and
 * the last key. A cubic between two automatic keys therefore never passes the value of either, and
 * a key that all but holds its neighbour's value is all but flat.
 **/
class Curve final {
 public:
    enum class Interpolation : std::uint8_t {
        Step,     /**< held until the next key **/
        Linear,   /**< a straight line to the next key **/
        Bezier    /**< a cubic to the next key, by the two keys' slopes **/
    };

    /**
     * A value at a frame, with the slopes the curve arrives and leaves with.
     **/
    struct Key final {
        float frame = 0.0F;
        float value = 0.0F;
        /** How the curve leaves this key for the next one. **/
        Interpolation interpolation = Interpolation::Bezier;
        /** The slope the curve arrives with, from the key before. **/
        float in = 0.0F;
        /** The slope the curve leaves with, toward the key after. **/
        float out = 0.0F;
        /** Whether the slopes are worked out from the neighbours. **/
        bool automatic = true;

        bool operator==(const Key& other) const = default;
    };

    /**
     * The slopes a key arrives and leaves with, in value per frame.
     **/
    struct Slopes final {
        float in = 0.0F;
        float out = 0.0F;
    };

    /**
     * Two frames closer than this are the same frame, so a key set there replaces the key on it.
     **/
    static constexpr float SAME_FRAME = 1e-4F;

    /**
     * A curve with no keys, which is 0 everywhere.
     **/
    Curve();

    /**
     * Whether keys make a curve, for a caller holding keys it did not make, such as a file's.
     *
     * @return nothing, or why not: a key is not finite, or the keys do not rise in frame
     **/
    [[nodiscard]] static std::expected<void, v3d::type::Failure> validate(const std::vector<Key>& keys);

    /**
     * @param keys in rising frame, each finite. The slopes of the automatic ones are worked out
     * @throw std::invalid_argument for keys validate() refuses
     **/
    explicit Curve(const std::vector<Key>& keys);

    /**
     * @return the value at a frame, or 0 when there are no keys. A frame that is not finite reads
     *         as the first key
     **/
    float sample(float frame) const;

    /**
     * Key a value at a frame. A key already on that frame takes the value and keeps its
     * interpolation and slopes. Otherwise a new automatic Bezier key is added in its place.
     **/
    void set(float frame, float value);

    /**
     * @return whether there was a key on that frame to remove
     **/
    bool remove(float frame);

    /**
     * Shift the keys on some frames along by an offset. Each moved key keeps its value, its
     * interpolation and its slopes. A key that stays where it is and lies on a frame a moved
     * key lands on is replaced by the moved one.
     *
     * @return how many keys moved. An offset that is not finite moves none
     **/
    std::size_t shift(const std::vector<float>& frames, float offset);

    /**
     * Give the key on a frame slopes of its own. It stops being automatic, so its slopes are
     * no longer worked out from its neighbours.
     *
     * @return whether there was a key on that frame. Slopes that are not finite change nothing
     **/
    bool slopes(float frame, const Slopes& given);

    bool empty() const noexcept;

    const std::vector<Key>& keys() const noexcept;

    bool operator==(const Curve& other) const = default;

 private:
    /**
     * Work out the slopes of every automatic key from its neighbours.
     **/
    void smooth();

    std::vector<Key> keys_;
};

};  // namespace v3d::animation
