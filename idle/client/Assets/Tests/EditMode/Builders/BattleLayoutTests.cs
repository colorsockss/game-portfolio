using NUnit.Framework;
using PortfolioIdleRpg.Views;
using UnityEditor;
using UnityEngine;

namespace PortfolioIdleRpg.Editor.Tests
{
    public sealed class BattleLayoutTests
    {
        /// <summary>피벗을 기준으로 몸의 경계와 접지 띠를 따로 재고 다른 프레임과 반투명 픽셀을 무시한다.</summary>
        [Test]
        public void IdleFrameUsesOpaqueBoundsAndOnlyTheFootRowsForShadowWidth()
        {
            const int stride = 16;
            var pixels = new Color32[stride * 8];
            var opaque = new Color32(255, 255, 255, 255);
            pixels[0] = opaque;
            pixels[7 * stride + 9] = new Color32(255, 255, 255, 127);
            pixels[2 * stride + 10] = opaque;
            pixels[4 * stride + 12] = opaque;
            pixels[5 * stride + 8] = opaque;
            pixels[6 * stride + 14] = opaque;

            ActorSilhouette result = BattlePrefabs.MeasureSilhouette(
                pixels, stride, new RectInt(8, 0, 8, 8), new Vector2(4, 2));

            Assert.That(result.Top, Is.EqualTo(5f));
            Assert.That(result.Bottom, Is.Zero);
            Assert.That(result.Center, Is.EqualTo(-0.5f));
            Assert.That(result.Width, Is.EqualTo(7));
            Assert.That(result.FootCenter, Is.EqualTo(-0.5f));
            Assert.That(result.FootWidth, Is.EqualTo(3));
        }

        /// <summary>몸과 손 기준점은 표시 위치와 반전을 따르며 손 좌표가 있는 프레임에서만 그것을 쓴다.</summary>
        [TestCase(1f)]
        [TestCase(-1f)]
        public void BodyAndLaunchAnchorsFollowTheDisplayedSprite(float facing)
        {
            const int density = BattleArt.WorldPixelsPerUnit;
            var root = new GameObject("Actor");
            root.SetActive(false);
            var texture = new Texture2D(20, 20);
            Sprite sprite = Sprite.Create(texture, new Rect(0f, 0f, 20f, 20f), new Vector2(0.5f, 0.25f), density);
            var set = ScriptableObject.CreateInstance<SpriteClipSet>();
            try
            {
                var serializedSet = new SerializedObject(set);
                SerializedProperty clips = serializedSet.FindProperty("_clips");
                clips.arraySize = 1;
                SerializedProperty idle = clips.GetArrayElementAtIndex(0);
                idle.FindPropertyRelative(nameof(SpriteClip.Name)).stringValue = "idle";
                Fields.Set(idle.FindPropertyRelative(nameof(SpriteClip.Frames)), new[] { sprite });
                serializedSet.ApplyModifiedPropertiesWithoutUndo();

                var actor = root.AddComponent<ActorView>();
                var animator = root.AddComponent<SpriteAnimator>();
                var icons = root.AddComponent<EffectIcons>();
                SpriteRenderer body = AddRenderer(root.transform, "Body");
                SpriteRenderer weapon = AddRenderer(body.transform, "Weapon");
                Fields.Wire(animator, ("_renderer", body), ("_weapon", weapon));
                Fields.Wire(icons, ("_icons", new[] { AddRenderer(root.transform, "Icon") }),
                    ("_bars", new[] { AddRenderer(root.transform, "Bar") }));
                Fields.Wire(actor, ("_body", body), ("_animator", animator), ("_clipSets", new[] { set }),
                    ("_shadow", AddRenderer(root.transform, "Shadow")), ("_effects", icons),
                    ("_hpBack", AddRenderer(root.transform, "HealthBar")));

                var serializedActor = new SerializedObject(actor);
                SerializedProperty shapes = serializedActor.FindProperty("_silhouettes");
                shapes.arraySize = 1;
                SerializedProperty shape = shapes.GetArrayElementAtIndex(0);
                shape.FindPropertyRelative(nameof(ActorSilhouette.Center)).floatValue = 2f;
                shape.FindPropertyRelative(nameof(ActorSilhouette.Top)).floatValue = 14f;
                shape.FindPropertyRelative(nameof(ActorSilhouette.Width)).intValue = 12;
                shape.FindPropertyRelative(nameof(ActorSilhouette.FootWidth)).intValue = 12;
                serializedActor.ApplyModifiedPropertiesWithoutUndo();

                actor.Setup(set.name, 1f, 1f, 1f, 1f, 1f, facing);
                actor.Place(3f, 1f);
                body.transform.localPosition = new Vector3(0.5f, 0f, 0f);

                Assert.That((actor.BodyAnchor - new Vector3(3.5f + (facing * 2f / density), 1f + (7f / density))).magnitude,
                    Is.LessThan(0.0001f));
                Assert.That(actor.FrontAnchor.x, Is.EqualTo(3.5f + (facing * 8f / density)).Within(0.0001f));
                Assert.That(actor.FrontAnchor.y, Is.EqualTo(actor.FeetAnchor.y));
                var defaultLaunch = new Vector3(3.5f + (facing * 6.2f / density), 1f + (8.12f / density));
                Assert.That((actor.LaunchAnchor - defaultLaunch).magnitude, Is.LessThan(0.0001f));

                var cast = new SpriteClip
                {
                    Frames = new[] { sprite, sprite },
                    _launchPoints = new[] { new SpriteClip.LaunchPoint { Frame = 1, X = 15, Y = 8 } },
                };
                animator.Play(cast);
                Assert.That((actor.LaunchAnchor - defaultLaunch).magnitude, Is.LessThan(0.0001f));
                animator.Play(cast, 0.15f);
                var hand = new Vector3(3.5f + (facing * 5.5f / density), 1f + (6.5f / density));
                Assert.That((actor.LaunchAnchor - hand).magnitude, Is.LessThan(0.0001f));

                var attack = new SpriteClip
                {
                    Frames = new[] { sprite },
                    _weapons = new[] { new SpriteClip.WeaponPose { Sprite = sprite, X = 15, Y = 8, FlipX = true, FlipY = true } },
                };
                animator.Play(attack);
                Assert.That((weapon.transform.position - hand).magnitude, Is.LessThan(0.0001f));
                Assert.That(weapon.sprite, Is.EqualTo(sprite));
                Assert.That(weapon.flipX, Is.EqualTo(facing > 0f));
                Assert.That(weapon.flipY, Is.True);
                animator.Play(cast);
                Assert.That(weapon.sprite == null, Is.True);

                // 영웅(0)과 무기(-1)는 줄을 서는 나머지 배우보다 앞이다.
                Assert.That(body.sortingOrder, Is.Zero);
                actor.SetFormation(actor, false, 0f);
                Assert.That(body.sortingOrder, Is.LessThan(-1));
            }
            finally
            {
                Object.DestroyImmediate(root);
                Object.DestroyImmediate(set);
                Object.DestroyImmediate(sprite);
                Object.DestroyImmediate(texture);
            }
        }

        /// <summary>배우 아래에 테스트용 렌더러를 만든다.</summary>
        private static SpriteRenderer AddRenderer(Transform root, string name)
        {
            var child = new GameObject(name, typeof(SpriteRenderer));
            child.transform.SetParent(root, false);
            return child.GetComponent<SpriteRenderer>();
        }

        /// <summary>전투 글자의 정수 배율을 화면 너비에서 고른다.</summary>
        [TestCase(1080, 3, 4)]
        [TestCase(1170, 3, 4)]
        [TestCase(1284, 4, 5)]
        [TestCase(1440, 4, 5)]
        [TestCase(720, 2, 3)]
        [TestCase(1536, 4, 6)]
        public void GlyphScaleUsesNativeScreenPixels(int width, int number, int banner)
        {
            Assert.That(BattleTextCanvas.GlyphScale(width, number: true), Is.EqualTo(number));
            Assert.That(BattleTextCanvas.GlyphScale(width, number: false), Is.EqualTo(banner));
        }

        /// <summary>카메라가 사라져도 마지막 프레임 위치를 쓰고, 같은 뷰포트 안의 흔들림도 반영한다.</summary>
        [Test]
        public void ProjectionUsesTheLastFramedCameraPosition()
        {
            BattleTextCanvas canvas = BattleTextCanvas.Create();
            var camera = new GameObject("Camera");
            try
            {
                var viewport = new RectInt(10, 20, 1080, 1920);
                var band = new Vector2(100, 1000);
                canvas.Frame(viewport, 10, camera.transform.position, band);
                Assert.That(canvas.Project(Vector3.zero), Is.EqualTo(new Vector2(540, 960)));

                camera.transform.position = Vector3.right / BattleArt.WorldPixelsPerUnit;
                band.y -= 100;
                canvas.Frame(viewport, 10, camera.transform.position, band);
                Object.DestroyImmediate(camera);
                Assert.That(canvas.Project(Vector3.zero), Is.EqualTo(new Vector2(530, 960)));
                Assert.That(canvas.Band, Is.EqualTo(band));
            }
            finally
            {
                if (camera != null)
                    Object.DestroyImmediate(camera);
                Object.DestroyImmediate(canvas.gameObject);
            }
        }

        /// <summary>띠의 양 끝에서 전체 그림을 안으로 들이고, 들어갈 수 없는 높이는 빈 범위를 돌려준다.</summary>
        [TestCase(10.25f, 50.75f, 1f, 9f, 12f, 41f)]
        [TestCase(10.25f, 50.75f, 4.5f, 17.5f, 15f, 33f)]
        [TestCase(10.25f, 20.75f, 3f, 8f, 14f, 12f)]
        public void OverlayAnchorRangeRoundsInward(
            float floor, float ceiling, float below, float above, float first, float last)
        {
            Vector2 range = BattleFrame.AnchorRange(new Vector2(floor, ceiling), below, above);

            Assert.That(range, Is.EqualTo(new Vector2(first, last)));
        }

        /// <summary>천장에 가까운 배너와 숫자의 시작점과 상승 끝이 모두 들어온다.</summary>
        [TestCase(7, 3)]
        [TestCase(11, 6)]
        public void BannerAndNumberRiseStayInsideTheBattleBand(int artScale, int glyphScale)
        {
            float ceiling = 63 * artScale;
            float glyphExtent = 10 * glyphScale;
            Vector2 range = BattleFrame.AnchorRange(new Vector2(0f, ceiling), glyphExtent, glyphExtent);
            float bannerRise = 8 * artScale;
            float numberRise = 3 * artScale;
            float numberAnchor = range.y - artScale;

            Assert.That(FloatingText.RiseWithinBand(ceiling, range, bannerRise, 0f, number: false),
                Is.EqualTo(range.y - bannerRise));
            Assert.That(FloatingText.RiseWithinBand(ceiling, range, bannerRise, 1f, number: false),
                Is.EqualTo(range.y));
            Assert.That(FloatingText.RiseWithinBand(numberAnchor, range, numberRise, 0f, number: true),
                Is.EqualTo(numberAnchor));
            Assert.That(FloatingText.RiseWithinBand(numberAnchor, range, numberRise, 1f, number: true),
                Is.EqualTo(range.y));
        }

        /// <summary>숫자가 배너 및 앞선 전투 글자와 겹치면 가장 가까운 빈 높이에 들어간다.</summary>
        [Test]
        public void CombatTextUsesTheNearestSpaceAroundAnnouncementsAndOtherNumbers()
        {
            var range = new Vector2(12f, 108f);
            var text = new Rect(40f, -12f, 24f, 24f);
            var occupied = new[]
            {
                new Rect(20f, 80f, 80f, 32f),
                new Rect(40f, 45f, 24f, 24f),
                new Rect(110f, 0f, 20f, 120f),
            };

            Assert.That(BattleTextCanvas.OpenHeight(text, range, 55f, occupied), Is.EqualTo(33f));
            Assert.That(BattleTextCanvas.OpenHeight(text, range, 12f, occupied), Is.EqualTo(12f));
            Assert.That(BattleTextCanvas.OpenHeight(text, new Vector2(50f, 85f), 66f, occupied),
                Is.EqualTo(float.PositiveInfinity));
        }

        /// <summary>배너가 상승하고 레벨업이 영웅 쪽에서 나타나도 두 글자의 윤곽선이 넘어갈 수 없다.</summary>
        [TestCase(640f, 1063f, 7, 3)]
        [TestCase(1600f, 2797f, 13, 5)]
        public void AnnouncementSlotsKeepBothOutlinesInsideTheBand(float floor, float ceiling, int artScale, int glyphScale)
        {
            var band = new Vector2(floor, ceiling);
            float divider = BattleTextCanvas.AnnouncementDivider(band);
            float extent = 10 * glyphScale;
            Vector2 banner = BattleFrame.AnchorRange(new Vector2(floor, divider), extent, extent);
            Vector2 levelUp = BattleFrame.AnchorRange(new Vector2(divider, ceiling), extent, extent);
            float bannerTop = FloatingText.RiseWithinBand(ceiling, banner, 4.5f * artScale, 1f, number: false) + extent;
            float levelBottom = FloatingText.RiseWithinBand(divider, levelUp, 2.88f * artScale, 0f, number: true) - extent;

            Assert.That(banner.x, Is.LessThan(banner.y));
            Assert.That(levelUp.x, Is.LessThan(levelUp.y));
            Assert.That(bannerTop, Is.LessThanOrEqualTo(levelBottom));
            Assert.That(levelUp.y + extent, Is.LessThanOrEqualTo(ceiling));
        }

        /// <summary>숫자가 따라갈 HP 바가 먼저 없어져도 배우가 앵커를 읽지 않는다.</summary>
        [Test]
        public void HitTextAnchorIsUnavailableAfterTheHealthBarIsDestroyed()
        {
            var root = new GameObject("Actor");
            root.SetActive(false);
            try
            {
                var actor = root.AddComponent<ActorView>();
                var bar = new GameObject("HealthBar", typeof(SpriteRenderer));
                bar.transform.SetParent(root.transform, false);
                Fields.Wire(actor, ("_hpBack", bar.GetComponent<SpriteRenderer>()));

                Assert.That(actor.TryGetHitTextAnchor(out _), Is.True);
                Object.DestroyImmediate(bar);
                Assert.That(actor.TryGetHitTextAnchor(out _), Is.False);
            }
            finally
            {
                Object.DestroyImmediate(root);
            }
        }
    }
}
