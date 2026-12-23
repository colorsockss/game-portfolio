using UnityEngine;

namespace PortfolioIdleRpg.Views
{
    /// <summary>
    /// SpriteRenderer 하나에 SpriteClip의 프레임을 차례로 넣는다. 무엇을 언제 재생할지는 부르는 쪽(ActorView)이
    /// 정한다. 프레임이 바뀔 때만 sprite를 쓴다.
    /// </summary>
    [DisallowMultipleComponent]
    public sealed class SpriteAnimator : MonoBehaviour
    {
        /// <summary>프레임을 넣을 렌더러.</summary>
        [SerializeField]
        private SpriteRenderer _renderer;

        /// <summary>손에 든 무기를 넣을 렌더러. 무기를 들지 않는 발사체에는 없다.</summary>
        [SerializeField]
        private SpriteRenderer _weapon;

        /// <summary>재생 중인 클립. 아직 없으면 null이다.</summary>
        private SpriteClip _clip;

        /// <summary>재생을 시작한 뒤 지난 시간(초).</summary>
        private float _time;

        /// <summary>렌더러에 넣은 프레임의 번호. 넣은 것이 없으면 -1이다.</summary>
        private int _shown = -1;

        /// <summary>재생 중인 클립. 아직 없으면 null이다.</summary>
        public SpriteClip Clip => _clip;

        /// <summary>지금 렌더러에 넣은 프레임의 피벗 기준 발사점을 읽는다.</summary>
        internal bool TryGetLaunchOffset(out Vector2 offset)
        {
            offset = default;
            return (_clip != null) && _clip.TryGetLaunchOffset(_shown, out offset);
        }

        /// <summary>반복하지 않는 클립이 끝까지 재생되었으면 true.</summary>
        public bool Finished => (_clip != null) && !_clip.Loop && (_time >= _clip.Duration);

        /// <summary>클립을 <paramref name="time"/>초 지점부터 재생한다. 늦게 시작하면 앞 프레임을 건너뛴다.</summary>
        /// <param name="clip">재생할 클립.</param>
        /// <param name="time">시작할 지점(초).</param>
        public void Play(SpriteClip clip, float time = 0f)
        {
            _clip = clip;
            _time = time;
            _shown = -1;
            Show();
        }

        /// <summary>재생 중인 클립을 시간만큼 진행한다.</summary>
        private void Update()
        {
            if (_clip == null)
                return;
            _time += Time.deltaTime;
            Show();
        }

        /// <summary>지금 시간의 프레임이 넣은 것과 다르면 렌더러에 넣는다.</summary>
        private void Show()
        {
            int frame = _clip.FrameAt(_time);
            if (frame == _shown)
                return;
            _shown = frame;
            _renderer.sprite = _clip.Frames[frame];
            if (_weapon != null)
                ShowWeapon(frame);
        }

        /// <summary>프레임의 손 위치에 무기를 놓는다. 몸을 뒤집었으면 함께 뒤집고, 무기가 없는 클립이면 비운다.</summary>
        private void ShowWeapon(int frame)
        {
            if (!_clip.TryGetWeapon(frame, out SpriteClip.WeaponPose pose, out Vector2 offset))
            {
                _weapon.sprite = null;
                return;
            }
            bool mirrored = _renderer.flipX;
            _weapon.sprite = pose.Sprite;
            _weapon.flipX = pose.FlipX != mirrored;
            _weapon.flipY = pose.FlipY;
            _weapon.transform.localPosition = new Vector3(mirrored ? -offset.x : offset.x, offset.y, 0f);
        }
    }
}
