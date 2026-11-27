/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PlaybackCommands.h"

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Context.h>
#include <vertical3d/src/scene/Scene.h>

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
    table->script("timeline::playback::toggle", [&context]() -> Ran {
        if (context.playback->playing()) {
            context.playback->stop();
        } else {
            context.playback->play();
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
    table->script("timeline::playback::next_key", [&context]() -> Ran {
        context.playback->nextKey(context.document->scene()->selection(), true);
        return {};
    });
    table->script("timeline::playback::previous_key", [&context]() -> Ran {
        context.playback->nextKey(context.document->scene()->selection(), false);
        return {};
    });
    table->script("timeline::playback::first_key", [&context]() -> Ran {
        context.playback->firstKey(context.document->scene()->selection());
        return {};
    });
    table->script("timeline::playback::last_key", [&context]() -> Ran {
        context.playback->lastKey(context.document->scene()->selection());
        return {};
    });
}

};  // namespace v3d::editor::app
