/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/Blob.h>
#include <vertical3d/src/store/Buffer.h>
#include <vertical3d/src/store/Bytes.h>
#include <vertical3d/src/store/Records.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

/**
 * How each kind of item, and each material, is written as a payload and read back.
 **/
namespace v3d::editor::store::codec {

/**
 * A kind's blobs as a document reads them, by role.
 **/
using Blobs = std::map<std::string, Blob>;

/**
 * The item a codec made from a row, without its id or placement, or why the row is not one.
 **/
using Decoded = std::expected<boost::shared_ptr<scene::item::Item>, v3d::type::Failure>;

/**
 * How a scene document writes and reads one kind of item.
 *
 * What every item has, its id, place, placement, rotation order and parent, is the store's. A
 * codec holds what its kind adds: a JSON payload of fields, blobs for what is too large for one,
 * and references to the document's records. The payload holds every field its version defines
 * and nothing else, so a change to what a kind stores is a new version of the codec. From version
 * 2 every kind's payload also holds the item's rotation order as "order", which the store writes
 * and reads, so a codec never sees it.
 *
 * A codec reads every version of its kind, and writes only its own.
 *
 * Adding a kind of item to a document is writing its codec and returning it from codecOf().
 * codecOf() switches on every kind, so a kind it does not return a codec for does not compile,
 * and codecs() is built from it.
 **/
class Codec {
 public:
    virtual ~Codec() = default;

    /**
     * @return the kind of item the codec writes
     **/
    virtual scene::item::Item::Kind kind() const noexcept = 0;

    /**
     * @return the name the kind's rows carry, such as "mesh"
     **/
    virtual std::string_view name() const noexcept = 0;

    /**
     * @return the version of the payload and the blobs the codec writes. A row stores it
     *         beside them, and a read refuses a row of a later version
     **/
    virtual std::int64_t version() const noexcept = 0;

    /**
     * @return whether a row of the kind can hold blobs, at its version or an earlier one, so a
     *         read has to fetch them
     **/
    virtual bool buffered() const noexcept;

    /**
     * @param records the records the document will hold, which every record the item refers to
     *        is among
     * @return the fields the kind adds, for an item of the codec's kind
     **/
    virtual boost::json::object payload(const scene::item::Item& item, const Records& records) const = 0;

    /**
     * @return the blobs the kind adds at the codec's version, for an item of the codec's kind,
     *         which is none unless the kind is buffered
     **/
    virtual std::vector<Buffer> buffers(const scene::item::Item& item) const;

    /**
     * Make an item from a row's payload and blobs.
     *
     * @param version the version the row was written at, from 1 to the codec's own
     * @param records the records the document holds, which a payload refers to by id
     **/
    [[nodiscard]] virtual Decoded read(std::int64_t version, const boost::json::object& payload, const Blobs& blobs,
        const Records& records) const = 0;
};

/**
 * @return the codec of a kind of item. Every kind has one
 **/
const Codec& codecOf(scene::item::Item::Kind kind);

/**
 * @return the codec of every kind of item a document holds, in the order of the kinds
 **/
const std::vector<const Codec*>& codecs();

/**
 * @return the codec whose rows carry a name, or null when no kind this build reads does
 **/
const Codec* codecNamed(std::string_view name);

};  // namespace v3d::editor::store::codec
