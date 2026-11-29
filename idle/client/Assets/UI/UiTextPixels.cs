using TMPro;
using UnityEngine;

namespace PortfolioIdleRpg.Facades
{
    /// <summary>Neo둥근모 Pro의 원본 글자 픽셀을 기기에서 정수 배율로 그린다.</summary>
    [DisallowMultipleComponent]
    [RequireComponent(typeof(TMP_Text))]
    internal sealed class UiTextPixels : MonoBehaviour
    {
        /// <summary>Neo둥근모 Pro가 래스터화되는 원본 크기.</summary>
        internal const int NativeSize = 16;

        /// <summary>캔버스가 한 배일 때의 글자 크기.</summary>
        [SerializeField]
        private float _designSize;

        /// <summary>글자가 정해진 영역을 넘으면 들어가는 정수 배율까지 줄인다.</summary>
        [SerializeField]
        private bool _fitToRect;

        /// <summary>해상도가 바뀔 때 크기를 다시 맞출 글자.</summary>
        private TMP_Text _text;

        /// <summary>직전에 글자 크기를 잰 내용, 영역 크기와 배율.</summary>
        private (string Text, Vector2 Size, float Scale) _lastFit;

        /// <summary>현재 캔버스 배율.</summary>
        private float _scale;

        /// <summary>현재 크기를 맞추고 캔버스의 배율 변경을 듣는다.</summary>
        private void OnEnable()
        {
            if (!Application.isPlaying)
                return;

            _text = GetComponent<TMP_Text>();
            UiRoot.ScaleChanged += Apply;
            var canvas = GetComponentInParent<Canvas>();
            if (canvas != null)
                Apply(canvas.scaleFactor);
            if (_fitToRect)
                Canvas.preWillRenderCanvases += Fit;
        }

        /// <summary>비활성 글자는 다시 켜질 때 크기를 맞춘다.</summary>
        private void OnDisable()
        {
            UiRoot.ScaleChanged -= Apply;
            if (_fitToRect)
                Canvas.preWillRenderCanvases -= Fit;
            _lastFit = default;
        }

        /// <summary>기본 배율에서 원본 글자 한 픽셀을 화면의 최소 두 픽셀로 그린다.</summary>
        internal static int ScreenPointSize(float designSize, float scale) =>
            NativeSize * Mathf.Max(2, Mathf.RoundToInt(designSize * scale / NativeSize));

        /// <summary>정수 화면 크기를 캔버스 단위로 환산해서 TMP에 넘긴다.</summary>
        private void Apply(float scale)
        {
            _scale = scale;
            _text.fontSize = ScreenPointSize(_designSize, scale) / scale;
        }

        /// <summary>내용이나 영역이 바뀌었을 때 기본 글자 크기부터 줄바꿈을 포함한 실제 크기를 잰다.</summary>
        private void Fit()
        {
            Vector2 size = _text.rectTransform.rect.size;
            var current = (_text.text, size, _scale);
            if ((_scale <= 0f) || (size.x <= 0f) || (size.y <= 0f) || (current == _lastFit))
                return;

            _lastFit = current;
            for (int points = ScreenPointSize(_designSize, _scale); points >= NativeSize; points -= NativeSize)
            {
                _text.fontSize = points / _scale;
                Vector2 required = _text.GetPreferredValues(_text.text, size.x, size.y);
                const float tolerance = 0.05f;
                if ((required.x <= size.x + tolerance) && (required.y <= size.y + tolerance))
                    break;
            }
        }
    }
}
