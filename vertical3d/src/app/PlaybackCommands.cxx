/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PlaybackCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Context.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <expected>
#include <functional>
#include <string>

namespace v3d::editor::app {

/**
 **/
PlaybackCommands::PlaybackCommands(const Context& context) :
    context_(context) {
}

/**
 **/
void PlaybackCommands::registerCommands(CommandTable* table) const {
    const Context& context = context_;
    table->script("timeline::playback::play", [&context]() -> Ran {
        context.playback->play();
        return {};
    });
    table->script("timeline::playback::stop", [&context]() -> Ran {
        context.playback->stop();
        return {};
    });
    // a toggle is listed with the way it turned, so running the line again sets it rather than
    // flipping it
    table->script("timeline::playback::toggle", { { "on", script::Type::Boolean } }, [&context](script::Arguments* arguments) -> Ran {
        const bool on = arguments->boolean("on", [&context]() { return !context.playback->playing(); });
        if (on) {
            context.playback->play();
        } else {
            context.playback->stop();
        }
        return {};
    });
    table->script("timeline::playback::next", [&context]() -> Ran {
        context.playback->step(1);
        return {};
    });
    table->script("timeline::playback::previous", [&context]() -> Ran {
        context.playback->step(-1);
        return {};
    });
    table->script("timeline::playback::first", [&context]() -> Ran {
        context.playback->first();
        return {};
    });
    table->script("timeline::playback::last", [&context]() -> Ran {
        context.playback->last();
        return {};
    });
    // the keys gone to are those of the items a script names, or of the selected items, which
    // then fill the parameter so the journal's line goes to the same keys
    const auto keyed = [&context, table](const std::string& name, const std::string& what,
        const std::function<void(const scene::Items& items)>& go) {
        table->script(name, { { "items", script::Type::Items } }, [&context, what, go](script::Arguments* arguments) -> Ran {
            const std::expected<scene::Items, v3d::type::Failure> items = context.items(arguments, "items", what);
            if (!items) {
                return context.refuse(items.error().reason);
            }
            go(*items);
            return {};
        });
    };
    keyed("timeline::playback::next_key", "next key", [&context](const scene::Items& items) { context.playback->nextKey(items, true); });
    keyed("timeline::playback::previous_key", "previous key", [&context](const scene::Items& items) { context.playback->nextKey(items, false); });
    keyed("timeline::playback::first_key", "first key", [&context](const scene::Items& items) { context.playback->firstKey(items); });
    keyed("timeline::playback::last_key", "last key", [&context](const scene::Items& items) { context.playback->lastKey(items); });
}

};  // namespace v3d::editor::app
