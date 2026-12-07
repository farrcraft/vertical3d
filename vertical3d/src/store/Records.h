/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>

#include <cstddef>
#include <cstdint>
#include <map>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::store {

/**
 * The records a document holds apart from its items, which an item's payload refers to by id.
 *
 * A geometry record is the brep::BRep that one or more mesh items show. A write gives each
 * geometry the scene's mesh items show an id, and a read gives each id the geometry it holds, so
 * every mesh item that refers to one id shows the same BRep.
 **/
class Records final {
 public:
    /**
     * Hold a geometry under an id, which is above zero. A geometry is held under one id.
     **/
    void geometry(std::int64_t id, const boost::shared_ptr<v3d::brep::BRep>& geometry);

    /**
     * @return the geometry held under an id, or an empty pointer when none is
     **/
    boost::shared_ptr<v3d::brep::BRep> geometry(std::int64_t id) const;

    /**
     * @return the id a geometry is held under, or 0 when it is not held
     **/
    std::int64_t idOf(const v3d::brep::BRep& geometry) const;

    /**
     * @return how many geometries are held
     **/
    std::size_t geometries() const noexcept;

 private:
    std::map<std::int64_t, boost::shared_ptr<v3d::brep::BRep>> geometry_;
    std::map<const v3d::brep::BRep*, std::int64_t> ids_;
};

};  // namespace v3d::editor::store
