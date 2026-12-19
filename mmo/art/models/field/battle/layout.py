from pathlib import Path

ground = Path(__file__).resolve().parents[3] / "ground"
# 구역의 기준점은 언리얼과 같은 Zones 원본에서 가져온다.
from zipfile import ZipFile
from xml.etree import ElementTree as ET
with ZipFile(ground.parents[1] / 'data/Zones.xlsx') as book:
    names = [''.join(el.itertext()) for el in ET.fromstring(book.read('xl/sharedStrings.xml'))]
    zones = {}
    for row in ET.fromstring(book.read('xl/worksheets/sheet1.xml')).findall('.//{*}row')[1:]:
        values = [cell.findtext('{*}v') for cell in row.findall('{*}c')]
        key = names[int(values[1])]
        if key.startswith('zone.battle'):
            x0, z0, x1, z1 = map(int, values[3:7])
            zones[int(key[-2:])] = ((x0+x1)/2, (z0+z1)/2)


def placements(i):
    """영역 안의 장식 이름과 회전을 반영한 점유 사각형, 통행 여부를 돌려준다."""
    for key, x, z, w, h, solid, _ in placements_with_yaw(i):
        yield key, x, z, w, h, solid


def placements_with_yaw(i):
    """비대칭 구조물에 붙이는 장식은 원래 회전각도 함께 사용한다."""
    data = ground.parents[1] / 'shared/data/files/Map.tsv'
    bounds = {}
    cx, cz = zones[i]
    for line in data.read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == 'kind':
            bounds[fields[1]] = (*map(int, fields[2:5]), fields[6])
        elif fields[0] == 'object':
            w, h, solid, key = bounds[fields[1]]
            px, pz, yaw = map(int, fields[2:])
            if yaw % 180:
                w, h = h, w
            px, pz = px + w/2 - cx, pz + h/2 - cz
            if max(abs(px), abs(pz)) > 30:
                continue
            yield key, px, pz, w, h, solid, yaw
