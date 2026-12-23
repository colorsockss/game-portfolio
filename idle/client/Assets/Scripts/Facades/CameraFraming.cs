using PortfolioIdleRpg.Views;
using UnityEngine;
using UnityEngine.Rendering.Universal;

namespace PortfolioIdleRpg.Facades
{
    /// <summary>
    /// 전투 월드 카메라의 받침(카메라의 부모)을 프레임마다 화면과 전투 띠에 맞춘다. 직교 크기는 화면 크기와 월드 픽셀 배율로
    /// 정하고, y는 메인 화면의 전투 띠(BattleFrame) 가운데보다 배우가 조금 아래에 오게 한다. 띠의 실제 모서리를 화면 픽셀로 잰다.
    /// 메인 화면이 없으면 화면 가운데를 기준으로 삼는다. 흔들림(HitFeel)은
    /// 카메라를 받침 안에서 옮기므로 이것과 부딪치지 않는다. 화면 값 둘과 모서리 둘을 읽는 계산뿐이라 프레임마다 한다.
    /// </summary>
    [DefaultExecutionOrder(-100)]
    [DisallowMultipleComponent]
    internal sealed class CameraFraming : MonoBehaviour
    {
        /// <summary>화면 너비에 보일 월드 픽셀의 목표 개수.</summary>
        private const int TargetWorldWidth = 107;

        /// <summary>화면 높이에 보일 월드 픽셀의 목표 개수.</summary>
        private const int TargetWorldHeight = 190;

        /// <summary>
        /// 화면 오른쪽 끝의 최대 월드 x. 몬스터는 x=3.5에서 나온다. 화염 드래곤의 HP 막대 왼쪽 끝(x=2.52)도 타격 흔들림
        /// 최대 0.25유닛까지 화면 밖에 있도록 여유를 둔다.
        /// </summary>
        private const float RightEdge = 40f / BattleArt.WorldPixelsPerUnit;

        /// <summary>
        /// 영웅 피벗(-36), 뒷줄 거리(17), 늑대 동작의 왼쪽 돌출(16)과 흔들림 여백(5)을 합친 왼쪽 경계다.
        /// </summary>
        private const float PartyLeftEdge = -74f / BattleArt.WorldPixelsPerUnit;

        /// <summary>메인 화면이 없을 때 화면 가운데에 두는 월드 y.</summary>
        private const float DefaultActorsCenterY = 0.45f;

        /// <summary>전투 띠 가운데에 두는 월드 y. 영웅 줄 y=0과 적 줄 ±0.2가 기준 대비 0.5유닛 아래에 보인다.</summary>
        internal const float ActorsCenterY = DefaultActorsCenterY + 0.5f;

        /// <summary>받침 아래의 월드 카메라.</summary>
        private Camera _camera;

        /// <summary>월드를 저해상도 텍스처에 그리고 정수 배율로 확대하는 카메라 컴포넌트.</summary>
        private PixelPerfectCamera _pixelPerfect;

        /// <summary>카메라가 그리는 영역에 맞추는 전투 글자 오버레이.</summary>
        private BattleTextCanvas _text;

        /// <summary>현재 전투의 배경을 그리는 인스턴스.</summary>
        private StageView _stage;

        /// <summary>받침 아래의 카메라를 맞추기 시작한다.</summary>
        internal void Frame(Camera camera, PixelPerfectCamera pixelPerfect)
        {
            _camera = camera;
            _pixelPerfect = pixelPerfect;
            LateUpdate();
        }

        /// <summary>시야가 배경의 위아래 끝에 닿으면 두 겹을 함께 옮길 수 있게 한다.</summary>
        internal void TrackStage(StageView stage) => _stage = stage;

        /// <summary>전투 글자를 오버레이에 올린다. 필요하면 현재 카메라에 맞춰 오버레이를 만든다.</summary>
        internal void AttachText(FloatingText text, Matrix4x4 worldMatrix)
        {
            if (_text == null)
            {
                _text = BattleTextCanvas.Create();
                if (Application.isPlaying)
                    DontDestroyOnLoad(_text.gameObject);
                LateUpdate();
            }

            text.Attach(_text, worldMatrix);
        }

        /// <summary>최상위 캔버스도 카메라 받침과 함께 켜고 끈다.</summary>
        private void OnEnable() => ShowText(true);

        /// <summary>월드가 꺼지는 즉시 그 아래 글자도 숨긴다.</summary>
        private void OnDisable() => ShowText(false);

        /// <summary>오버레이가 만들어져 있으면 표시 여부를 바꾼다.</summary>
        private void ShowText(bool visible)
        {
            if (_text != null)
                _text.gameObject.SetActive(visible);
        }

        /// <summary>최상위 캔버스와 그 아래 글자 풀을 카메라 받침과 함께 없앤다.</summary>
        private void OnDestroy()
        {
            if (_text != null)
                UiRoot.Discard(_text.gameObject);
        }

        /// <summary>
        /// 월드 y <paramref name="target"/>가 화면 높이 <paramref name="pixel"/>에 보이게 하는 카메라 가운데의 y.
        /// </summary>
        /// <param name="target">맞출 월드 y.</param>
        /// <param name="pixel">그것이 보일 화면 높이(픽셀, 아래가 0).</param>
        /// <param name="screenHeight">화면 높이(픽셀).</param>
        /// <param name="orthographicSize">카메라의 직교 크기(보이는 세로의 절반).</param>
        /// <returns>카메라 가운데의 월드 y.</returns>
        internal static float CenterY(float target, float pixel, float screenHeight, float orthographicSize) =>
            target - ((pixel - (screenHeight / 2f)) * 2f * orthographicSize / screenHeight);

        /// <summary>목표 가로·세로 픽셀 수 중 화면에 더 빠듯한 축으로 공용 정수 배율을 고른다.</summary>
        internal static int WorldArtPixelScale(int screenWidth, int screenHeight) =>
            Mathf.Max(1, Mathf.RoundToInt(Mathf.Min(
                screenWidth / (float)TargetWorldWidth, screenHeight / (float)TargetWorldHeight)));

        /// <summary>
        /// 재단하는 두 변을 짝수로 맞춘다. Windowbox의 뷰포트는 이 크기의 정수 배율이고 반 픽셀 위상 차이를 피한다.
        /// </summary>
        internal static int ReferenceExtent(int screenPixels, int worldArtPixelScale) =>
            Mathf.Max(1, screenPixels / worldArtPixelScale / 2 * 2);

        /// <summary>Unity가 최종 합성하는 Windowbox 영역과 실제 정수 배율을 UI와 카메라에 함께 제공한다.</summary>
        internal static RectInt Windowbox(int width, int height, out int scale, out Vector2Int reference)
        {
            int desiredScale = WorldArtPixelScale(width, height);
            reference = new Vector2Int(ReferenceExtent(width, desiredScale), ReferenceExtent(height, desiredScale));
            // 큰 화면에서는 짝수로 내린 기준 해상도에 URP가 한 배 더 들어갈 수 있다.
            scale = Mathf.Max(1, Mathf.Min(width / reference.x, height / reference.y));
            int visibleWidth = reference.x * scale;
            int visibleHeight = reference.y * scale;
            return new RectInt((width - visibleWidth) / 2, (height - visibleHeight) / 2, visibleWidth, visibleHeight);
        }

        /// <summary>화면의 가로 또는 세로 한 변이 보는 월드 길이의 절반.</summary>
        internal static float HalfWorldExtent(float screenPixels, int worldArtPixelScale) =>
            screenPixels / (2f * BattleArt.WorldPixelsPerUnit * worldArtPixelScale);

        /// <summary>보이는 반너비로 뒷줄의 여백을 확보하고, 넓어진 영역은 영웅 뒤쪽에 보인다.</summary>
        internal static float CenterX(float screenWidth, int worldArtPixelScale)
        {
            float halfWidth = HalfWorldExtent(screenWidth, worldArtPixelScale);
            return Mathf.Min(RightEdge - halfWidth, PartyLeftEdge + halfWidth);
        }

        /// <summary>
        /// 화면에 들어가는 짝수 개의 월드 픽셀과 영웅 뒤쪽의 여백에 맞춘다. 전투 띠의 중심은 UI가
        /// 옮겨 간 뒤에 재도록 LateUpdate에서 읽는다.
        /// </summary>
        private void LateUpdate()
        {
            int height = Screen.height;
            int width = Screen.width;
            if ((_camera == null) || (_pixelPerfect == null))
            {
                ShowText(false);
                return;
            }
            if ((height <= 0) || (width <= 0))
                return;
            RectInt viewport = Windowbox(width, height, out int scale, out Vector2Int reference);
            _pixelPerfect.refResolutionX = reference.x;
            _pixelPerfect.refResolutionY = reference.y;
            float size = HalfWorldExtent(viewport.height, scale);
            _camera.orthographicSize = size;
            BattleFrame frame = BattleFrame.Active;
            Vector2 band = default;
            bool hasBand = (frame != null) && frame.TryMeasurePixels(out band);
            if (!hasBand)
                band = new Vector2(0f, height);
            Vector2 visibleBand = ClipBand(band, viewport);
            float center = (visibleBand.x + visibleBand.y) * 0.5f;
            float target = hasBand ? ActorsCenterY : DefaultActorsCenterY;
            var position = new Vector3(
                CenterX(viewport.width, scale),
                CenterY(target, center, viewport.height, size), 0f);
            transform.localPosition = BattleArt.Snap(position);
            Vector3 cameraPosition = _camera.transform.position;
            if (frame != null)
            {
                float cameraTexel = Mathf.Round(cameraPosition.y * BattleArt.WorldPixelsPerUnit);
                frame.WorldTexelBand = ((visibleBand - (Vector2.one * (viewport.height * 0.5f))) /
                    scale) + (Vector2.one * cameraTexel);
            }
            if (_text != null)
                _text.Frame(viewport, scale, cameraPosition, visibleBand);
            if ((_stage != null) && _stage.isActiveAndEnabled)
                _stage.FrameBackgrounds(cameraPosition, HalfWorldExtent(viewport.width, scale), size);
        }

        /// <summary>화면 띠를 잘라 Windowbox 아래를 기준으로 잰다.</summary>
        internal static Vector2 ClipBand(Vector2 band, RectInt viewport) => new Vector2(
            Mathf.Clamp(band.x - viewport.y, 0f, viewport.height),
            Mathf.Clamp(band.y - viewport.y, 0f, viewport.height));
    }
}
