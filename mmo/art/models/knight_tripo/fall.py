"""궁수와 마법사의 죽음. 기사의 죽음(고개가 처지고 무릎을 꿇었다가 앞으로 무너진다)을 그 체형으로 옮기고, 무기는 손에서 놓쳐 바닥에 눕힌다."""
import bpy
import numpy as np
from mathutils import Matrix

from motion import Layer, between, bones, head, knight_clip, point, rest, retime, rig, rotvec, unit

TRUNK = ("pelvis", "Abdomen", "spine_03", "neck_01", "head", *(b + s for b in ("thigh_", "calf_", "foot_", "clavicle_") for s in "lr"))
ease = lambda t: np.clip(t, 0, 1) ** 2 * (3 - 2 * np.clip(t, 0, 1))


def skin(mesh, names, keep):
    """keep이 고른 정점과 그 가중치. 손가락처럼 움직이지 않는 뼈의 몫은 부모에게 준다."""
    group, column = {g.index: g.name for g in mesh.vertex_groups}, {n: i for i, n in enumerate(names)}
    points, weights = [], []
    for v in mesh.data.vertices:
        row = np.zeros(len(names))
        for g in v.groups:
            bone = bones.get(group[g.group])
            while bone and bone.name not in column:
                bone = bone.parent
            if bone:
                row[column[bone.name]] += g.weight
        if row.sum() > 0 and keep(names[int(row.argmax())]):
            points.append(v.co)
            weights.append(row / row.sum())
    return np.array(points), np.array(weights)


def lowest(c, cloud, names):
    """프레임마다 cloud에서 가장 낮은 높이"""
    points, weights = cloud
    low = np.full(len(c.F), np.inf)
    z = np.zeros((len(c.F), len(points)))
    for i, n in enumerate(names):
        used = np.flatnonzero(weights[:, i] > .001)
        if len(used):
            z[:, used] += weights[used, i] * (c.P[n][:, None, 2] + np.einsum("nj,kj->nk", c.R[n][:, 2], points[used] - head(n)))
    return np.minimum(low, z.min(1))


def fall(mesh, gear, side, frames, let_go, landed, lie, turned, blend=.2):
    """side는 무기를 든 손, let_go와 landed는 놓는 때와 다 누운 때(0~1), lie는 누운 무기의 가운데(m), turned는 누운 무기가 향한 각도(도, +가 왼쪽)다."""
    c = Layer(retime(bpy.data.actions["Idle"], frames, {1: 1, frames: 1}))
    body, names, n = bpy.data.objects[mesh], c.names, len(c.F)
    R0, P0 = {b: c.R[b][0].copy() for b in names}, {b: c.P[b][0].copy() for b in names}
    R, P, _, home = knight_clip("Death", 1 + 72 * c.T, mirror=side == "l")
    fade = 1 - ease(c.T / blend)
    long = lambda at: sum(np.linalg.norm(at(a) - at(b)) for a, b in (("thigh_l", "calf_l"), ("calf_l", "foot_l")))
    size = long(head) / long(home.__getitem__)
    floor = np.array((0, 0, head("foot_l")[2] - size * home["foot_l"][2]))

    def settle(b, made):
        # 처음에는 이 직업의 대기에서 시작해 기사의 움직임으로 넘어간다.
        c.R[b] = made @ rotvec(fade[:, None] * np.repeat(turnvec(made[0].T @ R0[b])[None], n, 0))

    turnvec = lambda m: np.array(Matrix(m.tolist()).to_quaternion().to_exponential_map())
    for b in TRUNK:
        settle(b, R[b])
    hips = lambda at: (at("thigh_l") + at("thigh_r")) / 2
    pelvis = size * hips(P.__getitem__) + floor - R["pelvis"] @ (hips(head) - head("pelvis"))
    feet = {s: size * P["foot_" + s] + floor for s in "lr"}
    gap = {s: P0["foot_" + s] - feet[s][0] for s in "lr"}
    aside = (gap["l"] + gap["r"]) / 2 * (1, 1, 0)
    c.P["pelvis"] = pelvis + aside + (P0["pelvis"] - pelvis[0] - aside) * fade[:, None]
    for s in "lr":
        c.P["foot_" + s] = feet[s] + gap[s] * (1, 1, 0) + gap[s] * (0, 0, 1) * fade[:, None]
        for b in ("thigh_", "calf_"):
            c.P[b + s] = size * P[b + s] + floor + aside
        upper, lower, palm = (b + s for b in ("upperarm_", "lowerarm_", "hand_"))
        for b, end in ((upper, lower), (lower, palm)):
            settle(b, point(R[b], unit(head(end) - head(b)), unit(P[end] - P[b])))
        settle(palm, c.R[lower] @ np.swapaxes(R[lower], -1, -2) @ R[palm])
    c.legs(.997)
    for b in ("hem_l", "hem_r", "hair"):
        if b in names:
            c.R[b] = c.R["pelvis" if b != "hair" else "head"] @ R0["pelvis" if b != "hair" else "head"].T @ R0[b]
    c.place()

    # 몸이 두꺼운 만큼 들어 올려 바닥에 얹는다.
    arm = ("lowerarm_", "hand_")
    lift = np.maximum(.003 - lowest(c, skin(body, names, lambda b: not b.startswith((*arm, "upperarm_", "hem", "hair"))), names), 0)
    for b in names:
        c.P[b] = c.P[b] + np.outer(lift, (0, 0, 1))
    # 손과 옷자락, 머리카락은 바닥을 뚫지 않을 때까지만 뿌리에서 들어 올린다.
    for roots, kin, axis in ((("upperarm_l",), ("upperarm_l", "lowerarm_l", "hand_l"), None), (("upperarm_r",), ("upperarm_r", "lowerarm_r", "hand_r"), None), (("hem_l", "hem_r"), ("hem_l", "hem_r"), (1, 0, 0)), (("hair",), ("hair",), (1, 0, 0))):
        if roots[0] not in names:
            continue
        cloud = skin(body, names, lambda b: b in kin and not b.startswith("upperarm"))
        kept = {b: c.R[b].copy() for b in kin}
        end = kin[-1]
        way = unit(c.P[end] - c.P[roots[0]]) if axis is None else None
        across = unit(np.cross(way, (0, 0, 1))) if axis is None else np.repeat([axis], n, 0)
        # 엎드린 뒤 옷자락은 접히지 않는 원뿔이라 천막처럼 솟는다. 아래로 눕히고 땅에 닿은 앞쪽은 땅에 묻는다.
        flat = ease((c.T - .5) / .25) if roots[0] == "hem_l" and mesh == "mage" else 0 * c.T
        need, angle = np.full(n, np.nan), 0.
        while np.isnan(need).any() and angle < 130:
            for b in kin:
                c.R[b] = rotvec(np.radians(angle) * across) @ kept[b]
            for b in kin:
                link(c, b)
            need[np.isnan(need) & (lowest(c, cloud, names) > (.016 if axis is None else .003) - .3 * flat)] = angle
            angle += 2
        need = np.nan_to_num(need, nan=130)
        wide = np.hanning(2 * round(.02 * n) + 3)[1:-1]
        top = np.max([np.pad(need, len(wide), "edge")[k:k + n + len(wide) + 1] for k in range(len(wide))], 0)
        need = np.convolve(top, wide / wide.sum(), "same")[len(wide) // 2:][:n] * ease(c.T / .1) - 16 * flat
        for b in kin:
            c.R[b] = rotvec(np.radians(need)[:, None] * across) @ kept[b]
            link(c, b)
        print(f"[fall] {roots[0]}: lifted up to {need.max():.0f} deg")
    print(f"[fall] {mesh}: body lifted up to {lift.max() * 100:.1f} cm")
    held = release(c, gear, side, let_go, landed, lie, turned)
    c.store("Death", loop=False)
    slot = rig.pose.bones["Weapon_" + side.upper()]
    for i, f in enumerate(c.F):
        slot.location, slot.rotation_quaternion = held[i]
        for path in ("location", "rotation_quaternion"):
            slot.keyframe_insert(path, frame=float(f), group=slot.name)
    for curve in [k for a in rig.animation_data.action.layers for s in a.strips for b in s.channelbags for k in b.fcurves]:
        for key in curve.keyframe_points:
            key.interpolation = "LINEAR"
    bpy.data.actions.remove(c.base)
    # 무기 자리에 키가 없는 동작은 바로 전에 본 동작의 자리를 물려받는다. 모두 손에 쥔 자리로 못 박는다.
    death = rig.animation_data.action
    for action in [a for a in bpy.data.actions if a is not death]:
        curves = [k for a in action.layers for s in a.strips for b in s.channelbags for k in b.fcurves]
        for path, value in (("location", c.start[0][slot.name].translation), ("rotation_quaternion", c.start[0][slot.name].to_quaternion())):
            if curves and not any(k.data_path == f'pose.bones["{slot.name}"].{path}' for k in curves):
                rig.animation_data.action = action
                rig.animation_data.action_slot = action.slots[0]
                setattr(slot, path, value)
                slot.keyframe_insert(path, frame=1, group=slot.name)
                print(f"[fall] {action.name}: pinned {slot.name} {path}")


def link(c, b):
    up = bones[b].parent.name
    c.P[b] = c.P[up] + np.einsum("nij,j->ni", c.R[up], head(b) - head(up))


def release(c, gear, side, let_go, landed, lie, turned):
    """손을 놓은 뒤 무기는 월드에서 따로 떨어진다. 넘어질수록 빨라지고, 어느 순간에도 가장 낮은 곳이 바닥 위에 있다."""
    slot, hand = "Weapon_" + side.upper(), "hand_" + side
    R1, P1 = c.start[1], c.start[2]
    # 활의 메시에는 등에 남는 화살통도 들어 있다.
    group = {g.index: g.name for g in bpy.data.objects[gear].vertex_groups}
    points = np.array([v.co for v in bpy.data.objects[gear].data.vertices if group[max(v.groups, key=lambda g: g.weight).group].startswith(("Weapon_", "string"))]) - head(slot)
    grip, spot = R1[hand].T @ R1[slot], R1[hand].T @ (P1[slot] - P1[hand])
    turned_, where = c.R[hand] @ grip, c.P[hand] + c.R[hand] @ spot
    middle = points.mean(0)
    _, spread, axes = np.linalg.svd(points - middle, full_matrices=False)
    long, thin = axes[0], axes[2]
    k = int(np.abs(c.T - let_go).argmin())
    a = np.radians(turned)
    along, up = np.array((np.sin(a), -np.cos(a), 0)), np.array((0, 0, 1.))
    if (turned_[k] @ long) @ along < 0:
        long = -long
    if (turned_[k] @ thin) @ up < 0:
        thin = -thin
    frame = lambda x, y: np.stack([x, y, np.cross(x, y)], -1)
    # 둥근 지팡이는 구르지 않고 넘어지기만 한다. 활은 넓은 면으로 눕는다.
    flat = frame(along, up) @ frame(long, thin).T if spread[1] > 2 * spread[2] else point(turned_[k], long, along)
    # 머리 쪽이 굵은 지팡이는 끝과 머리가 함께 바닥에 닿게 조금 기운다.
    z = (points - middle) @ flat.T
    span = z @ along
    head_low, butt_low = z[span > .6 * span.max(), 2].min(), z[span < .6 * span.min(), 2].min()
    tilt = np.arctan2(butt_low - head_low, span.max() - span.min())
    flat = rotvec(np.cross(along, up) * tilt) @ flat
    s = np.clip((c.T - let_go) / (landed - let_go), 0, 1)
    bounce = np.clip((c.T - landed) / .06, 0, 1)
    after = c.T >= let_go
    spin = between(np.repeat(turned_[k][None], len(s), 0), np.repeat(flat[None], len(s), 0), s ** 2.2)
    spin = rotvec(np.outer(np.radians(4) * np.sin(np.pi * bounce), np.cross(along, up))) @ spin
    start = where[k] + turned_[k] @ middle
    # 놓자마자 손에서 튕겨 바깥으로 먼저 벗어난다. 늦으면 몸이나 옷자락을 지난다.
    path = start + (np.array((*lie, 0.)) - start) * (1 - (1 - s) ** 2.4)[:, None]
    low = np.einsum("nij,kj->nki", spin, points - middle)[..., 2].min(1)
    path[:, 2] = np.maximum(start[2] - (start[2] + low[-1]) * s ** 2, .003 - low)
    turned_[after], where[after] = spin[after], (path - spin @ middle)[after]
    inside, home = rest(slot), head(slot) - head(hand)
    return [(inside.T @ (c.R[hand][i].T @ (where[i] - c.P[hand][i]) - home),
             Matrix((inside.T @ c.R[hand][i].T @ turned_[i] @ inside).tolist()).to_quaternion()) for i in range(len(s))]
