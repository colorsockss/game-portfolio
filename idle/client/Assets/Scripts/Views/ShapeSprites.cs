using System.Collections.Generic;
using UnityEngine;

namespace PortfolioIdleRpg.Views
{
    /// <summary>
    /// 전투 월드의 도형이 쓰는 스프라이트. 에셋 파일 없이 실행 중에 한 번 만들고, 도형의 색은
    /// SpriteRenderer.color로 입힌다.
    /// </summary>
    internal static class ShapeSprites
    {
        /// <summary>늘려 그릴 수 있는 흰 사각형. 균일한 면으로 그릴 때 렌더러의 크기를 지정한다.</summary>
        private static Sprite s_square;

        /// <summary>HP 바의 짙은 테두리와 빈 트랙. 슬라이스 테두리는 월드 한 픽셀이다.</summary>
        private static Sprite s_healthTrack;

        /// <summary>배우의 크기에 맞춰 만든 발밑 그림자들. 키는 월드 픽셀 단위의 크기다.</summary>
        private static readonly Dictionary<Vector2Int, Sprite> s_shadows = new Dictionary<Vector2Int, Sprite>();

        /// <summary>월드 격자에 맞는 크기로 두 단계 타원 그림자를 그려 두고 재사용한다.</summary>
        /// <param name="width">그림자의 월드 너비.</param>
        /// <param name="height">그림자의 월드 높이.</param>
        internal static Sprite Shadow(float width, float height)
        {
            const int density = BattleArt.WorldPixelsPerUnit;
            var size = new Vector2Int(Mathf.Max(1, Mathf.RoundToInt(width * density)),
                Mathf.Max(1, Mathf.RoundToInt(height * density)));
            if (s_shadows.TryGetValue(size, out Sprite sprite) && (sprite != null))
                return sprite;

            var texture = new Texture2D(size.x, size.y, TextureFormat.RGBA32, false)
            {
                name = $"Shadow {size.x}x{size.y}",
                filterMode = FilterMode.Point,
                wrapMode = TextureWrapMode.Clamp
            };
            var pixels = new Color32[size.x * size.y];
            for (int y = 0; y < size.y; y++)
            {
                for (int x = 0; x < size.x; x++)
                {
                    var offset = new Vector2(((2f * x) + 1f) / size.x - 1f, ((2f * y) + 1f) / size.y - 1f);
                    float distance = offset.sqrMagnitude;
                    byte alpha = distance < 0.55f ? (byte)176 : distance < 1f ? (byte)80 : (byte)0;
                    pixels[(y * size.x) + x] = new Color32(255, 255, 255, alpha);
                }
            }
            texture.SetPixels32(pixels);
            texture.Apply(false, true);
            var pivot = new Vector2((size.x / 2) / (float)size.x, (size.y / 2) / (float)size.y);
            sprite = Sprite.Create(texture, new Rect(0f, 0f, size.x, size.y), pivot, density,
                0, SpriteMeshType.FullRect);
            sprite.name = texture.name;
            s_shadows[size] = sprite;
            return sprite;
        }

        /// <summary>중심이 피벗인 흰 사각형 스프라이트. 처음 쓸 때 만든다.</summary>
        internal static Sprite Square
        {
            get
            {
                if (s_square == null)
                {
                    var texture = new Texture2D(3, 3, TextureFormat.RGBA32, false)
                    {
                        name = "Square",
                        filterMode = FilterMode.Point,
                        wrapMode = TextureWrapMode.Clamp,
                    };
                    var pixels = new Color32[9];
                    System.Array.Fill(pixels, new Color32(255, 255, 255, 255));
                    texture.SetPixels32(pixels);
                    texture.Apply();
                    s_square = Sprite.Create(
                        texture, new Rect(0f, 0f, 3f, 3f), new Vector2(0.5f, 0.5f),
                        BattleArt.WorldPixelsPerUnit, 0, SpriteMeshType.FullRect, Vector4.one);
                    s_square.name = "Square";
                }
                return s_square;
            }
        }

        /// <summary>늘려도 한 픽셀 테두리가 유지되는 HP 바의 배경을 돌려준다.</summary>
        internal static Sprite HealthTrack
        {
            get
            {
                if (s_healthTrack == null)
                {
                    var texture = new Texture2D(3, 3, TextureFormat.RGBA32, false)
                    {
                        name = "HealthTrack",
                        filterMode = FilterMode.Point,
                        wrapMode = TextureWrapMode.Clamp
                    };
                    var border = new Color32(32, 25, 40, 255);
                    var empty = new Color32(74, 60, 84, 255);
                    texture.SetPixels32(new[] { border, border, border, border, empty, border, border, border, border });
                    texture.Apply(false, true);
                    s_healthTrack = Sprite.Create(texture, new Rect(0f, 0f, 3f, 3f), new Vector2(0.5f, 0.5f),
                        BattleArt.WorldPixelsPerUnit, 0, SpriteMeshType.FullRect, Vector4.one);
                    s_healthTrack.name = texture.name;
                }
                return s_healthTrack;
            }
        }
    }
}
