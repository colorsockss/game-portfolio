using PortfolioIdleRpg.Views;
using TMPro;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;
using Object = UnityEngine.Object;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// 골드 능력치 강화 화면의 프리팹(Remote/UI/UpgradeScreen, UpgradeCell)을 테마, 부품, 판 명세로 만든다. 메인 화면 아래 탭
    /// 위의 판이고, 머리에 ×1·×10·×100 배수 탭이 있다. 메인 화면의 강화 탭은 ScreenPrefabs가 만든다. 다시 실행하면 같은
    /// 경로를 덮어쓰므로 GUID와 fileID가 그대로다. 배치 모드에서는 다음을 쓴다.
    /// <code>
    /// Unity -batchmode -quit -projectPath client
    ///   -executeMethod PortfolioIdleRpg.Editor.UpgradePrefabs.Build
    /// </code>
    /// </summary>
    public static class UpgradePrefabs
    {
        /// <summary>목록 칸의 높이.</summary>
        private const float CellHeight = 164f;

        /// <summary>칸 왼쪽 아이콘 칸의 한 변.</summary>
        private const float TileSize = 140f;

        /// <summary>칸의 글자가 시작하는 자리(아이콘 칸 오른쪽).</summary>
        private const float TextLeft = 176f;

        /// <summary>칸 오른쪽의 강화 버튼 너비.</summary>
        private const float ButtonWidth = 250f;

        /// <summary>머리의 배수 탭 막대 너비. 제목의 오른쪽에 들어간다.</summary>
        private const float MultiplierWidth = 440f;

        /// <summary>UpgradeCell.prefab과 그것을 쓰는 UpgradeScreen.prefab을 만든다.</summary>
        [MenuItem("Tools/UI/Build Upgrade Prefabs")]
        public static void Build()
        {
            BuildScreen(BuildCell());
            AssetDatabase.SaveAssets();
            Debug.Log($"[UI] Built the upgrade prefabs in {UiPrefabs.Folder}");
        }

        /// <summary>
        /// 목록의 칸 프리팹(철제 줄)을 만든다. ViewRefs 항목은 아이콘(왼쪽 칸), 이름과 단계(위 줄), 지금 더한 양과 강화 뒤의
        /// 양(아래 줄), 오른쪽의 강화 버튼과 그 글자(고른 배수의 비용)다. 버튼은 길게 누르면 되풀이해 눌린다(RepeatButton).
        /// </summary>
        /// <returns>저장한 프리팹의 ViewRefs.</returns>
        private static ViewRefs BuildCell()
        {
            UiTheme theme = UiTheme.Load();
            return UiPrefabs.SaveView("UpgradeCell", new[] { typeof(Image), typeof(LayoutElement) }, root =>
            {
                ((RectTransform)root.transform).sizeDelta = new Vector2(0f, CellHeight);
                root.GetComponent<LayoutElement>().preferredHeight = CellHeight;

                var background = root.GetComponent<Image>();
                UiParts.Paint(background, theme.CellSprite, theme.Cell);
                background.raycastTarget = false;

                Image tile = UiParts.AddFrame(background.transform, "Tile", theme.SlotSprite, theme.Secondary);
                UiPrefabs.Place(tile, new Vector2(0f, 0.5f), new Vector2(16f, 0f), new Vector2(TileSize, TileSize));
                IconView icon = UiIcons.Add(tile.transform, "Icon");

                TMP_Text upgradeName = UiPrefabs.AddText(
                    background.transform, "Name", TextStyle.Ink, new Vector2(0f, 0.5f), new Vector2(0.3f, 1f));
                upgradeName.rectTransform.offsetMin = new Vector2(TextLeft, 0f);
                upgradeName.alignment = TextAlignmentOptions.BottomLeft;
                theme.ApplyFont(upgradeName, theme.LabelSize, ink: true);
                TMP_Text level = UiPrefabs.AddText(
                    background.transform, "Level", TextStyle.InkLabel, new Vector2(0.3f, 0.5f), new Vector2(0.62f, 1f));
                level.alignment = TextAlignmentOptions.BottomLeft;
                theme.ApplyFont(level, theme.SmallSize, ink: true);
                TMP_Text bonus = UiPrefabs.AddText(
                    background.transform, "Bonus", TextStyle.InkLabel, Vector2.zero, new Vector2(0.3f, 0.5f));
                bonus.rectTransform.offsetMin = new Vector2(TextLeft, 0f);
                // 화살표 글자의 줄이 더 높아 위로 맞추면 두 수치가 어긋난다.
                bonus.alignment = TextAlignmentOptions.BaselineLeft;
                theme.ApplyFont(bonus, theme.SmallSize, ink: true);
                TMP_Text next = UiPrefabs.AddText(
                    background.transform, "Next", TextStyle.Ink, new Vector2(0.3f, 0f), new Vector2(0.62f, 0.5f));
                next.alignment = TextAlignmentOptions.BaselineLeft;
                theme.ApplyFont(next, theme.SmallSize, ink: true);
                next.color = theme.GoodInk;

                Button upgrade = UiParts.AddButton(background.transform, "UpgradeButton", ButtonStyle.Positive);
                UiPrefabs.Place(upgrade, new Vector2(1f, 0.5f), new Vector2(-12f, 2f), new Vector2(ButtonWidth, 112f));
                upgrade.gameObject.AddComponent<RepeatButton>();
                Image coin = UiIcons.AddFixed(upgrade.transform, "Coin", UiIcons.Get("currency_gold", small: true));
                UiPrefabs.Place(coin, new Vector2(0f, 0.5f), new Vector2(12f, 4f), UiIcons.s_smallRect);
                TMP_Text cost = UiPrefabs.LabelOf(upgrade);
                cost.rectTransform.offsetMin = new Vector2(100f, 4f);
                theme.ApplyFont(cost, theme.LabelSize);

                return new (string Name, Object Target)[]
                {
                    ("icon", icon), ("nameText", upgradeName), ("levelText", level), ("bonusText", bonus),
                    ("nextText", next), ("upgradeButton", upgrade), ("costText", cost)
                };
            }).GetComponent<ViewRefs>();
        }

        /// <summary>
        /// 메인 화면 아래 탭 위의 판을 만든다. 머리(제목, 배수 탭), 길게 누르기 안내, 강화 목록을 담는다. 배수 탭은 항목
        /// multipliers, 안내는 holdHintLabel이다.
        /// </summary>
        /// <param name="cell">목록의 칸 프리팹.</param>
        private static void BuildScreen(ViewRefs cell)
        {
            UiSpec spec = UiSpec.Sheet("UpgradeScreen").Header();
            TabBar multipliers = UiParts.AddTabs(spec.Panel, "Multipliers", labelInset: 10f);
            UiPrefabs.Place(
                multipliers, Vector2.one, new Vector2(-spec.Theme.Padding, 0f),
                new Vector2(MultiplierWidth, spec.Theme.HeaderHeight));
            spec.Ref("multipliers", multipliers)
                .Text("holdHintLabel", TextStyle.InkLabel, 56f, gap: 0f, alignment: TextAlignmentOptions.MidlineRight)
                .List("items", cell)
                .Save();
        }
    }
}
