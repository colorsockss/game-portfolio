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

        /// <summary>몸 뒤에 그리는, 손에 든 무기의 이미지.</summary>
        [SerializeField]
        private Image _weapon;

        /// <summary>빌더가 영웅의 대기 클립에서 복사한 프레임과 속도, 무기의 자리.</summary>
        [SerializeField]
        private SpriteClip _idle = new SpriteClip();

        /// <summary>이번 반복에서 지난 시간(초).</summary>
        private float _elapsed;

        /// <summary>다시 열면 첫 대기 자세부터 재생한다.</summary>
        private void OnEnable()
        {
            _elapsed = 0f;
            Show(0);
        }

        /// <summary>화면이 떠 있는 동안 멈추지 않고 다음 대기 자세를 그린다.</summary>
        private void Update()
        {
            _elapsed = Mathf.Repeat(_elapsed + Time.unscaledDeltaTime, _idle.Duration);
            int frame = _idle.FrameAt(_elapsed);
            if (_image.sprite != _idle.Frames[frame])
                Show(frame);
        }

        /// <summary>대기 프레임과 그 손의 무기를 원본 픽셀 크기를 맞춰 놓는다.</summary>
        private void Show(int index)
        {
            Sprite frame = _idle.Frames[index];
            _image.sprite = frame;
            _weapon.enabled = _idle.TryGetWeapon(index, out SpriteClip.WeaponPose pose, out Vector2 offset);
            if (!_weapon.enabled)
                return;
            RectTransform body = _image.rectTransform;
            float pixel = body.rect.width / frame.rect.width;
            Vector2 grip = (offset * frame.pixelsPerUnit) + frame.pivot - (frame.rect.size * 0.5f);
            _weapon.sprite = pose.Sprite;
            RectTransform weapon = _weapon.rectTransform;
            weapon.anchorMin = body.anchorMin;
            weapon.anchorMax = body.anchorMax;
            weapon.sizeDelta = pose.Sprite.rect.size * pixel;
            weapon.anchoredPosition = body.anchoredPosition + (grip * pixel);
            weapon.localScale = new Vector3(pose.FlipX ? -1f : 1f, pose.FlipY ? -1f : 1f, 1f);
        }
    }
}
