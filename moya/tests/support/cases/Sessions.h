/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Device.h>

/**
 * The session's cases, each run on the device it is given, so that every device is held to the
 * same checks. A case compares a session's pictures with renders on the same device, which gives
 * the same bytes on every run. Each renders a scene of two quads of their own materials, red and
 * blue, under a dome and a sphere light, in four passes of 16 samples.
 **/
namespace v3d::moya::tracing::cases::sessions {

/**
 * A session that takes no edit ends where render() does.
 **/
void unedited(device::Device & device);

/**
 * After each kind of edit, a session edited after its first pass ends on the bytes of a render of
 * the edited scene from nothing.
 **/
void eachKindOfEdit(device::Device & device);

/**
 * A session over a scene that is guided, walks its caustics through a glass ball marked as a
 * caster, and disperses light in a second ball. Edited after its first pass, it ends on the
 * bytes of a render of the edited scene from nothing. Edits to each of those settings and to the
 * mark are among its edits.
 **/
void guidedWalkedDispersedEdited(device::Device & device);

/**
 * The film keeps its storage while its resolution and channels are the same, and is made again when
 * either changes.
 **/
void filmForNewPixelsOrChannels(device::Device & device);

/**
 * A session edited many times before a pass ends takes every batch.
 **/
void everyBatch(device::Device & device);

/**
 * A commit made during a pass is not in that pass's samples, and is applied after it.
 **/
void commitDuringAPass(device::Device & device);

/**
 * An edit said during a pass drops it: the film holds the passes before it, and the session applies
 * the edit next.
 **/
void editDropsAPass(device::Device & device);

/**
 * A session's build says what it made again: everything from nothing, nothing but the film's
 * sampling for a camera move, the surfaces for a material, and the pixel filter for an option. Each
 * edited session still ends where a fresh render of the edited scene does.
 **/
void buildKeepsTheUntouched(device::Device & device);

/**
 * A session the checkpoints' stop ended samples on once resumed, and ends where a render that was
 * never stopped does. A stop asked before a pass and one asked during it are both resumed.
 **/
void stoppedVersionResumes(device::Device & device);

/**
 * A session its caller renders on a thread of its own takes the edits clients commit and say while
 * it runs, and ends where a fresh render of the edited scene does.
 **/
void editsFromAnotherThread(device::Device & device);

/**
 * A session sampled adaptively, and edited once some of its pixels have stopped, samples every
 * pixel of the new version again, and ends where a fresh render of the edited scene does.
 **/
void adaptiveEdited(device::Device & device);

/**
 * The session forgets the scene's removals once it has built past them.
 **/
void forgetsRemovals(device::Device & device);

/**
 * A session that resumes from a checkpoint it cannot read says why, from advance().
 **/
void unreadableCheckpoint(device::Device & device);

/**
 * A session that makes pictures shows coarse blocks first, then passes that double the samples the
 * film holds, and each picture holds more than the one before.
 **/
void picturesGrow(device::Device & device);

/**
 * A session that makes pictures counts the whole passes its film holds, as a checkpoint does: the
 * passes that double its samples count once they add up to a whole pass.
 **/
void picturesCountWholePasses(device::Device & device);

/**
 * The pictures after an edit name the new version, and start again from coarse blocks.
 **/
void picturesAfterAnEdit(device::Device & device);

/**
 * An edit said during a coarse pass drops it, and its picture is not made.
 **/
void editDropsACoarsePass(device::Device & device);

/**
 * The last picture, and the film, are those of a render that made no pictures, though pixels stop
 * on their noise as the passes of growing size end.
 **/
void picturesEndOnARender(device::Device & device);

/**
 * A session denoises the pictures whose pixels hold the samples the caller sets, and the raw
 * pictures are the same bytes whether it denoises or not.
 **/
void denoisedFromTheSamplesSet(device::Device & device);

/**
 * A denoised picture of a few samples lies nearer the converged picture than the raw one.
 **/
void denoisedIsNearer(device::Device & device);

/**
 * The picture that ends a version is denoised as a batch render denoises its beauty, even when
 * adaptive sampling ends it after a picture denoised for a preview.
 **/
void lastDenoisedAsARender(device::Device & device);

/**
 * A picture shows the guides when asked, but for a coarse one, and the beauty's bytes do not depend
 * on it. A scene that holds no guides shows none.
 **/
void picturesShowTheGuides(device::Device & device);

/**
 * A session makes its latest picture again as show() now asks for, and one that has ended denoises
 * it as the last of a version is.
 **/
void againShowsTheLatest(device::Device & device);

/**
 * A render that a stop ends, before a pass or during one, writes a checkpoint, and resumed from
 * it ends on the bytes of a render that never stopped.
 **/
void resumedFromACheckpoint(device::Device & device);

};  // namespace v3d::moya::tracing::cases::sessions
