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
