/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Resources.h>

#include <map>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::resource {

/**
 * A renderer's pipelines, one for each variant it draws with, keyed by what tells the variants
 * apart: whether the pass has depth, how a quad blends, or which stage of a lit draw it is.
 *
 * Every variant is built when the set is, by one function of its key, so nothing is compiled
 * while a frame is built. pick() names the variant for a key. The set releases every variant
 * through Resources when it goes, so a renderer's pipelines live as long as it does, and a
 * frame still drawing with one finishes first.
 *
 * @tparam Key what tells the variants apart, ordered by operator<
 **/
template <typename Key>
class Variants final {
 public:
    /**
     * @param resources where each variant is registered
     * @param keys the variants to build
     * @param build makes the pipeline for a key
     * @throw whatever build throws, once the variants already built are released
     **/
    template <typename Build>
    Variants(const boost::shared_ptr<Resources>& resources, const std::vector<Key>& keys, Build build) :
        resources_(resources) {
        try {
            for (const Key& key : keys) {
                handles_.emplace(key, resources_->add(build(key)));
            }
        } catch (...) {
            release();
            throw;
        }
    }

    ~Variants() {
        release();
    }

    Variants(const Variants&) = delete;
    Variants& operator=(const Variants&) = delete;

    /**
     * @return the variant built for a key, or an unset handle for a key that was not built
     **/
    PipelineHandle pick(const Key& key) const {
        const typename std::map<Key, PipelineHandle>::const_iterator found = handles_.find(key);
        return found != handles_.end() ? found->second : PipelineHandle();
    }

 private:
    /**
     * Release every variant through Resources, which destroys each once no frame draws with it.
     **/
    void release() noexcept {
        for (const typename std::map<Key, PipelineHandle>::value_type& variant : handles_) {
            resources_->release(variant.second);
        }
        handles_.clear();
    }

    boost::shared_ptr<Resources> resources_;
    std::map<Key, PipelineHandle> handles_;
};

};  // namespace v3d::render::realtime::resource
