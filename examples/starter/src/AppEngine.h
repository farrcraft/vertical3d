/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/Engine.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/render/realtime/WindowRenderer.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>

#include <boost/shared_ptr.hpp>

/**
 * An application is a subclass of the game engine. The engine calls start() once before
 * the loop, tick() and render() every frame, and release() once after it.
 **/
class AppEngine final : public v3d::engine::Engine {
 public:
    explicit AppEngine(const std::string& path);

    bool tick(unsigned int delta) override;
    std::expected<void, v3d::type::Failure> render() override;

 protected:
    v3d::engine::Features features() const override;
    std::expected<void, v3d::type::Failure> start() override;
    bool release() override;

 private:
    boost::shared_ptr<v3d::render::realtime::WindowRenderer> renderer_;
    v3d::render::realtime::canvas::Canvas canvas_;
};
