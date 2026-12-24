/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/shell/FileDialog.h>

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace v3d::ui::shell::internal {

/**
 * What one of SDL's dialogs was asked with. SDL reads the filters until it answers, so they are
 * kept beside the reply until then.
 **/
struct PlatformRequest final {
    std::vector<std::string> names{};
    std::vector<std::string> patterns{};
    std::vector<SDL_DialogFileFilter> filters{};  /**< pointers into the names and the patterns **/
    FileDialog::Answered reply{};
};

};  // namespace v3d::ui::shell::internal
