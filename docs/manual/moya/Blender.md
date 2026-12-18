# Render in Blender

moya's add-on for Blender adds moya as a render engine. Blender gives it the scene, and moya
renders the final render and the viewport, as it renders a USD file. The add-on runs on Windows,
in the Blender release it was built for: Blender 5.3.

## Install the add-on

The add-on is `moya_blender.zip`. A build of the repository makes it in
`out/build/<preset>/moya/hydra/` when it is configured with Blender's libraries, as
[Dependencies.md](../../contributing/Dependencies.md#blenders-libraries) says. The blender CI job
keeps it as the artifact `moya-blender`.

1. In Blender, open **Edit > Preferences > Add-ons**.
2. Choose **Install from Disk** in the menu at the top right, and pick `moya_blender.zip`.
3. Turn on **moya**.

## Render

1. In the **Render** properties, set **Render Engine** to **moya**.
2. Set the samples in the **moya** panel. Each pixel of the final render takes that many, 64
   unless you change it. **Denoise** writes the final render denoised. **Device** renders on the
   CPU, or on the GPU when one opens.
3. Press **F12** for the final render, or set the viewport's shading to **Rendered** to render
   the viewport as you work.

- **Blender's passes are moya's channels.** Turn on **Z**, **Normal**, **Position**, **UV** or
  **Vector** under **View Layer > Passes**, and the final render writes each from moya's channel of
  the same meaning. **Z** is the distance along the camera's view.
- **Colours are Blender's working space.** moya renders in ACEScg, and gives Blender each picture
  in the working space the file names, Linear Rec. 709 unless you change it.
- **Either export method renders the same picture.** **Hydra** and **USD**, under **Render >
  Hydra**, give moya the same scene.
- **Materials are UsdPreviewSurface.** Blender writes a Principled BSDF as a UsdPreviewSurface,
  which moya renders. A node UsdPreviewSurface has no input for is left out, as Blender's USD
  export leaves it out.
- **The log is `v3d.log`** in the folder Blender runs in, as [CommandLine.md](CommandLine.md#the-log)
  says of moya.
