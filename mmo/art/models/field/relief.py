"""UV 이음매 양쪽을 한 점으로 취급해 뭉개진 돌출부와 단단한 모서리를 복원한다."""
import numpy as np


def refine(mesh, key):
    # 면을 새로 자르지 않아 기존 PBR의 UV 및 건물 입구 크기를 보존한다.
    leaves = key in {"ElderOak", "Cherry", "Willow", "Fir", "Reef"}
    rock = key in {"SM_FieldLog", "SM_FieldCrag", "Outcrop", "MinePortal", "Hart", "King", "Seraph"}
    coords = np.array([v.co[:] for v in mesh.vertices])
    p, idx = np.unique(coords, return_inverse=True, axis=0)
    idx = idx.ravel()
    tri = idx[np.array([f.vertices[:] for f in mesh.polygons])]
    assert tri.shape[1] == 3
    a, b, c = tri.T
    src = np.concatenate([a, b, c, a, b, c])
    dst = np.concatenate([b, c, a, c, a, b])

    def unit(v):
        return v / np.maximum(1.e-12, np.linalg.norm(v, axis=1, keepdims=True))

    def total(indices, v):
        return np.stack([np.bincount(indices, weights=x, minlength=len(p)) for x in v.T], axis=1)

    def normals(q):
        return np.cross(q[b]-q[a], q[c]-q[a])

    old = normals(p)
    # 1링의 평균 곡률 중 표면 법선 방향만 사용한다. 얇은 판과 열린 경계는 밀지 않는다.
    length = np.linalg.norm(p[src]-p[dst], axis=1)
    inverse = 1. / np.maximum(length, 1.e-5)
    invsum = np.bincount(src, weights=inverse, minlength=len(p))[:, None].clip(1.e-9)
    mean = total(src, (p[src]-p[dst])*inverse[:, None])/invsum
    n = unit(total(tri.ravel(), np.repeat(old, 3, axis=0)))
    shortest = np.full(len(p), .04)
    np.minimum.at(shortest, src, length)
    limit = .18*shortest[:, None]
    gain = .22 if leaves else .32 if rock else .46
    shift = np.clip(gain*(mean*n).sum(1, keepdims=True), -limit, limit)*n
    # 지면, 문턱, 실루엣 끝점과 충돌 폭을 고정하고 뒤집힐 수 있는 면은 주변까지 보호한다.
    lo, hi = p.min(0), p.max(0)
    shift[((p-lo < .0002) | (hi-p < .0002)).any(1)] = 0
    shift[p[:, 2] < (.5 if key.startswith("SM_Town") else .032)] = 0
    shift = np.clip(p+shift, lo, hi) - p
    for _ in range(8):
        trial = normals(p+shift)
        bad = (trial*old).sum(1) < .64*(old*old).sum(1)
        if not bad.any():
            break
        shift[tri[bad]] = 0
    assert not bad.any() and np.isfinite(shift).all()
    # 코너 법선으로 석재·목재의 앞면과 측면을 구분하고 수관에는 원래 법선을 둔다.
    saved = np.array([v.vector[:] for v in mesh.corner_normals])
    mesh.vertices.foreach_set("co", np.asarray((p+shift)[idx], "f").ravel())
    mesh.update()
    face = unit(trial)
    weights = np.linalg.norm(trial, axis=1, keepdims=True)**.57
    avg = unit(total(tri.ravel(), np.repeat(face*weights, 3, axis=0)))
    planes = np.repeat(face, 3, axis=0)
    smooth = avg[tri.ravel()]
    edge = np.clip((.96-(smooth*planes).sum(1, keepdims=True))*2.2, 0, 1)
    mix = .08 if leaves else .22 if rock else .51
    final = unit((1-mix)*saved + mix*(smooth*(1-edge)+planes*edge))
    mesh.normals_split_custom_set(final.tolist())
    mesh.update()
    print("Relief", key, len(tri), int((np.linalg.norm(shift,axis=1)>.0001).sum()), flush=True)
