"""언리얼에서 세 직업의 머티리얼, 2K 텍스처와 애니메이션 반복 경계를 검사한다."""

import math

import unreal

materials = unreal.MaterialEditingLibrary
props = unreal.MaterialProperty
space = unreal.AnimPoseSpaces.WORLD
poses = unreal.AnimPoseExtensions


def check_materials(mesh, folder, slug):
    expected = {"M_CharacterPBR", "M_Celestial"}
    for slot in mesh.get_editor_property("materials"):
        instance = slot.get_editor_property("material_interface")
        parent = instance.get_editor_property("parent")
        name = parent.get_name()
        if name not in expected or parent.get_path_name() != f"/Game/Characters/{name}.{name}":
            raise RuntimeError(f"Unexpected material on {slug}: {name}")
        expected.remove(name)
        if (parent.get_editor_property("shading_model") != unreal.MaterialShadingModel.MSM_DEFAULT_LIT
                or not parent.get_editor_property("used_with_skeletal_mesh")):
            raise RuntimeError(f"Invalid skeletal material: {name}")
        for channel in ("BASE_COLOR", "ROUGHNESS", "METALLIC", "AMBIENT_OCCLUSION", "EMISSIVE_COLOR"):
            prop = getattr(props, "MP_" + channel)
            node = materials.get_material_property_input_node(parent, prop)
            if not node:
                raise RuntimeError(f"{name}: disconnected {channel}")
            orm = {"AMBIENT_OCCLUSION": "R", "ROUGHNESS": "G", "METALLIC": "B"}
            if name == "M_CharacterPBR" and channel in orm:
                output = materials.get_material_property_input_node_output_name(parent, prop)
                if str(node.get_editor_property("parameter_name")) != "ORM" or str(output) != orm[channel]:
                    raise RuntimeError(f"{slug}: incorrect ORM binding on {channel}")
        if name == "M_Celestial":
            style = materials.get_material_instance_scalar_parameter_value(instance, "Engraving")
            if style != {"knight": 0., "mage": 1., "archer": 2.}[slug]:
                raise RuntimeError(f"{slug}: incorrect weapon engraving")
            for channel, output in (("ROUGHNESS", "MicroRoughness"), ("METALLIC", "MetalAmount"),
                                    ("AMBIENT_OCCLUSION", "Occluded"), ("EMISSIVE_COLOR", "Radiance"),
                                    ("NORMAL", "Relief")):
                prop = getattr(props, "MP_" + channel)
                if str(materials.get_material_property_input_node_output_name(parent, prop)) != output:
                    raise RuntimeError(f"Incorrect weapon material output: {channel}")
            continue
        eyes = materials.get_material_instance_static_switch_parameter_value(instance, "Eyelids")
        overrides = instance.get_editor_property("base_property_overrides")
        motion = overrides.get_editor_property("override_b_has_pixel_animation") and overrides.get_editor_property("has_pixel_animation")
        if eyes != (slug in ("mage", "archer")) or eyes != motion:
            raise RuntimeError(f"{slug}: incorrect portrait switch")
        normal = materials.get_material_property_input_node(parent, props.MP_NORMAL)
        if not normal or str(normal.get_editor_property("parameter_name")) != "Normal":
            raise RuntimeError(f"{slug}: missing normal map input")
        for param in ("BaseColor", "Normal", "ORM"):
            texture = materials.get_material_instance_texture_parameter_value(instance, param)
            key = slug + "_" + param.lower()
            if not texture or texture.get_path_name() != f"{folder}/Textures/{key}.{key}":
                raise RuntimeError(f"{slug}: incorrect texture for {param}")
            size = (texture.blueprint_get_size_x(), texture.blueprint_get_size_y())
            srgb = texture.get_editor_property("srgb")
            flip = texture.get_editor_property("flip_green_channel")
            compression = texture.get_editor_property("compression_settings")
            if size != (2048, 2048) or srgb != (param == "BaseColor") or flip != (param == "Normal"):
                raise RuntimeError(f"{key}: invalid texture settings")
            if (compression == unreal.TextureCompressionSettings.TC_NORMALMAP) != (param == "Normal"):
                raise RuntimeError(f"{key}: unexpected compression {compression}")
            if param != "Normal" and compression != unreal.TextureCompressionSettings.TC_BC7:
                raise RuntimeError(f"{key}: expected BC7")
            if param == "ORM":
                normals = materials.get_material_instance_texture_parameter_value(instance, "Normal")
                if (texture.get_editor_property("composite_texture") != normals
                        or texture.get_editor_property("composite_texture_mode") != unreal.CompositeTextureMode.CTM_NORMAL_ROUGHNESS_TO_GREEN
                        or not 0.0 < texture.get_editor_property("composite_power") <= 1.0):
                    raise RuntimeError(f"{key}: missing normal variance on green roughness")
            unreal.log(f"PBR_CHECK {key} {size} sRGB={srgb} flip={flip} {compression}")
    if expected:
        raise RuntimeError(f"{slug}: missing materials {expected}")


def check_motion(mesh, folder, slug):
    clips = ["SelectionIdle", "Idle", "Walk", "Run", "Attack", "Skill", "Hit", "Gather", "Death"]
    if slug != "knight":
        clips.append("Cast")
    if slug == "knight":
        clips.extend(["Bash", "Whirl", "Aegis", "Fury"])
    if slug == "archer":
        clips.extend(["Rain", "Hawk"])
    if slug == "mage":
        clips.extend(["Bolt", "Meteor", "Heal", "Frost", "Pyro", "Spirit"])
    options = unreal.AnimPoseEvaluationOptions()
    scale = 1800 / (2 * mesh.get_bounds().box_extent.z)
    for clip in clips:
        seq = unreal.load_asset(f"{folder}/{slug}_Anim_Armature_{clip}")
        if not isinstance(seq, unreal.AnimSequence) or seq.get_editor_property("skeleton") != mesh.get_editor_property("skeleton"):
            raise RuntimeError(f"{slug}: missing or incompatible animation {clip}")
        # 원본의 프레임 간격에 맞춰 검사하고 마지막 자세는 재생 종료 시점에서 읽는다.
        duration = seq.get_play_length()
        frames = round(duration * (50 if slug == "mage" else 30))
        if frames <= 0:
            raise RuntimeError(f"{slug}: empty clip {clip}")
        first = None
        movement = 0.0
        for i in range(frames + 1):
            pose = poses.get_anim_pose_at_time(seq, duration * (i / frames), options)
            joints = [poses.get_bone_pose(pose, bone, space).translation
                      for bone in ("pelvis", "head", "hand_l", "hand_r", "foot_l", "foot_r")]
            if first is None:
                first = joints
            delta = max((a - b).length() for a, b in zip(joints, first)) * scale
            if not math.isfinite(delta):
                raise RuntimeError(f"{slug}: invalid pose {clip} frame {i}")
            movement = max(movement, delta)
        if movement < 0.5 or (clip != "Death" and delta > 3.0):
            raise RuntimeError(f"{slug}: {clip} movement {movement:.3f}, end displacement {delta:.3f} mm")
        unreal.log(f"MOTION_CHECK {slug} {clip} {frames + 1} samples, end displacement {delta:.3f} mm")


# 커맨드렛에서도 사용할 수 있는 기본 객체로 장비와 UV 경계까지 포함해 센다.
reduction = unreal.get_default_object(unreal.SkeletalMeshEditorSubsystem)
for hero in ("Knight", "Archer", "Mage"):
    directory = f"/Game/Characters/{hero}"
    body = unreal.load_asset(f"{directory}/{hero.lower()}")
    if not body or reduction.get_lod_count(body) != 3:
        raise RuntimeError(f"{hero}: expected a skeletal mesh with 3 LODs")
    vertices = reduction.get_num_verts(body, 0)
    if not 0 < vertices <= 10000:
        raise RuntimeError(f"{hero}: invalid vertex count {vertices} including equipment")
    unreal.log(f"MESH_CHECK {hero} LOD0 {vertices} vertices")
    check_materials(body, directory, hero.lower())
    check_motion(body, directory, hero.lower())
unreal.log("PBR_CHECK all player assets passed")
