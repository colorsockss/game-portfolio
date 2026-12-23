"""Tripo GLB의 PBR 텍스처를 게임의 세 채널 묶음으로 분리한다."""
from io import BytesIO
import json
from pathlib import Path
import struct
import sys
from PIL import Image


root = Path(__file__).resolve().parents[3]
regional = json.loads((root / 'models/field/reserve/rig/cast.json').read_text())


def extract(path):
    data = path.read_bytes()
    length = struct.unpack_from('<I', data, 12)[0]
    doc = json.loads(data[20:20+length])
    body = memoryview(data)[28+length:]

    def get(entry):
        index = doc['textures'][entry['index']]['source']
        view = doc['bufferViews'][doc['images'][index]['bufferView']]
        start = view.get('byteOffset', 0)
        return Image.open(BytesIO(body[start:start+view['byteLength']])).convert('RGB')

    mat, = doc['materials']
    pbr = mat['pbrMetallicRoughness']
    base = get(pbr['baseColorTexture'])
    normal = get(mat['normalTexture'])
    mr = get(pbr['metallicRoughnessTexture'])
    ao = get(mat['occlusionTexture']).getchannel('R') if 'occlusionTexture' in mat else Image.new('L', mr.size, 255)
    # HD 원본은 4K로 보관하고 게임에서는 같은 크기의 2K 세 장만 사용한다.
    if max(base.size) > 2048:
        assert base.size == normal.size == mr.size == ao.size == (4096, 4096)
        base, normal, mr, ao = [image.resize((2048, 2048), Image.Resampling.LANCZOS)
                                for image in (base, normal, mr, ao)]
    orm = Image.merge('RGB', [ao, mr.getchannel('G'), mr.getchannel('B')])
    if path.stem == "Cherry":
        sys.dont_write_bytecode = True
        from cherry_atlas import atlas
        base, normal, orm = atlas(base,normal,orm)
    if path.stem == "Fir":
        sys.dont_write_bytecode = True
        from fir_atlas import atlas
        base, normal, orm = atlas(base, normal, orm)
    if path.stem == "Willow":
        sys.dont_write_bytecode = True
        from willow_atlas import atlas
        base,normal,orm = atlas(base,normal,orm)
    if path.stem == "Rails":
        sys.dont_write_bytecode = True
        from railway import channels
        base, normal, orm = channels()
    if path.stem == "MinePortal":
        # 뒷면의 젖은 암석이 광택 금속처럼 보이지 않게 거칠기에 하한을 둔다.
        orm = Image.merge('RGB', (ao, mr.getchannel('G').point(lambda x: max(153, x)),
                                  mr.getchannel('B').point(lambda x: min(35, x))))
    if path.stem in regional:
        out = root / 'characters/cast' / path.stem
    else:
        out = root / 'field_props' / ('SM_Battle' + path.stem) / ('' if path.stem == 'Rails' else 'high')
    out.mkdir(parents=True, exist_ok=True)
    for name, image in [('BaseColor', base), ('Normal', normal), ('ORM', orm)]:
        tmp = out / (name + '.tmp')
        image.save(tmp, format='PNG', compress_level=2)
        tmp.replace(out / (name + '.png'))
    print(path.stem, base.size, normal.size, orm.size, flush=True)


for source in sys.argv[1:]:
    extract(Path(source))
