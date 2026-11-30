/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PlaybackCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <expected>
#include <functional>
#include <string>

namespace v3d::editor::app {

/**
 **/
PlaybackCommands::PlaybackCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void PlaybackCommands::registerCommands(CommandTable* table) const {
    const Parts parts = parts_;
    table->script("timeline::playback::play", [parts]() -> Ran {
        parts.playback->play();
        return {};
    });
    table->script("timeline::playback::stop", [parts]() -> Ran {
        parts.playback->stop();
        return {};
    });
    // a toggle is listed with the way it turned, so running the line again sets it rather than
    // flipping it
    table->script("timeline::playback::toggle", { { "on", script::Type::Boolean } }, [parts](script::Arguments* arguments) -> Ran {
        const bool on = arguments->boolean("on", [parts]() { return !parts.playback->playing(); });
        if (on) {
            parts.playback->play();
        } else {
            parts.playback->stop();
        }
        return {};
    });
    table->script("timeline::playback::next", [parts]() -> Ran {
        parts.playback->step(1);
        return {};
    });
    table->script("timeline::playback::previous", [parts]() -> Ran {
        parts.playback->step(-1);
        return {};
    });
    table->script("timeline::playback::first", [parts]() -> Ran {
        parts.playback->first();
        return {};
    });
    table->script("timeline::playback::last", [parts]() -> Ran {
        parts.playback->last();
        return {};
    });
    // the keys gone to are those of the items a script names, or of the selected items, which
    // then fill the parameter so the journal's line goes to the same keys
    const auto keyed = [parts, table](const std::string& name, const std::string& what,
        const std::function<void(const scene::Items& items)>& go) {
        table->script(name, { { "items", script::Type::Items } }, [parts, what, go](script::Arguments* arguments) -> Ran {
            const std::expected<scene::Items, v3d::type::Failure> named = items(*parts.document->scene(), arguments, "items", what);
            if (!named) {
                return parts.reporter.refuse(named.error().reason);
            }
            go(*named);
            return {};
        });
    };
    keyed("timeline::playback::next_key", "next key", [parts](const scene::Items& items) { parts.playback->nextKey(items, true); });
    keyed("timeline::playback::previous_key", "previous key", [parts](const scene::Items& items) { parts.playback->nextKey(items, false); });
    keyed("timeline::playback::first_key", "first key", [parts](const scene::Items& items) { parts.playback->firstKey(items); });
    keyed("timeline::playback::last_key", "last key", [parts](const scene::Items& items) { parts.playback->lastKey(items); });
}

};  // namespace v3d::editor::app
