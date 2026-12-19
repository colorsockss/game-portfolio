"""블렌더에서 기본 자세의 위치로 표면 무늬와 탄젠트 공간의 높이 변화를 굽는다."""
import numpy as np

SIZE = 2048


def smooth(a, b, x):
    k = np.clip((x - a) / (b - a), 0., 1.)
    return k * k * (3. - 2. * k)


def surface(mesh, height=1.8):
    """픽셀 중심에서의 기본 자세 위치를 구한다. UV가 나뉘어도 맞닿은 양쪽이 같은 무늬를 받는다."""
    vertices = np.array([v.co[:] for v in mesh.vertices], dtype='f')
    vertices[:, 2] -= vertices[:, 2].min()
    vertices *= height / vertices[:, 2].max()
    uv = np.array([v.uv[:] for v in mesh.uv_layers.active.data], dtype='f') * SIZE - .5
    points = np.zeros((SIZE, SIZE, 3), dtype='f')
    points[:, :, 2] = -1.
    for tri in mesh.loop_triangles:
        corners = uv[list(tri.loops)]
        x0, y0 = np.maximum(0, np.ceil(corners.min(axis=0)).astype(int))
        x1, y1 = np.minimum(SIZE, np.floor(corners.max(axis=0)).astype(int) + 1)
        if x0 >= x1 or y0 >= y1:
            continue
        a, b, c = corners
        (bx, by), (cx, cy) = b - a, c - a
        det = bx * cy - cx * by
        if abs(det) < 1e-6:
            continue
        x = np.arange(x0, x1, dtype='f') - a[0]
        y = np.arange(y0, y1, dtype='f')[:, None] - a[1]
        u, v = (x * cy - y * cx) / det, (y * bx - x * by) / det
        ids = np.nonzero((u >= 0) & (v >= 0) & (u + v <= 1.))
        p, q, r = vertices[list(tri.vertices)]
        points[y0 + ids[0], x0 + ids[1]] = p + u[ids][:, None] * (q - p) + v[ids][:, None] * (r - p)
    return points


def relief(points, j, i, rise, normal, mask):
    """UV 경계를 건너뛰고 미세한 높이 변화의 법선을 원본의 법선 방향에 맞춰 합성한다."""
    slope = []
    for axis in (1, 0):
        travel = np.roll(points, -1, axis) - np.roll(points, 1, axis)
        valid = np.sum(travel * travel, axis=2) < .014 ** 2
        slope.append(((np.roll(rise, -1, axis) - np.roll(rise, 1, axis)) * .5 * valid)[j, i])
    detail = np.stack([*slope, np.ones_like(i, dtype='f')], axis=-1)
    t = 2. * normal - 1.
    t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-6)
    t[:, 2] += 1.
    n = t * (t * detail).sum(axis=1, keepdims=True) / np.maximum(.001, t[:, 2:]) - detail
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6)
    change = ((abs(slope[0]) + abs(slope[1])) > 1e-6) & (t[:, 2] > 1.) & mask
    normal[change] = .5 * n[change] + .5
    return change.sum()


def fill(points, j, i, images, layers, *, mask=None, stripes=None):
    # 축소할 때 UV 섬 가장자리가 원래 색으로 돌아가지 않게 기존 여백에도 차이만 옮긴다.
    owner = np.full(points.shape[:2], -1, dtype=np.int32)
    owner[j, i] = np.arange(len(j))
    for step in (1, 2, 4):
        for axis in (1, 0):
            for offset in (-step, step):
                edges = [slice(None)] * 2
                edges[axis] = slice(offset, None) if offset > 0 else slice(None, offset)
                target = owner[tuple(edges)]
                edges[axis] = slice(None, -offset) if offset > 0 else slice(-offset, None)
                np.copyto(target, owner[tuple(edges)], where=target < 0)
    row, col = np.where((owner >= 0) & (points[:, :, 2] < 0.))
    near = owner[row, col]
    # 기존 색과 재료의 RGB에 영향을 주지 않고 UV 여백에도 발광이나 문양을 복사한다.
    for index, layer_mask in ((2, mask), (0, stripes)):
        if layer_mask is None:
            continue
        alpha = images[index][:, :, 3]
        alpha.fill(0.)
        alpha[j, i] = layer_mask
        alpha[row, col] = layer_mask[near]
    for image, layer in zip(images, layers):
        delta = layer - image[j, i, :3]
        image[j, i, :3] = np.clip(layer, 0., 1.)
        image[row, col, :3] = np.clip(image[row, col, :3] + delta[near], 0., 1.)
