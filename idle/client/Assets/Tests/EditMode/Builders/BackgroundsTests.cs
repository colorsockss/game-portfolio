using NUnit.Framework;
using PortfolioIdleRpg.Views;
using UnityEditor;
using UnityEngine;

namespace PortfolioIdleRpg.Editor.Tests
{
    public sealed class BackgroundsTests
    {
        /// <summary>배경마다 두 겹이 같은 높이에서 시작하고 보행 거리의 절반과 전체를 각각 흐른다.</summary>
        [TestCase("meadow")]
        [TestCase("forest")]
        [TestCase("camp")]
        [TestCase("fortress")]
        [TestCase("snow")]
        [TestCase("lava")]
        public void LayersShareGroundRowAndScrollAtDifferentSpeeds(string name)
        {
            Sprite far = AssetDatabase.LoadAssetAtPath<Sprite>($"{Backgrounds.Folder}/Far/{name}.png");
            Sprite near = AssetDatabase.LoadAssetAtPath<Sprite>($"{Backgrounds.Folder}/Near/{name}.png");
            Assert.That(far, Is.Not.Null);
            Assert.That(near, Is.Not.Null);
            Assert.That(far.rect.size, Is.EqualTo(new Vector2(144, 122)));
            Assert.That(near.rect.size, Is.EqualTo(far.rect.size));
            Assert.That(far.pivot, Is.EqualTo(new Vector2(72, 61)));
            Assert.That(near.pivot, Is.EqualTo(far.pivot));
            Assert.That(far.pixelsPerUnit, Is.EqualTo(BattleArt.WorldPixelsPerUnit));
            Assert.That(near.pixelsPerUnit, Is.EqualTo(far.pixelsPerUnit));

            var root = new GameObject("Stage");
            root.SetActive(false);
            try
            {
                SpriteRenderer farLayer = AddLayer(root.transform, "Far");
                SpriteRenderer nearLayer = AddLayer(root.transform, "Near");
                var view = root.AddComponent<StageView>();
                Fields.Wire(view, ("_far", farLayer), ("_near", nearLayer),
                    ("_fars", new[] { far }), ("_nears", new[] { near }));

                float pixel = 1f / BattleArt.WorldPixelsPerUnit;
                view.Show(name);
                view.Scroll(10f * pixel, seconds: 0f);
                view.FrameBackgrounds(new Vector3(0f, -2f, 0f), viewHalfWidth: 3f, viewHalfHeight: 6f);

                Assert.That(nearLayer.enabled, Is.True);
                Assert.That(farLayer.transform.localPosition.x, Is.EqualTo(-5f * pixel).Within(0.00001f));
                Assert.That(nearLayer.transform.localPosition.x, Is.EqualTo(-10f * pixel).Within(0.00001f));
                Assert.That(farLayer.transform.localPosition.y, Is.EqualTo((86f - 61f) * pixel).Within(0.00001f));
                Assert.That(nearLayer.transform.localPosition.y, Is.EqualTo(farLayer.transform.localPosition.y));
                if (name == "meadow")
                {
                    const float cameraX = -11f;
                    const float halfWidth = 12f;
                    view.FrameBackgrounds(new Vector3(cameraX, -2f, 0f), halfWidth, viewHalfHeight: 6f);
                    AssertCoversView(farLayer, cameraX, halfWidth, -5f * pixel);
                    AssertCoversView(nearLayer, cameraX, halfWidth, -10f * pixel);
                }
            }
            finally
            {
                Object.DestroyImmediate(root);
            }
        }

        /// <summary>넓은 화면을 덮으면서 타일 한 장씩만 옮겨 스크롤 위상을 지킨다.</summary>
        private static void AssertCoversView(SpriteRenderer layer, float cameraX, float halfWidth, float offset)
        {
            float center = layer.transform.position.x;
            float halfLayerWidth = layer.size.x * 0.5f;
            Assert.That(center - halfLayerWidth, Is.LessThanOrEqualTo(cameraX - halfWidth));
            Assert.That(center + halfLayerWidth, Is.GreaterThanOrEqualTo(cameraX + halfWidth));
            float tileOffset = (layer.transform.localPosition.x - offset) / layer.sprite.bounds.size.x;
            Assert.That(tileOffset, Is.EqualTo(Mathf.Round(tileOffset)).Within(0.00001f));
        }

        /// <summary>타일을 그리는 자식 렌더러를 붙인다.</summary>
        private static SpriteRenderer AddLayer(Transform parent, string name)
        {
            var child = new GameObject(name, typeof(SpriteRenderer));
            child.transform.SetParent(parent, false);
            var layer = child.GetComponent<SpriteRenderer>();
            layer.drawMode = SpriteDrawMode.Tiled;
            return layer;
        }
    }
}
