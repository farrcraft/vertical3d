/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/kernel/texture/Pages.h>
#include <moya/libmoya/kernel/texture/Texture.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::texture {
class Textures;
};  // namespace v3d::moya::texture

namespace v3d::moya::device::gpu {

class GpuDevice;

/**
 * A scene's textures as a GPU holds them: a pool of pages in the GPU's memory, and the page table,
 * requests and reads that stages::Textures reads beside it. The pages are filled from the textures'
 * cache on the host, between runs of kernels.
 *
 * - **The pool holds as many pages as the textures' memory allows**, capped by the GPU's free
 *   memory, and never more pages than the textures have. It holds at least one page.
 * - **load() reads every page a run requested into the pool.** A page goes to a free slot, or else
 *   to the slot read longest ago. A page loaded by the same call is never replaced, so a request
 *   the pool has no room for stays unloaded, and load() counts it.
 *
 * Valid while the textures live and are not updated.
 **/
class GpuTextures final {
 public:
    /** What a load did: the pages it read in, and those requested that it had no room for. **/
    struct Loaded {
        std::uint32_t pages { 0 };
        std::uint32_t left { 0 };
    };

    /** @throws std::runtime_error when the GPU cannot hold one page **/
    GpuTextures(GpuDevice & device, const texture::Textures & textures);

    /** The access a run of kernels reads through, numbered as the run after the last load. **/
    stages::Textures view() const;

    /**
     * Reads the pages the runs since the last load requested into the pool, and clears the
     * requests. Runs after it are numbered after the runs before it.
     *
     * @throws std::runtime_error when a copy fails on the GPU
     **/
    Loaded load();

    /** How many pages the pool holds. **/
    std::uint32_t slots() const {
        return static_cast<std::uint32_t>(held_.size());
    }

    /** How many pages the textures have, at every level. **/
    std::uint32_t pages() const {
        return static_cast<std::uint32_t>(pages_.size());
    }

 private:
    /** Where a page lies: its texture, its level, and its column and row among its level's. **/
    struct Place {
        std::uint32_t texture { 0 };
        std::uint32_t level { 0 };
        std::uint32_t column { 0 };
        std::uint32_t row { 0 };
    };

    /** Reads a page's texels from the cache into a slot of the pool. **/
    void fill(const Place & place, std::uint32_t slot);

    GpuDevice & device_;
    const texture::Textures & textures_;
    std::vector<kernel::texture::Texture> sizes_;

    /** Each page's place, by its index. **/
    std::vector<Place> places_;

    /** The host's copy of the page table. **/
    std::vector<std::uint32_t> pages_;

    /** The page each slot holds, or kernel::texture::kNotHeld. **/
    std::vector<std::uint32_t> held_;

    std::uint32_t run_ { 1 };

    boost::shared_ptr<Buffer> levelBuffer_;
    boost::shared_ptr<Buffer> firstBuffer_;
    boost::shared_ptr<Buffer> pageBuffer_;
    boost::shared_ptr<Buffer> poolBuffer_;
    boost::shared_ptr<Buffer> requestBuffer_;
    boost::shared_ptr<Buffer> readBuffer_;
};

};  // namespace v3d::moya::device::gpu
