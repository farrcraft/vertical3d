"""moya's render engine for Blender: Blender's Hydra render engine, given moya's render delegate.

Blender exports its scene to Hydra and renders it through the delegate hdMoya, in hdMoya/ beside
this file, for the final render and for the viewport. The delegate was built against Blender's
OpenUSD, and its plugInfo.json registers it with Blender's Plug when the add-on is registered.
"""

import pathlib

import bpy

bl_info = {
    "name": "moya",
    "author": "Joshua Farr",
    "version": (1, 0, 0),
    "blender": (5, 3, 0),
    "description": "moya's path tracer, through its Hydra render delegate",
    "category": "Render",
}

DELEGATE = pathlib.Path(__file__).resolve().parent / "hdMoya"

# Blender's passes and the AOV each reads: its name, its count of floats and its channels' letters.
# Depth is the distance along the camera's view, which moya's cameraDepth is; Hydra's depth is
# clip space.
PASSES = {
    "Combined": ("color", 4, "RGBA", "COLOR", "use_pass_combined"),
    "Depth": ("cameraDepth", 1, "Z", "VALUE", "use_pass_z"),
    "Normal": ("normal", 3, "XYZ", "VECTOR", "use_pass_normal"),
    "Position": ("position", 3, "XYZ", "VECTOR", "use_pass_position"),
    "UV": ("st", 3, "UVA", "VECTOR", "use_pass_uv"),
    "Vector": ("motion", 4, "XYZW", "VECTOR", "use_pass_vector"),
}


class MoyaSettings(bpy.types.PropertyGroup):
    """moya's settings for a scene, which the delegate reads as its render settings."""

    device: bpy.props.EnumProperty(
        name="Device",
        description="The device moya renders on",
        items=[("cpu", "CPU", "Render on the CPU"), ("gpu", "GPU", "Render on the GPU, or on the CPU when no GPU opens")],
        default="cpu",
    )
    samples: bpy.props.IntProperty(
        name="Samples",
        description="The samples each pixel takes in the final render",
        default=64,
        min=1,
    )
    denoise: bpy.props.BoolProperty(
        name="Denoise",
        description="Write the final render's beauty denoised",
        default=False,
    )


class MoyaRenderEngine(bpy.types.HydraRenderEngine):
    bl_idname = "MOYA"
    bl_label = "moya"
    bl_info = "moya's path tracer, through its Hydra render delegate"

    bl_use_preview = False
    bl_use_gpu_context = False
    bl_use_materialx = False

    bl_delegate_id = "v3d::moya::hydra::RendererPlugin"

    def get_render_settings(self, engine_type):
        settings = bpy.context.scene.moya
        result = {
            "moya:device": settings.device,
            "moya:interactive": engine_type == "VIEWPORT",
            # Blender reads the beauty in its working space, where moya's film holds ACEScg, and
            # its Hydra export gives a material's colours in that space without naming it
            "moya:bufferSpace": bpy.data.colorspace.working_space_interop_id,
            "moya:materialSpace": bpy.data.colorspace.working_space_interop_id,
        }
        if engine_type != "VIEWPORT":
            result["moya:samples"] = settings.samples
            result["moya:denoise"] = settings.denoise
            for name, (aov, _, _, _, _) in PASSES.items():
                result["aovToken:" + name] = aov
        return result

    def update_render_passes(self, scene, render_layer):
        for name, (_, floats, letters, kind, used) in PASSES.items():
            if getattr(render_layer, used):
                self.register_pass(scene, render_layer, name, floats, letters, kind)


class MOYA_PT_settings(bpy.types.Panel):
    bl_space_type = "PROPERTIES"
    bl_region_type = "WINDOW"
    bl_context = "render"
    bl_label = "moya"
    COMPAT_ENGINES = {"MOYA"}

    @classmethod
    def poll(cls, context):
        return context.engine in cls.COMPAT_ENGINES

    def draw(self, context):
        layout = self.layout
        layout.use_property_split = True
        settings = context.scene.moya
        layout.prop(settings, "device")
        layout.prop(settings, "samples")
        layout.prop(settings, "denoise")


CLASSES = (MoyaSettings, MoyaRenderEngine, MOYA_PT_settings)


def register():
    from pxr import Plug

    Plug.Registry().RegisterPlugins(str(DELEGATE))
    for cls in CLASSES:
        bpy.utils.register_class(cls)
    bpy.types.Scene.moya = bpy.props.PointerProperty(type=MoyaSettings)


def unregister():
    del bpy.types.Scene.moya
    for cls in reversed(CLASSES):
        bpy.utils.unregister_class(cls)
