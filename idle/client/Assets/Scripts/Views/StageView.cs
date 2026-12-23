using UnityEngine;
using UnityEngine.Scripting;

namespace PortfolioIdleRpg.Views
{
    /// <summary>
    /// 전투 배경 두 겹과 장면을 덮는 막, 스프라이트 효과 풀을 관리한다. 배경이 흐르면 땅에 남은 효과와 글자도 옮긴다.
    /// </summary>
    [DisallowMultipleComponent]
    public sealed class StageView : MonoBehaviour
    {
        /// <summary>막이 다 덮이는 데 걸리는 시간(초).</summary>
        private const float DarkenSeconds = 0.3f;

        /// <summary>다 덮은 막이 걷히기 전에 머무는 시간(초).</summary>
        private const float HoldSeconds = 0.15f;

        /// <summary>막이 다 걷히는 데 걸리는 시간(초).</summary>
        private const float LightenSeconds = 0.45f;

        /// <summary>전투 카메라와 흔들리는 영역을 넉넉히 덮는 막의 한 변(유닛).</summary>
        private const float CoverSize = 100f;

        /// <summary>원경이 근경보다 몇 배 느리게 흐르는지.</summary>
        private const float FarSlowdown = 2f;

        /// <summary>배경 원경을 보이는 렌더러. 근경보다 아래에 그려진다.</summary>
        [SerializeField]
        private SpriteRenderer _far;

        /// <summary>배경 근경을 보이는 렌더러. 배우보다 아래에 그려진다.</summary>
        [SerializeField]
        private SpriteRenderer _near;

        /// <summary>Show가 고르는 원경. _nears와 같은 차례다.</summary>
        [SerializeField]
        private Sprite[] _fars;

        /// <summary>원경과 같은 차례의 근경.</summary>
        [SerializeField]
        private Sprite[] _nears;

        /// <summary>시트에서 임포트한 효과 클립 묶음.</summary>
        [SerializeField]
        private SpriteClipSet _effectClips;

        /// <summary>풀의 각 칸이 쓰는 비활성 효과 프리팹.</summary>
        [SerializeField]
        private EffectView _effectPrefab;

        /// <summary>동시에 보관하는 효과의 상한. 대부분의 전투에서는 필요한 만큼만 만든다.</summary>
        private const int EffectLimit = 32;

        /// <summary>배경 위, 배우 그림자 아래에 그리는 효과.</summary>
        private const int BehindActors = -4;

        /// <summary>발사체 위, 무대의 막 아래에 그리는 효과.</summary>
        private const int InFrontOfActors = 7;

        /// <summary>먼저 만든 칸부터 훑고, 비어 있는 칸을 다시 쓴다.</summary>
        private readonly EffectView[] _effects = new EffectView[EffectLimit];

        /// <summary>
        /// 무대를 덮는 막. 화면보다 넓은 사각형이고, 배우·발사체·전투 효과 위, 글자 아래에 그려져 배너는 막 위에 보인다. 걷혀
        /// 있으면 끈다.
        /// </summary>
        [SerializeField]
        private SpriteRenderer _cover;

        /// <summary>처음 배경을 보였는지. 처음은 덮지 않고 바로 보인다.</summary>
        private bool _shown;

        /// <summary>지금 보이는 배경의 번호.</summary>
        private int _picture;

        /// <summary>막이 다 덮으면 바꿀 배경의 번호. -1이면 바꿀 것이 없다.</summary>
        private int _pending = -1;

        /// <summary>막이 덮이는 중인지.</summary>
        private bool _darkening;

        /// <summary>다 덮은 막이 걷히기 전에 남은 시간(초).</summary>
        private float _holdLeft;

        /// <summary>지금 흐름에서 더 갈 거리(유닛). 두 겹의 반복 거리와는 독립적이다.</summary>
        private float _scrollDistance;

        /// <summary>근경의 흐른 거리(유닛). 근경 그림의 너비 안에서 유지한다.</summary>
        private float _nearOffset;

        /// <summary>원경의 흐른 거리(유닛). 원경 그림의 너비 안에서 유지한다.</summary>
        private float _farOffset;

        /// <summary>카메라가 마지막으로 잡은 월드 가로 위치.</summary>
        private float _cameraX;

        /// <summary>지금 흐름의 길이(초). 0이면 흐르지 않는다.</summary>
        private float _scrollSeconds;

        /// <summary>지금 흐름이 시작한 뒤 지난 시간(초).</summary>
        private float _scrollElapsed;

        /// <summary>
        /// 이 프레임에 땅이 옮겨 간 거리(유닛, 왼쪽이 음수). 땅을 따르는 글자(FloatingText)가 듣는다. 무대는 하나라서
        /// 정적 이벤트로 알린다.
        /// </summary>
        internal static event System.Action<float> GroundMoved;

        /// <summary>
        /// 이름이 <paramref name="background"/>인 배경 그림을 보인다. 없으면 첫 그림이다. 처음이면 바로 보이고, 이미 보이던
        /// 그림과 다르면 무대를 검게 다 덮은 순간에 바꾸고 걷는다.
        /// </summary>
        /// <param name="background">배경 그림의 이름(Stages 테이블의 background).</param>
        [Preserve]
        public void Show(string background)
        {
            if ((_fars == null) || (_fars.Length == 0))
                return;
            var shown = 0;
            for (var i = 0; i < _fars.Length; i++)
            {
                if ((_fars[i] != null) && (_fars[i].name == background))
                {
                    shown = i;
                    break;
                }
            }
            if (!_shown)
            {
                _shown = true;
                SetPicture(shown);
                return;
            }
            int next = (_pending >= 0) ? _pending : _picture;
            if (shown == next)
                return;
            _pending = shown;
            Darken(Color.black);
        }

        /// <summary>
        /// 무대를 (<paramref name="r"/>, <paramref name="g"/>, <paramref name="b"/>)색으로 다 덮었다가 걷는다. 그림은 그대로다.
        /// </summary>
        /// <param name="r">색의 빨강(0~1).</param>
        /// <param name="g">색의 초록(0~1).</param>
        /// <param name="b">색의 파랑(0~1).</param>
        [Preserve]
        public void Cover(float r, float g, float b) => Darken(new Color(r, g, b));

        /// <summary>
        /// 배경을 지금 자리에서 <paramref name="distance"/>만큼 더 왼쪽으로 <paramref name="seconds"/>초 동안 흘린다(영웅이
        /// 그만큼 앞으로 걸었다). 흐르는 중이면 지금 보이는 자리에서 새로 시작한다.
        /// </summary>
        /// <param name="distance">흘릴 거리(유닛).</param>
        /// <param name="seconds">흐르는 시간(초).</param>
        [Preserve]
        public void Scroll(float distance, float seconds)
        {
            _scrollDistance = distance;
            _scrollSeconds = seconds;
            _scrollElapsed = 0f;
            if (seconds <= 0f)
                AdvanceLayers(distance);
        }

        /// <summary>배우가 그려진 현재 위치에 효과를 한 번 재생한다.</summary>
        [Preserve]
        public void PlayActorEffect(
            string clip, ActorView actor, bool atFeet, bool flip, bool behind, bool grounded)
        {
            if ((actor == null) || !actor.isActiveAndEnabled)
                return;
            SpriteClip asset = FindEffect(clip, false);
            if (asset == null)
                return;
            Acquire()?.Play(asset, actor.EffectAnchor(atFeet), flip,
                behind ? BehindActors : InFrontOfActors, grounded);
        }

        /// <summary>배우의 지금 발사점(손이나 찌르는 칼끝)에 효과를 한 번 재생한다.</summary>
        [Preserve]
        public void PlayLaunchEffect(string clip, ActorView actor, bool flip, bool grounded)
        {
            if ((actor == null) || !actor.isActiveAndEnabled)
                return;
            SpriteClip asset = FindEffect(clip, false);
            if (asset != null)
                Acquire()?.Play(asset, actor.LaunchAnchor, flip, InFrontOfActors, grounded);
        }

        /// <summary>배우의 앞 가장자리와 접지선이 만나는 곳에 효과를 한 번 재생한다. 덩치 큰 배우의 베기가 몸통에 겹치지 않는다.</summary>
        [Preserve]
        public void PlayFrontEffect(string clip, ActorView actor, bool flip, bool grounded)
        {
            if ((actor == null) || !actor.isActiveAndEnabled)
                return;
            SpriteClip asset = FindEffect(clip, false);
            if (asset != null)
                Acquire()?.Play(asset, actor.FrontAnchor, flip, InFrontOfActors, grounded);
        }

        /// <summary>배너 자리의 땅에, 배우 뒤로 효과를 한 번 재생한다. <paramref name="centered"/>면 글자처럼 화면 가운데, 아니면 적이 서는 월드 원점이다.</summary>
        [Preserve]
        public void PlayBannerEffect(string clip, bool centered, float y)
        {
            SpriteClip asset = FindEffect(clip, false);
            if (asset == null)
                return;
            Vector3 anchor = transform.TransformPoint(new Vector3(centered ? _cameraX : 0f, y, 0f));
            Acquire()?.Play(asset, anchor, false, BehindActors, false, keepInBand: true);
        }

        /// <summary>상태 효과 하나가 배우를 따라 반복되게 하거나 거둔다. 다시 걸려도 재생은 이어 간다.</summary>
        [Preserve]
        public void SetAura(string clip, ActorView actor, bool active, bool behind, bool atFeet, float headOffset)
        {
            SpriteClip asset = FindEffect(clip, true);
            if ((asset == null) || (actor == null))
                return;
            foreach (EffectView effect in _effects)
            {
                if ((effect == null) || !effect.Matches(asset, actor))
                    continue;
                if (!active)
                    effect.Stop();
                return;
            }
            if (active && actor.CanShowEffects)
                Acquire()?.PlayFollowing(asset, actor, atFeet, headOffset, behind ? BehindActors : InFrontOfActors);
        }

        /// <summary>묶음에서 정확히 그 이름의 효과를 찾는다. 반복 여부도 지시와 맞아야 한다.</summary>
        private SpriteClip FindEffect(string name, bool loop)
        {
            if ((_effectClips == null) || (_effectPrefab == null))
                return null;
            SpriteClip clip = _effectClips.FindExact(name);
            return ((clip != null) && (clip.Loop == loop) &&
                (clip.Frames != null) && (clip.Frames.Length > 0) &&
                (clip.FramesPerSecond > 0f) && float.IsFinite(clip.FramesPerSecond)) ? clip : null;
        }

        /// <summary>빈 칸을 꺼낸다. 모두 차면 가장 오래 재생된 일회용 효과의 칸을 쓴다.</summary>
        private EffectView Acquire()
        {
            EffectView oldest = null;
            float age = -1f;
            for (int i = 0; i < _effects.Length; i++)
            {
                EffectView effect = _effects[i];
                if (effect == null)
                {
                    effect = Instantiate(_effectPrefab, transform, false);
                    _effects[i] = effect;
                    return effect;
                }
                if (!effect.gameObject.activeSelf)
                    return effect;
                if (effect.Age > age)
                {
                    age = effect.Age;
                    oldest = effect;
                }
            }
            return oldest;
        }

        /// <summary>막에 도형 스프라이트를 넣고 걷어 둔다.</summary>
        private void Awake()
        {
            _cover.sprite = ShapeSprites.Square;
            _cover.drawMode = SpriteDrawMode.Sliced;
            _cover.size = new Vector2(CoverSize, CoverSize);
            _cover.transform.localScale = Vector3.one;
            _cover.color = Color.clear;
            _cover.enabled = false;
        }

        /// <summary>막을 옮기고, 흐르는 중이면 배경을 지금 거리만큼 민다. 히트스톱 동안은 배우처럼 멈춘다.</summary>
        private void Update()
        {
            MoveCover();
            if (_scrollSeconds <= 0f)
                return;
            float before = Scrolled();
            _scrollElapsed += Time.deltaTime;
            if (_scrollElapsed >= _scrollSeconds)
                _scrollSeconds = 0f;
            float scrolled = Scrolled();
            AdvanceLayers(scrolled - before);
        }

        /// <summary>각 겹을 그 겹의 반복 거리만큼 접으며 옮긴다.</summary>
        private void AdvanceLayers(float distance)
        {
            _nearOffset = WrapOffset(_near, _nearOffset + distance);
            _farOffset = WrapOffset(_far, _farOffset + distance / FarSlowdown);
            MoveGround(-distance);
        }

        /// <summary>흐른 거리를 각 겹의 타일 한 장의 너비로 접는다.</summary>
        private static float WrapOffset(SpriteRenderer layer, float distance)
        {
            if ((layer == null) || (layer.sprite == null))
                return 0f;
            float width = layer.sprite.bounds.size.x;
            return (width > 0f) ? Mathf.Repeat(distance + (width * 0.5f), width) - (width * 0.5f) : 0f;
        }

        /// <summary>두 겹을 같은 접지 높이에 두고 넓은 화면에서도 타일을 가로로 이어 그린다.</summary>
        internal void FrameBackgrounds(Vector3 cameraPosition, float viewHalfWidth, float viewHalfHeight)
        {
            _cameraX = cameraPosition.x;
            if ((_far == null) || (_far.sprite == null))
                return;
            float halfHeight = _far.sprite.bounds.extents.y;
            float restCenter = BattleArt.MeadowGroundRow / (float)BattleArt.WorldPixelsPerUnit - halfHeight;
            float travel = halfHeight - viewHalfHeight;
            float center = (travel > 0f)
                ? Mathf.Clamp(restCenter, cameraPosition.y - travel, cameraPosition.y + travel) : restCenter;
            FrameLayer(_far, _farOffset, cameraPosition.x, center, viewHalfWidth);
            FrameLayer(_near, _nearOffset, cameraPosition.x, center, viewHalfWidth);
        }

        /// <summary>스크롤 위상을 보존하면서 카메라에 가까운 타일을 가운데에 두고 양쪽을 채운다.</summary>
        private static void FrameLayer(SpriteRenderer layer, float offset, float cameraX, float centerY, float viewHalfWidth)
        {
            if ((layer == null) || (layer.sprite == null))
                return;
            Vector2 tile = layer.sprite.bounds.size;
            if (tile.x <= 0f)
                return;
            float centerX = (Mathf.Round((cameraX + offset) / tile.x) * tile.x) - offset;
            const float pixel = 1f / BattleArt.WorldPixelsPerUnit;
            int sideTiles = Mathf.Max(1, Mathf.CeilToInt((viewHalfWidth + pixel) / tile.x));
            Vector2 size = new Vector2((1 + (2 * sideTiles)) * tile.x, tile.y);
            if (layer.size != size)
                layer.size = size;
            Transform layerTransform = layer.transform;
            Vector3 position = BattleArt.Snap(new Vector3(centerX, centerY, layerTransform.localPosition.z));
            if (layerTransform.localPosition != position)
                layerTransform.localPosition = position;
        }

        /// <summary><paramref name="index"/>번 배경의 두 겹을 보인다.</summary>
        /// <param name="index">배경의 번호.</param>
        private void SetPicture(int index)
        {
            _picture = index;
            SetLayer(_far, _fars[index]);
            SetLayer(_near, ((_nears != null) && (index < _nears.Length)) ? _nears[index] : null);
            _farOffset = WrapOffset(_far, _farOffset);
            _nearOffset = WrapOffset(_near, _nearOffset);
        }

        /// <summary>새 겹의 타일 세 장이 보이도록 렌더러 크기를 정하거나 비어 있는 겹을 숨긴다.</summary>
        internal static void SetLayer(SpriteRenderer layer, Sprite sprite)
        {
            if (layer == null)
                return;
            layer.sprite = sprite;
            layer.enabled = sprite != null;
            if (sprite != null)
            {
                Vector2 tile = sprite.bounds.size;
                layer.size = new Vector2(3f * tile.x, tile.y);
            }
        }

        /// <summary>막을 <paramref name="color"/>로 바꾸고 지금 투명도에서 다 덮기 시작한다.</summary>
        /// <param name="color">막의 색. 투명도는 쓰지 않는다.</param>
        private void Darken(Color color)
        {
            _darkening = true;
            _holdLeft = 0f;
            color.a = _cover.color.a;
            _cover.color = color;
            _cover.enabled = true;
        }

        /// <summary>막을 덮거나, 머물거나, 걷는다. 다 덮인 순간에 바꿀 배경이 있으면 바꾼다.</summary>
        private void MoveCover()
        {
            if (!_cover.enabled)
                return;
            float delta = FrameTime.Scaled;
            Color color = _cover.color;
            if (_darkening)
            {
                color.a = Mathf.MoveTowards(color.a, 1f, delta / DarkenSeconds);
                if (color.a >= 1f)
                {
                    _darkening = false;
                    _holdLeft = HoldSeconds;
                    if (_pending >= 0)
                        SetPicture(_pending);
                    _pending = -1;
                }
            }
            else if (_holdLeft > 0f)
            {
                _holdLeft -= delta;
            }
            else
            {
                color.a = Mathf.MoveTowards(color.a, 0f, delta / LightenSeconds);
                _cover.enabled = color.a > 0f;
            }
            _cover.color = color;
        }

        /// <summary>땅에 붙은 효과와 글자를 <paramref name="distance"/>만큼 옮긴다.</summary>
        /// <param name="distance">옮길 거리(유닛, 왼쪽이 음수).</param>
        private void MoveGround(float distance)
        {
            if (distance == 0f)
                return;
            foreach (EffectView effect in _effects)
            {
                if ((effect != null) && effect.gameObject.activeSelf)
                    effect.MoveGround(distance);
            }
            GroundMoved?.Invoke(distance);
        }

        /// <summary>이번 흐름에서 이동한 거리(유닛).</summary>
        /// <returns>거리.</returns>
        private float Scrolled() => (_scrollSeconds > 0f)
            ? Mathf.Lerp(0f, _scrollDistance, _scrollElapsed / _scrollSeconds)
            : _scrollDistance;
    }
}
