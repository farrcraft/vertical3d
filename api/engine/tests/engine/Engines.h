/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/event/Context.h>
#include <api/event/Event.h>
#include <api/event/Source.h>
#include <api/event/State.h>
#include <api/event/Type.h>
#include <api/engine/Engine.h>
#include <api/engine/Feature.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * What the engine's cases share: an app that records the events it is offered, the features
 * it asks for, the mapped events it is sent, and the events SDL delivers.
 **/
namespace v3d::engine::fixture {

/**
 * An app subclass, so that a test reaches the engine's protected members as an app does.
 **/
class TestEngine final : public v3d::engine::Engine {
 public:
    explicit TestEngine(const std::string& path, v3d::engine::Features features = v3d::engine::Features()) :
        Engine(path),
        features_(features) {
    }

    /**
     * route() offers an event to the app, the input devices and the engine, in that order.
     * eventLoop() renders, so a test drives route() and never eventLoop().
     **/
    void offer(const SDL_Event& event) {
        route(event);
    }

    using Engine::rebind;
    using Engine::bindings;

    bool onEvent(const SDL_Event& event) override {
        offered_.push_back(event.type);
        return take_;
    }

    // whether onEvent() takes the events offered to it
    void take(bool value) {
        take_ = value;
    }

    // the type of each event onEvent() was offered, in order
    const std::vector<Uint32>& offered() const {
        return offered_;
    }

    // whether quitRequested() holds the quit
    void hold(bool value) {
        hold_ = value;
    }

    // how many times the app was asked whether to quit
    int asked() const {
        return asked_;
    }

 protected:
    v3d::engine::Features features() const override {
        return features_;
    }

    bool quitRequested() override {
        asked_++;
        return !hold_;
    }

 private:
    v3d::engine::Features features_;
    bool take_ = false;
    bool hold_ = false;
    int asked_ = 0;
    std::vector<Uint32> offered_;
};

/**
 * Collects the destination events a mapping produced.
 **/
struct Recorder {
    void handle(const v3d::event::Event& event) {
        if (event.type() == v3d::event::Type::Destination) {
            events_.push_back(event);
        }
    }

    std::vector<v3d::event::Event> events_;
};

inline const v3d::engine::Features configFeature = v3d::engine::Feature::Config;
inline const v3d::engine::Features boundFeature = v3d::engine::Feature::Config | v3d::engine::Feature::KeyboardInput;

inline v3d::event::Source source(const boost::shared_ptr<v3d::event::Context>& context,
    const std::string& name, v3d::event::State state) {
    return v3d::event::Source(name, context, state);
}

/**
 * An app path, not a data path. initialize() appends "data/" to it, so each fixture keeps
 * its documents in a data/ subdirectory.
 **/
inline std::string appPath(const std::string& fixture) {
    return "fixtures/" + fixture + "/";
}

/**
 * A key going down, as SDL delivers it. Keys are the only events the cases send that the input
 * devices handle.
 **/
inline SDL_Event keyDown(SDL_Keycode key) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = key;
    return event;
}

inline SDL_Event keyUp(SDL_Keycode key) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_UP;
    event.key.key = key;
    return event;
}

};  // namespace v3d::engine::fixture
