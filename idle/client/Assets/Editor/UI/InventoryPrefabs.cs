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
    /// 가방 화면의 프리팹(Remote/UI/InventoryScreen, InventoryCell)을 코드로 만든다. 다시 실행하면 같은
    /// 경로의 프리팹을 덮어쓰므로 GUID와 참조가 그대로다. 배치 모드에서는 다음을 쓴다.
    /// <code>
    /// Unity -batchmode -quit -projectPath client
    ///   -executeMethod PortfolioIdleRpg.Editor.InventoryPrefabs.Build
    /// </code>
    /// </summary>
    public static class InventoryPrefabs
    {
        /// <summary>그리드의 열 수.</summary>
        private const int Columns = 4;

        /// <summary>영문 이름도 넣을 수 있는 그리드 칸의 너비.</summary>
        private const float CellWidth = 210f;

        /// <summary>칸(등급 칸)의 한 변.</summary>
        private const float SlotSize = 140f;

        /// <summary>칸 아래 이름 줄의 높이.</summary>
        private const float NameHeight = 80f;

        /// <summary>아이콘 아래 수량 줄의 높이.</summary>
        private const float AmountHeight = 40f;

        /// <summary>가방 한 칸의 크기.</summary>
        private static readonly Vector2 s_cellSize = new Vector2(CellWidth, SlotSize + NameHeight + AmountHeight);

        /// <summary>InventoryCell.prefab을 만든 뒤 그것을 쓰는 InventoryScreen.prefab을 만든다.</summary>
        [MenuItem("Tools/UI/Build Inventory Prefabs")]
        public static void Build()
        {
            ViewRefs cell = BuildCell();
            BuildScreen(cell);
            AssetDatabase.SaveAssets();
            Debug.Log($"[UI] Built the inventory prefabs in {UiPrefabs.Folder}");
        }

        /// <summary>
        /// 그리드의 칸 프리팹을 만든다. 등급 색 칸에 아이콘을 놓고 그 아래에 수량과 이름을 쌓는다. ViewRefs 항목은 아이콘,
        /// 이름, 수량, 칸의 등급 색(tint)이다.
        /// </summary>
        /// <returns>저장한 프리팹의 ViewRefs.</returns>
        private static ViewRefs BuildCell()
        {
            UiTheme theme = UiTheme.Load();
            return UiPrefabs.SaveView("InventoryCell", Type.EmptyTypes, root =>
            {
                ((RectTransform)root.transform).sizeDelta = s_cellSize;
                Image tile = UiParts.AddFrame(root.transform, "Tile", theme.SlotSprite, theme.Grades[0]);
                UiPrefabs.Place(tile, new Vector2(0.5f, 1f), Vector2.zero, new Vector2(SlotSize, SlotSize));
                TintView tint = UiParts.AddTint(tile, theme.Grades);
                IconView icon = UiIcons.Add(tile.transform, "Icon");
                TMP_Text amount = UiPrefabs.AddText(root.transform, "Amount", TextStyle.InkLabel, Vector2.zero, Vector2.right);
                amount.rectTransform.offsetMin = new Vector2(0f, NameHeight);
                amount.rectTransform.offsetMax = new Vector2(0f, NameHeight + AmountHeight - 4f);
                amount.color = theme.Ink;
                // 장비 그림이 생기기 전에는 같은 슬롯의 장비가 같은 아이콘이라 이름이 가른다.
                TMP_Text itemName = UiPrefabs.AddText(root.transform, "Name", TextStyle.InkLabel, Vector2.zero, Vector2.right);
                itemName.rectTransform.offsetMax = new Vector2(0f, NameHeight);
                itemName.alignment = TextAlignmentOptions.Top;
                itemName.textWrappingMode = TextWrappingModes.Normal;
                itemName.overflowMode = TextOverflowModes.Ellipsis;

                return new (string Name, Object Target)[]
                {
                    ("icon", icon), ("nameText", itemName), ("amountText", amount), ("tint", tint)
                };
            }).GetComponent<ViewRefs>();
        }

        /// <summary>
        /// 메인 화면 아래 탭 위의 판(제목, 탭 막대, 그리드)을 만든다.
        /// </summary>
        /// <param name="cell">그리드의 칸 프리팹.</param>
        private static void BuildScreen(ViewRefs cell) =>
            UiSpec.Sheet("InventoryScreen")
                .Header()
                .Tabs("tabs")
                .Grid("items", cell, s_cellSize, Columns)
                .Save();
    }
}
