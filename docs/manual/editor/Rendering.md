# Rendering

How to render the scene with moya, change what a render is made with, and render every frame of
the animation to files. moya is the renderer that comes with Vertical|3D. It renders by path
tracing, which follows random paths of light from the camera into the scene.
[offline/](../../offline/README.md) describes it.

## Choose the camera

A render looks through one camera:

- If exactly one scene camera is selected, the render looks through it, as the current frame
  places it.
- Otherwise it looks through the active view's camera. That is the view the cursor was last
  over.

The picture has the size the render settings give, whatever the shape of the view.

## Render the current frame

1. Choose the camera as above.
2. Choose **Render > Render**.

The picture appears in a render view. If an area holds a render view, that area shows it. If no
area holds one, a window of its own opens, holding a render view. You can split that window and
add tabs to it as you can the main window. Its close button closes it, and the render goes on.

The picture appears within a moment and improves as the render samples. The first pictures after
a change are coarse. The top of the render view says what the render is doing: Nothing rendered
yet, Rendering with how much is done, Rendered, Stopped, or that the render failed. Beside it are
the samples each pixel of the picture holds, those it holds when the render is done, and the
device it renders on.

The **Channel** box chooses what the render view shows:

| Channel | Shows |
|---|---|
| Beauty | The picture as it renders |
| Denoised | The picture with its noise filtered out, once it holds 16 samples. Until then it shows the beauty. A render of fewer than 4 along each side of a pixel never reaches 16 |
| Albedo | The colour of each surface, without its lighting |
| Normal | The direction each surface faces, as a colour |

A render view shows Denoised until you choose another. Each render view keeps its own channel, and
a saved workspace keeps it too. Choosing a channel does not render again.

While a render view is shown, the editor renders again after each change to the scene, the
camera, the frame or the settings. A render already running takes the change without stopping,
and starts its samples again.

The render view has two buttons. **Render** starts a render. **Stop** stops it, and keeps the
latest picture.

moya runs inside the editor while it renders into the render view. If moya fails, the editor
closes with it. Save your project before a long render.

The Rendering workspace shows a render view with the render settings beside it.

## Change the render settings

Choose **Render > Settings**, or press Shift+F10 with the cursor over an area.

| Setting | What it sets | Default | Range |
|---|---|---|---|
| Width, Height | The picture's size in pixels | 640 by 480 | 1 to 16384 each |
| Samples | How many samples are taken along each side of a pixel. More samples give smoother edges and less noise | 4 | 1 to 16 |
| Device | What renders the picture: the CPU, or the GPU of a computer with an NVIDIA or AMD graphics card that moya can render on | CPU | CPU or GPU |

Drag a number, or click it and type. The change is taken when you let go or finish typing. A
number that is not whole, or is out of its range, is refused. Choose the device from its list.
Each change is one step of the history, and the project saves the settings.

A render asked of the GPU on a computer where moya finds none renders on the CPU. The top of the
render view names the device the render runs on, and says when no GPU opened. The log says why.
On a computer of several GPUs, the environment variable `MOYA_GPU` chooses the one the editor
renders on, such as `hip` or `cuda:1`, as it does for moya. Without it, the first NVIDIA GPU
renders, or else the first AMD GPU.
A batch render and a RIB export render on the device the settings name too.

## What a render shows

- Every mesh, in the [materials](Materials.md) its faces wear. A mesh with no material is a plain
  matte surface, in its own colours or white. A mesh with [deformers](Deformers.md) shows as they
  bend it, and one bound to [joints](Characters.md) as they pose it.
- Each curve whose **Renders** box is checked, at its **Width**.
- Every light. A scene with no light is lit by a distant light from the camera.
- Each [cut-out figure](CutOutFigures.md), in the skin it wears, with its parts in their draw
  order. It shows its images' own colours unless its **Lit by the Scene** is on. A joint hidden in
  renders is left out with its parts. A part whose image cannot be read is plain, and the log names
  the file.
- Cameras, joints, lattices, groups and the grid are not drawn.

A render shows bright colours darker than the shaded views do. Batch Render and an export to RIB
show the same as Render does.

## Render every frame to files

Choose **Render > Batch Render**.

The batch renders each frame of the timeline's range from each camera in the scene. A scene
with no camera is rendered once for each frame, from the active view.

The pictures go into the `renders` directory of the open project, with a directory for each
camera. Each camera's directory is named by a number the scene gives the camera, such as
`camera3`. The active view's directory is named `view`. Each frame gives two files, such as
`camera3.0001.rib` and `camera3.0001.png`. The `.rib` file describes the frame for moya, and the
`.png` file is the picture. When a mesh wears a material or a figure is shown, the `renders`
directory also holds `materials.mtlx`, which every `.rib` file reads.

While a batch runs, the caption says how many frames are rendering and how many are done, as in
`rendering 4 frames, 2 of 120 done`. You can go on working. A batch renders the animation as
keyed, so a change you have not keyed is not in it.

A batch renders several frames at once, each with an equal share of the computer's threads.
Unless you choose otherwise, it renders a quarter as many frames at once as the computer has
threads, and at least one. To choose the number, type `render.batch_processes({ count: 4 })` in
the console, as [Commands.md](Commands.md#name-a-command-in-a-script) says. The editor keeps the
number for every project. A batch rendered on the GPU renders one frame at a time.

Choose **Render > Stop** to stop the render and the batch. Every frame being rendered stops, and
no more frames are rendered.

A batch can also run with no window, from a script, as
[Commands.md](Commands.md#run-a-script-with-no-window) says.
