using UnityEngine;

namespace PortfolioIdleRpg.Views
{
    /// <summary>전투 효과 풀의 한 칸. 스프라이트를 바꾸고, 반복 효과는 배우를 따라간다.</summary>
    [DisallowMultipleComponent]
    public sealed class EffectView : MonoBehaviour
    {
        /// <summary>효과의 현재 프레임.</summary>
        [SerializeField]
        private SpriteRenderer _renderer;

        /// <summary>현재 재생 중인 클립.</summary>
        private SpriteClip _clip;

        /// <summary>반복 효과가 따라가는 배우와 기준점.</summary>
        private ActorView _follow;
        private bool _atFeet;
        private float _headOffset;
        private int _appearance;

        /// <summary>떨어진 효과를 배경 스크롤과 함께 옮길지.</summary>
        private bool _grounded;

        /// <summary>전투 띠 안에 둘 배너 클립이 피벗 아래·위로 차지하는 최대 높이(텍셀).</summary>
        private Vector2? _bannerExtents;

        /// <summary>재생 시간, 현재 프레임, 화면 격자에 맞추기 전 위치.</summary>
        private float _elapsed;
        private int _frame;
        private Vector3 _anchor;

        /// <summary>활성화된 일회용 효과의 재생 시간. 반복 효과와 빈 칸은 교체 후보에서 뺀다.</summary>
        internal float Age => (gameObject.activeSelf && (_clip != null) && !_clip.Loop) ? _elapsed : -1f;

        /// <summary>배우에게 재생 중인 반복 효과인지 확인한다.</summary>
        internal bool Matches(SpriteClip clip, ActorView actor) =>
            gameObject.activeSelf && (_clip == clip) && (_follow == actor) && (_appearance == actor.Appearance);

        /// <summary>지정한 월드 위치에서 효과를 시작한다.</summary>
        internal void Play(SpriteClip clip, Vector3 anchor, bool flip, int order, bool grounded, bool keepInBand = false)
        {
            _clip = clip;
            _anchor = anchor;
            _follow = null;
            _grounded = grounded;
            _elapsed = 0f;
            _frame = 0;
            _renderer.flipX = flip;
            _renderer.sortingOrder = order;
            _renderer.sprite = clip.Frames[0];
            _renderer.forceRenderingOff = false;
            _bannerExtents = keepInBand ? MeasureExtents(clip) : (Vector2?)null;
            Place();
            gameObject.SetActive(true);
        }

        /// <summary>지정한 배우의 기준점을 따라가는 반복 효과를 시작한다.</summary>
        internal void PlayFollowing(SpriteClip clip, ActorView actor, bool atFeet, float headOffset, int order)
        {
            Play(clip, actor.EffectAnchor(atFeet, headOffset), false, order, false);
            _follow = actor;
            _appearance = actor.Appearance;
            _atFeet = atFeet;
            _headOffset = headOffset;
        }

        /// <summary>재생을 끝내고 풀의 빈 칸으로 되돌린다.</summary>
        internal void Stop()
        {
            gameObject.SetActive(false);
            _follow = null;
            _clip = null;
            _renderer.sprite = null;
        }

        /// <summary>배경을 흐를 때 땅에 남은 일회용 효과를 옮긴다.</summary>
        internal void MoveGround(float distance)
        {
            if (_grounded)
                _anchor.x += distance;
        }

        /// <summary>배우가 움직인 뒤 화면에 효과의 위치와 프레임을 반영한다.</summary>
        private void LateUpdate()
        {
            if (_clip == null)
                return;
            if (_clip.Loop)
            {
                if ((_follow == null) || !_follow.CanShowEffects || (_follow.Appearance != _appearance))
                {
                    Stop();
                    return;
                }
                _anchor = _follow.EffectAnchor(_atFeet, _headOffset);
            }

            _elapsed += Time.deltaTime;
            if (_elapsed >= _clip.Duration)
            {
                if (!_clip.Loop)
                {
                    Stop();
                    return;
                }
                _elapsed %= _clip.Duration;
            }
            int frame = _clip.FrameAt(_elapsed);
            if (_frame != frame)
            {
                _frame = frame;
                _renderer.sprite = _clip.Frames[frame];
            }
            Place();
        }

        /// <summary>프레임을 바꿔도 배너의 기준점이 움직이지 않도록 클립 전체의 세로 경계를 잰다.</summary>
        private static Vector2 MeasureExtents(SpriteClip clip)
        {
            var extents = Vector2.zero;
            foreach (Sprite sprite in clip.Frames)
            {
                if (sprite == null)
                    continue;
                Bounds bounds = sprite.bounds;
                extents.x = Mathf.Max(extents.x, -bounds.min.y);
                extents.y = Mathf.Max(extents.y, bounds.max.y);
            }
            return extents * BattleArt.WorldPixelsPerUnit;
        }

        /// <summary>피벗을 아트 픽셀 격자에 맞추고, 배너면 효과 전체를 띠 안으로 옮긴다.</summary>
        private void Place()
        {
            Vector3 position = BattleArt.Snap(_anchor);
            if (_bannerExtents is Vector2 extents)
            {
                Vector2 range = BattleFrame.WorldAnchorRange(extents.x + 1f, extents.y + 1f);
                _renderer.forceRenderingOff = range.x > range.y;
                if (!_renderer.forceRenderingOff)
                {
                    float texel = Mathf.Round(position.y * BattleArt.WorldPixelsPerUnit);
                    position.y = Mathf.Clamp(texel, range.x, range.y) / BattleArt.WorldPixelsPerUnit;
                }
            }
            transform.position = position;
        }
    }
}
