using NUnit.Framework;
using UnityEngine;

namespace PortfolioIdleRpg.Facades.Tests
{
    /// <summary>UI와 월드의 아트 픽셀 배율과 전투 띠 배치를 검사한다.</summary>
    public sealed class CameraFramingTests
    {
        /// <summary>캔버스와 월드 뷰포트가 같은 정수 배율로 원본 픽셀을 그린다.</summary>
        [TestCase(1080, 1920, 10, 108, 192)]
        [TestCase(1170, 2532, 11, 106, 230)]
        [TestCase(1284, 2778, 12, 106, 230)]
        [TestCase(1440, 3200, 13, 110, 246)]
        [TestCase(720, 1280, 7, 102, 182)]
        [TestCase(1536, 2048, 11, 138, 186)]
        [TestCase(969, 1439, 8, 120, 178)]
        [TestCase(1620, 2880, 15, 108, 192)]
        [TestCase(2532, 1170, 6, 422, 194)]
        [TestCase(53, 1920, 1, 52, 1920)]
        [TestCase(1, 1, 1, 1, 1)]
        public void CanvasAndCameraUseIntegerArtPixelScales(
            int width, int height, int expectedWorldScale, int expectedReferenceWidth, int expectedReferenceHeight)
        {
            int worldScale = CameraFraming.WorldArtPixelScale(width, height);
            Assert.AreEqual(expectedWorldScale, worldScale);
            Assert.AreEqual(expectedWorldScale, UiRoot.ScaleForScreen(width, height, out _, out _) * UiRoot.ArtPixel, 1e-5f);
            int referenceWidth = CameraFraming.ReferenceExtent(width, worldScale);
            int referenceHeight = CameraFraming.ReferenceExtent(height, worldScale);
            Assert.AreEqual(expectedReferenceWidth, referenceWidth);
            Assert.AreEqual(expectedReferenceHeight, referenceHeight);
            // URP의 정수 나눗셈으로 구한 확대 배율을 확인한다.
            Assert.AreEqual(worldScale, Mathf.Min(width / referenceWidth, height / referenceHeight));
            float size = CameraFraming.HalfWorldExtent(referenceHeight * worldScale, worldScale);
            Assert.AreEqual(referenceHeight / 36f, size, 1e-5f);
        }

        /// <summary>짝수 기준 크기로 한 배 더 맞는 화면에서도 카메라와 UI는 같은 격자를 쓴다.</summary>
        [Test]
        public void CanvasFollowsTheActualUrpScaleWhenTheEvenReferenceFitsAnExtraStep()
        {
            const int width = 10176;
            const int height = 18048;
            Assert.AreEqual(95, CameraFraming.WorldArtPixelScale(width, height));
            RectInt viewport = CameraFraming.Windowbox(width, height, out int scale, out Vector2Int reference);
            Assert.AreEqual(new Vector2Int(106, 188), reference);
            Assert.AreEqual(new RectInt(0, 0, width, height), viewport);
            Assert.AreEqual(96, scale);
            float canvasScale = UiRoot.ScaleForScreen(width, height, out RectInt uiViewport, out int artScale);
            Assert.AreEqual(viewport, uiViewport);
            Assert.AreEqual(scale, artScale);
            Assert.AreEqual(scale, canvasScale * UiRoot.ArtPixel, 1e-5f);
        }

        /// <summary>노치 등으로 띠가 재단 경계에 걸리면 양쪽 끝을 보이는 범위 안으로 제한한다.</summary>
        [TestCase(10, 175, 0, 155)]
        [TestCase(200, 230, 160, 160)]
        [TestCase(5, 15, 0, 0)]
        public void ClipsBothBandEdgesToTheViewport(int floor, int ceiling, int expectedFloor, int expectedCeiling)
        {
            var viewport = new RectInt(0, 20, 100, 160);
            Assert.AreEqual(new Vector2(expectedFloor, expectedCeiling),
                CameraFraming.ClipBand(new Vector2(floor, ceiling), viewport));
        }

        /// <summary>Neo둥근모 Pro의 16px 원본은 화면에서 정수 배율로 확대된다.</summary>
        [TestCase(1080, 1920, 32, 48)]
        [TestCase(1170, 2532, 32, 48)]
        [TestCase(1284, 2778, 32, 64)]
        [TestCase(1440, 3200, 48, 64)]
        [TestCase(720, 1280, 32, 32)]
        [TestCase(1536, 2048, 32, 48)]
        public void TextUsesItsOwnIntegerPixelScale(int width, int height, int captionSize, int bodySize)
        {
            float scale = UiRoot.ScaleForScreen(width, height, out _, out _);
            Assert.AreEqual(captionSize, UiTextPixels.ScreenPointSize(32f, scale));
            Assert.AreEqual(bodySize, UiTextPixels.ScreenPointSize(48f, scale));
        }

        /// <summary>1284픽셀 화면에서 재단한 가로 106 아트 픽셀은 이전 시야와 비슷하다.</summary>
        [Test]
        public void ReferencePortraitKeepsTheHorizontalWorldExtent()
        {
            int scale = CameraFraming.WorldArtPixelScale(1284, 2778);
            int visibleWidth = CameraFraming.ReferenceExtent(1284, scale) * scale;
            Assert.AreEqual(142f / 48f, CameraFraming.HalfWorldExtent(visibleWidth, scale), 0.02f);
        }

        /// <summary>노치는 UI의 세이프 에어리어 경계를 옮기고 전체 화면 크기에서 구한 배율을 유지한다.</summary>
        [Test]
        public void InsetsMoveTheSafeAreaWithoutChangingTheSharedArtScale()
        {
            var screen = new Vector2(1080f, 1920f);
            Assert.IsTrue(SafeAreaFit.TryFit(
                new Rect(0f, 24f, 1080f, 1880f), screen, UiRoot.s_referenceResolution,
                out _, out Vector2 min, out Vector2 max));
            Assert.AreEqual(24f / 1920f, min.y, 1e-5f);
            Assert.AreEqual(1904f / 1920f, max.y, 1e-5f);
            float scale = UiRoot.ScaleForScreen((int)screen.x, (int)screen.y, out _, out _);
            Assert.AreEqual(10f, scale * UiRoot.ArtPixel, 1e-5f);
            Assert.AreEqual(10, CameraFraming.WorldArtPixelScale((int)screen.x, (int)screen.y));
        }

        /// <summary>가로와 세로 중 더 빠듯한 축의 배율을 가장 가까운 정수로 반올림한다. 작은 창은 최소 한 배다.</summary>
        [TestCase(1, 1, 1)]
        [TestCase(53, 1920, 1)]
        [TestCase(160, 1920, 1)]
        [TestCase(161, 1920, 2)]
        [TestCase(1080, 284, 1)]
        [TestCase(1080, 285, 2)]
        public void WorldScaleRoundsFromTheLimitingScreenDimension(int width, int height, int expectedWorldScale)
        {
            Assert.AreEqual(expectedWorldScale, CameraFraming.WorldArtPixelScale(width, height));
        }

        /// <summary>작은 창에서도 UI 그림의 원본 한 픽셀은 화면 한 픽셀로 보인다.</summary>
        [Test]
        public void CanvasArtScaleHasAMinimumOfOnePixel()
        {
            Assert.AreEqual(1f, UiRoot.ScaleForScreen(1, 1, out _, out _) * UiRoot.ArtPixel, 1e-5f);
        }

        /// <summary>
        /// 뒷줄의 왼쪽 끝에서 여백을 남기고, 화면이 넓을 때는 적의 등장 위치 앞에서 오른쪽 시야를 멈춘다.
        /// </summary>
        [TestCase(720, 1280, 28)]
        [TestCase(1284, 2778, 32)]
        [TestCase(1080, 1920, 34)]
        [TestCase(1536, 2048, 40)]
        [TestCase(2532, 1170, 40)]
        public void CameraLeavesRoomForTheRearLaneAndKeepsSpawnsOffscreen(int width, int height, int rightPixel)
        {
            int worldScale = CameraFraming.WorldArtPixelScale(width, height);
            int visibleWidth = CameraFraming.ReferenceExtent(width, worldScale) * worldScale;
            float halfWidth = CameraFraming.HalfWorldExtent(visibleWidth, worldScale);
            float center = CameraFraming.CenterX(visibleWidth, worldScale);
            float right = center + halfWidth;
            Assert.AreEqual(rightPixel / 18f, right, 1e-5f);
            Assert.AreEqual(center * 18f, Mathf.Round(center * 18f), 1e-5f);
            Assert.Less(right + 0.25f, 2.52f);
            Assert.LessOrEqual((center - halfWidth) * 18f, -74f + 1e-5f);
        }

        /// <summary>화면 가운데에 보일 점이면 카메라가 그 점에 선다.</summary>
        [Test]
        public void ScreenCenterPutsTheCameraOnTheTarget()
        {
            Assert.AreEqual(0.45f, CameraFraming.CenterY(0.45f, 960f, 1920f, 5f), 1e-5f);
        }

        /// <summary>화면 위 가장자리에 보일 점이면 카메라는 보이는 세로의 절반만큼 아래에 선다.</summary>
        [Test]
        public void TopEdgePutsTheCameraHalfAViewBelow()
        {
            Assert.AreEqual(0.45f - 6.09f, CameraFraming.CenterY(0.45f, 2532f, 2532f, 6.09f), 1e-5f);
        }

        /// <summary>
        /// 전투 띠가 세이프 에어리어에 맞춰 이동하고, 배우는 같은 띠에서 기존 배치보다 0.5유닛 아래에 선다.
        /// </summary>
        [TestCase(1920f, 1920f, 0f)]
        [TestCase(1920f, 1880f, 24f)]
        public void FramingLowersActorsWithinTheSharedBattleBand(
            float screenHeight, float safeHeight, float safeBottom)
        {
            float size = CameraFraming.HalfWorldExtent(screenHeight, CameraFraming.WorldArtPixelScale(1080, (int)screenHeight));
            float floor = safeBottom + (safeHeight / 2f);
            float ceiling = safeBottom + safeHeight - (312f * UiRoot.ScaleForScreen(1080, (int)screenHeight, out _, out _));
            float midpoint = (floor + ceiling) / 2f;
            float previousCenter = CameraFraming.CenterY(0.45f, midpoint, screenHeight, size);
            float center = CameraFraming.CenterY(CameraFraming.ActorsCenterY, midpoint, screenHeight, size);
            float pixelsPerUnit = screenHeight / (2f * size);
            float heroPixel = (screenHeight / 2f) - (center * pixelsPerUnit);

            Assert.AreEqual(0.5f, center - previousCenter, 1e-5f);
            Assert.Greater(heroPixel, floor);
            Assert.Less(heroPixel + (2.6f * pixelsPerUnit), ceiling);
        }
    }
}
