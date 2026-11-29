using NUnit.Framework;
using PortfolioIdleRpg.Views;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;

namespace PortfolioIdleRpg.Editor.Tests
{
    /// <summary>생성된 UI 프리팹이 세이프 에어리어 너비에 맞춰 가로로 배치되는지 확인한다.</summary>
    public sealed class UiWidthTests
    {
        /// <summary>웨이브 줄의 그림과 아래 탭 다섯 개가 화면 가운데를 기준으로 놓인다.</summary>
        [TestCase(1080f)]
        [TestCase(1284f)]
        public void MainScreenCentersWaveAndTabs(float width)
        {
            var parent = new GameObject("SafeArea", typeof(RectTransform));
            try
            {
                RectTransform screen = InstantiateScreen(parent, "MainScreen", width);
                float midpoint = screen.rect.center.x;
                Rect stage = BoundsInScreen(screen, "StagePill");
                Rect wave = BoundsInScreen(screen, "WaveCount");
                Rect gauge = BoundsInScreen(screen, "StageProgress");
                Rect skull = BoundsInScreen(screen, "BossButton/Icon");
                Assert.That(stage.center.x, Is.EqualTo(midpoint));
                Assert.That((wave.xMin + skull.xMax) / 2f, Is.EqualTo(midpoint));
                Assert.That(gauge.xMin - wave.xMax, Is.EqualTo(10f));
                Assert.That(gauge.width, Is.EqualTo(220f));

                string[] tabs = { "Upgrade", "Skills", "Equipment", "Inventory", "Rebirth" };
                for (int index = 0; index < tabs.Length; index++)
                {
                    Rect tab = BoundsInScreen(screen, $"{tabs[index]}Button");
                    Assert.That(tab.width, Is.EqualTo(width / tabs.Length - 10f).Within(0.001f));
                    Assert.That(tab.center.x - midpoint, Is.EqualTo((index - 2) * width / tabs.Length).Within(0.001f));
                    Assert.That(tab.xMin, Is.GreaterThanOrEqualTo(screen.rect.xMin));
                    Assert.That(tab.xMax, Is.LessThanOrEqualTo(screen.rect.xMax));
                }
            }
            finally
            {
                Object.DestroyImmediate(parent);
            }
        }

        /// <summary>장착 현황의 단계와 장비 칸의 수량·뱃지가 아이콘 영역을 덮지 않는다.</summary>
        [Test]
        public void LoadoutAndEquipmentReserveSpaceOutsideTheIcon()
        {
            var parent = new GameObject("SafeArea", typeof(RectTransform));
            try
            {
                RectTransform loadout = InstantiateScreen(parent, "LoadoutSlot", 1080f);
                Assert.That(BoundsInScreen(loadout, "Level").yMax,
                    Is.LessThanOrEqualTo(BoundsInScreen(loadout, "Tile").yMin));

                RectTransform cell = InstantiateScreen(parent, "EquipmentCell", 1080f);
                Rect icon = BoundsInScreen(cell, "Tile/Icon");
                Assert.That(icon.size, Is.EqualTo(UiIcons.s_smallRect));
                Rect count = BoundsInScreen(cell, "Tile/Count");
                Rect countText = BoundsInScreen(cell, "Tile/Count/CountText");
                Assert.That(countText.yMax, Is.LessThanOrEqualTo(count.yMax));
                Assert.That(count.yMax, Is.LessThanOrEqualTo(icon.yMin));
                Rect badge = BoundsInScreen(cell, "Badge");
                Assert.That(badge.xMax, Is.EqualTo(cell.rect.xMax));
                Assert.That(badge.yMax, Is.EqualTo(cell.rect.yMax));
                Assert.That(badge.yMin, Is.GreaterThan(count.yMax));
            }
            finally
            {
                Object.DestroyImmediate(parent);
            }
        }

        /// <summary>장비와 가방은 열 영역을 스크롤 뷰포트 가운데에 둔다.</summary>
        [TestCase("EquipmentScreen", 1080f)]
        [TestCase("EquipmentScreen", 1284f)]
        [TestCase("InventoryScreen", 1080f)]
        [TestCase("InventoryScreen", 1284f)]
        public void SheetKeepsGridColumnsInCenteredFrame(string prefabName, float width)
        {
            var parent = new GameObject("SafeArea", typeof(RectTransform));
            try
            {
                RectTransform screen = InstantiateScreen(parent, prefabName, width);
                Rect viewport = BoundsInScreen(screen, "Panel/Grid");
                Rect content = BoundsInScreen(screen, "Panel/Grid/Content");

                var layout = screen.Find("Panel/Grid/Content").GetComponent<GridLayoutGroup>();
                float cellWidth = layout.constraintCount * layout.cellSize.x;
                float gaps = (layout.constraintCount - 1) * layout.spacing.x;
                Assert.That(viewport.width, Is.EqualTo(width - 60f));
                Assert.That(content.width, Is.EqualTo(cellWidth + gaps));
                Assert.That(content.width, Is.LessThan(viewport.width));
                Assert.That(content.center.x, Is.EqualTo(screen.rect.center.x));
            }
            finally
            {
                Object.DestroyImmediate(parent);
            }
        }

        /// <summary>세이프 에어리어 크기가 달라져도 모든 탭과 장착 현황 판이 아래 탭과 영웅 띠 사이를 채운다.</summary>
        [TestCase(1080f, 1920f, 10f)]
        [TestCase(1170f, 2532f, 11f)]
        [TestCase(1284f, 2778f, 12f)]
        [TestCase(1440f, 3200f, 13f)]
        [TestCase(720f, 1280f, 7f)]
        [TestCase(1536f, 2048f, 11f)]
        public void AllBottomSheetsShareTheSafeAreaMidpoint(float pixelsWide, float pixelsHigh, float artScale)
        {
            var parent = new GameObject("SafeArea", typeof(RectTransform));
            try
            {
                float width = pixelsWide * 10f / artScale;
                float height = pixelsHigh * 10f / artScale;
                RectTransform main = InstantiateScreen(parent, "MainScreen", width, height);
                var dock = main.Find("HeroStrip").GetComponent<DockView>();
                var cases = new (string Key, string Prefab)[]
                {
                    ("", "MainScreen"), ("upgrade", "UpgradeScreen"), ("skills", "SkillScreen"),
                    ("equipment", "EquipmentScreen"), ("inventory", "InventoryScreen"), ("rebirth", "RebirthScreen"),
                };
                float navTop = BoundsInScreen(main, "Nav").yMax;
                foreach ((string key, string prefab) in cases)
                {
                    dock.Show(key);
                    Rect strip = BoundsInScreen(main, "HeroStrip");
                    Rect sheet = (key == "") ? BoundsInScreen(main, "HomePanel")
                        : BoundsInScreen(InstantiateScreen(parent, prefab, width, height), "Panel");

                    Assert.That(strip.yMax, Is.EqualTo(main.rect.center.y).Within(0.001f), key);
                    Assert.That(sheet.yMax, Is.EqualTo(strip.yMin).Within(0.001f), key);
                    Assert.That(sheet.yMin, Is.EqualTo(navTop).Within(0.001f), key);
                }

                Rect home = BoundsInScreen(main, "HomePanel");
                Rect equipment = BoundsInScreen(main, "HomePanel/Rows/EquipmentRow");
                Rect skills = BoundsInScreen(main, "HomePanel/Rows/SkillsRow");
                Assert.That(BoundsInScreen(main, "HomePanel/Rows/SkillsRow/Slots/LoadoutSlot/Tile").width, Is.EqualTo(190f));
                float gap = equipment.yMin - skills.yMax;
                Assert.That(gap, Is.GreaterThan(0f));
                Assert.That(home.yMax - equipment.yMax, Is.EqualTo(gap).Within(0.001f));
                Assert.That(skills.yMin - home.yMin, Is.EqualTo(gap).Within(0.001f));
            }
            finally
            {
                Object.DestroyImmediate(parent);
            }
        }

        /// <summary>태블릿에서도 장비 두 줄과 각 판의 본문을 놓을 높이가 남는다.</summary>
        [TestCase("EquipmentScreen", "Panel/Grid", (2f * UiTheme.EquipmentTileHeight) + 10f)]
        [TestCase("InventoryScreen", "Panel/Grid", 260f)]
        [TestCase("SkillScreen", "Panel/Grid", 176f)]
        [TestCase("RebirthScreen", "Panel/Resets", 128f)]
        public void CompactSheetsReserveRoomForTheirContent(string prefab, string path, float minimumHeight)
        {
            var parent = new GameObject("SafeArea", typeof(RectTransform));
            try
            {
                RectTransform screen = InstantiateScreen(parent, prefab, 1536f * 10f / 11f, 2048f * 10f / 11f);
                Assert.That(BoundsInScreen(screen, path).height, Is.GreaterThanOrEqualTo(minimumHeight));
            }
            finally
            {
                Object.DestroyImmediate(parent);
            }
        }

        /// <summary>작은 화면에서도 성장 배율과 장비의 가장 긴 필터·일괄 동작 이름을 넣을 자리가 남는다.</summary>
        [TestCase(720f, 1280f, 7f)]
        [TestCase(1536f, 2048f, 11f)]
        public void CompactTabsAndButtonsFitTheirLabels(float width, float height, float scale)
        {
            var parent = new GameObject("SafeArea", typeof(RectTransform));
            try
            {
                float canvasWidth = width * 10f / scale;
                float canvasHeight = height * 10f / scale;
                float glyphWidth = 16f * 10f / scale;
                RectTransform upgrade = InstantiateScreen(parent, "UpgradeScreen", canvasWidth, canvasHeight);
                Assert.That(TabLabelWidth(upgrade, "Panel/Multipliers", 3), Is.GreaterThanOrEqualTo(4f * glyphWidth));
                Assert.That(BoundsInScreen(upgrade, "Panel/Multipliers").yMin,
                    Is.GreaterThanOrEqualTo(BoundsInScreen(upgrade, "Panel/HoldHint").yMax));

                RectTransform equipment = InstantiateScreen(parent, "EquipmentScreen", canvasWidth, canvasHeight);
                Assert.That(TabLabelWidth(equipment, "Panel/Tabs", 4), Is.GreaterThanOrEqualTo(9f * glyphWidth));
                Assert.That(BoundsInScreen(equipment, "Panel/Grid").height,
                    Is.GreaterThanOrEqualTo((2f * UiTheme.EquipmentTileHeight) + UiTheme.Load().Spacing));
                Assert.That(BoundsInScreen(equipment, "Panel/EquipBestButton/Text (TMP)").width,
                    Is.GreaterThanOrEqualTo(9f * glyphWidth));
                Assert.That(BoundsInScreen(equipment, "Panel/MergeAllButton/Text (TMP)").width,
                    Is.GreaterThanOrEqualTo(8f * glyphWidth));
            }
            finally
            {
                Object.DestroyImmediate(parent);
            }
        }

        /// <summary>균등 분할한 탭 하나에서 글자 여백을 뺀 너비.</summary>
        private static float TabLabelWidth(RectTransform screen, string path, int count)
        {
            var bar = (RectTransform)screen.Find(path);
            var layout = bar.GetComponent<HorizontalLayoutGroup>();
            var label = (RectTransform)bar.Find("TabTemplate/Text (TMP)");
            float tabWidth = (bar.rect.width - layout.padding.horizontal - ((count - 1) * layout.spacing)) / count;
            return tabWidth - label.offsetMin.x + label.offsetMax.x;
        }

        /// <summary>지정한 너비의 세이프 에어리어 아래에 저장된 화면 프리팹을 올린다.</summary>
        private static RectTransform InstantiateScreen(GameObject parent, string prefabName, float width, float height = 1920f)
        {
            ((RectTransform)parent.transform).sizeDelta = new Vector2(width, height);
            var prefab = AssetDatabase.LoadAssetAtPath<GameObject>($"{UiPrefabs.Folder}/{prefabName}.prefab");
            Assert.That(prefab, Is.Not.Null);
            var screen = (RectTransform)Object.Instantiate(prefab, parent.transform, false).transform;
            screen.ForceUpdateRectTransforms();
            return screen;
        }

        /// <summary>지정한 요소의 사각형을 화면의 로컬 좌표로 돌려준다.</summary>
        private static Rect BoundsInScreen(RectTransform screen, string path)
        {
            var item = (RectTransform)screen.Find(path);
            Assert.That(item, Is.Not.Null, path);
            var corners = new Vector3[4];
            item.GetWorldCorners(corners);
            Vector3 min = screen.InverseTransformPoint(corners[0]);
            Vector3 max = screen.InverseTransformPoint(corners[2]);
            return Rect.MinMaxRect(min.x, min.y, max.x, max.y);
        }
    }
}
