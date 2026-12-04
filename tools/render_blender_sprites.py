"""
Headless Blender 5.x Cycles script to render physically-lit 3D Ulm hardware sprites for Butter:
  - build/blender/knob49.png    (196x196 -> 49x49 matte-black rotary knob)
  - build/blender/knob25.png    (100x100 -> 25x25 compact rotary knob)
  - build/blender/cap25.png     (100x44  -> 25x11 mixer fader cap, #B8B4AA)
  - build/blender/cap26.png     (104x44  -> 26x11 master fader cap, #F2EFE8)
  - build/blender/cap27.png     (108x44  -> 27x11 macro fader cap, #B8B4AA)
  - build/blender/logo.png      (240x144 -> 30x18 isometric waffle + two butter pats, BUT -> TER uphill, shaded left)

Run:
  /Applications/Blender.app/Contents/MacOS/Blender --background --python tools/render_blender_sprites.py
"""
import math, os, sys
import bpy
import bmesh
from mathutils import Vector, Euler

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "build", "blender")
os.makedirs(OUT, exist_ok=True)


def srgb_to_linear(hex_col):
    def c(v):
        v /= 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return (c((hex_col >> 16) & 255), c((hex_col >> 8) & 255), c(hex_col & 255), 1.0)


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 64
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.cycles.transparent_max_bounces = 4
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = 0.0

    world = bpy.data.worlds.new("World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs[0].default_value = (0.04, 0.039, 0.036, 1.0)
        bg.inputs[1].default_value = 0.45
    return scene


def make_mat(name, hex_col, roughness=0.45, metallic=0.0, coat=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = srgb_to_linear(hex_col)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    if "Coat Weight" in bsdf.inputs:
        bsdf.inputs["Coat Weight"].default_value = coat
    return mat


def add_area_light(name, loc, rot_deg, energy, size, color=(1.0, 0.99, 0.97)):
    ld = bpy.data.lights.new(name, type="AREA")
    ld.energy = energy
    ld.size = size
    ld.color = color
    ob = bpy.data.objects.new(name, ld)
    bpy.context.collection.objects.link(ob)
    ob.location = loc
    ob.rotation_euler = tuple(math.radians(a) for a in rot_deg)
    return ob


def add_shadow_plane(z=0.0, size=20.0):
    bpy.ops.mesh.primitive_plane_add(size=size, location=(0, 0, z))
    pl = bpy.context.active_object
    pl.name = "ShadowCatcher"
    pl.is_shadow_catcher = True
    pl.data.materials.append(make_mat("GroundMat", 0x22211F, roughness=0.9))
    return pl


def add_ortho_cam(loc, rot_deg, scale):
    cd = bpy.data.cameras.new("Cam")
    cd.type = "ORTHO"
    cd.ortho_scale = scale
    cd.clip_start = 0.01
    cd.clip_end = 100.0
    cam = bpy.data.objects.new("Cam", cd)
    bpy.context.collection.objects.link(cam)
    cam.location = loc
    cam.rotation_euler = tuple(math.radians(a) for a in rot_deg)
    bpy.context.scene.camera = cam
    return cam


def set_smooth(obj):
    for p in obj.data.polygons:
        p.use_smooth = True


def render_to(scene, filename, w, h):
    scene.render.resolution_x = w
    scene.render.resolution_y = h
    scene.render.resolution_percentage = 100
    scene.render.filepath = os.path.join(OUT, filename)
    bpy.ops.render.render(write_still=True)


def render_knobs():
    scene = clear_scene()
    add_shadow_plane(0.0, 12.0)

    # Dieter Rams / Braun Atelier stepped cylindrical matte-black rotary knob (lathed profile via bmesh)
    mesh = bpy.data.meshes.new("KnobMesh")
    bm = bmesh.new()
    # Profile (r, z): crisp machined base skirt -> matte-black cylinder -> subtle satin chamfer -> recessed Braun cap ring -> flat matte-black cap
    profile = [
        (0.84, 0.00),
        (0.86, 0.04),
        (0.86, 0.14),
        (0.83, 0.22),
        (0.81, 0.56),
        (0.79, 0.62),
        (0.75, 0.64),
        (0.72, 0.632),  # subtle Braun Atelier cap seam
        (0.69, 0.64),
        (0.32, 0.639),
        (0.001, 0.638),
    ]
    segs = 96
    rings = []
    for r, z in profile:
        ring = []
        for i in range(segs):
            a = 2.0 * math.pi * i / segs
            ring.append(bm.verts.new((r * math.cos(a), r * math.sin(a), z)))
        rings.append(ring)
    for k in range(len(rings) - 1):
        for i in range(segs):
            j = (i + 1) % segs
            f = bm.faces.new((rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]))
            f.material_index = 1 if k >= 7 else 0
    top_f = bm.faces.new(rings[-1])
    top_f.material_index = 1
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()

    knob = bpy.data.objects.new("UlmKnob", mesh)
    bpy.context.collection.objects.link(knob)
    set_smooth(knob)
    # Material 0: machined satin-anodized outer skirt & chamfer rim (crisp #4A4945 catchlight)
    bevel_mat = make_mat("BevelAnodized", 0x161513, roughness=0.40, metallic=0.22, coat=0.08)
    # Material 1: deep matte Braun carbon cap (renders true #0E0D0C..#141311 for crisp text & pointer legibility)
    cap_mat = make_mat("CapMatteBlack", 0x050504, roughness=0.78, metallic=0.0, coat=0.0)
    bsdf_c = cap_mat.node_tree.nodes.get("Principled BSDF")
    if "Specular IOR Level" in bsdf_c.inputs:
        bsdf_c.inputs["Specular IOR Level"].default_value = 0.12
    knob.data.materials.append(bevel_mat)
    knob.data.materials.append(cap_mat)

    # Broad soft studio lighting: clean satin rim highlight + tight grounded shadow, zero specular glare on cap
    add_area_light("Key", (-1.5, 1.9, 4.4), (24, -18, 0), energy=185.0, size=2.6, color=(1.0, 0.99, 0.97))
    add_area_light("Rim", (2.1, -1.7, 2.5), (-32, 30, 0), energy=50.0, size=2.4, color=(0.95, 0.96, 1.0))
    add_area_light("TopFill", (0.0, 0.0, 5.4), (0, 0, 0), energy=12.0, size=4.4)

    # Top-down ortho camera with generous margin around the tight shadow for Braun graduation ticks
    add_ortho_cam((0.0, -0.04, 6.0), (0, 0, 0), scale=2.16)
    render_to(scene, "knob49.png", 196, 196)
    render_to(scene, "knob25.png", 100, 100)


def render_fader_caps():
    for fname, pw, ph, hex_col in [
        ("cap25.png", 100, 44, 0xB8B4AA),
        ("cap26.png", 104, 44, 0xF2EFE8),
        ("cap27.png", 108, 44, 0xB8B4AA),
    ]:
        scene = clear_scene()
        add_shadow_plane(0.0, 12.0)

        aspect = pw / float(ph)
        # Machined fader cap with beveled edges and gentle finger scoop along Y
        w = aspect * 0.92
        d = 0.78
        h = 0.42
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0, 0.04, h * 0.5))
        cap = bpy.context.active_object
        cap.scale = (w, d, h)
        bpy.ops.object.transform_apply(scale=True)

        # Subdivide top slightly for concave scoop + bevel all edges
        bev = cap.modifiers.new("Bevel", "BEVEL")
        bev.width = 0.065
        bev.segments = 4
        bev.limit_method = "ANGLE"
        bpy.ops.object.modifier_apply(modifier="Bevel")
        set_smooth(cap)
        cap.data.materials.append(make_mat("CapMat", hex_col, roughness=0.38, metallic=0.12))

        add_area_light("Key", (-1.8, 3.0, 4.4), (30, -18, 0), energy=290.0, size=3.2)
        add_area_light("Fill", (2.4, -1.5, 3.6), (-22, 26, 0), energy=120.0, size=3.4)
        add_area_light("Top", (0.0, 0.0, 5.2), (0, 0, 0), energy=140.0, size=4.0)

        add_ortho_cam((0.0, -0.03, 6.0), (0, 0, 0), scale=aspect * 1.06)
        render_to(scene, fname, pw, ph)


def render_logo():
    """
    True 3D isometric Butter logo:
      - ceramic plate with raised rim
      - golden Belgian waffle with recessed 3D pockets
      - two 3D butter pats with lettered faces sloping uphill (facing bottom-right),
        reading BUT (lower-left) -> TER (upper-right) left-to-right, shaded sides on the left.
    """
    scene = clear_scene()
    # Isometric camera looking toward origin from (+1, -1, +1) direction:
    #   +X axis goes right-up (uphill ↗)
    #   +Y axis goes left-up  (↖)
    #   Wait: let's verify standard isometric camera at (d, -d, d) looking at (0,0,0):
    #     camera right vector = normalize((1, 1, 0)) -> +X goes bottom-right? Wait:
    #     Let's check! Camera at (-d, -d, d) looking at (0,0,0):
    #       view dir = (+1, +1, -1)
    #       right    = view x (0,0,1) = (+1, -1, 0)  -> +X goes RIGHT-UP? Let's compute screen coords:
    #       dot((1,0,0), right) = +0.707 (RIGHT), dot((1,0,0), up) = dot((1,0,0), (-1,-1,2)/sqrt6) = -0.408 (DOWN)
    #       dot((0,1,0), right) = -0.707 (LEFT),  dot((0,1,0), up) = -0.408 (DOWN)
    #     Aha! Camera at (+d, -d, +d) looking at (0,0,0):
    #       view dir = (-1, +1, -1)
    #       right    = normalize(view x (0,0,1)) = normalize((+1, +1, 0))
    #       up       = normalize(right x view)   = normalize((-1, +1, +2))
    #       Check +Y (0,1,0): screen_x = +0.707 (RIGHT!), screen_y = +0.408 (UP! UPHILL ↗!!)
    #       Check +X (1,0,0): screen_x = +0.707 (RIGHT!), screen_y = -0.408 (DOWN! ↘)
    #       SO WITH CAMERA AT (+d, -d, +d):
    #         - A box aligned along +Y has its LONG side facing +X (BOTTOM-RIGHT!) and sloping UPHILL ↗!
    #         - Its SHORT end faces -Y (BOTTOM-LEFT = LEFT SIDE!)!
    #         - Placing BUT at negative Y and TER at positive Y reads BUT (lower-left) -> TER (upper-right) LEFT-TO-RIGHT!
    #         - Lighting from (+X, -Y, +Z) / right-front makes the +X (bottom-right) lettered face BRIGHT and the -Y (left) end face SHADED!

    plate_mat = make_mat("Plate", 0xD9D6CE, roughness=0.35)
    plate_in_mat = make_mat("PlateInner", 0xC9C5BB, roughness=0.40)
    waffle_mat = make_mat("Waffle", 0xC98B2E, roughness=0.65)
    pocket_mat = make_mat("WafflePocket", 0x8F5A14, roughness=0.80)
    butter_mat = make_mat("Butter", 0xF7D754, roughness=0.28, coat=0.25)
    text_mat = make_mat("ButterText", 0x7A4E06, roughness=0.60)

    # 1. Ceramic plate (cylindrical dish)
    bpy.ops.mesh.primitive_cylinder_add(vertices=64, radius=1.95, depth=0.14, location=(0, 0, -0.07))
    plate = bpy.context.active_object
    bev = plate.modifiers.new("Bevel", "BEVEL")
    bev.width = 0.04
    bev.segments = 3
    bpy.ops.object.modifier_apply(modifier="Bevel")
    set_smooth(plate)
    plate.data.materials.append(plate_mat)

    bpy.ops.mesh.primitive_cylinder_add(vertices=64, radius=1.48, depth=0.04, location=(0, 0, -0.005))
    dish = bpy.context.active_object
    set_smooth(dish)
    dish.data.materials.append(plate_in_mat)

    # 2. Square Belgian waffle with real 3D waffle grid ridges
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0, 0, 0.14))
    waffle = bpy.context.active_object
    waffle.scale = (2.15, 2.15, 0.24)
    bpy.ops.object.transform_apply(scale=True)
    bev = waffle.modifiers.new("Bevel", "BEVEL")
    bev.width = 0.03
    bev.segments = 2
    bpy.ops.object.modifier_apply(modifier="Bevel")
    waffle.data.materials.append(waffle_mat)

    # Dark recessed waffle grid pockets on top (6x6 pockets)
    for ix in range(6):
        for iy in range(6):
            px = -0.82 + ix * 0.328
            py = -0.82 + iy * 0.328
            bpy.ops.mesh.primitive_cube_add(size=1.0, location=(px, py, 0.255))
            pk = bpy.context.active_object
            pk.scale = (0.21, 0.21, 0.04)
            bpy.ops.object.transform_apply(scale=True)
            pk.data.materials.append(pocket_mat)

    # 3. Two 3D butter pats along +Y (BUT at lower-left y=-0.56, TER at upper-right y=+0.56)
    #    Long lettered face faces +X (bottom-right, sloping uphill ↗); shaded end faces -Y (left)
    def add_pat(cx, cy, label):
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=(cx, cy, 0.44))
        pat = bpy.context.active_object
        pat.scale = (0.58, 0.94, 0.36)
        bpy.ops.object.transform_apply(scale=True)
        bev = pat.modifiers.new("Bevel", "BEVEL")
        bev.width = 0.025
        bev.segments = 2
        bpy.ops.object.modifier_apply(modifier="Bevel")
        set_smooth(pat)
        pat.data.materials.append(butter_mat)

        # Real 3D text on the +X face (facing bottom-right, reading uphill left-to-right!)
        bpy.ops.object.text_add(location=(cx + 0.295, cy, 0.41))
        txt = bpy.context.active_object
        txt.data.body = label
        txt.data.align_x = "CENTER"
        txt.data.align_y = "CENTER"
        txt.data.size = 0.36
        txt.data.extrude = 0.02
        txt.data.space_character = 0.92
        # Rotate text so its front faces +X and reads along +Y (uphill ↗)
        txt.rotation_euler = (math.radians(90), 0.0, math.radians(90))
        txt.data.materials.append(text_mat)

    add_pat(-0.08, -0.55, "BUT")
    add_pat(0.08, 0.55, "TER")

    # Lighting: bright top + front-right key light so top is #FBE38A, bottom-right (+X) is bright #F4CD45, left (-Y) is shaded #DDAE2A!
    add_area_light("TopKey", (0.5, 0.5, 5.5), (0, 0, 0), energy=340.0, size=3.5, color=(1.0, 0.99, 0.95))
    add_area_light("RightFaceKey", (4.5, 0.5, 2.2), (0, 62, 0), energy=260.0, size=3.0, color=(1.0, 0.97, 0.90))
    add_area_light("LeftShadowFill", (-2.0, -4.5, 1.8), (68, 0, -24), energy=35.0, size=2.5, color=(0.95, 0.92, 0.88))

    # True isometric orthographic camera at (+d, -d, +d) looking at (0, 0, 0.12)
    d = 8.0
    cam = add_ortho_cam((d, -d, d + 0.12), (0, 0, 0), scale=4.55)
    # Point camera directly at (0, 0, 0.12)
    direction = Vector((0.0, 0.0, 0.12)) - cam.location
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()

    render_to(scene, "logo.png", 240, 144)


if __name__ == "__main__":
    render_knobs()
    render_fader_caps()
    render_logo()
    print("Blender sprites rendered to", OUT)
