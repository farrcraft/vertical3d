/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "PongEngine.h"

#include <api/audio/Player.h>
#include <api/audio/Loaders.h>
#include <api/engine/Engine.h>
#include <api/event/Event.h>
#include <api/event/Source.h>
#include <api/event/State.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/shell/GameMenu.h>
#include <demos/pong/src/component/Position1D.h>
#include <demos/pong/src/component/Position2D.h>

#include <array>
#include <expected>
#include <utility>
#include <string>
#include <string_view>
#include <variant>

#include "PongRenderer.h"
#include "PongScene.h"

#include <boost/lexical_cast.hpp>
#include <boost/make_shared.hpp>

std::string_view PongEngine::paddleCommand(std::string_view item) {
    for (const auto& binding : PADDLE_COMMANDS) {
        if (binding.first == item) {
            return binding.second;
        }
    }
    return std::string_view();
}

PongEngine::PongEngine(const std::string & path) :
    v3d::engine::Engine(path),
    shell_(this, { .menu = true, .statistics = "pong::toggleStatistics" }) {
    // the renderer draws the ball and the paddles between the last two steps
    interpolate<Position2D>();
    interpolate<Position1D>();
    // simulate() reads whether each paddle command's key is held
    for (const std::string_view command : PongScene::paddleCommands) {
        commands().addHeld("pong::" + std::string(command));
    }

    // what the menu's items send
    commands().add("ui::setMaxScore", [this](const v3d::event::Event& event) {
        boost::optional<v3d::event::EventData> data = event.data();
        if (data && std::holds_alternative<int>(data.get())) {
            scene_->state().maxScore(std::get<int>(data.get()));
        }
    });
    for (const auto& binding : PADDLE_COMMANDS) {
        commands().add("ui::" + std::string(binding.first), [this](const v3d::event::Event& event) {
            rebindPaddleKey(event);
        });
    }
    commands().addPress("ui::setSingleplayerMode", [this]() { mode(false); });
    commands().addPress("ui::setCoopMode", [this]() { mode(true); });
}

std::expected<void, v3d::type::Failure> PongEngine::start() {
    window()->caption("Pong!");

    player_ = boost::make_shared<v3d::audio::Player>(logger(), dispatcher());
    v3d::audio::registerLoaders(*assets(), logger());
    // a player with no device stays silent, and play() returns Voice::None
    if (const std::expected<void, v3d::type::Failure> opened = player_->initialize(); !opened) {
        logger()->get()->warn("{}, so the game is silent", opened.error().describe());
    }

    const v3d::ui::shell::GameMenu::Suspend pause = [this](bool suspended) { scene_->state().pause(suspended); };
    if (!shell_.start(pause)) {
        // the shell logs its own reason
        return v3d::type::fail("the shell did not start");
    }

    const boost::json::object* sounds = document(v3d::audio::Player::DOCUMENT);
    if (sounds != nullptr) {
        if (const std::expected<void, v3d::type::Failure> loaded = player_->load(*sounds, *assets()); !loaded) {
            logger()->get()->warn("{}", loaded.error().describe());
        }
    }
    const boost::shared_ptr<v3d::window::Window> win = window();
    renderer_ = boost::make_shared<PongRenderer>(logger(), &shell_);
    if (std::expected<void, v3d::type::Failure> started = renderer_->start(win); !started) {
        return started;
    }
    scene_ = boost::make_shared<PongScene>(&registry(), dispatcher());
    renderer_->scene(scene_);
    // the Options menu shows the rounds played to from the start, not only after a change
    const boost::shared_ptr<v3d::ui::component::menu::Item> rounds =
        shell_.menu() ? shell_.menu()->item("setMaxScore") : nullptr;
    if (rounds) {
        rounds->value(scene_->state().maxScore());
    }

    // a key captured for a rebinding is taken before it reaches the bindings
    sources_ = dispatcher()->sink<v3d::event::Source>().connect<&PongEngine::handleSource>(*this);

    // reset scene & game state
    scene_->reset();

    return {};
}

/**
 **/
bool PongEngine::simulate(float step) {
    if (!v3d::engine::Engine::simulate(step)) {
        return false;
    }
    // steer by the keys held now, not by the presses and releases received. A key held while
    // the menu was open, or across a change of mode, then moves its paddle as soon as play resumes
    for (const std::string_view command : PongScene::paddleCommands) {
        scene_->steer(command, held("pong::" + std::string(command)));
    }
    scene_->tick(step);
    return true;
}

std::expected<void, v3d::type::Failure> PongEngine::render() {
    return renderer_->draw(alpha());
}

/**
 **/
bool PongEngine::release() {
    if (player_) {
        player_->shutdown();
    }
    // the screen draws through the renderer, so it goes first
    shell_.release();
    if (renderer_) {
        // the device has to be idle before the window it presents to is destroyed
        renderer_->shutdown();
    }
    return true;
}

/**
 **/
void PongEngine::mode(bool coop) {
    scene_->coop(coop);
    scene_->reset();
}

/**
 **/
void PongEngine::rebindPaddleKey(const v3d::event::Event& event) {
    boost::optional<v3d::event::EventData> data = event.data();
    if (!data || !std::holds_alternative<std::string>(data.get())) {
        return;
    }
    const std::string key = std::get<std::string>(data.get());

    const std::string_view command = paddleCommand(event.name());
    if (command.empty()) {
        return;
    }
    if (!rebind(std::string(command), key)) {
        return;
    }
    logger()->get()->info("bound {} to {}", command, key);
}

/**
 **/
void PongEngine::handleSource(const v3d::event::Source& source) {
    const boost::shared_ptr<v3d::ui::shell::GameMenu>& menu = shell_.menu();
    if (!menu || !menu->capturing() || source.state() != v3d::event::State::Pressed) {
        return;
    }
    // escape is never captured as a paddle key. Its binding steps back out of the menu, which
    // abandons the capture
    if (source.name() == "escape") {
        return;
    }
    // a paddle is steered by keys, and a mouse button shares names with some of them, so
    // only a keyboard source is captured
    if (!source.context() || source.context()->name() != "keyboard") {
        return;
    }
    // the capturing menu item takes the key's name. Consuming the source stops the key's own
    // bindings from firing
    menu->capture(std::string(source.name()));
    source.consume();
}
