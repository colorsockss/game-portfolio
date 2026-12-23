# 땅 텍스처 여덟 벌(풀밭·숲 바닥·흙·돌길·그을린 땅·바위·모래·눈)을 실제 요철에서 굽는다. 색과 표면 값이 같은 형상에서 나와 빛을 받으면 결이 살아난다.
#   - <이름>.png: 1024² 색(sRGB). 그늘을 굽지 않은 표면색이다.
#   - <이름>_surface.png: 거칠기, 경사 Y, 가림, 경사 X. 경사는 0.5 + 기울기 / 3.2이고 V는 아래가 양수다(M_Ground가 3.2를 곱해 되돌림).
# 풀잎과 낙엽은 메시를 바로 위에서 찍고, 돌과 흙은 높이 지도에서 계산한다. 블러는 FFT라 네 변이 저절로 이어진다.
#
#   /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 --python mmo/art/ground/source/bake.py -- [출력 폴더] [이름 ...]
import os
import sys
import tempfile

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else os.path.dirname(HERE)
N = 1024
FREQ = np.fft.fftfreq(N)[:, None] ** 2 + np.fft.rfftfreq(N)[None, :] ** 2


def blur(a, radius):
    return np.fft.irfft2(np.fft.rfft2(a) * np.exp(-2 * np.pi ** 2 * radius ** 2 * FREQ), s=(N, N))


def noise(rng, radius):
    """평균 0, 표준편차 1인 타일 노이즈."""
    a = blur(rng.standard_normal((N, N)), radius)
    return (a - a.mean()) / a.std()


def fbm(rng, radius, octaves=5, gain=.55):
    a = sum(noise(rng, max(.6, radius / 2 ** i)) * gain ** i for i in range(octaves))
    return a / a.std()


def step(a, lo, hi):
    t = np.clip((a - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return a + (b - a) * (t[..., None] if np.ndim(t) == 2 and np.ndim(a - b) in (1, 3) else t)


def srgb(c):
    return np.where(c <= .0031308, c * 12.92, 1.055 * np.maximum(c, 1e-6) ** (1 / 2.4) - .055)


def save(path, a):
    a = np.clip(a, 0, 1)
    if a.shape[2] == 3:
        a = np.dstack((a, np.ones((N, N))))
    image = bpy.data.images.new("out", N, N, alpha=True)
    image.colorspace_settings.name = "Non-Color"
    image.alpha_mode = "CHANNEL_PACKED"
    image.pixels.foreach_set(a[::-1].astype(np.float32).ravel())
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    bpy.data.images.remove(image)


def occlusion(height, size, strength=.8):
    """높이(m)에서 주변보다 낮은 만큼 어둡게 한다. 넓이에 견준 깊이라 텍스처의 크기와 상관없다."""
    deep = sum(np.maximum(0, blur(height, r) - height) / (r * size / N) for r in (2, 5, 12, 28))
    return np.clip(1 - deep * strength, .12, 1)


def write(name, color, rough, slope_x, slope_y, ao):
    save(os.path.join(OUT, name + ".png"), srgb(np.clip(color, 0, 1)))
    enc = [np.clip(.5 + np.clip(s, -1.55, 1.55) / 3.2, 0, 1) for s in (slope_y, slope_x)]
    save(os.path.join(OUT, name + "_surface.png"), np.dstack((rough, enc[0], ao, enc[1])))
    luma = color @ np.array([.2126, .7152, .0722])
    print(f"[ground] {name}: albedo {luma.mean():.3f} ±{luma.std():.3f}, slope {np.hypot(slope_x, slope_y).mean():.2f}, ao {ao.mean():.2f}")


def slopes(height, size):
    """법선의 접선 성분: 높이가 u, v로 올라가면 음수다."""
    texel = size / N
    return ((np.roll(height, 1, 1) - np.roll(height, -1, 1)) / (2 * texel),
            (np.roll(height, 1, 0) - np.roll(height, -1, 0)) / (2 * texel))


# ── 높이 지도 ──────────────────────────────────────────────
def stamp_stones(rng, height, count, lo, hi, size, buried=.45, sharp=2.6):
    """반쯤 묻힌 각진 돌을 찍는다. 돌마다 번호와 표면 위로 나온 정도를 돌려준다."""
    texel = size / N
    ident = np.zeros((N, N), np.int32)
    for k in range(count):
        r = lo * (hi / lo) ** (rng.random() ** 2.4)
        cx, cy = rng.random(2) * N
        reach = int(np.ceil(r * 1.35 / texel)) + 1
        ix, iy = np.arange(-reach, reach + 1) + int(cx), np.arange(-reach, reach + 1) + int(cy)
        dx, dy = np.meshgrid((ix - cx) * texel, (iy - cy) * texel)
        turn, flat = rng.random() * np.pi, rng.uniform(.62, 1)
        u, v = dx * np.cos(turn) + dy * np.sin(turn), (dy * np.cos(turn) - dx * np.sin(turn)) / flat
        # 임의의 절단면 여섯 개로 깎아 각을 낸다.
        angles = np.sort(rng.random(6)) * 2 * np.pi
        cut = np.max([u * np.cos(a) + v * np.sin(a) for a in angles], axis=0)
        d = np.maximum(np.hypot(u, v) * .80, cut * 1.12) / r
        top = r * rng.uniform(.5, .82) * (1 - np.clip(d, 0, 1) ** sharp) ** .8 + (u * rng.normal(0, .16) + v * rng.normal(0, .16))
        rows, cols = np.ix_(iy % N, ix % N)
        ground = height[rows, cols]
        base = height[int(cy) % N, int(cx) % N] - r * buried * .5
        new = base + top
        hit = (d < 1) & (new > ground)
        height[rows, cols] = np.where(hit, new, ground)
        ident[rows, cols] = np.where(hit, k + 1, ident[rows, cols])
    return ident


def dirt(rng):
    size = 4.32
    soil = fbm(rng, 90, 7, .56) * .011 + fbm(rng, 7, 4, .7) * .0034
    # 마른 흙이 갈라져 덩이진 자리.
    clod = np.abs(fbm(rng, 26, 3))
    soil -= .010 * (1 - step(clod, .02, .20)) * step(fbm(rng, 120, 2), -.2, .9)
    height = soil.copy()
    ident = stamp_stones(rng, height, 4200, .006, .056, size)
    stone = ident > 0
    tone = fbm(rng, 60, 5)
    color = mix(np.array([.096, .066, .043]), np.array([.190, .138, .092]), step(tone + soil * 40, -1.3, 1.6))
    color = mix(color, np.array([.072, .050, .034]), .7 * step(-soil + blur(soil, 10), .001, .008))
    table = np.vstack((np.zeros(3), np.array([.098, .083, .067]) + np.array([.150, .130, .103]) * rng.random((4200, 1)) ** 1.5))
    speckle = 1 + .13 * noise(rng, 1.2)
    color = np.where(stone[..., None], table[ident] * speckle[..., None], color * (1 + .10 * noise(rng, .9))[..., None])
    sx, sy = slopes(blur(height, .8), size)
    write("dirt", color, np.where(stone, .62, .86) + .05 * noise(rng, 5), sx, sy, occlusion(height, size, 1.3))


def cells(rng, columns, rows, jitter=.34):
    """어긋난 칸의 보로노이. 가장 가까운 칸 번호와 경계까지의 거리(칸의 폭 기준)를 준다. 행마다 반 칸씩 민다."""
    px, py = np.meshgrid((np.arange(N) + .5) / N * columns, (np.arange(N) + .5) / N * rows)
    wx, wy = fbm(rng, 14, 3) * .035, fbm(rng, 14, 3) * .035
    px, py = px + wx, py + wy
    jx, jy = rng.uniform(-jitter, jitter, (rows, columns)), rng.uniform(-jitter * .6, jitter * .6, (rows, columns))
    gx, gy = np.floor(px).astype(int), np.floor(py).astype(int)
    first, second = np.full((N, N), 9.), np.full((N, N), 9.)
    points, owner = np.zeros((N, N, 2)), np.zeros((N, N), int)
    near = []
    for oy in range(-2, 3):
        for ox in range(-2, 3):
            cy, cx = gy + oy, gx + ox
            r, c = cy % rows, cx % columns
            x, y = cx + .5 + jx[r, c] + .5 * (r % 2) - .25, cy + .5 + jy[r, c]
            near.append((x, y, r * columns + c))
            d = np.maximum(np.abs(px - x), np.abs(py - y)) * .55 + np.hypot(px - x, py - y) * .45
            closer = d < first
            second = np.where(closer, first, np.minimum(second, d))
            points[..., 0], points[..., 1] = np.where(closer, x, points[..., 0]), np.where(closer, y, points[..., 1])
            owner = np.where(closer, r * columns + c, owner)
            first = np.where(closer, d, first)
    return owner, second - first, px - points[..., 0], py - points[..., 1]


def cobble(rng):
    size = 12.
    # 가로 26, 세로 30개: 돌 하나가 약 45 × 40 cm다. 기본 시점에서 돌마다 윗면과 모서리가 구별되는 크기다.
    owner, edge, ox, oy = cells(rng, 26, 30)
    count = 26 * 30
    lift, tilt = rng.normal(0, .013, count), rng.normal(0, .055, (count, 2))
    chip = fbm(rng, 5, 4)
    body = step(edge + .035 * chip, .035, .27) ** .55
    face = fbm(rng, 9, 5, .62)
    height = (body * .068 + lift[owner] * body + (tilt[owner, 0] * ox + tilt[owner, 1] * oy) * .45 * body + face * .0032 * body)
    height += (1 - body) * fbm(rng, 3, 3) * .005
    # 넷에 하나쯤은 금이 갔다.
    crack = np.abs(fbm(rng, 34, 4) + rng.normal(0, .8, count)[owner])
    cracked = (rng.random(count) < .28)[owner]
    fissure = cracked * (1 - step(crack, .0, .055)) * body
    height -= .014 * fissure
    hue = rng.random(count)[owner]
    value = rng.uniform(.62, 1.24, count)[owner]
    stone = mix(np.array([.150, .150, .152]), np.array([.225, .196, .160]), step(hue, .15, .95)) * value[..., None]
    stone *= (1 + .16 * face)[..., None]
    # 모서리는 닳아 밝고, 줄눈에는 젖은 흙과 이끼가 끼었다.
    rim = step(edge, .10, .22) * (1 - step(edge, .22, .42))
    stone *= (1 + .30 * rim * step(chip, -.6, 1.))[..., None]
    joint = mix(np.array([.040, .032, .022]), np.array([.050, .062, .022]), step(fbm(rng, 40, 4), .1, 1.2))
    color = mix(joint, stone, step(body, .25, .72))
    color = mix(color, joint * .8, fissure * .85)
    stain = step(fbm(rng, 70, 5), .2, 1.6)
    color *= (1 - .30 * stain)[..., None]
    rough = np.clip(.60 - .20 * stain + .07 * face + .26 * (1 - body), .2, .95)
    sx, sy = slopes(blur(height, .9), size)
    write("cobble", color, rough, sx * 1.35, sy * 1.35, occlusion(height, size))


def scorched(rng):
    size = 6.
    plates = fbm(rng, 46, 6, .56)
    owner, edge, ox, oy = cells(rng, 9, 9, .46)
    lift, tilt = rng.normal(0, .017, 81), rng.normal(0, .06, (81, 2))
    ragged = edge + .05 * fbm(rng, 8, 4)
    body = step(ragged, .0, .11)
    fine = np.abs(fbm(rng, 22, 4))
    hair = (1 - step(fine, .0, .05)) * step(fbm(rng, 90, 2), -.3, .8)
    height = plates * .008 + body * .030 + lift[owner] + (tilt[owner, 0] * ox + tilt[owner, 1] * oy) * .6 - hair * .007 + fbm(rng, 4, 4) * .0021
    ident = stamp_stones(rng, height, 1500, .008, .07, size, .3)
    color = mix(np.array([.034, .031, .031]), np.array([.120, .108, .101]), step(plates + .8 * lift[owner] / .017 * .4, -1.4, 1.7))
    color = mix(np.array([.016, .013, .012]), color, step(body, .1, .8))
    color = mix(color, np.array([.20, .185, .17]), .55 * step(fbm(rng, 55, 6), .7, 2.1))
    color *= (1 - .5 * hair)[..., None]
    stone = ident > 0
    color = np.where(stone[..., None], (np.array([.105, .098, .094]) * (.6 + rng.random(1501)[ident] * .9)[..., None]), color)
    sx, sy = slopes(blur(height, .8), size)
    write("scorched", color * (1 + .1 * noise(rng, 1.1))[..., None], np.clip(.66 + .1 * plates, .35, .95), sx, sy, occlusion(height, size, 1.1))


def rock(rng):
    """닳은 석판의 윗면. 전투 구역의 포장과 마을의 석판이 함께 쓴다. 줄눈은 없다."""
    size = 5.
    # 층이 떨어져 나간 자리: 높이를 계단으로 자르고 턱만 남긴다.
    broad = fbm(rng, 70, 7, .58)
    level = np.floor(broad * 1.7)
    shelf = level + step(broad * 1.7 - level, .0, .16)
    pits = step(fbm(rng, 5, 3), 1.15, 2.1)
    fine = np.abs(fbm(rng, 40, 5))
    crack = (1 - step(fine, .0, .032)) * step(fbm(rng, 110, 2), -.1, .8)
    height = shelf * .0085 + fbm(rng, 16, 5, .62) * .0042 - pits * .0065 - crack * .013
    tone = fbm(rng, 36, 6)
    color = mix(np.array([.128, .125, .121]), np.array([.196, .188, .172]), step(tone + .35 * (shelf - shelf.mean()), -1.7, 1.8))
    color *= (1 - .22 * pits - .45 * crack + .10 * noise(rng, 1.1))[..., None]
    lichen = step(fbm(rng, 30, 5), 1.1, 2.) * .4
    color = mix(color, np.array([.190, .185, .130]), lichen)
    sx, sy = slopes(blur(height, .7), size)
    write("rock", color, np.clip(.56 + .10 * fbm(rng, 24, 4) + .2 * pits, .25, .95), sx * 1.2, sy * 1.2, occlusion(height, size, 1.2))


def ripples(rng, waves, sharp, wander):
    """한쪽으로 기운 바람 물결. waves는 타일을 가로지르는 물결의 수(정수라 이어진다)."""
    x, y = np.meshgrid(np.arange(N) / N, np.arange(N) / N)
    phase = waves[0] * x + waves[1] * y + fbm(rng, 110, 3) * wander
    f = phase - np.floor(phase)
    return np.where(f < sharp, f / sharp, (1 - f) / (1 - sharp)) ** 1.3


def sand(rng):
    size = 6.
    # 물결은 바람이 닿은 자리에만 남기고 나머지는 고른 모래로 비운다. 온 바닥에 깔면 지문처럼 보인다.
    patch = step(fbm(rng, 130, 3), -.2, 1.1)
    wave = ripples(rng, (7, 24), .74, 1.5)
    height = wave * .020 * (.05 + .95 * patch) + fbm(rng, 60, 5) * .009 + fbm(rng, 2.2, 2) * .0011
    ident = stamp_stones(rng, height, 900, .007, .045, size)
    stone = ident > 0
    color = mix(np.array([.235, .180, .112]), np.array([.40, .322, .215]), step(fbm(rng, 46, 6) + (wave - .5) * .75 * patch, -1.6, 1.7))
    color *= (1 + .10 * noise(rng, .8))[..., None]
    color = np.where(stone[..., None], (np.array([.19, .165, .13]) * (.6 + .9 * rng.random(901)[ident])[..., None]), color)
    sx, sy = slopes(blur(height, .8), size)
    write("sand", color, np.where(stone, .6, .84), sx, sy, occlusion(height, size, .8))


def snow(rng):
    size = 7.
    drift = fbm(rng, 120, 5, .5)
    wave = ripples(rng, (3, 11), .80, .45) * step(fbm(rng, 140, 2), .1, 1.4)
    crust = fbm(rng, 30, 4)
    broken = step(crust, .55, .72)
    height = drift * .052 + wave * .016 + broken * .012 + fbm(rng, 5, 4) * .0024
    # 바람에 드러난 얼음 알갱이.
    ident = stamp_stones(rng, height, 700, .008, .05, size, .5)
    stone = ident > 0
    color = mix(np.array([.50, .56, .64]), np.array([.80, .82, .84]), step(drift * .5 + (wave - .4) + .4 * broken, -.9, 1.1))
    color = np.where(stone[..., None], np.array([.62, .71, .80]), color * (1 + .035 * noise(rng, .9))[..., None])
    sx, sy = slopes(blur(height, 1.), size)
    write("snow", color, np.clip(np.where(stone, .3, .62 - .22 * broken) + .04 * noise(rng, 1.), .2, .9), sx, sy, occlusion(height, size, .5))


# ── 메시를 위에서 찍는 면 ───────────────────────────────────
class Tile:
    """타일 하나의 삼각형을 모아 네 변을 감고, 색·법선·높이·가림을 직교 카메라로 찍는다."""

    def __init__(self, size):
        self.size, self.v, self.f, self.c, self.n = size, [], [], [], 0

    def add(self, vertices, faces, colors):
        """vertices (k, m, 3), faces (t, 3), colors (k, m, 3): 같은 모양 k개."""
        k, m = vertices.shape[:2]
        self.v.append(vertices.reshape(-1, 3))
        self.c.append(colors.reshape(-1, 3))
        self.f.append((faces[None] + (np.arange(k) * m)[:, None, None]).reshape(-1, 3) + self.n)
        self.n += k * m

    def render(self):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        v, f, c = np.vstack(self.v), np.vstack(self.f), np.vstack(self.c)
        mesh = bpy.data.meshes.new("tile")
        mesh.vertices.add(len(v))
        mesh.vertices.foreach_set("co", v.astype(np.float32).ravel())
        mesh.loops.add(len(f) * 3)
        mesh.loops.foreach_set("vertex_index", f.astype(np.int32).ravel())
        mesh.polygons.add(len(f))
        mesh.polygons.foreach_set("loop_start", np.arange(0, len(f) * 3, 3, dtype=np.int32))
        mesh.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
        layer = mesh.color_attributes.new("Col", "FLOAT_COLOR", "POINT")
        layer.data.foreach_set("color", np.hstack((c, np.ones((len(c), 1)))).astype(np.float32).ravel())
        mesh.update()
        scene = bpy.context.scene
        for x in (-1, 0, 1):
            for y in (-1, 0, 1):
                o = bpy.data.objects.new("tile", mesh)
                o.location = (x * self.size, y * self.size, 0)
                scene.collection.objects.link(o)
        camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
        camera.data.type, camera.data.ortho_scale = "ORTHO", self.size
        camera.location = (self.size / 2, self.size / 2, 5)
        scene.collection.objects.link(camera)
        scene.camera = camera
        scene.world = bpy.data.worlds.new("w")
        scene.render.engine = "CYCLES"
        scene.cycles.use_denoising = False
        scene.cycles.max_bounces = 0
        scene.render.resolution_x = scene.render.resolution_y = N
        scene.render.image_settings.file_format = "OPEN_EXR"
        scene.render.image_settings.color_depth = "32"
        scene.view_settings.view_transform = "Raw"
        material = bpy.data.materials.new("bake")
        material.use_nodes = True
        mesh.materials.append(material)
        nodes, links = material.node_tree.nodes, material.node_tree.links
        nodes.clear()
        emit, target = nodes.new("ShaderNodeEmission"), nodes.new("ShaderNodeOutputMaterial")
        links.new(emit.outputs[0], target.inputs[0])
        vertex = nodes.new("ShaderNodeVertexColor")
        vertex.layer_name = "Col"
        geometry = nodes.new("ShaderNodeNewGeometry")
        ao = nodes.new("ShaderNodeAmbientOcclusion")
        ao.samples, ao.inputs["Distance"].default_value = 8, .22
        result = {}
        with tempfile.TemporaryDirectory() as folder:
            for key, socket, samples in (("color", vertex.outputs[0], 24), ("normal", geometry.outputs["Normal"], 24),
                                         ("position", geometry.outputs["Position"], 16), ("ao", ao.outputs["AO"], 24)):
                links.new(socket, emit.inputs[0])
                scene.cycles.samples = samples
                scene.render.filepath = os.path.join(folder, key + ".exr")
                bpy.ops.render.render(write_still=True)
                image = bpy.data.images.load(scene.render.filepath)
                a = np.empty(N * N * 4, np.float32)
                image.pixels.foreach_get(a)
                result[key] = a.reshape(N, N, 4)[::-1, :, :3].astype(np.float64)
        return result


def bed(rng, tile, colors, relief=.03):
    """밑바닥 흙."""
    m = 160
    pick = (np.linspace(0, N, m + 1) % N).astype(int)
    h, t = fbm(rng, 60, 5)[np.ix_(pick, pick)] * relief * .4, fbm(rng, 40, 5)[np.ix_(pick, pick)]
    x, y = np.meshgrid(np.linspace(0, tile.size, m + 1), np.linspace(0, tile.size, m + 1))
    i = (np.arange(m)[:, None] * (m + 1) + np.arange(m)[None]).ravel()
    faces = np.vstack((np.c_[i, i + 1, i + m + 2], np.c_[i, i + m + 2, i + m + 1]))
    color = mix(np.array(colors[0]), np.array(colors[1]), step(t, -1.2, 1.4)[..., None])
    tile.add(np.dstack((x, y, h)).reshape(1, -1, 3), faces, color.reshape(1, -1, 3))


def sample(field, xy, size):
    p = (xy / size * N).astype(int) % N
    return field[p[:, 1], p[:, 0]]


def blades(rng, tile, count, palette, length, width, patch, lean=(.55, 1.25), flow=None):
    """세 마디로 휘어 눕는 풀잎. 한 포기의 잎은 가운데에서 바깥으로 퍼진다."""
    tufts = count // 14
    root = rng.random((tufts, 2)) * tile.size
    root = root[rng.random(tufts) < patch(root)]
    k = len(root) * 14
    center = np.repeat(root, 14, 0)
    angle = rng.random(k) * 2 * np.pi
    if flow is not None:
        angle = sample(flow, center, tile.size) + rng.normal(0, 1.0, k)
    start = center + np.c_[np.cos(angle), np.sin(angle)] * (rng.random((k, 1)) * .055)
    vigor = np.repeat(rng.uniform(.62, 1.25, len(root)), 14)
    span, wide = rng.uniform(*length, k) * vigor, rng.uniform(*width, k) * vigor ** .5
    bend = rng.uniform(*lean, k)
    along = np.c_[np.cos(angle), np.sin(angle)]
    side = np.c_[-np.sin(angle), np.cos(angle)]
    twist = rng.normal(0, .5, k)
    points, position, height, pitch = [], start.copy(), np.zeros(k), np.pi / 2 - bend * .35
    for joint, taper in enumerate((1., .92, .62, .0)):
        w = side * (wide * taper * .5)[:, None]
        tilt = wide * taper * .5 * np.sin(twist)
        for s in ((1, -1) if taper else (0,)):
            points.append(np.c_[position + s * w, height + s * tilt])
        position = position + along * (span / 3 * np.cos(pitch))[:, None]
        height = height + span / 3 * np.sin(pitch)
        pitch = pitch - bend * .55
    faces = np.array([[0, 1, 3], [0, 3, 2], [2, 3, 5], [2, 5, 4], [4, 5, 6]])
    colors, weights = np.array([p[0] for p in palette]), np.array([p[1] for p in palette])
    kind = rng.choice(len(palette), k, p=weights / weights.sum())
    # 포기의 절반은 한 색으로 모은다. 마른 포기가 점처럼 흩어지지 않고 덩어리로 보인다.
    kind = np.where(rng.random(k) < .62, np.repeat(rng.choice(len(palette), len(root), p=weights / weights.sum()), 14), kind)
    tone = colors[kind] * rng.uniform(.72, 1.28, (k, 1))
    ramp = np.array([.34, .34, .74, .74, 1.08, 1.08, 1.35])
    tile.add(np.stack(points, 1), faces, tone[:, None] * ramp[None, :, None])


def leaves(rng, tile, count, palette, radius, patch):
    """바닥에 떨어진 잎. 가운데가 접히고 가장자리가 들린다."""
    root = rng.random((count, 2)) * tile.size
    root = root[rng.random(count) < patch(root)]
    k = len(root)
    r = rng.uniform(*radius, k)
    t = np.array([[-1, 0], [-.45, .42], [.35, .40], [1, 0], [.35, -.40], [-.45, -.42], [0, 0]])
    turn = rng.random(k) * 2 * np.pi
    x = t[None, :, 0] * r[:, None]
    y = t[None, :, 1] * r[:, None] * rng.uniform(.8, 1.5, (k, 1))
    z = np.abs(y) * rng.uniform(.1, .8, (k, 1)) + x * rng.normal(0, .25, (k, 1)) + rng.uniform(.01, .055, (k, 1))
    v = np.dstack((root[:, :1] + x * np.cos(turn)[:, None] - y * np.sin(turn)[:, None],
                   root[:, 1:] + x * np.sin(turn)[:, None] + y * np.cos(turn)[:, None], z))
    faces = np.array([[6, i, (i + 1) % 6] for i in range(6)])[:, [0, 2, 1]]
    tone = np.array(palette)[rng.integers(len(palette), size=k)] * rng.uniform(.6, 1.35, (k, 1))
    tile.add(v, faces, np.repeat(tone[:, None], 7, 1) * np.array([.8, 1, 1, .8, 1, 1, .62])[None, :, None])


def rubble(rng, tile, count, lo, hi, colors):
    """풀 사이로 보이는 납작한 돌."""
    k = count
    phi = np.linspace(0, 2 * np.pi, 7, endpoint=False)
    r = lo * (hi / lo) ** (rng.random((k, 1)) ** 2)
    outer = r * rng.uniform(.8, 1.15, (k, 7))
    root, turn = rng.random((k, 2)) * tile.size, rng.random((k, 1)) * 6.28
    ring = lambda s, z: np.dstack((root[:, :1] + outer * s * np.cos(phi + turn), root[:, 1:] + outer * s * np.sin(phi + turn), np.broadcast_to(z, (k, 7))))
    tilt = rng.normal(0, .2, (k, 1)) * outer
    v = np.concatenate((ring(1, 0 * r), ring(.86, r * .42) + np.dstack((0 * tilt, 0 * tilt, tilt)), ), 1)
    v = np.concatenate((v, np.c_[root, r * .5][:, None]), 1)
    faces = np.array([q for i in range(7) for q in ([i, (i + 1) % 7, 7 + (i + 1) % 7], [i, 7 + (i + 1) % 7, 7 + i], [14, 7 + i, 7 + (i + 1) % 7])])
    tone = np.array(colors[0]) + np.subtract(colors[1], colors[0]) * rng.random((k, 1))
    tile.add(v, faces, np.repeat(tone[:, None], 15, 1))


def finish(name, tile, rough):
    r = tile.render()
    up = r["normal"] * np.sign(r["normal"][..., 2:3] + 1e-6)
    # 잎은 가늘어 법선이 픽셀마다 튄다. 눕는 방향만 남도록 기울기를 눌러 담는다.
    slope = up[..., :2] / np.maximum(up[..., 2:3], .35)
    # 결이 한쪽으로 눕는 자리마다 평균 기울기가 치우쳐, 해를 등진 자리가 몇 미터짜리 검은 얼룩이 된다. 눕는 결은 색에 남기고 기울기에서는 뺀다.
    slope = np.dstack([slope[..., i] - blur(slope[..., i], 26) for i in (0, 1)])
    ao = np.clip(r["ao"].mean(-1), 0, 1)
    height = r["position"][..., 2]
    ao = np.clip(ao ** 1.15 * (.66 + .34 * step(height, blur(height, 24) - .05, blur(height, 24) + .02)), .1, 1)
    write(name, r["color"], np.clip(rough + .06 * (1 - ao), 0, 1), slope[..., 0] * .8, -slope[..., 1] * .8, ao)


def grass(rng):
    tile = Tile(4.8)
    bed(rng, tile, ([.040, .034, .020], [.085, .064, .036]))
    thick, flow = fbm(rng, 75, 4), fbm(rng, 130, 2) * 1.6
    palette = [([.052, .082, .018], 34), ([.076, .100, .024], 28), ([.034, .060, .018], 18), ([.150, .135, .042], 11), ([.235, .180, .070], 7), ([.200, .115, .040], 2)]
    rubble(rng, tile, 260, .015, .055, ([.12, .11, .095], [.27, .245, .20]))
    blades(rng, tile, 92000, palette, (.10, .23), (.011, .021), lambda p: .58 + .42 * step(sample(thick, p, 4.8), -1.3, .4), flow=flow)
    leaves(rng, tile, 1500, [[.07, .10, .025], [.05, .085, .03]], (.018, .036), lambda p: step(sample(thick, p, 4.8), -.4, 1.))
    finish("grass", tile, .74)


def forest(rng):
    size = 7.74
    tile = Tile(size)
    bed(rng, tile, ([.030, .024, .016], [.074, .052, .031]), .06)
    thick = fbm(rng, 70, 4)
    rubble(rng, tile, 300, .02, .10, ([.075, .078, .066], [.17, .165, .13]))
    palette = [([.040, .068, .016], 40), ([.062, .084, .020], 25), ([.026, .048, .016], 20), ([.120, .092, .034], 15)]
    blades(rng, tile, 70000, palette, (.10, .26), (.014, .028), lambda p: step(sample(thick, p, size), -.35, 1.))
    leaves(rng, tile, 17000, [[.150, .078, .026], [.205, .120, .034], [.090, .050, .024], [.125, .098, .040], [.060, .042, .024], [.055, .070, .022]],
           (.026, .062), lambda p: 1 - .72 * step(sample(thick, p, size), -.5, .9))
    finish("forest", tile, .70)


SURFACES = {"grass": grass, "forest": forest, "dirt": dirt, "cobble": cobble, "scorched": scorched,
            "rock": rock, "sand": sand, "snow": snow}
for order, (label, build) in enumerate(SURFACES.items()):
    if len(argv) < 2 or label in argv[1:]:
        build(np.random.default_rng(1200 + order))
