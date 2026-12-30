/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>

#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

namespace v3d::moya {

/** What moya renders a USD file with, from its command line. **/
struct StageRender {
    /** The USD file. **/
    std::string file;
    /** The file the first output is written to in place of the scene's own, or empty. **/
    std::string output;
    /** The render settings prim --settings names, or empty for the stage's. **/
    std::string settings;
    /** The camera --camera names, or empty for the settings prim's or the stage's. **/
    std::string camera;
    /** The first frame, or none for the stage's start time. **/
    std::optional<double> frame;
    /** How many frames are rendered, and the time from one to the next. **/
    int count { 1 };
    double step { 1.0 };
    /** The resolution --width and --height give, in place of the settings prim's. **/
    std::optional<glm::ivec2> resolution;
    /** Whether each frame's scene is printed in place of rendering it. **/
    bool describe { false };
    /** Whether no progress line is printed. **/
    bool silent { false };
    /** Whether the beauty is written denoised beside it, whatever the settings prim says. **/
    bool denoise { false };
    /** Whether each frame's hit view is written in place of rendering it. **/
    bool hits { false };
    /** The device --device names, cpu or gpu, or empty for the options'. **/
    std::string device;
    /** The GPU --gpu names, or empty for the machine's choice. **/
    std::string gpu;
    /** The checkpoint written after each pass, or empty to write none. **/
    std::string checkpoint;
    /** The least seconds between two checkpoints. **/
    double interval { 0.0 };
    /** Whether the render continues from the checkpoint. **/
    bool resume { false };
};

/** Whether a file is a USD file, by its extension: .usd, .usda, .usdc or .usdz, in any case. **/
bool isStage(const std::string & file);

/**
 * Renders a USD file through hdMoya, as a Hydra host does, and writes the outputs the delegate
 * makes of its render products.
 *
 * **The delegate is loaded through Plug** from hdMoya/ beside the executable. One delegate, one
 * render index and one render pass render every frame, and the stage's time moves between frames.
 * The render is a batch, so `moya:interactive` is off. `moya:denoise` is on when the beauty is
 * written denoised. The device, the GPU and the checkpoints named are the delegate's settings of
 * the same names.
 *
 * **The settings prim** is the one named, then the one the stage's `renderSettingsPrimPath` names,
 * then the first under /Render. **The camera** is the one named, then the settings prim's, then
 * the stage's only camera. A stage with several cameras and none named fails. The host gives the
 * delegate both through the scene globals, with the frame.
 *
 * **The resolution** is the one named, then the settings prim's, then the options'. The pass
 * frames the whole of it.
 *
 * **The outputs** are written by the delegate once each frame holds every sample. A scene with no
 * output writes its beauty to the file named, or else to the USD file's name with `.exr`. When more
 * than one frame is rendered, each frame's file has the frame number before its extension. A
 * render product's own file is the one its productName gives at the frame, with no number added.
 *
 * **A mesh a skeleton or a blend shape bends** keeps the normals it was given, and its hard
 * edges, as skinNormals() says.
 *
 * **The hit view** is written in place of rendering, through `moya:hits`, to the file named or
 * else to `hits.exr`, numbered as an output is.
 *
 * A stage that cannot be opened, a prim named that is not of its type, a frame that cannot be
 * rendered and an output that cannot be written are printed, and the render fails. A frame that
 * fails does not stop the frames after it.
 *
 * @return EXIT_SUCCESS, or EXIT_FAILURE once the reason is printed
 **/
int renderStage(const StageRender & render, const boost::shared_ptr<v3d::log::Logger> & logger);

};  // namespace v3d::moya
