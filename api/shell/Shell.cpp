/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shell.h"

#include <api/asset/kind/Json.h>
#include <api/asset/Manager.h>
#include <api/asset/Manifest.h>
#include <api/engine/Engine.h>
#include <api/engine/Statistics.h>
#include <api/event/Bindings.h>
#include <api/event/Chord.h>
#include <api/event/Commands.h>
#include <api/event/Context.h>
#include <api/event/Event.h>
#include <api/event/kind/DisplayScale.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/WindowRenderer.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/renderer/Quad.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/window/Window.h>
#include <api/ui/Interface.h>
#include <api/ui/shell/GameMenu.h>
#include <api/ui/shell/Screen.h>
#include <api/ui/shell/StatisticsOverlay.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <string>

#include <boost/make_shared.hpp>

namespace v3d::shell {

const char* const Shell::gameTheme = "ui/game.json";

/**
 **/
v3d::ui::shell::Screen::Options Shell::game() {
    v3d::ui::shell::Screen::Options options;
    options.size = bodySize;
    options.scaling = v3d::ui::shell::Screen::Scaling::Height;
    return options;
}

/**
 **/
Shell::Shell(v3d::engine::Engine* engine, const Options& options) :
    engine_(engine),
    options_(options) {
    // the shell draws through a WindowRenderer, so every window the engine opens is made for it
    engine_->presentWith(v3d::render::realtime::WindowRenderer::WINDOW_FLAGS);
    if (options_.menu) {
        v3d::ui::shell::GameMenu::declare(engine_->commands(), menu_);
    }
    if (!options_.statistics.empty()) {
        engine_->commands().addPress(options_.statistics, [this]() {
            if (screen_ && screen_->statistics()) {
                screen_->statistics()->toggle();
            }
        }, v3d::event::Commands::Paused::Runs);
    }
}

/**
 **/
std::expected<void, v3d::type::Failure> Shell::start(const v3d::ui::shell::GameMenu::Suspend& suspend) {
    ui_ = boost::make_shared<v3d::ui::Interface>(engine_->events(), engine_->dispatcher(), engine_->logger());
    if (options_.menu) {
        v3d::engine::Engine* const engine = engine_;
        menu_ = boost::make_shared<v3d::ui::shell::GameMenu>(ui_, [engine, suspend](bool suspended) {
            engine->pause(suspended);
            if (suspend) {
                suspend(suspended);
            }
        });
    }
    const boost::shared_ptr<v3d::asset::Manifest>& manifest = engine_->manifest();
    const boost::shared_ptr<v3d::asset::kind::Json> document =
        manifest ? manifest->get(v3d::ui::Interface::DOCUMENT) : boost::shared_ptr<v3d::asset::kind::Json>();
    if (document) {
        if (const std::expected<void, v3d::type::Failure> loaded = ui_->load(document->document()); !loaded) {
            return std::unexpected(v3d::type::Failure{ .reason = "the ui document did not load: " + loaded.error().reason,
                .place = loaded.error().place });
        }
    }
    if (options_.theme.empty()) {
        return {};
    }
    const std::expected<boost::shared_ptr<v3d::asset::kind::Json>, v3d::type::Failure> beneath =
        engine_->assets()->load<v3d::asset::kind::Json>(options_.theme);
    const std::expected<void, v3d::type::Failure> loaded = beneath
        ? ui_->beneath((*beneath)->document())
        : std::unexpected(beneath.error());
    if (!loaded) {
        return std::unexpected(v3d::type::Failure{ .reason = "the theme beneath the ui, " + options_.theme + ", did not load: " + loaded.error().reason,
            .place = loaded.error().place });
    }
    return {};
}

/**
 **/
void Shell::present(v3d::render::realtime::WindowRenderer* renderer, const v3d::ui::shell::Screen::Options& options) {
    v3d::ui::shell::Screen::Options shown = options;
    if (!shown.shortcut) {
        // read from the bindings as they stand when the menu is drawn, so a rebinding shows
        // at once. A menu has room for one shortcut, so a command bound to several keys shows
        // the first the bindings list
        shown.shortcut = [engine = engine_](const v3d::event::Event& command) {
            const boost::shared_ptr<v3d::event::Bindings> bindings = engine->bindings();
            if (!bindings) {
                return std::string();
            }
            for (const v3d::event::Event& source : bindings->sources(command.str())) {
                if (source.context() && source.context()->name() == "keyboard") {
                    return v3d::event::printed(source.name());
                }
            }
            return std::string();
        };
    }
    renderer_ = renderer;
    screen_ = boost::make_shared<v3d::ui::shell::Screen>(renderer, engine_->assets(), engine_->logger(), shown);
    // the monitor's scale now, and whenever it changes after
    if (engine_->window()) {
        screen_->display(engine_->window()->displayScale());
    }
    scaled_ = engine_->dispatcher()->sink<v3d::event::kind::DisplayScale>().connect<&Shell::rescale>(*this);
    // a capture the command line asks for is a frame of the window this renderer presents to
    engine_->capturer([renderer](const std::string& file) { return renderer->capture(file); });
}

/**
 **/
void Shell::rescale(const v3d::event::kind::DisplayScale& event) {
    if (screen_) {
        screen_->display(event.scale());
    }
}

/**
 **/
std::expected<bool, v3d::type::Failure> Shell::begin() {
    if (!screen_) {
        return false;
    }
    return screen_->begin(ui_.get());
}

/**
 **/
std::expected<void, v3d::type::Failure> Shell::end(v3d::render::realtime::frame::Pass* pass, uint16_t layer,
    const v3d::ui::shell::StatisticsOverlay::Sample& sample) {
    if (!screen_ || renderer_ == nullptr) {
        return {};
    }
    draw(sample);
    boost::shared_ptr<v3d::render::realtime::frame::Pass> colour;
    if (pass == nullptr) {
        colour = renderer_->frame()->pass(v3d::render::realtime::WindowRenderer::colourPass);
        pass = colour.get();
    }
    renderer_->quads()->submit(screen_->canvas(), pass, layer);
    return renderer_->renderFrame();
}

/**
 **/
std::expected<void, v3d::type::Failure> Shell::end() {
    return end(nullptr, 0, sample());
}

/**
 **/
void Shell::release() {
    // the screen's text, and what the app drew, may still be read by a frame in flight
    if (renderer_ != nullptr) {
        if (const boost::shared_ptr<v3d::render::realtime::DeviceContext> context = renderer_->context()) {
            context->ring()->waitIdleNoThrow();
        }
    }
    renderer_ = nullptr;
    engine_->capturer({});
    scaled_.release();
    screen_.reset();
    menu_.reset();
    ui_.reset();
}

/**
 **/
const boost::shared_ptr<v3d::ui::Interface>& Shell::ui() const noexcept {
    return ui_;
}

/**
 **/
const boost::shared_ptr<v3d::ui::shell::GameMenu>& Shell::menu() const noexcept {
    return menu_;
}

/**
 **/
v3d::ui::shell::Screen* Shell::screen() noexcept {
    return screen_.get();
}

/**
 **/
v3d::ui::shell::StatisticsOverlay::Sample Shell::sample() const {
    const v3d::engine::Statistics& measured = engine_->statistics();
    v3d::ui::shell::StatisticsOverlay::Sample sample{ measured.mean(), measured.last(), measured.steps(), {} };
    for (const v3d::engine::Statistics::Row& row : measured.rows()) {
        sample.spans.push_back({ row.name, row.mean });
    }
    return sample;
}

/**
 **/
void Shell::draw(const v3d::ui::shell::StatisticsOverlay::Sample& sample) {
    if (screen_) {
        screen_->draw(ui_.get(), sample);
    }
}

/**
 **/
void Shell::draw() {
    draw(sample());
}

};  // namespace v3d::shell
