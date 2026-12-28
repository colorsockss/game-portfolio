"""플레이어 동작의 압축 기준을 뼈대의 단위에 맞춘다. 따로 돌리면 가져온 동작에 다시 적용한다.

FBX의 뿌리(Armature)에 100배 크기가 있어 골반의 좌표가 100분의 1로 저장된다. ACL의 기본 기준(0.01)을 그대로 쓰면
키의 1% 안쪽의 골반 이동이 계단이 되거나 사라져, 두 발이 바닥에서 5–17 mm씩 떨린다.
"""
import unreal

SETTINGS = "/Game/Characters/ACL_Player"
UNIT = .01


def compress(folder, exact=()):
    """folder의 동작에 적용한다. exact는 엔진의 녹화용 압축(원본 그대로)을 쓰는 동작의 이름이다."""
    assets = unreal.EditorAssetLibrary
    if not assets.does_asset_exist(SETTINGS):
        assets.duplicate_asset("/ACLPlugin/ACLAnimBoneCompressionSettings", SETTINGS)
        codec = unreal.load_asset(SETTINGS).get_editor_property("codecs")[0]
        for key in ("ErrorThreshold", "DefaultVirtualVertexDistance", "SafeVirtualVertexDistance"):
            codec.set_editor_property(key, codec.get_editor_property(key) * UNIT)
    if not assets.save_asset(SETTINGS, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {SETTINGS}")
    scaled, recorder = unreal.load_asset(SETTINGS), unreal.load_asset("/Engine/Animation/DefaultRecorderBoneCompression")
    found = set()
    for path in assets.list_assets(folder, recursive=False):
        sequence = unreal.load_asset(path)
        if not isinstance(sequence, unreal.AnimSequence):
            continue
        name = sequence.get_name().rsplit("_", 1)[-1]
        found.add(name)
        if name in exact:
            sequence.set_editor_property("compression_error_threshold_scale", 18.0)
        sequence.set_editor_property("bone_compression_settings", recorder if name in exact else scaled)
        if not assets.save_loaded_asset(sequence, only_if_is_dirty=False):
            raise RuntimeError(f"Could not save {path}")
    if set(exact) - found:
        raise RuntimeError(f"{folder}: missing {sorted(set(exact) - found)}")


# 기사는 대기와 달리기의 골반 이동, 걷기·기본 공격·스킬·채집의 접지, 두 손의 파지, 죽을 때 바닥에 놓인 검을 1/4프레임까지 보존한다.
EXACT = {"Knight": ("Idle", "Walk", "Run", "Attack", "Skill", "Bash", "Aegis", "Whirl", "Hamstring", "Fury", "Hit", "Gather", "Death")}

if __name__ == "__main__":
    for hero in ("Knight", "Mage", "Archer"):
        compress(f"/Game/Characters/{hero}", EXACT.get(hero, ()))
