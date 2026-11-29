using UnityEngine;
using UnityEngine.UI;

namespace PortfolioIdleRpg.Views
{
    /// <summary>로그인 배경에서 영웅의 전투 대기 프레임을 같은 속도로 반복한다.</summary>
    [DisallowMultipleComponent]
    internal sealed class LoginHero : MonoBehaviour
    {
        /// <summary>대기 프레임을 비추는 이미지.</summary>
        [SerializeField]
        private Image _image;

        /// <summary>빌더가 영웅의 대기 클립에서 복사한 프레임과 속도.</summary>
        [SerializeField]
        private SpriteClip _idle = new SpriteClip();

        /// <summary>이번 반복에서 지난 시간(초).</summary>
        private float _elapsed;

        /// <summary>다시 열면 첫 대기 자세부터 재생한다.</summary>
        private void OnEnable()
        {
            _elapsed = 0f;
            _image.sprite = _idle.Frames[0];
        }

        /// <summary>화면이 떠 있는 동안 멈추지 않고 다음 대기 자세를 그린다.</summary>
        private void Update()
        {
            _elapsed = Mathf.Repeat(_elapsed + Time.unscaledDeltaTime, _idle.Duration);
            Sprite frame = _idle.Frames[_idle.FrameAt(_elapsed)];
            if (_image.sprite != frame)
                _image.sprite = frame;
        }
    }
}
