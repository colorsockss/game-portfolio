# 필드의 해·하늘빛·안개·공용 후처리 값. create_content.py가 새 레벨에 쓰고, 단독으로 실행하면 레벨을 다시 만들지 않고 값만 갱신한다.
import unreal


def apply(sun, sky_light, fog, post):
    # 따뜻한 해와 차가운 하늘빛의 색 차이로 양지와 그늘을 나눈다. 하늘빛은 그늘 속 돌결이 보일 만큼 둔다.
    for part, values in (
        (sun.light_component, {
            "intensity": 14.6,
            "light_color": unreal.Color(r=255, g=228, b=199, a=255),
        }),
        (sky_light.light_component, {
            "intensity": 1.5,
            "light_color": unreal.Color(r=208, g=227, b=255, a=255),
        }),
        # 멀리 있는 지면만 청회색으로 옅어지게 한다. 기본 시점에서 플레이어까지는 약 39.5 m다.
        (fog.component, {
            "fog_density": 0.21,
            "fog_height_falloff": 0.18,
            "fog_inscattering_luminance": unreal.LinearColor(0.32, 0.40, 0.53, 1.0),
            "start_distance": 3950.0,
            "fog_max_opacity": 0.20,
        }),
    ):
        for name, value in values.items():
            part.set_editor_property(name, value)

    settings = post.get_editor_property("settings")
    for name, value in (
        # 풍경은 문턱 아래에 두고 그보다 밝은 이펙트와 불빛만 번지게 한다. 세기가 1을 크게 넘으면 섬광이 흰 안개로 번져 이펙트의 모양을 덮는다.
        ("bloom_intensity", 0.9),
        ("bloom_threshold", 2.2),
        ("bloom_size_scale", 1.0),
        ("vignette_intensity", 0.74),
        ("scene_fringe_intensity", 0.22),
        ("chromatic_aberration_start_offset", 0.78),
        ("auto_exposure_speed_up", 2.2),
        ("auto_exposure_speed_down", 1.6),
        ("auto_exposure_bias", -0.38),
        ("white_temp", 6500.0),
        ("motion_blur_amount", 0.0),
        # 차가운 그늘과 따뜻한 밝은 면을 분리하되 색을 들어 올리지는 않는다.
        ("color_saturation", unreal.Vector4(0.94, 0.91, 0.94, 1.0)),
        ("color_contrast", unreal.Vector4(1.115, 1.10, 1.085, 1.0)),
        ("color_gain_shadows", unreal.Vector4(0.90, 0.985, 1.09, 1.0)),
        ("color_gamma_midtones", unreal.Vector4(1.04, 1.025, 1.015, 1.0)),
        ("color_gain_highlights", unreal.Vector4(1.04, 1.01, 0.97, 1.0)),
        ("color_correction_shadows_max", 0.14),
        ("color_correction_highlights_min", 0.57),
        ("local_exposure_highlight_contrast_scale", 0.80),
        ("local_exposure_shadow_contrast_scale", 0.85),
        ("local_exposure_detail_strength", 1.12),
        # 카메라가 약 40 m 떨어져 있어도 발밑의 가림이 유지되도록 거리를 정한다.
        ("ambient_occlusion_intensity", 1.0),
        ("ambient_occlusion_radius_in_ws", True),
        ("ambient_occlusion_radius", 92.0),
        ("ambient_occlusion_bias", 2.2),
        ("ambient_occlusion_power", 2.3),
        ("ambient_occlusion_quality", 76.0),
        ("ambient_occlusion_fade_distance", 8400.0),
        ("ambient_occlusion_fade_radius", 2300.0),
    ):
        settings.set_editor_property(f"override_{name}", True)
        settings.set_editor_property(name, value)
    post.set_editor_property("settings", settings)


if __name__ == "__main__":
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not levels.load_level("/Game/Maps/Field"):
        raise RuntimeError("Cannot load field")
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()

    def single(kind):
        found = [a for a in actors if isinstance(a, kind)]
        if len(found) != 1:
            raise RuntimeError(f"Expected one {kind.__name__}, got {len(found)}")
        return found[0]

    apply(*map(single, (unreal.DirectionalLight, unreal.SkyLight, unreal.ExponentialHeightFog, unreal.PostProcessVolume)))
    if not levels.save_current_level():
        raise RuntimeError("Cannot save field")
    unreal.log("Field light updated")
