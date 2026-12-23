using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;

namespace PortfolioIdleRpg.Views
{
    /// <summary>Windowbox 안에서 전투 글자의 자리와 그리는 순서를 정한다.</summary>
    [DefaultExecutionOrder(100)]
    internal sealed class BattleTextCanvas : MonoBehaviour
    {
        /// <summary>배너가 올라갈 수 있는 높이. 그 위는 영웅 머리와 레벨업 글자 자리다.</summary>
        private const float BannerFraction = 0.60f;

        private readonly List<FloatingText> _combatTexts = new List<FloatingText>();
        private readonly List<Rect> _occupied = new List<Rect>();
        private FloatingText _banner;
        private FloatingText _levelUp;
        private RectInt _viewport;
        private Vector2 _cameraPosition;

        /// <summary>메인 UI 아래에 독립된 픽셀 캔버스를 만든다.</summary>
        internal static BattleTextCanvas Create()
        {
            var root = new GameObject("BattleText", typeof(Canvas), typeof(BattleTextCanvas));
            Canvas canvas = root.GetComponent<Canvas>();
            canvas.renderMode = RenderMode.ScreenSpaceOverlay;
            canvas.sortingOrder = -1;
            canvas.pixelPerfect = true;

            var viewport = new GameObject("Viewport", typeof(RectTransform), typeof(RectMask2D));
            var layout = root.GetComponent<BattleTextCanvas>();
            layout.Content = viewport.GetComponent<RectTransform>();
            layout.Content.SetParent(root.transform, false);
            layout.Content.anchorMin = layout.Content.anchorMax = layout.Content.pivot = Vector2.zero;
            return layout;
        }

        internal RectTransform Content { get; private set; }
        internal float Width => _viewport.width;

        /// <summary>월드 한 유닛을 그리는 화면 픽셀 수.</summary>
        internal float PixelsPerUnit { get; private set; }

        /// <summary>Windowbox 아래에서 잰 전투 띠의 바닥과 천장.</summary>
        internal Vector2 Band { get; private set; }

        /// <summary>카메라 받침이 계산한 확대 영역, 배율, 전투 띠를 적용한다.</summary>
        internal void Frame(RectInt viewport, int artScale, Vector3 cameraPosition, Vector2 band)
        {
            PixelsPerUnit = artScale * BattleArt.WorldPixelsPerUnit;
            _cameraPosition = BattleArt.Snap(cameraPosition);
            Band = band;
            if (_viewport == viewport)
                return;
            _viewport = viewport;
            Content.anchoredPosition = viewport.position;
            Content.sizeDelta = viewport.size;
        }

        /// <summary>배너와 레벨업은 각각 한 자리만 쓰며, 전투 숫자 위에 그린다.</summary>
        internal void Track(FloatingText text, FloatingText.Kind kind)
        {
            Untrack(text);
            switch (kind)
            {
                case FloatingText.Kind.Banner:
                    if (_banner != null)
                        _banner.Stop();
                    _banner = text;
                    break;
                case FloatingText.Kind.LevelUp:
                    if (_levelUp != null)
                        _levelUp.Stop();
                    _levelUp = text;
                    break;
                case FloatingText.Kind.Combat:
                    _combatTexts.Add(text);
                    text.transform.SetAsFirstSibling();
                    return;
            }

            text.transform.SetAsLastSibling();
        }

        /// <summary>풀로 돌아간 글자의 자리를 비운다.</summary>
        internal void Untrack(FloatingText text)
        {
            if (_banner == text)
                _banner = null;
            else if (_levelUp == text)
                _levelUp = null;
            else
                _combatTexts.Remove(text);
        }

        /// <summary>카메라와 배우 표시줄이 자리 잡은 뒤 배너, 레벨업, 먼저 뜬 전투 글자 순으로 배치한다.</summary>
        private void LateUpdate()
        {
            _occupied.Clear();
            float divider = AnnouncementDivider(Band);
            if ((_banner == null) || !_banner.Layout(new Vector2(Band.x, divider), _occupied))
                _banner = null;
            if ((_levelUp == null) || !_levelUp.Layout(new Vector2(divider, Band.y), _occupied))
                _levelUp = null;
            int index = 0;
            while (index < _combatTexts.Count)
            {
                FloatingText text = _combatTexts[index];
                if ((text != null) && text.Layout(Band, _occupied))
                {
                    index++;
                    continue;
                }
                _combatTexts.RemoveAt(index);
                if (text != null)
                    text.gameObject.SetActive(false);
            }
        }

        /// <summary>전투 띠 안에서 배너와 레벨업을 가르는 화면 높이.</summary>
        internal static float AnnouncementDivider(Vector2 band) => Mathf.Lerp(band.x, band.y, BannerFraction);

        /// <summary>원래 높이에서 시작해 위나 아래에서 글자와 윤곽선이 들어가는 가장 가까운 정수 높이를 찾는다.</summary>
        internal static float OpenHeight(Rect bounds, Vector2 range, float preferred, IReadOnlyList<Rect> occupied)
        {
            float above = FreeHeight(bounds, range, preferred, occupied, upwards: true);
            if (above == preferred)
                return above;
            float below = FreeHeight(bounds, range, preferred, occupied, upwards: false);
            return (above - preferred <= preferred - below) ? above : below;
        }

        /// <summary>겹친 글자를 건너뛰며 한 방향으로 탐색한다. 자리가 없으면 해당 방향의 무한대를 돌려준다.</summary>
        private static float FreeHeight(Rect bounds, Vector2 range, float height, IReadOnlyList<Rect> occupied, bool upwards)
        {
            float bottom = bounds.yMin;
            float top = bounds.yMax;
            while ((height >= range.x) && (height <= range.y))
            {
                bounds.y = bottom + height;
                float next = height;
                for (var i = 0; i < occupied.Count; i++)
                {
                    Rect other = occupied[i];
                    if (!bounds.Overlaps(other))
                        continue;
                    next = upwards
                        ? Mathf.Max(next, Mathf.Ceil(other.yMax - bottom))
                        : Mathf.Min(next, Mathf.Floor(other.yMin - top));
                }
                if (next == height)
                    return height;
                height = next;
            }

            return upwards ? float.PositiveInfinity : float.NegativeInfinity;
        }

        /// <summary>흔들림을 포함한 직교 카메라의 위치에서 오버레이 안의 화면 픽셀을 구한다.</summary>
        internal Vector2 Project(Vector3 world) =>
            ((Vector2)_viewport.size * 0.5f) + (((Vector2)world - _cameraPosition) * PixelsPerUnit);

        /// <summary>Neo둥근모 Pro의 원본 한 픽셀을 화면 정수 픽셀로 확대한다.</summary>
        internal static int GlyphScale(int screenWidth, bool number)
        {
            int numberScale = Mathf.Max(1, Mathf.RoundToInt(screenWidth / 360f));
            return number ? numberScale : Mathf.Max(numberScale + 1, Mathf.RoundToInt(screenWidth / 270f));
        }
    }
}
