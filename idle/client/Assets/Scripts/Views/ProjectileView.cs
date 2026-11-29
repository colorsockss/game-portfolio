using UnityEngine;
using UnityEngine.Scripting;

namespace PortfolioIdleRpg.Views
{
    /// <summary>
    /// 날아가는 발사체 하나: 정해진 시간 동안 출발점에서 도착점으로 곧게 날며 클립을 재생한다. 날아가는 쪽을 향해
    /// 픽셀 격자가 맞는 직각으로 돌므로 클립은 오른쪽을 향해 그린다. 언제 쏘고 언제 거둘지는 TypeScript가 정한다.
    /// </summary>
    [DisallowMultipleComponent]
    [RequireComponent(typeof(SpriteRenderer))]
    public sealed class ProjectileView : MonoBehaviour
    {
        /// <summary>떨어지기 전에 흐려지는 시간(초).</summary>
        private const float FizzleSeconds = 0.15f;

        /// <summary>운석이 접지점에서 왼쪽 위로 떨어지기 시작하는 거리(유닛).</summary>
        private static readonly Vector3 s_fallOffset = new Vector3(-1.5f, 6f, 0f);

        /// <summary>모습에 클립의 프레임을 넣는다.</summary>
        [SerializeField]
        private SpriteAnimator _animator;

        /// <summary>발사체 클립 묶음(arrow, orb, blob, rock).</summary>
        [SerializeField]
        private SpriteClipSet _clips;

        /// <summary>비행을 마치면 투명도를 낮추는 스프라이트 렌더러.</summary>
        private SpriteRenderer _renderer;

        /// <summary>출발점.</summary>
        private Vector3 _from;

        /// <summary>도착점.</summary>
        private Vector3 _to;

        /// <summary>나는 시간(초).</summary>
        private float _seconds;

        /// <summary>쏜 뒤 지난 시간(초).</summary>
        private float _elapsed;

        /// <summary>사라지는 중이면 true.</summary>
        private bool _fizzling;

        /// <summary>프리팹의 스프라이트 렌더러를 얻는다.</summary>
        private void Awake() => _renderer = GetComponent<SpriteRenderer>();

        /// <summary>사라지기 시작한 뒤 지난 시간(초).</summary>
        private float _fizzleElapsed;

        /// <summary>진행 중인 비행과 사라짐을 시간만큼 진행한다.</summary>
        private void Update()
        {
            float delta = Time.deltaTime;
            _elapsed += delta;
            _fizzleElapsed = Mathf.Min(_fizzleElapsed + delta, FizzleSeconds);
            Apply();
        }

        /// <summary>
        /// 발사할 때의 손과 대상 몸 위치를 읽어 <paramref name="seconds"/>초 동안 곧게 난다.
        /// 운석은 대상의 접지점 위에서 시작해 발에 닿는다.
        /// </summary>
        /// <param name="clip">클립 이름. 없으면 묶음의 첫 클립이다.</param>
        /// <param name="caster">발사하는 배우.</param>
        /// <param name="target">맞힐 배우.</param>
        /// <param name="fromAbove">대상의 발 위에서 떨어지는지.</param>
        /// <param name="seconds">나는 시간(초).</param>
        [Preserve]
        public void Fly(string clip, ActorView caster, ActorView target, bool fromAbove, float seconds)
        {
            _to = fromAbove ? target.FeetAnchor : target.BodyAnchor;
            _from = fromAbove ? _to + s_fallOffset : caster.LaunchAnchor;
            _seconds = Mathf.Max(seconds, 0f);
            _elapsed = 0f;
            _fizzling = false;
            _fizzleElapsed = 0f;
            Vector3 direction = _to - _from;
            float angle = Mathf.Atan2(direction.y, direction.x) * Mathf.Rad2Deg;
            transform.localRotation = Quaternion.Euler(0f, 0f, 90f * Mathf.Round(angle / 90f));
            _animator.Play(_clips.Find(clip));
            Apply();
        }

        /// <summary>그 자리에서 0.15초 동안 흐려진다.</summary>
        [Preserve]
        public void Fizzle()
        {
            _fizzling = true;
            _fizzleElapsed = 0f;
            Apply();
        }

        /// <summary>지금 시각의 위치와 투명도를 넣는다. 사라지는 중에는 그 자리에 멈춘다.</summary>
        private void Apply()
        {
            float progress = (_seconds > 0f) ? Mathf.Clamp01(_elapsed / _seconds) : 1f;
            if (!_fizzling)
                transform.position = BattleArt.Snap(Vector3.Lerp(_from, _to, progress));
            Color color = _renderer.color;
            color.a = _fizzling ? (1f - (_fizzleElapsed / FizzleSeconds)) : 1f;
            _renderer.color = color;
        }
    }
}
