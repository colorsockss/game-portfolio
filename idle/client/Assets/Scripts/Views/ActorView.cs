using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Scripting;

namespace PortfolioIdleRpg.Views
{
    /// <summary>
    /// 전투 월드의 배우 하나: 클립을 재생하는 몸, 발밑의 그림자, 몸 위의 HP 바. TypeScript가 부르는 메서드는 상태를
    /// 바꾸기만 하고, 몸의 프레임은 SpriteAnimator가, 움직임은 Update의 짧은 보간이 그린다. 전투 규칙은
    /// 모르고 보이는 모양(클립 묶음, 위치, 색, 크기, HP 비율)만 쥔다.
    /// </summary>
    [DisallowMultipleComponent]
    public sealed class ActorView : MonoBehaviour
    {
        /// <summary>찌르기에 걸리는 시간(초).</summary>
        private const float LungeSeconds = 0.15f;

        /// <summary>앞 공격의 타격 프레임을 적어도 이만큼 보인 뒤 다음 공격 클립을 시작한다(초).</summary>
        private const float ImpactHoldSeconds = 0.05f;

        /// <summary>찌르기가 가장 멀리 나가는 거리(유닛).</summary>
        private const float LungeDistance = 0.5f;

        /// <summary>피격 깜빡임이 이어지는 시간(초).</summary>
        private const float FlashSeconds = 0.1f;

        /// <summary>쓰러지지 않고 물러나며(소환수의 만료) 흐려지는 데 걸리는 시간(초).</summary>
        private const float LeaveSeconds = 0.3f;

        /// <summary>월드 아트 한 픽셀의 길이(유닛).</summary>
        private const float Pixel = 1f / BattleArt.WorldPixelsPerUnit;

        /// <summary>손 좌표가 없을 때 대기 실루엣의 아래에서 잰 높이와 중심에서 앞쪽으로 옮기는 너비 비율.</summary>
        private const float LaunchHeight = 0.58f;
        private const float LaunchForward = 0.35f;

        /// <summary>HP 바 채움의 높이(월드 픽셀).</summary>
        private const int BarFillHeight = 2;

        /// <summary>HP 바 테두리의 두께(월드 픽셀).</summary>
        private const int BarBorder = 1;

        /// <summary>몸 윗면에서 HP 바 아래 끝까지의 기본 여백(유닛).</summary>
        private const float BarGap = 2f * Pixel;

        /// <summary>배우 위에 뜨는 숫자가 띠의 천장에 닿기까지 남겨 둘 공간(텍셀). 효과 칸이 있으면 숫자가 칸 위로 겹친다.</summary>
        private const int HitTextHeadroom = 8;

        /// <summary>대기 자세의 가장 가까운 두 경계 사이에 둘 원본 픽셀 수.</summary>
        private const int StandingGap = 3;

        /// <summary>영웅 뒤에 그리는 소환수의 몸만 영웅 쪽으로 이만큼 들여놓을 수 있다.</summary>
        private const int RearOverlap = 11;

        /// <summary>그림자 타원의 너비(크기 1의 유닛).</summary>
        private const float ShadowWidth = 0.8f;

        /// <summary>그림자 타원의 높이(크기 1의 유닛).</summary>
        private const float ShadowHeight = 0.22f;

        /// <summary>
        /// 피격 깜빡임의 몸 색. 그림이 있는 배우는 색을 입히지 않아(흰색) 흰색으로는 깜빡임이 보이지 않으므로 붉게 물들인다.
        /// </summary>
        private static readonly Color s_flashColor = new Color(1f, 0.66f, 0.62f, 1f);

        /// <summary>클립의 프레임을 보이는 몸. 색은 프레임에 곱해진다.</summary>
        [SerializeField]
        private SpriteRenderer _body;

        /// <summary>몸의 자식이며 바로 뒤에 그리는, 손에 든 무기.</summary>
        [SerializeField]
        private SpriteRenderer _weapon;

        /// <summary>몸에 클립의 프레임을 넣는다.</summary>
        [SerializeField]
        private SpriteAnimator _animator;

        /// <summary>Setup이 이름으로 고르는 클립 묶음. 0번은 이름이 맞는 것이 없을 때 쓴다.</summary>
        // shortcut: 모든 묶음을 프리팹이 쥐어 배우 하나가 모든 시트를 함께 불러온다. 62–63에서 시트가 늘면 키로 불러온다.
        [SerializeField]
        private SpriteClipSet[] _clipSets;

        /// <summary>같은 순서의 클립 묶음에서 빌더가 잰 첫 대기 프레임의 실루엣.</summary>
        [SerializeField]
        private ActorSilhouette[] _silhouettes;

        /// <summary>몸 피벗에서 좌우 불투명 경계까지의 거리. 뒤집기를 반영한 월드 픽셀 단위다.</summary>
        private float _bodyLeft;
        private float _bodyRight;

        /// <summary>적의 찌르기가 끝나는 가장 왼쪽의 월드 x.</summary>
        private float _lungeStop;

        /// <summary>중앙 피벗이 남은 프리팹에서 모든 동작에 공통으로 적용할 접지 보정.</summary>
        private float _bodyGroundOffset;

        /// <summary>발밑의 그림자. 몸 아래에 그려지고 몸 크기를 따른다.</summary>
        [SerializeField]
        private SpriteRenderer _shadow;

        /// <summary>HP 바의 어두운 뒤판.</summary>
        [SerializeField]
        private SpriteRenderer _hpBack;

        /// <summary>HP 바의 채움. 왼쪽을 기준으로 줄어든다.</summary>
        [SerializeField]
        private SpriteRenderer _hpFill;

        /// <summary>HP 바 위에 걸린 효과의 칸.</summary>
        [SerializeField]
        private EffectIcons _effects;

        /// <summary>Attack이 예약한, 아직 타격이 지나지 않은 공격. 타격이 이른 것부터다.</summary>
        private readonly List<PendingAttack> _pending = new List<PendingAttack>();

        /// <summary>Setup이 고른 클립 묶음.</summary>
        private SpriteClipSet _clips;

        /// <summary>재생 중인 클립이 대기·등장처럼 상태가 바뀌면 바로 바뀌는 바탕 클립이면 true.</summary>
        private bool _onBase;

        /// <summary>Setup이 정한 몸의 색.</summary>
        private Color _color = Color.white;

        /// <summary>HP 바와 머리 효과가 몸 위에 놓이는 기준 높이.</summary>
        private float _headHeight = 0.5f;

        /// <summary>몸의 좌우 반전을 반영한 HP 바의 가로 위치.</summary>
        private float _indicatorX;

        /// <summary>대기 실루엣에서 잰 몸 중심과 기본 발사점. 좌우 반전을 반영한 몸 피벗 기준 좌표다.</summary>
        private Vector2 _bodyCenter;
        private Vector2 _defaultLaunch;

        /// <summary>대기 실루엣의 앞 가장자리. 몸 피벗 기준 가로 좌표다.</summary>
        private float _bodyFront;

        /// <summary>가득 채웠을 때 HP 바의 안쪽 너비(월드 픽셀).</summary>
        private int _barFillWidth;

        /// <summary>Place나 MoveTo가 정한 자리. 옮겨 가는 중이면 도착할 자리다.</summary>
        private Vector2 _home;

        /// <summary>옮겨 가기 시작한 자리.</summary>
        private Vector2 _from;

        /// <summary>옮겨 가는 데 걸리는 시간(초). 0이면 이미 자리에 있다.</summary>
        private float _moveSeconds;

        /// <summary>옮겨 가기 시작한 뒤 지난 시간(초).</summary>
        private float _moveElapsed;

        /// <summary>걷는 중이면 true. 바탕 클립이 걷기(등장)다.</summary>
        private bool _walking;

        /// <summary>바라보고 찌르는 쪽. 1이면 오른쪽, -1이면 왼쪽이다.</summary>
        private float _facing = 1f;

        /// <summary>찌르기가 시작한 뒤 지난 시간(초). LungeSeconds면 끝난 것이다.</summary>
        private float _lungeElapsed = LungeSeconds;

        /// <summary>피격 깜빡임이 시작한 뒤 지난 시간(초). FlashSeconds면 끝난 것이다.</summary>
        private float _flashElapsed = FlashSeconds;

        /// <summary>쓰러지는 중이거나 쓰러졌으면 true.</summary>
        private bool _dead;

        /// <summary>쓰러지기 시작한 뒤 지난 시간(초).</summary>
        private float _dieElapsed;

        /// <summary>물러나는 중이거나 물러났으면 true.</summary>
        private bool _leaving;

        /// <summary>풀에서 새 배우로 초기화되었는지 구별하는 번호.</summary>
        internal int Appearance { get; private set; }

        /// <summary>물러나기 시작한 뒤 지난 시간(초).</summary>
        private float _leaveElapsed;

        /// <summary>프리팹이 정한 그림자의 색. 물러날 때 흐리게 한다.</summary>
        private Color _shadowColor;

        /// <summary>프리팹이 정한 HP 바 채움의 색.</summary>
        private Color _hpFillColor;

        /// <summary>그림자와 HP 바에 도형 스프라이트를 넣고, Setup 전에도 부를 수 있게 첫 클립 묶음의 대기를 재생한다.</summary>
        private void Awake()
        {
            _hpBack.sprite = ShapeSprites.HealthTrack;
            _hpBack.drawMode = SpriteDrawMode.Sliced;
            _hpFill.sprite = ShapeSprites.Square;
            _hpFill.drawMode = SpriteDrawMode.Sliced;
            _shadowColor = _shadow.color;
            _hpFillColor = _hpFill.color;
            _clips = _clipSets[0];
            PlayBase();
        }

        /// <summary>진행 중인 움직임을 시간만큼 진행시킨다.</summary>
        private void Update()
        {
            float delta = Time.deltaTime;
            _moveElapsed = Mathf.Min(_moveElapsed + delta, _moveSeconds);
            _lungeElapsed = Mathf.Min(_lungeElapsed + delta, LungeSeconds);
            _flashElapsed = Mathf.Min(_flashElapsed + delta, FlashSeconds);
            _dieElapsed = Mathf.Min(_dieElapsed + delta, DieSeconds);
            _leaveElapsed = Mathf.Min(_leaveElapsed + delta, LeaveSeconds);
            Advance(delta);
            if (!_dead && ((_onBase && (_animator.Clip != BaseClip())) || (!_onBase && _animator.Finished)))
                PlayBase();
            Apply();
        }

        /// <summary>카메라와 UI 배치가 끝나면 HP 바와 아이콘 줄을 띠에 맞춘다.</summary>
        private void LateUpdate() => PlaceIndicators();

        /// <summary>
        /// 클립 묶음, 몸의 색과 크기를 정하고 HP 바를 가득 채우며 진행 중인 움직임과 예약한 공격을 모두
        /// 끝낸다. 풀에서 다시 꺼낸 배우도 이것으로 새로 시작한다.
        /// </summary>
        /// <param name="clips">클립 묶음(SpriteClipSet 에셋)의 이름. 없으면 첫 묶음이다.</param>
        /// <param name="r">몸 색의 빨강(0~1).</param>
        /// <param name="g">몸 색의 초록(0~1).</param>
        /// <param name="b">몸 색의 파랑(0~1).</param>
        /// <param name="size">HP 바 너비와 그림자 높이에 쓰는 크기(유닛).</param>
        /// <param name="bodyScale">이전 브리지 호출과 호환하기 위한 인수. 몸의 배율은 항상 1이다.</param>
        /// <param name="facing">바라보고 찌르는 쪽. 양수는 오른쪽이고 음수는 왼쪽이다.</param>
        [Preserve]
        public void Setup(string clips, float r, float g, float b, float size, float bodyScale, float facing)
        {
            Appearance++;
            int clipIndex = 0;
            for (int i = 0; i < _clipSets.Length; i++)
            {
                if (_clipSets[i].name == clips)
                    clipIndex = i;
            }
            _clips = _clipSets[clipIndex];
            _pending.Clear();
            _effects.SetCount(0);
            _leaving = false;
            _color = new Color(r, g, b, 1f);
            // 작은 몬스터도 충분한 칸을 쓰고, 큰 배우의 바도 이웃의 영역을 덜 가리도록 너비를 제한한다.
            _barFillWidth = 2 * Mathf.Clamp(Mathf.RoundToInt(size * 8f), 5, 14);
            _hpBack.size = new Vector2((_barFillWidth + (2 * BarBorder)) * Pixel, (BarFillHeight + (2 * BarBorder)) * Pixel);
            _body.transform.localScale = Vector3.one;
            _body.sortingOrder = 0;
            _shadow.sortingOrder = -3;
            _lungeStop = float.NegativeInfinity;
            _facing = (facing >= 0f) ? 1f : -1f;
            _body.flipX = _facing < 0f;
            SetSilhouette(clipIndex, size);
            _moveSeconds = 0f;
            _moveElapsed = 0f;
            _walking = false;
            _lungeElapsed = LungeSeconds;
            _flashElapsed = FlashSeconds;
            _dead = false;
            SetHp(1f);
            PlayBase();
            Apply();
        }

        /// <summary>첫 대기 자세에서 머리와 발의 위치를 잡는다. 이전 프리팹에는 기존 크기 기준을 쓴다.</summary>
        private void SetSilhouette(int clipIndex, float size)
        {
            ActorSilhouette shape = (_silhouettes != null) && (clipIndex < _silhouettes.Length)
                ? _silhouettes[clipIndex] : default;
            float direction = _body.flipX ? -1f : 1f;
            // 이전 프리팹은 대기 스프라이트의 사각형을 보수적인 경계로 쓴다.
            Sprite idle = _clips.Find("idle").Frames[0];
            Bounds frame = idle.bounds;
            // 실루엣은 원본 픽셀 단위라, 월드보다 촘촘하게 그린 그림(영웅)은 월드 텍셀로 환산한다.
            float texels = BattleArt.WorldPixelsPerUnit / idle.pixelsPerUnit;
            float center = (shape.Width > 0 ? shape.Center * texels : frame.center.x / Pixel) * direction;
            float width = (shape.Width > 0) ? shape.Width * texels : frame.size.x / Pixel;
            float halfWidth = 0.5f * width;
            _bodyLeft = halfWidth - center;
            _bodyRight = halfWidth + center;
            float bottom = (shape.FootWidth > 0) ? shape.Bottom * texels * Pixel : frame.min.y;
            float top = (shape.FootWidth > 0) ? shape.Top * texels * Pixel : frame.max.y;
            _bodyCenter = new Vector2(center * Pixel, (bottom + top) * 0.5f);
            _bodyFront = _bodyCenter.x + (_facing * halfWidth * Pixel);
            _defaultLaunch = new Vector2(
                _bodyCenter.x + (_facing * LaunchForward * width * Pixel),
                Mathf.Lerp(bottom, top, LaunchHeight));
            float shadowWidth;
            _bodyGroundOffset = (shape.FootWidth > 0) ? -bottom : 0f;
            if (shape.FootWidth > 0)
            {
                _headHeight = top - bottom;
                _indicatorX = shape.Center * texels * Pixel * direction;
                shadowWidth = Mathf.Round(shape.FootWidth * texels) * Pixel;
            }
            else
            {
                _headHeight = frame.max.y;
                _indicatorX = 0f;
                shadowWidth = ShadowWidth * size;
            }
            _shadow.sprite = ShapeSprites.Shadow(shadowWidth, ShadowHeight * size);
            // 홀수 너비도 스프라이트 경계가 격자에 오도록 그림자 피벗만큼 옮긴다.
            float shadowX = (shape.FootCenter * texels * direction * Pixel) + ((_shadow.sprite.pivot.x * Pixel) - (shadowWidth * 0.5f));
            _shadow.transform.localPosition = BattleArt.Snap(new Vector3(shadowX, 0f, 0f));
        }

        /// <summary>영웅과 사이에 둘 표시 거리를 반환하고, 몸을 영웅과 그 무기보다 뒤에 그린다. 찌르는 검이 적에 가려지지 않는다.</summary>
        /// <param name="hero">거리의 기준이 되는 영웅.</param>
        /// <param name="behind">영웅 뒤에 서는 아군 소환수인지.</param>
        /// <param name="laneY">이전 브리지 호출과 호환하기 위한 줄 높이.</param>
        /// <returns>영웅 피벗에서부터의 부호 있는 월드 거리.</returns>
        [Preserve]
        public float SetFormation(ActorView hero, bool behind, float laneY)
        {
            _body.sortingOrder = -2;
            if (behind)
            {
                // 낮은 소환수의 바는 소환수 높이를 따르며 영웅 HP 바와 가로 공간을 나눈다.
                float distance = Mathf.Ceil(hero._bodyLeft + _bodyRight - RearOverlap + StandingGap);
                return -distance * Pixel;
            }

            float barCenter = Mathf.Round(_indicatorX / Pixel);
            float barHalfWidth = (_barFillWidth * 0.5f) + BarBorder;
            float edge = hero._bodyRight + Mathf.Max(_bodyLeft, barHalfWidth - barCenter);
            _lungeStop = hero._home.x + (Mathf.Ceil(hero._bodyRight + _bodyLeft) * Pixel);
            return Mathf.Ceil(edge + StandingGap) * Pixel;
        }

        /// <summary>배우를 자리에 바로 놓고 걷기를 멈춘다. 걷기 클립은 다음 프레임에 대기로 바뀐다.</summary>
        /// <param name="x">월드 x.</param>
        /// <param name="y">월드 y.</param>
        [Preserve]
        public void Place(float x, float y)
        {
            _home = new Vector2(x, y);
            _from = _home;
            _moveSeconds = 0f;
            _walking = false;
            Apply();
        }

        /// <summary>
        /// 지금 자리에서 (<paramref name="x"/>, <paramref name="y"/>)로 <paramref name="seconds"/> 동안 고르게 옮겨 간다.
        /// <paramref name="walking"/>이면 바탕 클립이 걷기(등장, 없으면 대기)다. 시뮬레이션이 한 틱마다 걸어서 TypeScript가 틱마다 부른다.
        /// </summary>
        /// <param name="x">도착할 월드 x.</param>
        /// <param name="y">도착할 월드 y.</param>
        /// <param name="seconds">옮겨 가는 시간(초).</param>
        /// <param name="walking">걷는 중인지.</param>
        [Preserve]
        public void MoveTo(float x, float y, float seconds, bool walking)
        {
            _from = Position();
            _home = new Vector2(x, y);
            _moveSeconds = Mathf.Max(seconds, 0f);
            _moveElapsed = 0f;
            _walking = walking;
            Apply();
        }

        /// <summary>
        /// 공격 클립을 그 타격 프레임이 <paramref name="impactSeconds"/>초 뒤에 오게 재생하고, 그때 바라보는
        /// 쪽으로 가장 멀리 찌르게 0.15초 동안 찔렀다가 돌아온다. 시작할 때까지 남은 시간이 선딜레이보다 길면
        /// 기다렸다가 시작하고, 짧으면(늦게 알았다) 앞 프레임을 건너뛴다.
        /// </summary>
        /// <param name="clip">클립 이름(attack, cast, special). 묶음에 없으면 공격 클립이다.</param>
        /// <param name="impactSeconds">타격까지 남은 시간(초).</param>
        [Preserve]
        public void Attack(string clip, float impactSeconds)
        {
            if (_dead)
                return;
            _pending.Add(new PendingAttack { Clip = _clips.Find(clip), ImpactIn = impactSeconds });
            Advance(0f);
            Apply();
        }

        /// <summary>
        /// 0.1초 동안 붉게 깜빡이고 HP 바를 갱신한다. 피격 클립은 공격 클립을 끊지 않는다.
        /// </summary>
        /// <param name="hpRatio">남은 HP 비율(0~1).</param>
        [Preserve]
        public void Hit(float hpRatio)
        {
            _flashElapsed = 0f;
            SetHp(hpRatio);
            bool attacking = !_onBase && !_animator.Finished && (_animator.Clip.ImpactFrame >= 0);
            if (!_dead && !attacking)
                PlayOnce(_clips.Find("hit"), 0f);
            Apply();
        }

        /// <summary>깜빡이지 않고 HP 바만 갱신한다(지속 피해와 회복).</summary>
        /// <param name="hpRatio">남은 HP 비율(0~1).</param>
        [Preserve]
        public void SetHp(float hpRatio)
        {
            if (_hpFill != null)
            {
                float ratio = Mathf.Clamp01(hpRatio);
                int width = ratio > 0f ? Mathf.Max(1, Mathf.RoundToInt(_barFillWidth * ratio)) : 0;
                _hpFill.size = new Vector2(width * Pixel, BarFillHeight * Pixel);
                _hpFill.enabled = !_dead && (width > 0);
            }
            PlaceIndicators();
        }

        /// <summary>사망 클립을 재생하며 그 길이 동안 흐려진다. 예약한 공격과 효과 칸은 버린다.</summary>
        [Preserve]
        public void Die()
        {
            _dead = true;
            _dieElapsed = 0f;
            _pending.Clear();
            _effects.SetCount(0);
            PlayOnce(_clips.Find("die"), 0f);
            Apply();
        }

        /// <summary>쓰러지지 않고 0.3초 동안 흐려지며 물러난다(소환수의 만료). 예약한 공격과 효과 칸은 버린다.</summary>
        [Preserve]
        public void Leave()
        {
            _leaving = true;
            _leaveElapsed = 0f;
            _pending.Clear();
            _effects.SetCount(0);
            Apply();
        }

        /// <summary>전투 효과가 따라갈 수 있는 배우인지.</summary>
        internal bool CanShowEffects => isActiveAndEnabled && !_dead && !_leaving;

        /// <summary>현재 그려지는 HP 바 또는 아이콘 줄 바로 위의 글자 기준점을 구한다.</summary>
        internal bool TryGetHitTextAnchor(out Vector3 position, bool includeEffects = true)
        {
            if ((_hpBack == null) || _hpBack.forceRenderingOff)
            {
                position = default;
                return false;
            }

            float height = (_hpBack.size.y * 0.5f) + Pixel;
            if (includeEffects && (_effects != null) && _effects.FitsBand && (_effects.RowHeight > 0))
                height += (1 + _effects.RowHeight) * Pixel;
            position = _hpBack.transform.TransformPoint(new Vector3(0f, height, 0f));
            return true;
        }

        /// <summary>첫 대기 실루엣의 중심을 움직이는 몸의 현재 월드 위치로 옮긴다.</summary>
        internal Vector3 BodyAnchor => _body.transform.TransformPoint(_bodyCenter);

        /// <summary>접지 띠의 가운데에 놓인 발밑 효과의 기준점.</summary>
        internal Vector3 FeetAnchor => _shadow.transform.position;

        /// <summary>움직이는 몸의 앞 가장자리와 접지선이 만나는 곳.</summary>
        internal Vector3 FrontAnchor
        {
            get
            {
                Vector3 front = _body.transform.TransformPoint(new Vector2(_bodyFront, 0f));
                front.y = FeetAnchor.y;
                return front;
            }
        }

        /// <summary>보이는 프레임의 손 좌표를 쓰고, 없으면 대기 실루엣 앞쪽에서 발사한다.</summary>
        internal Vector3 LaunchAnchor
        {
            get
            {
                if (!_animator.TryGetLaunchOffset(out Vector2 offset))
                    return _body.transform.TransformPoint(_defaultLaunch);
                if (_body.flipX)
                    offset.x = -offset.x;
                return _body.transform.TransformPoint(offset);
            }
        }

        /// <summary>배우의 중심 또는 접지선. 머리 효과는 실루엣 윗면에서 원본 피벗 거리를 뺀 곳에 둔다.</summary>
        internal Vector3 EffectAnchor(bool atFeet, float headOffset = -1f)
        {
            if (headOffset >= 0f)
                return _body.transform.TransformPoint(
                    new Vector2(_bodyCenter.x, _headHeight - _bodyGroundOffset - headOffset));
            return atFeet ? FeetAnchor : BodyAnchor;
        }

        /// <summary>쓰러진 배우를 되살리고 HP 바를 갱신한다. 깜빡임은 없다.</summary>
        /// <param name="hpRatio">남은 HP 비율(0~1).</param>
        [Preserve]
        public void Revive(float hpRatio)
        {
            _dead = false;
            _leaving = false;
            SetHp(hpRatio);
            PlayBase();
            Apply();
        }

        /// <summary>
        /// 예약한 공격을 시간만큼 진행한다. 타격까지 선딜레이만큼 남으면 클립을 시작하고, 찌르기의 절반만큼
        /// 남으면 찌르기를 시작하고, 타격 프레임을 ImpactHoldSeconds만큼 보이면 예약을 지운다. 그 전에는 다음
        /// 공격이 그 클립을 끊지 않고 기다렸다가, 늦은 만큼 앞 프레임을 건너뛰어 시작한다.
        /// </summary>
        /// <param name="delta">지난 시간(초).</param>
        private void Advance(float delta)
        {
            int index = 0;
            while (index < _pending.Count)
            {
                PendingAttack attack = _pending[index];
                attack.ImpactIn -= delta;
                if (!attack.Started && (index == 0) && (attack.ImpactIn <= attack.Clip.Windup))
                {
                    PlayOnce(attack.Clip, attack.Clip.Windup - attack.ImpactIn);
                    attack.Started = true;
                }
                float halfLunge = LungeSeconds * 0.5f;
                if (!attack.Lunged && (attack.ImpactIn <= halfLunge))
                {
                    _lungeElapsed = Mathf.Min(halfLunge - attack.ImpactIn, LungeSeconds);
                    attack.Lunged = true;
                }
                if (attack.Started && attack.Lunged && (attack.ImpactIn <= -ImpactHoldSeconds))
                {
                    _pending.RemoveAt(index);
                    continue;
                }
                _pending[index] = attack;
                index++;
            }
        }

        /// <summary>쓰러지며 사라지는 데 걸리는 시간(초), 곧 사망 클립의 길이.</summary>
        private float DieSeconds => _clips.Find("die").Duration;

        /// <summary>지금 상태의 바탕 클립: 걷는 중이면 걷기, 아니면 대기.</summary>
        /// <returns>바탕 클립.</returns>
        private SpriteClip BaseClip() => _clips.Find(_walking ? "walk" : "idle");

        /// <summary>찌르기를 빼고 지금 시각의 자리.</summary>
        /// <returns>월드 자리.</returns>
        private Vector2 Position() =>
            (_moveSeconds > 0f) ? Vector2.Lerp(_from, _home, Mathf.Clamp01(_moveElapsed / _moveSeconds)) : _home;

        /// <summary>바탕 클립을 처음부터 재생한다.</summary>
        private void PlayBase()
        {
            _onBase = true;
            _animator.Play(BaseClip());
        }

        /// <summary>한 번 재생하는 클립을 <paramref name="time"/>초 지점부터 재생한다.</summary>
        /// <param name="clip">재생할 클립.</param>
        /// <param name="time">시작할 지점(초).</param>
        private void PlayOnce(SpriteClip clip, float time)
        {
            _onBase = false;
            _animator.Play(clip, time);
        }

        /// <summary>HP 바와 효과 칸을 월드 픽셀 격자와 전투 띠 안에 함께 배치한다.</summary>
        private void PlaceIndicators()
        {
            if ((_hpBack == null) || (_hpFill == null) || (_effects == null))
                return;
            Vector3 anchor = BattleArt.Snap(new Vector3(_indicatorX, _headHeight + BarGap, 0f));
            const int barHeight = BarFillHeight + (2 * BarBorder);
            int rowHeight = _effects.RowHeight;
            int stackHeight = barHeight + ((rowHeight > 0) ? 1 + rowHeight : 0);
            Vector2 range = BattleFrame.WorldAnchorRange(1, stackHeight + 1);
            bool showIcons = range.x <= range.y;
            if (!showIcons)
                range = BattleFrame.WorldAnchorRange(1, barHeight + 1);
            bool showBar = range.x <= range.y;
            _hpBack.forceRenderingOff = _hpFill.forceRenderingOff = !showBar;
            _effects.SetFitsBand(showIcons);
            if (!showBar)
                return;

            // 효과 칸까지 띄우면 큰 배우의 바가 눈까지 내려오므로, 그때는 숫자 자리를 남기지 않는다.
            int headroom = (showIcons && (rowHeight > 0)) ? 0 : HitTextHeadroom;
            float top = Mathf.Max(range.x, range.y - headroom);
            float actorY = transform.position.y;
            float worldTexel = Mathf.Round((actorY + anchor.y) * BattleArt.WorldPixelsPerUnit);
            anchor.y = (Mathf.Clamp(worldTexel, range.x, top) * Pixel) - actorY;
            float halfHeight = barHeight * 0.5f * Pixel;
            float fillInset = (_hpFill.size.x - (_barFillWidth * Pixel)) * 0.5f;
            _hpBack.transform.localPosition = new Vector3(anchor.x, anchor.y + halfHeight, 0f);
            _hpFill.transform.localPosition = new Vector3(anchor.x + fillInset, anchor.y + halfHeight, 0f);
            _effects.transform.localPosition = new Vector3(anchor.x, anchor.y + (2f * halfHeight) + Pixel, 0f);
        }

        /// <summary>지금 시각의 위치와 색을 계산해 넣는다.</summary>
        private void Apply()
        {
            float lunge = (_lungeElapsed < LungeSeconds)
                ? (Mathf.Sin(Mathf.PI * _lungeElapsed / LungeSeconds) * LungeDistance)
                : 0f;
            Vector2 position = Position();
            transform.localPosition = BattleArt.Snap(new Vector3(position.x, position.y, 0f));
            float bodyShift = Mathf.Max(_facing * lunge, _lungeStop - transform.localPosition.x);
            _body.transform.localPosition = BattleArt.Snap(new Vector3(bodyShift, _bodyGroundOffset, 0f));

            Color body = (_flashElapsed < FlashSeconds) ? s_flashColor : _color;
            float alpha = _leaving ? (1f - (_leaveElapsed / LeaveSeconds)) :
                _dead ? (1f - (_dieElapsed / DieSeconds)) : 1f;
            _body.color = new Color(body.r, body.g, body.b, alpha);
            if (_weapon != null)
                _weapon.color = _body.color;
            _shadow.color = new Color(_shadowColor.r, _shadowColor.g, _shadowColor.b, _shadowColor.a * alpha);
            if (_hpBack != null)
            {
                _hpBack.enabled = !_dead;
                _hpBack.color = new Color(1f, 1f, 1f, alpha);
            }
            if (_hpFill != null)
            {
                if (_dead)
                    _hpFill.enabled = false;
                _hpFill.color = new Color(_hpFillColor.r, _hpFillColor.g, _hpFillColor.b, alpha);
            }
        }

        /// <summary>Attack이 예약한 공격 하나.</summary>
        private struct PendingAttack
        {
            /// <summary>재생할 공격 클립.</summary>
            public SpriteClip Clip;

            /// <summary>타격까지 남은 시간(초).</summary>
            public float ImpactIn;

            /// <summary>클립을 시작했으면 true.</summary>
            public bool Started;

            /// <summary>찌르기를 시작했으면 true.</summary>
            public bool Lunged;
        }
    }
}
