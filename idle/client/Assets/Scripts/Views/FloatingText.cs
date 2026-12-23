using System;
using System.Collections.Generic;
using TMPro;
using UnityEngine;
using UnityEngine.Scripting;
using UnityEngine.TextCore;

namespace PortfolioIdleRpg.Views
{
    /// <summary>
    /// 전투 월드에 뜨는 짧은 글자. 배너는 가운데에, 레벨업과 전투 숫자는 배우 머리 위에 뜬다.
    /// 전투 띠 안에 남도록 줄 너비와 떠오르는 위치를 맞춘다.
    /// 끝난 뒤 풀로 돌려놓는 것은 TypeScript가 정한다.
    /// </summary>
    [DisallowMultipleComponent]
    public sealed class FloatingText : MonoBehaviour
    {
        /// <summary>전투 캔버스에서 글자가 들어갈 자리.</summary>
        internal enum Kind { Banner, LevelUp, Combat }

        /// <summary>떠오르며 사라지는 데 걸리는 시간(초).</summary>
        private const float Seconds = 0.8f;

        /// <summary>투명해지기 시작하는 시각(초).</summary>
        private const float FadeStart = 0.56f;

        /// <summary>배너가 떠오르는 높이(유닛).</summary>
        private const float BannerRise = 0.25f;

        /// <summary>숫자가 머리 위에서 떠오르는 높이(유닛).</summary>
        private const float NumberRise = 0.16f;

        /// <summary>화면에 그릴 글자. 이전 프리팹의 월드 글자도 연결할 때 캔버스용으로 바꾼다.</summary>
        [SerializeField]
        private TMP_Text _label;

        /// <summary>화면 해상도에서 글자를 그리는 전투 캔버스.</summary>
        private BattleTextCanvas _canvas;

        /// <summary>배너 좌표를 월드 좌표로 옮기는 고정된 전투 루트의 행렬.</summary>
        private Matrix4x4 _worldMatrix;

        /// <summary>마지막으로 적용한 글꼴 한 픽셀의 화면 배율.</summary>
        private int _glyphScale;

        /// <summary>마지막으로 줄바꿈에 적용한 뷰포트의 너비.</summary>
        private float _width;

        /// <summary>배우에게 붙지 않은 글자가 땅을 따라 흐르는지.</summary>
        private bool _grounded;

        /// <summary>숫자가 따라가는 배우. 쓰러지거나 풀로 돌아가면 마지막 위치에서 흐려진다.</summary>
        private ActorView _target;

        /// <summary>숫자를 띄울 때의 배우 번호. 같은 풀 인스턴스의 다음 배우를 따라가지 않게 한다.</summary>
        private int _appearance;

        /// <summary>상태 아이콘과 겹치지 않도록 머리 옆으로 옮길 거리.</summary>
        private float _sideOffset;

        /// <summary>글자의 크기, 위치와 표시 시간을 정하는 종류.</summary>
        private Kind _kind;

        /// <summary>화면 배율의 자간을 넣기 전 글자.</summary>
        private string _text;

        /// <summary>글자 메시의 경계. 글꼴이나 문장이 바뀔 때 다시 잰다.</summary>
        private Bounds _textBounds;

        /// <summary>글자를 보인 자리.</summary>
        private Vector3 _start;

        /// <summary>레벨업 글자를 이보다 낮게 배치하면 영웅의 HP 바를 가린다.</summary>
        private Vector3 _healthAnchor;

        /// <summary>글자의 색. 투명도는 시간에 따라 바뀐다.</summary>
        private Color _color = Color.white;

        /// <summary>보인 뒤 지난 시간(초). Seconds면 끝난 것이다.</summary>
        private float _elapsed = Seconds;

        /// <summary>이번 글자가 흐려지기 시작하는 시각.</summary>
        private float _fadeAt;

        /// <summary>땅이 옮겨 가는 것을 듣는다(풀에서 꺼낸 동안).</summary>
        private void OnEnable() => StageView.GroundMoved += Follow;

        /// <summary>풀로 돌아가면 그만 듣는다.</summary>
        private void OnDisable()
        {
            StageView.GroundMoved -= Follow;
            if (_elapsed < Seconds)
                Stop();
        }

        /// <summary>배우를 놓고 이번 글자를 숨긴다.</summary>
        internal void Stop()
        {
            Finish();
            if (_canvas != null)
                _canvas.Untrack(this);
        }

        /// <summary>배치를 끝내고 이번 글자가 잡고 있던 배우와 문구를 놓는다.</summary>
        private void Finish()
        {
            _target = null;
            _text = null;
            _grounded = false;
            _elapsed = Seconds;
            if (_label != null)
                _label.enabled = false;
        }

        /// <summary>글자의 풀 인스턴스를 캔버스에 올리고 월드 기준점을 연결한다.</summary>
        internal void Attach(BattleTextCanvas canvas, Matrix4x4 worldMatrix)
        {
            _canvas = canvas;
            _worldMatrix = worldMatrix;
            var root = (RectTransform)transform;
            root.SetParent(canvas.Content, false);
            root.anchorMin = root.anchorMax = Vector2.zero;
            root.anchoredPosition = Vector2.zero;
            if (_label == null)
                return;
            if (_label is TextMeshPro mesh)
            {
                mesh.enabled = false;
                var label = new GameObject("Label", typeof(TextMeshProUGUI)).GetComponent<TextMeshProUGUI>();
                label.rectTransform.SetParent(root, false);
                label.font = mesh.font;
                label.fontSharedMaterial = mesh.fontSharedMaterial;
                label.characterSpacing = mesh.characterSpacing;
                label.alignment = mesh.alignment;
                label.textWrappingMode = mesh.textWrappingMode;
                _label = label;
            }
            RectTransform rect = _label.rectTransform;
            if (rect != root)
                rect.anchorMin = rect.anchorMax = root.pivot;
            _label.raycastTarget = false;
            _label.enabled = false;
        }

        /// <summary>땅을 따르는 글자면 땅이 옮겨 간 만큼 옮긴다.</summary>
        /// <param name="distance">땅이 옮겨 간 거리(유닛).</param>
        private void Follow(float distance)
        {
            if (_grounded && (_target is null))
                _start.x += distance;
        }

        /// <summary>배우를 따라가며 글자의 실제 경계를 주어진 띠 안에 배치한다.</summary>
        internal bool Layout(Vector2 band, List<Rect> occupied)
        {
            float delta = (_kind == Kind.Combat) ? Time.deltaTime : Time.unscaledDeltaTime;
            _elapsed = Mathf.Min(_elapsed + delta, Seconds);
            if ((_elapsed >= Seconds) || (_label == null) || (_label.font == null))
            {
                Finish();
                return false;
            }

            UpdateLayout();
            if (_target is not null)
            {
                if ((_target != null) && _target.CanShowEffects && (_target.Appearance == _appearance) &&
                    _target.TryGetHitTextAnchor(out Vector3 anchor))
                    SetActorAnchor(anchor);
                else
                {
                    _target = null;
                    _fadeAt = Mathf.Min(_elapsed, _fadeAt);
                }
            }
            Apply(band, occupied);
            return true;
        }

        /// <summary>글자를 (x, y)에 띄우고 처음부터 다시 움직이게 한다.</summary>
        /// <param name="text">보일 글자.</param>
        /// <param name="r">글자 색의 빨강(0~1).</param>
        /// <param name="g">글자 색의 초록(0~1).</param>
        /// <param name="b">글자 색의 파랑(0~1).</param>
        /// <param name="x">시작하는 월드 x.</param>
        /// <param name="y">시작하는 월드 y.</param>
        /// <param name="grounded">영웅이 걷는 동안 땅을 따라 흐르는지.</param>
        [Preserve]
        public void Show(string text, float r, float g, float b, float x, float y, bool grounded)
        {
            _target = null;
            _kind = Kind.Banner;
            _start = _worldMatrix.MultiplyPoint3x4(new Vector3(x, y, 0f));
            Begin(text, r, g, b, grounded);
        }

        /// <summary>숫자를 맞은 배우의 머리 위에 띄운다. 배우가 움직이면 따라간다.</summary>
        [Preserve]
        public void ShowOnActor(string text, float r, float g, float b, ActorView actor, float sideOffset, bool grounded)
            => ShowAttached(text, r, g, b, actor, sideOffset, grounded, Kind.Combat);

        /// <summary>영웅의 HP 바 위에 레벨업 글자를 띄운다.</summary>
        [Preserve]
        public void ShowLevelUp(string text, float r, float g, float b, ActorView actor)
            => ShowAttached(text, r, g, b, actor, 0f, false, Kind.LevelUp);

        /// <summary>배우 머리 위의 글자는 현재 표시줄을 기준으로 시작한다.</summary>
        private void ShowAttached(string text, float r, float g, float b, ActorView actor, float sideOffset,
            bool grounded, Kind kind)
        {
            if ((actor == null) || !actor.isActiveAndEnabled || !actor.TryGetHitTextAnchor(out Vector3 anchor))
            {
                Stop();
                if (kind == Kind.Combat)
                    gameObject.SetActive(false);
                return;
            }

            _target = actor;
            _appearance = actor.Appearance;
            _sideOffset = sideOffset;
            _kind = kind;
            SetActorAnchor(anchor);
            Begin(text, r, g, b, grounded);
        }

        /// <summary>숫자는 표시줄을 따라가고 레벨업은 HP 바 높이도 기억한다.</summary>
        private void SetActorAnchor(Vector3 anchor)
        {
            _start = anchor + (Vector3.right * _sideOffset);
            if (_kind == Kind.LevelUp)
                _target.TryGetHitTextAnchor(out _healthAnchor, includeEffects: false);
        }

        /// <summary>글자의 내용, 색과 표시 시간을 설정하고 이번 프레임의 배치에 등록한다.</summary>
        private void Begin(string text, float r, float g, float b, bool grounded)
        {
            if ((_canvas == null) || (_label == null) || (_label.font == null))
            {
                Stop();
                if (_kind == Kind.Combat)
                    gameObject.SetActive(false);
                return;
            }
            _text = text ?? string.Empty;
            _label.enabled = true;
            _grounded = grounded;
            _color = new Color(r, g, b, 0f);
            _label.color = _color;
            _glyphScale = 0;
            _elapsed = 0f;
            _fadeAt = FadeStart;
            _canvas.Track(this, _kind);
        }

        /// <summary>글꼴을 정수 배율로 확대하고, 줄바꿈을 포함한 글자의 경계를 잰다.</summary>
        private void UpdateLayout()
        {
            bool number = _kind == Kind.Combat;
            int scale = BattleTextCanvas.GlyphScale(Screen.width, number);
            float width = _canvas.Width;
            if ((scale == _glyphScale) && (width == _width))
                return;
            _glyphScale = scale;
            _width = width;
            FaceInfo face = _label.font.faceInfo;
            if (face.scale > 0f)
                _label.fontSize = (face.pointSize / face.scale) * scale;
            // 치명타 느낌표 앞에 원본 픽셀 세 칸을 더해 양쪽 획의 테두리를 벌린다.
            _label.text = number && _text.EndsWith("!", StringComparison.Ordinal)
                ? _text.Insert(_text.Length - 1, $"<space={3 * scale}px>")
                : _text;
            float margin = 2f * scale;
            _label.rectTransform.sizeDelta = new Vector2(Mathf.Max(1f, width - (2f * margin)), 1f);
            _label.ForceMeshUpdate();
            _textBounds = _label.textBounds;
        }

        /// <summary>지금 시각의 위치와 투명도를 넣는다.</summary>
        private void Apply(Vector2 band, List<Rect> occupied)
        {
            bool banner = _kind == Kind.Banner;
            bool number = _kind == Kind.Combat;
            float rise = (banner ? BannerRise : NumberRise) * _canvas.PixelsPerUnit;
            Vector2 position = _canvas.Project(_start);
            if (!banner)
                position.y += (2f * _glyphScale) - _textBounds.min.y;
            float margin = 2f * _glyphScale;
            var bounds = Rect.MinMaxRect(
                Mathf.Floor(_textBounds.min.x - margin), Mathf.Floor(_textBounds.min.y - margin),
                Mathf.Ceil(_textBounds.max.x + margin), Mathf.Ceil(_textBounds.max.y + margin));
            if (_kind == Kind.LevelUp)
                band.x = Mathf.Max(band.x, _canvas.Project(_healthAnchor).y);
            Vector2 vertical = BattleFrame.AnchorRange(band, -bounds.yMin, bounds.yMax);
            if (banner && !_grounded)
                position.x = _width * 0.5f;
            if (!number || ((position.x >= margin) && (position.x <= _width - margin)))
            {
                float left = -bounds.xMin;
                float right = _width - bounds.xMax;
                position.x = (left <= right) ? Mathf.Clamp(position.x, left, right) : (_width * 0.5f);
            }

            position.x = Mathf.Round(position.x);
            position.y = Mathf.Round(RiseWithinBand(position.y, vertical, rise, _elapsed / Seconds, !banner));
            bounds.x += position.x;
            if (number)
                position.y = BattleTextCanvas.OpenHeight(bounds, vertical, position.y, occupied);
            bool fits = (position.y >= vertical.x) && (position.y <= vertical.y);
            _color.a = fits ? 1f - Mathf.InverseLerp(_fadeAt, _fadeAt + (Seconds - FadeStart), _elapsed) : 0f;
            _label.color = _color;
            if (_color.a <= 0f)
                return;
            _label.rectTransform.anchoredPosition = position;
            bounds.y += position.y;
            occupied.Add(bounds);
        }

        /// <summary>배너는 낮게 시작하고, 숫자는 배우 가까이에서 시작해 남은 높이만큼 뜬다.</summary>
        internal static float RiseWithinBand(float anchor, Vector2 range, float rise, float progress, bool number)
        {
            float latestStart = range.y - (number ? 0f : rise);
            float start = Mathf.Clamp(anchor, range.x, Mathf.Max(range.x, latestStart));
            float travel = Mathf.Clamp(range.y - start, 0f, rise);
            return start + (travel * progress);
        }
    }
}
