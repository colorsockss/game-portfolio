using UnityEngine;

namespace PortfolioIdleRpg.Views
{
    /// <summary>
    /// 메인 화면에서 전투를 보이는 띠: 천장(스테이지 막대)의 아래 가장자리와 바닥(영웅 띠)의 위 가장자리 사이. 월드
    /// 카메라(Facades의 CameraFraming)가 프레임마다 양쪽 경계를 화면 픽셀로 잰다. 바닥은 세이프 에어리어 가운데에 붙는
    /// 영웅 띠의 위쪽이다. 켜진 것 하나만 쓴다.
    /// </summary>
    [DisallowMultipleComponent]
    public sealed class BattleFrame : MonoBehaviour
    {
        /// <summary>GetWorldCorners의 버퍼.</summary>
        private static readonly Vector3[] s_corners = new Vector3[4];

        /// <summary>띠의 위를 정하는 UI. 아래 가장자리를 쓴다.</summary>
        [SerializeField]
        private RectTransform _ceiling;

        /// <summary>띠의 아래를 정하는 UI. 위 가장자리를 쓴다.</summary>
        [SerializeField]
        private RectTransform _floor;

        /// <summary>지금 켜진 띠. 메인 화면이 없으면 null이다.</summary>
        internal static BattleFrame Active { get; private set; }

        /// <summary>
        /// 카메라의 재단과 흔들림을 반영한 바닥·천장의 월드 텍셀 좌표.
        /// </summary>
        internal Vector2 WorldTexelBand { private get; set; } =
            new Vector2(float.NegativeInfinity, float.PositiveInfinity);

        /// <summary>바닥과 천장의 화면 높이. Screen Space Overlay의 월드 좌표가 곧 화면 픽셀이다.</summary>
        internal bool TryMeasurePixels(out Vector2 band)
        {
            band = default;
            if ((_floor == null) || (_ceiling == null))
                return false;
            band = new Vector2(Corner(_floor, 1), Corner(_ceiling, 0));
            return float.IsFinite(band.x) && float.IsFinite(band.y);
        }

        /// <summary>아래·위로 돌출된 부분을 포함해 띠 안에 드는 정수 기준점 범위.</summary>
        internal static Vector2 AnchorRange(Vector2 band, float below, float above) =>
            new Vector2(Mathf.Ceil(band.x + below), Mathf.Floor(band.y - above));

        /// <summary>월드 오버레이의 기준점 범위. 메인 화면을 열기 전에는 배치를 제한하지 않는다.</summary>
        internal static Vector2 WorldAnchorRange(float below, float above) =>
            (Active != null)
                ? AnchorRange(Active.WorldTexelBand, below, above)
                : new Vector2(float.NegativeInfinity, float.PositiveInfinity);

        /// <summary>켜지면 지금 띠가 된다.</summary>
        private void OnEnable() => Active = this;

        /// <summary>꺼지면 지금 띠에서 빠진다.</summary>
        private void OnDisable()
        {
            if (Active == this)
                Active = null;
        }

        /// <summary><paramref name="rect"/>의 모서리 하나의 화면 높이.</summary>
        /// <param name="rect">UI.</param>
        /// <param name="corner">GetWorldCorners의 순서(0 왼쪽 아래, 1 왼쪽 위).</param>
        /// <returns>화면 높이(픽셀).</returns>
        private static float Corner(RectTransform rect, int corner)
        {
            rect.GetWorldCorners(s_corners);
            return s_corners[corner].y;
        }
    }
}
