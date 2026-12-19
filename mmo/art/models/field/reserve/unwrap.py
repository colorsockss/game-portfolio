"""블렌더와 별도의 Python에서 xatlas로 게임 메시의 UV를 전개한다."""
import sys
import numpy as np
import xatlas


def unwrap(source, output):
    data = np.load(source)
    atlas = xatlas.Atlas()
    atlas.add_mesh(data['points'], data['faces'])
    charts = xatlas.ChartOptions()
    charts.max_cost = 3.4
    charts.max_iterations = 2
    packing = xatlas.PackOptions()
    packing.resolution = 2048
    packing.padding = 6
    atlas.generate(charts, packing)
    originals, indices, uv = atlas[0]
    # xatlas가 UV를 분리해도 각 면의 원래 모서리 순서를 쓰는지 확인한다.
    assert atlas.atlas_count == 1 and np.array_equal(originals[indices], data['faces'])
    np.save(output, uv[indices].reshape(-1, 2))


if __name__ == '__main__':
    unwrap(*sys.argv[1:])
