# 필드의 해·하늘빛·안개·공용 후처리 값. create_content.py가 새 레벨에 쓰고, 단독으로 실행하면 레벨을 다시 만들지 않고 값만 갱신한다.
import unreal


def apply(sun, sky_light, fog, post):
    # 해의 방향은 field_sun.py에 있다. 하늘빛은 그늘을 채우므로 약하게 둔다. 전체 빛의 3분의 1을 넘으면 구름 그늘과 물체의 그림자가 묻혀 평평해진다.
    for part, values in (
        (sun.light_component, {
            "intensity": 11.0,
            # 해를 마주 보는 각도라 바닥의 윤기가 세다. 판석의 모서리에만 맺히게 줄인다.
            "specular_scale": 0.3,
            "light_color": unreal.Color(r=255, g=228, b=199, a=255),
        }),
        (sky_light.light_component, {
            "intensity": 1.9,
            "light_color": unreal.Color(r=255, g=236, b=228, a=255),
        }),
        # 멀리 있는 지면만 청회색으로 옅어지게 한다. 기본 시점에서 플레이어까지는 약 39.5 m다.
        (fog.component, {
            "fog_density": 0.21,
            "fog_height_falloff": 0.18,
            # 안개가 하늘 대기에서 받는 빛(.1163, .1713, .2405)까지 더한 색이다. 게임은 하늘을 한 번 찍은 뒤 대기를 끄므로(AMmoPlayerController::RestSky)
            # 엔진이 더하던 몫을 여기에 둔다. 해의 방향이나 색을 바꾸면 이 값도 다시 잰다.
            "fog_inscattering_luminance": unreal.LinearColor(0.4363, 0.5713, 0.7705, 1.0),
            "sky_atmosphere_ambient_contribution_color_scale": unreal.LinearColor(0.0, 0.0, 0.0, 1.0),
            "start_distance": 3950.0,
            "fog_max_opacity": 0.20,
        }),
    ):
        for name, value in values.items():
            part.set_editor_property(name, value)

    oval = unreal.Vector2f()
    oval.import_text("(X=2.1,Y=1.45)")
    settings = post.get_editor_property("settings")
    for name, value in (
        # 모든 맵이 이 값 하나를 쓴다. 맵마다 다르면 같은 스킬의 번짐이 달라진다. 문턱을 두지 않아 풍경의 빛도 넓고 옅게 번진다. ROM의 뿌연 느낌은 색을 빼는 안개가 아니라 이 빛이다.
        ("bloom_intensity", 4.0),
        ("bloom_threshold", -1.0),
        ("bloom_size_scale", 2.5),
        # ROM의 라이브 방송 여섯 편, 248장면을 자리마다 평균 낸 모양이다. 가운데가 1이면 좌우 끝은 .26, 위아래 끝은 .39이다.
        # 엔진의 기본 비네팅은 동그라미라 위아래가 덜 어두워지므로 타원을 쓴다. 모든 맵이 같다.
        ("vignette_type", unreal.VignetteType.OVAL),
        ("vignette_size", oval),
        ("vignette_softness", 5.8),
        ("vignette_intensity", 0.85),
        ("scene_fringe_intensity", 0.0),
        ("auto_exposure_speed_up", 2.2),
        ("auto_exposure_speed_down", 1.6),
        ("auto_exposure_bias", -0.53),
        ("white_temp", 6500.0),
        ("motion_blur_amount", 0.0),
        ("color_saturation", unreal.Vector4(0.94, 0.91, 0.94, 0.86)),
        # 풀의 초록을 ROM의 올리브빛으로 옮기고, 불과 이펙트처럼 밝은 것은 제 색을 지킨다.
        ("color_gain", unreal.Vector4(1.07, 0.985, 0.96, 1.0)),
        ("color_saturation_highlights", unreal.Vector4(1.0, 1.0, 1.0, 1.2)),
        ("color_contrast", unreal.Vector4(1.115, 1.10, 1.085, 0.9)),
        ("color_gain_shadows", unreal.Vector4(0.84, 1.0, 1.02, 1.0)),
        # 그늘은 땅의 색을 진하게 띤다. 회색으로 띄우면 뿌옇기는 해도 색이 죽는다.
        ("color_offset_shadows", unreal.Vector4(0.0, 0.0, 0.0, 0.0)),
        ("color_saturation_shadows", unreal.Vector4(1.0, 1.0, 1.0, 1.3)),
        ("color_gamma_midtones", unreal.Vector4(1.04, 1.025, 1.015, 1.0)),
        ("color_gain_highlights", unreal.Vector4(1.06, 1.03, 0.95, 1.0)),
        ("color_correction_shadows_max", 0.14),
        ("color_correction_highlights_min", 0.57),
        ("local_exposure_highlight_contrast_scale", 0.80),
        ("local_exposure_shadow_contrast_scale", 0.85),
        # 풀잎과 돌의 잔결을 눌러 공기가 낀 듯 부드럽게 한다. 결이 거칠면 안개를 더해도 맑은 날로 보인다.
        ("local_exposure_detail_strength", 0.4),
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
