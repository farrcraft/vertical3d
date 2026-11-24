# ADR-0263: Assets: an app registers the loaders it uses

**Status**: accepted
**Date**: 2026-11-24
**Tags**: assets, apps, build
**Documented in**: [Assets.md](../../api/Assets.md#loaders)

## Context

Each kind of asset beyond a document has its loader registered by a `registerLoaders()` in the
library that holds it. The engine calls the one for pictures and models on the manager it builds,
so it links the glTF reader and the model and animation libraries, which it never uses itself. An
app that plays sound calls the audio one itself, so the tree follows two rules for one question.
Godot registers a format's loader in the module that brings it, and Bevy in the plugin that brings
it, leaving the app to choose which modules or plugins it takes.

## Decision

An app calls the `registerLoaders()` of each kind of asset it reads, in its constructor, and
neither the engine nor the shell calls one for it. A manager asked for a file whose extension has
no loader returns an error that names the extension.

## Alternatives

### The engine registers them, as it does for pictures and models
- **For**: an app reads every picture and model format with no setup.
- **Against**: the engine links every format the tree learns to read, and every app that uses it
  carries them. Sound already breaks the rule, because the engine does not link audio.
- **Rejected because**: a library's dependencies should be the ones it uses, and this rule cannot
  cover every kind without the engine linking all of them.

### The shell registers them, as Bevy's default plugins do
- **For**: every game reads every format with no setup, and an app that links only the engine,
  such as a test, carries none of them.
- **Against**: the shell draws the menu, the text and the screen, and would carry a glTF reader it
  never uses. Sound stays a second rule unless the shell links audio as well.
- **Rejected because**: it moves the dependency to another library that does not use it, and
  still leaves two rules.

## Consequences

- **Gains**: one rule for every kind of asset, the one sound already follows. The engine links
  only what it uses, and a new kind of asset changes neither the engine nor the shell.
- **Costs**: each app writes a line for each kind it reads. An app that forgets one fails at its
  first load rather than at link time, and learns why only from the manager's error.
- **Revisit when**: the tree has enough apps that the same lines are repeated in most of them,
  when a bundle that registers the usual kinds would pay for itself.
