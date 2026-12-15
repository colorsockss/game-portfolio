# Blender 전용. 기사와 마법사는 각자 뼈 좌표에 맞춘 메시를 같은 파일에서 가져온다.
from pathlib import Path

import bpy


def attach_equipment(armature, name):
    source = Path(__file__).resolve().parents[2] / "art/models/celestial.blend"
    with bpy.data.libraries.load(str(source), link=False) as (library, loaded):
        if name not in library.objects:
            raise RuntimeError(f"Missing {name} in {source}")
        loaded.objects = [name]
    held = loaded.objects[0]
    bpy.context.scene.collection.objects.link(held)
    held.location = (0, 0, 0)
    held.data.transform(armature.data.bones["Weapon_R"].matrix_local)
    held.parent = armature
    held.vertex_groups.new(name="Weapon_R").add(range(len(held.data.vertices)), 1.0, "REPLACE")
    held.modifiers.new("Armature", "ARMATURE").object = armature
    return held
