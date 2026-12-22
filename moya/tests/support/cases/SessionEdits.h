/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Handle.h>
#include <moya/tests/support/Staged.h>

#include <string>

/**
 * The edits the session's cases make of their lit scene, whose objects have been applied. Each
 * changes one kind of thing and commits nothing.
 **/
namespace v3d::moya::tracing::cases::edits {

/** The object of a kind with a name, which the scene holds. **/
scene::Handle found(const Staged & staged, const std::string & kind, const std::string & name);

/** Moves the camera to one side. **/
void cameraMoved(Staged & staged);

/** Moves the left quad's instance. **/
void instanceMoved(Staged & staged);

/** Makes the right quad's mesh a narrower one. **/
void geometryChanged(Staged & staged);

/** Makes the red material green. **/
void materialChanged(Staged & staged);

/** Lists both materials on the left quad's instance, and puts one of its faces in each slot. **/
void facesPainted(Staged & staged);

/** Swaps the slots of the left quad's faces. **/
void faceMoved(Staged & staged);

/** Swaps the materials the left quad's instance lists. **/
void slotPainted(Staged & staged);

/** Makes the sphere light brighter. **/
void lightChanged(Staged & staged);

/** Seeds the sampler from another frame. **/
void optionChanged(Staged & staged);

/** Writes the albedo beside the beauty. **/
void outputAdded(Staged & staged);

/** Places a third quad, of the blue material, in front of the two's upper half. **/
void objectCreated(Staged & staged);

/** Removes the right quad's instance. **/
void objectRemoved(Staged & staged);

/** Halves the picture's side. **/
void resolutionChanged(Staged & staged);

/**
 * Stops each pixel once its noise falls below a threshold some pixels reach before the end, checked
 * from four samples on, so that a check could come between the passes that grow.
 **/
void adaptive(Staged & staged);

/**
 * Places a glass ball between the sphere light and the quads, marked as a caster, and a smaller
 * dispersive ball before the left quad's lower half. The render is guided and walks its caustics,
 * and its paths go deep enough for a walk through both of a ball's sides from the first bounce.
 **/
void caustic(Staged & staged);

/** Turns guiding off. **/
void unguided(Staged & staged);

/** Freezes the guiding field after four samples a pixel. **/
void guidingLimited(Staged & staged);

/** Turns the caustics' walks off. **/
void unwalked(Staged & staged);

/** Holds each walk to two of Newton's steps. **/
void walksShortened(Staged & staged);

/** Takes the glass ball's caster mark away. **/
void casterUnmarked(Staged & staged);

/** Makes the dispersive ball's index of refraction the same at every wavelength. **/
void undispersed(Staged & staged);

};  // namespace v3d::moya::tracing::cases::edits
