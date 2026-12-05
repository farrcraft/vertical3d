/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <string>
#include <string_view>

#include "Events.h"
#include "Listener.h"

#include <glm/vec3.hpp>

namespace v3d::audio {

/**
 * The event backend of a build without one. It loads nothing, plays nothing and sets nothing,
 * and returns false or Instance::None from each, so a game that plays events runs silent
 * rather than failing.
 **/
class NullEvents final : public Events {
 public:
    [[nodiscard]] std::expected<void, v3d::type::Failure> bank(const std::string& path) override;
    bool play(std::string_view event) override;
    Instance start(std::string_view event) override;
    bool play(std::string_view event, const glm::vec3& position) override;
    Instance start(std::string_view event, const glm::vec3& position) override;
    bool position(Instance instance, const glm::vec3& position) override;
    std::optional<glm::vec3> position(Instance instance) const override;
    bool listener(const Listener& listener) override;
    bool stop(Instance instance, Stop how) override;
    bool playing(Instance instance) const override;
    bool parameter(std::string_view name, float value) override;
    bool volume(std::string_view path, float level) override;
    std::optional<float> volume(std::string_view path) const override;
    bool paused(std::string_view bus, bool paused) override;
    std::optional<bool> paused(std::string_view bus) const override;
    void update() override;
    std::string_view name() const noexcept override;
};

};  // namespace v3d::audio
