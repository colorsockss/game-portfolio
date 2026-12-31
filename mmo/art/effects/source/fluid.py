# 폭발과 연기의 플립북을 기체 시뮬레이션으로 굽는다. 8×8칸, 칸마다 256 px, sRGB. R 불의 밝기, G 빛을 받은 연기의 밝기, B 가림(알파), A는 1이다.
#
#   /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 --python mmo/art/effects/source/fluid.py -- <blast|smoke> [출력 폴더]
import math
import os
import sys
import tempfile

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[sys.argv.index("--") + 1:]
KIND = args[0]
OUT = args[1] if len(args) > 1 else os.path.dirname(HERE)
CELLS, SIZE = 8, 256
SETTINGS = {
    # 짧게 터지는 연료, 이후에는 식으면서 말려 올라가는 연기.
    "blast": dict(frames=64, stop=5, fuel=4., density=.35, heat=1.2, speed=4.6, vorticity=.42, rise=.32, dissolve=56, resolution=104),
    "smoke": dict(frames=64, stop=9, fuel=0., density=1.1, heat=.4, speed=3.0, vorticity=.36, rise=.16, dissolve=56, resolution=104),
}[KIND]
work = tempfile.mkdtemp(prefix="fluid_")
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.frame_start, scene.frame_end = 1, SETTINGS["frames"]

bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, .35))
domain = bpy.context.object
domain.scale = (4, 4, 4)
bpy.ops.object.transform_apply(scale=True)
fluid = domain.modifiers.new("Fluid", "FLUID")
fluid.fluid_type = "DOMAIN"
d = fluid.domain_settings
d.domain_type = "GAS"
d.resolution_max = SETTINGS["resolution"]
d.cache_directory = work
d.cache_type = "ALL"
d.cache_frame_start, d.cache_frame_end = 1, SETTINGS["frames"]
d.alpha, d.beta = SETTINGS["rise"], SETTINGS["rise"] * 1.6
d.vorticity = SETTINGS["vorticity"]
d.use_dissolve_smoke, d.dissolve_speed = True, SETTINGS["dissolve"]
d.burning_rate, d.flame_smoke, d.flame_vorticity = .30, .8, 1.
d.flame_ignition, d.flame_max_temp = 1.5, 3.2
d.use_noise = False
for side in ("top", "bottom", "left", "right", "front", "back"):
    setattr(d, "use_collision_border_" + side, False)

# 고르지 않은 덩어리 여럿이 바깥으로 튀어 나가야 버섯 하나가 아니라 뭉게뭉게 갈라진다.
rng = np.random.default_rng(7 if KIND == "blast" else 19)
for k in range(16):
    # 구를 고르게 나눈 방향. 한쪽으로 쏠리지 않는다.
    z = 1 - (2 * k + 1) / 16
    turn = 2.39996 * k
    axis = np.array([math.cos(turn) * math.sqrt(1 - z * z), math.sin(turn) * math.sqrt(1 - z * z), z]) + rng.normal(size=3) * .22
    axis /= np.linalg.norm(axis)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=rng.uniform(.10, .22), location=tuple(axis * rng.uniform(.26, .46) + np.array([0, 0, .1])))
    ball = bpy.context.object
    m = ball.modifiers.new("Fluid", "FLUID")
    m.fluid_type = "FLOW"
    f = m.flow_settings
    f.flow_type = "BOTH" if SETTINGS["fuel"] else "SMOKE"
    f.flow_behavior = "INFLOW"
    f.density, f.temperature = SETTINGS["density"], SETTINGS["heat"]
    if SETTINGS["fuel"]:
        f.fuel_amount = SETTINGS["fuel"]
    f.use_initial_velocity = True
    f.velocity_coord = tuple(axis * SETTINGS["speed"] * rng.uniform(.5, 1.25))
    f.use_inflow = True
    f.keyframe_insert("use_inflow", frame=1)
    f.use_inflow = False
    f.keyframe_insert("use_inflow", frame=SETTINGS["stop"] - int(rng.integers(0, 3)))
    ball.hide_render = True

with bpy.context.temp_override(object=domain, active_object=domain, selected_objects=[domain]):
    bpy.ops.fluid.bake_all()

material = bpy.data.materials.new("Volume")
material.use_nodes = True
tree = material.node_tree
tree.nodes.clear()
output = tree.nodes.new("ShaderNodeOutputMaterial")
volume = tree.nodes.new("ShaderNodeVolumePrincipled")
volume.inputs["Color"].default_value = (.82, .82, .82, 1)
volume.inputs["Density"].default_value = 9 if KIND == "smoke" else 6
volume.inputs["Anisotropy"].default_value = .15
flame = tree.nodes.new("ShaderNodeAttribute")
flame.attribute_name = "flame"
power = tree.nodes.new("ShaderNodeMath")
power.operation = "POWER"
power.inputs[1].default_value = 2.4
gain = tree.nodes.new("ShaderNodeMath")
gain.operation = "MULTIPLY"
gain.inputs[1].default_value = 0
tree.links.new(flame.outputs["Fac"], power.inputs[0])
tree.links.new(power.outputs[0], gain.inputs[0])
tree.links.new(gain.outputs[0], volume.inputs["Emission Strength"])
volume.inputs["Emission Color"].default_value = (1, 1, 1, 1)
tree.links.new(volume.outputs[0], output.inputs["Volume"])
domain.data.materials.append(material)

camera = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
scene.collection.objects.link(camera)
scene.camera = camera
camera.data.type, camera.data.ortho_scale = "ORTHO", 4
# 게임 카메라처럼 조금 내려다본다.
camera.location, camera.rotation_euler = (0, -8 * math.cos(.5), .35 + 8 * math.sin(.5)), (math.pi / 2 - .5, 0, 0)
sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
sun.data.energy, sun.data.angle = 5.5, .2
sun.rotation_euler = (-.35, .75, 0)
scene.collection.objects.link(sun)
scene.world = bpy.data.worlds.new("World")
scene.world.use_nodes = True
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (.12, .12, .12, 1)

scene.render.engine = "CYCLES"
prefs = bpy.context.preferences.addons["cycles"].preferences
prefs.compute_device_type = "METAL"
prefs.get_devices()
for device in prefs.devices:
    device.use = True
c = scene.cycles
c.device, c.samples, c.use_denoising, c.volume_bounces = "GPU", 24, True, 2
scene.render.film_transparent = True
scene.render.resolution_x = scene.render.resolution_y = SIZE
scene.render.image_settings.file_format = "OPEN_EXR"
scene.view_settings.view_transform = "Standard"


def shoot(name):
    scene.render.filepath = os.path.join(work, name)
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(scene.render.filepath + ".exr")
    pixels = np.empty(SIZE * SIZE * 4, np.float32)
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    return pixels.reshape(SIZE, SIZE, 4)[::-1]


sheet = np.zeros((CELLS * SIZE, CELLS * SIZE, 4), np.float32)
sheet[..., 3] = 1
for n in range(CELLS * CELLS):
    # 터지는 순간을 촘촘히 담는다.
    scene.frame_set(3 + round((n / 63) ** 1.25 * (SETTINGS["frames"] - 3)))
    row, column = divmod(n, CELLS)
    cell = sheet[row * SIZE:(row + 1) * SIZE, column * SIZE:(column + 1) * SIZE]
    sun.data.energy = 5.5
    gain.inputs[1].default_value = 0
    lit = shoot("lit")
    cell[..., 1], cell[..., 2] = lit[..., :3].mean(-1) / np.maximum(lit[..., 3], .02) * np.minimum(lit[..., 3] * 8, 1), lit[..., 3]
    if SETTINGS["fuel"]:
        sun.data.energy = 0
        gain.inputs[1].default_value = 14
        cell[..., 0] = np.maximum(shoot("fire")[..., :3].mean(-1) - .04 * lit[..., 3], 0)
print(f"[fluid] {KIND}: fire {sheet[...,0].max():.2f}, light {np.percentile(sheet[...,1][sheet[...,2]>.3],99):.2f}, cover {(sheet[...,2]>.1).mean():.2f}")
if SETTINGS["fuel"]:
    sheet[..., 0] = np.clip(sheet[..., 0] / np.percentile(sheet[..., 0][sheet[..., 0] > .05], 99), 0, 1)
sheet[..., 1] = np.clip(sheet[..., 1] / np.percentile(sheet[..., 1][sheet[..., 2] > .3], 99.5), 0, 1)
# 표본 24개의 렌더링 잡음을 걷는다. 게임에서 두세 배로 늘어나면 연기에 자갈이 박힌 것처럼 보인다. 불(R)은 잡음이 없어 그대로 둔다.
for _ in range(2):
    for side in (0, 1):
        sheet[..., 1:3] = sum(w * np.roll(sheet[..., 1:3], n, side) for n, w in zip(range(-2, 3), (.0625, .25, .375, .25, .0625)))
# 칸의 가장자리에 닿은 연기가 네모나게 잘리지 않게 한다.
axis = np.abs((np.arange(SIZE) + .5) / SIZE * 2 - 1)
fade = np.clip((1 - axis) / .14, 0, 1)
sheet[..., :3] *= np.tile(np.minimum(fade[:, None], fade[None, :]), (CELLS, CELLS))[..., None]
# 게임은 이 그림을 sRGB로 읽는다. 어두운 단계를 아낀다.
sheet[..., :3] = np.where(sheet[..., :3] <= .0031308, sheet[..., :3] * 12.92, 1.055 * np.maximum(sheet[..., :3], 1e-6) ** (1 / 2.4) - .055)
image = bpy.data.images.new("sheet", CELLS * SIZE, CELLS * SIZE, alpha=False)
image.colorspace_settings.name = "Non-Color"
image.pixels.foreach_set(np.clip(sheet, 0, 1)[::-1].ravel())
image.filepath_raw = os.path.join(OUT, f"fluid_{KIND}.png")
image.file_format = "PNG"
image.save()
