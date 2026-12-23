using System;
using PortfolioIdleRpg.Views;
using TMPro;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;
using Object = UnityEngine.Object;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// 장비 화면의 프리팹(Remote/UI/EquipmentScreen, EquipmentCell)을 테마, 부품, 판 명세로 만든다. 메인 화면 아래 탭 위의
    /// 판이고, 가진 장비가 등급 색 칸의 그리드로 보인다. 메인 화면의 장비 탭은 ScreenPrefabs가 만든다. 능력치 칸은 위젯의
    /// CurrencySlot을 쓰므로 Tools/UI/Build Widget Prefabs 다음에 실행한다. 다시 실행하면 같은 경로를 덮어쓰므로 GUID와
    /// fileID가 그대로다. 배치 모드에서는 다음을 쓴다.
    /// <code>
    /// Unity -batchmode -quit -projectPath client
    ///   -executeMethod PortfolioIdleRpg.Editor.EquipmentPrefabs.Build
    /// </code>
    /// </summary>
    public static class EquipmentPrefabs
    {
        /// <summary>능력치 칸으로 쓰는 위젯(이름표와 굴러가는 수).</summary>
        private const string StatSlotPath = UiPrefabs.Folder + "/CurrencySlot.prefab";

        /// <summary>장비 그리드의 열 수.</summary>
        private const int Columns = 4;

        /// <summary>아래쪽 강화·합성 패널의 테두리 안 여백, 글자 줄과 버튼 줄의 높이, 전체 높이.</summary>
        private const float ForgeInset = 10f;
        private const float ForgeTextHeight = 32f;

        /// <summary>글자 두 줄의 간격. 글자 위아래의 빈 곳만큼 줄보다 좁혀 첫 줄을 위 테두리에서 뗀다.</summary>
        private const float ForgeTextPitch = 28f;

        /// <summary>강화 비용의 동전이 버튼 위로 올라오는 만큼 글자를 띄운다.</summary>
        private const float ForgeTextGap = 4f;
        private const float ForgeButtonHeight = 60f;
        // 판 위쪽의 밝은 테두리에 글자가 걸치지 않게 위를 더 띄운다.
        private const float ForgeTopInset = 20f;
        private const float ForgeHeight = ForgeInset + ForgeButtonHeight + ForgeTextGap + ForgeTextPitch + ForgeTextHeight + ForgeTopInset;

        /// <summary>강화·합성 패널의 버튼 너비.</summary>
        private const float ButtonWidth = 208f;

        /// <summary>장비 머리의 일괄 장착·합성 버튼 너비.</summary>
        private const float BatchButtonWidth = 270f;

        /// <summary>EquipmentCell.prefab과 그것을 쓰는 EquipmentScreen.prefab을 만든다.</summary>
        [MenuItem("Tools/UI/Build Equipment Prefabs")]
        public static void Build()
        {
            var statSlot = AssetDatabase.LoadAssetAtPath<GameObject>(StatSlotPath);
            if (statSlot == null)
            {
                Debug.LogError($"[UI] {StatSlotPath} is missing; run Tools/UI/Build Widget Prefabs first");
                return;
            }
            BuildScreen(BuildCell(), statSlot);
            AssetDatabase.SaveAssets();
            Debug.Log($"[UI] Built the equipment prefabs in {UiPrefabs.Folder}");
        }

        /// <summary>
        /// 그리드의 칸 프리팹: 칸 전체가 누르는 등급 색 버튼이다. 윗줄에 아이콘과 단계, 오른쪽 위 모서리에
        /// 착용 표시(E) 또는 알림 점, 아랫줄에 합성 재료 막대와 수를 두고 고른 칸이면 밝은
        /// 띠가 둘레에 켜진다. ViewRefs 항목은 icon, tint, levelText, countBar(합성할 다음 장비가 없으면 숨는 막대), countFill,
        /// countText, wornMark, betterBadge, selectedMark, selectButton이다.
        /// </summary>
        /// <returns>저장한 프리팹의 ViewRefs.</returns>
        private static ViewRefs BuildCell()
        {
            UiTheme theme = UiTheme.Load();
            return UiPrefabs.SaveView("EquipmentCell", Type.EmptyTypes, root =>
            {
                ((RectTransform)root.transform).sizeDelta = new Vector2(UiTheme.EquipmentTileWidth, UiTheme.EquipmentTileHeight);
                // 고른 테두리를 칸 안에 두어 스크롤 목록의 가장자리에서 잘리지 않게 한다.
                // 칸 뒤에 깐 한 색 판이라 칸 둘레의 한 칸만 밝은 띠로 보인다.
                Image selected = UiPrefabs.AddImage(root.transform, "SelectedMark", theme.Highlight);
                selected.raycastTarget = false;
                UiPrefabs.Stretch(selected.rectTransform, Vector2.zero, Vector2.zero);
                Image tile = UiParts.AddFrame(root.transform, "Tile", theme.TileSprite, theme.Grades[0]);
                var inset = Vector2.one * UiTheme.EquipmentTileInset;
                UiPrefabs.Stretch(tile.rectTransform, inset, -inset);
                tile.raycastTarget = true;
                TintView tint = UiParts.AddTint(tile, theme.Grades);
                var button = tile.gameObject.AddComponent<Button>();
                button.targetGraphic = tile;
                button.colors = theme.ButtonColors;

                IconView icon = UiIcons.Add(tile.transform, "Icon", small: true);
                UiPrefabs.Place(icon, new Vector2(0.5f, 1f), Vector2.zero, UiIcons.s_smallRect);
                TMP_Text level = UiPrefabs.AddText(tile.transform, "Level", theme.SmallSize, Vector2.zero, Vector2.one);
                level.rectTransform.anchorMax = new Vector2(0.5f, 1f);
                level.rectTransform.offsetMin = new Vector2(1.5f * UiTheme.EquipmentTileInset, UiTheme.EquipmentCountHeight);
                level.rectTransform.offsetMax = new Vector2(-UiIcons.SmallSize / 2f, -UiTheme.EquipmentTileInset);
                level.alignment = TextAlignmentOptions.TopLeft;

                (Image track, Image fill) = UiParts.AddGauge(tile.transform, "Count");
                track.rectTransform.anchorMin = Vector2.zero;
                track.rectTransform.anchorMax = new Vector2(1f, 0f);
                track.rectTransform.pivot = new Vector2(0.5f, 0f);
                track.rectTransform.offsetMin = new Vector2(UiTheme.EquipmentTileInset, 0f);
                track.rectTransform.offsetMax = new Vector2(-UiTheme.EquipmentTileInset, UiTheme.EquipmentCountHeight);
                // 수치는 어두운 면에 두고 채움은 그 아래에 한 줄로 표시한다.
                fill.rectTransform.anchorMax = Vector2.right;
                fill.rectTransform.offsetMin = new Vector2(10f, 0f);
                fill.rectTransform.offsetMax = new Vector2(-10f, 10f);
                TMP_Text count = UiPrefabs.AddText(track.transform, "CountText", theme.CaptionSize, Vector2.zero, Vector2.one);
                count.rectTransform.offsetMin = new Vector2(0f, 10f);
                count.color = theme.Text;

                // 착용 표시는 누르는 것이 아니라 뱃지처럼 동그라미다. 뱃지와 함께 칸 안의 모서리에 두어 스크롤 목록의 마스크에 잘리지 않게 한다.
                Image worn = UiParts.AddFrame(root.transform, "WornMark", theme.DotSprite, theme.Primary);
                Vector2 badgeSize = Vector2.one * UiTheme.BadgeSize;
                UiPrefabs.Place(worn, Vector2.one, Vector2.zero, badgeSize);
                worn.type = Image.Type.Simple;
                TMP_Text wornText = UiPrefabs.AddText(worn.transform, "Text", theme.CaptionSize, Vector2.zero, Vector2.one);
                wornText.rectTransform.offsetMin = new Vector2(0f, 4f);
                wornText.text = "E";
                GameObject better = UiParts.AddBadge(root.transform);
                UiPrefabs.Place(better.transform, Vector2.one, Vector2.zero, badgeSize);

                return new (string Name, Object Target)[]
                {
                    ("icon", icon), ("tint", tint), ("levelText", level),
                    ("countBar", track.gameObject), ("countFill", fill),
                    ("countText", count), ("wornMark", worn.gameObject), ("betterBadge", better),
                    ("selectedMark", selected.gameObject), ("selectButton", button)
                };
            }).GetComponent<ViewRefs>();
        }

        /// <summary>
        /// 메인 화면 아래 탭 위의 판을 만든다. 머리(제목, 일괄 장착·합성 버튼), 능력치 줄, 슬롯 탭, 장비
        /// 그리드, 아래쪽 강화·합성 패널. 능력치 칸(공격, 방어, HP)의 수는 TypeScript가 정한다.
        /// </summary>
        /// <param name="cell">그리드의 칸 프리팹.</param>
        /// <param name="statSlot">능력치 칸 프리팹. 꺼 둔 틀로 넣는다.</param>
        private static void BuildScreen(ViewRefs cell, GameObject statSlot)
        {
            UiSpec spec = UiSpec.Sheet("EquipmentScreen").Header();
            Button equipBest = UiParts.AddButton(spec.Panel, "EquipBestButton", ButtonStyle.Positive);
            UiPrefabs.Place(
                equipBest, Vector2.one, new Vector2(-(spec.Theme.Padding + BatchButtonWidth + 10f), 0f),
                new Vector2(BatchButtonWidth, 70f));
            Button mergeAll = UiParts.AddButton(spec.Panel, "MergeAllButton", ButtonStyle.Special);
            UiPrefabs.Place(mergeAll, Vector2.one, new Vector2(-spec.Theme.Padding, 0f), new Vector2(BatchButtonWidth, 70f));
            spec.Theme.ApplyFont(UiPrefabs.LabelOf(equipBest), spec.Theme.SmallSize);
            spec.Theme.ApplyFont(UiPrefabs.LabelOf(mergeAll), spec.Theme.SmallSize);
            spec.Ref("equipBestButton", equipBest).Ref("equipBestLabel", UiPrefabs.LabelOf(equipBest))
                .Ref("mergeAllButton", mergeAll).Ref("mergeAllLabel", UiPrefabs.LabelOf(mergeAll))
                .Row("stats", statSlot, 50f, gap: 0f)
                .Tabs("tabs", height: 50f, gap: 0f, labelInset: 10f);
            spec.Dock("forgePanel", ForgeHeight, dock => AddForge(spec, dock), inset: 0f)
                .Grid("items", cell, new Vector2(UiTheme.EquipmentTileWidth, UiTheme.EquipmentTileHeight), Columns)
                .Save();
        }

        /// <summary>
        /// 고른 장비의 강화·합성 패널을 채운다. 위에서부터 이름·단계·스탯, 재료 수·합성 결과, 버튼(입기·벗기, 비용과 강화,
        /// 합성)의 세 줄이다. 합성에 관한 것은 다음 장비가 있을 때만 켜지는 mergeRow에 있다.
        /// </summary>
        /// <param name="spec">항목을 더할 명세.</param>
        /// <param name="dock">채울 판.</param>
        private static void AddForge(UiSpec spec, RectTransform dock)
        {
            UiTheme theme = spec.Theme;
            Image background = UiParts.AddFrame(dock, "Background", theme.CellSprite, theme.Cell);
            UiPrefabs.Stretch(background.rectTransform, Vector2.zero, Vector2.zero);

            const float nameColumn = 0.27f;
            const float detailColumn = 0.52f;
            TMP_Text forgeName = AddForgeText(dock, "ForgeName", TextStyle.InkLabel, 0f, nameColumn, 1);
            TMP_Text step = AddForgeText(dock, "ForgeStep", TextStyle.InkLabel, nameColumn, detailColumn, 1);
            TMP_Text detail = AddForgeText(dock, "ForgeDetail", TextStyle.InkSmall, detailColumn, 1f, 1);

            var buttonSize = new Vector2(ButtonWidth, ForgeButtonHeight);
            const float enhanceRight = -(ForgeInset + ButtonWidth + 20f);
            const float costRight = enhanceRight - ButtonWidth - 10f;
            const float costLeft = costRight - 110f;
            Button equip = UiParts.AddButton(dock, "EquipToggleButton", ButtonStyle.Primary);
            UiPrefabs.Place(equip, Vector2.zero, Vector2.one * ForgeInset, buttonSize);
            theme.ApplyFont(UiPrefabs.LabelOf(equip), theme.LabelSize);

            // 강화 버튼 왼쪽에 다음 단계의 골드를 붙인다.
            Image coin = UiIcons.AddFixed(dock, "Coin", UiIcons.Get("currency_gold", small: true));
            UiPrefabs.Place(coin, Vector2.right, new Vector2(costLeft, ForgeInset + ((ForgeButtonHeight - UiIcons.SmallSize) / 2f)), UiIcons.s_smallRect);
            TMP_Text cost = UiPrefabs.AddText(dock, "EnhanceCost", TextStyle.InkLabel, Vector2.right, Vector2.right);
            cost.rectTransform.offsetMin = new Vector2(costLeft, ForgeInset);
            cost.rectTransform.offsetMax = new Vector2(costRight, ForgeInset + ForgeButtonHeight);
            cost.text = "0";
            cost.alignment = TextAlignmentOptions.MidlineLeft;
            var rolling = cost.gameObject.AddComponent<RollingText>();
            Fields.Wire(rolling, ("_label", cost));
            Button enhance = UiParts.AddButton(dock, "EnhanceButton", ButtonStyle.Positive);
            UiPrefabs.Place(enhance, Vector2.right, new Vector2(enhanceRight, ForgeInset), buttonSize);
            theme.ApplyFont(UiPrefabs.LabelOf(enhance), theme.LabelSize);
            enhance.gameObject.AddComponent<RepeatButton>();

            RectTransform merge = UiPrefabs.AddRect(dock, "MergeRow");
            UiPrefabs.Stretch(merge, Vector2.zero, Vector2.zero);
            TMP_Text mergeCount = AddForgeText(merge, "MergeCount", TextStyle.InkSmall, 0f, nameColumn, 0);
            TMP_Text mergeInto = AddForgeText(merge, "MergeInto", TextStyle.InkSmall, nameColumn, 1f, 0);
            Button mergeButton = UiParts.AddButton(merge, "MergeButton", ButtonStyle.Special);
            UiPrefabs.Place(mergeButton, Vector2.right, new Vector2(-ForgeInset, ForgeInset), buttonSize);
            theme.ApplyFont(UiPrefabs.LabelOf(mergeButton), theme.LabelSize);

            spec.Ref("forgeNameText", forgeName).Ref("forgeStepText", step).Ref("forgeDetailText", detail)
                .Ref("equipToggleButton", equip).Ref("equipToggleLabel", UiPrefabs.LabelOf(equip))
                .Ref("enhanceCostText", rolling).Ref("enhanceButton", enhance).Ref("enhanceLabel", UiPrefabs.LabelOf(enhance))
                .Ref("mergeRow", merge.gameObject).Ref("mergeCountText", mergeCount).Ref("mergeIntoText", mergeInto)
                .Ref("mergeButton", mergeButton).Ref("mergeLabel", UiPrefabs.LabelOf(mergeButton));
        }

        /// <summary>강화·합성 패널의 버튼 위에 왼쪽 정렬한 글자 한 칸을 놓는다. 자리가 모자라면 줄이고 말줄임한다.</summary>
        /// <param name="parent">부모.</param>
        /// <param name="name">오브젝트 이름.</param>
        /// <param name="style">글자 모양.</param>
        /// <param name="left">왼쪽 가장자리의 비율.</param>
        /// <param name="right">오른쪽 가장자리의 비율.</param>
        /// <param name="row">버튼 바로 위를 0으로 세는 줄.</param>
        /// <returns>글자.</returns>
        private static TMP_Text AddForgeText(Transform parent, string name, TextStyle style, float left, float right, int row)
        {
            TMP_Text text = UiPrefabs.AddText(parent, name, style, new Vector2(left, 0f), new Vector2(right, 0f));
            float bottom = ForgeInset + ForgeButtonHeight + ForgeTextGap + (row * ForgeTextPitch);
            text.rectTransform.offsetMin = new Vector2(24f, bottom);
            text.rectTransform.offsetMax = new Vector2(-8f, bottom + ForgeTextHeight);
            text.alignment = TextAlignmentOptions.MidlineLeft;
            text.overflowMode = TextOverflowModes.Ellipsis;
            UiFont.FitToRect(text);
            return text;
        }
    }
}
