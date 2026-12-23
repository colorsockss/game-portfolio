using PortfolioIdleRpg.Views;
using TMPro;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;
using Object = UnityEngine.Object;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// 스킬 화면의 프리팹(Remote/UI/SkillScreen, SkillSlot, SkillCell)을 테마, 부품, 팝업 명세로 만든다. 메인 화면의 스킬
    /// 버튼은 ScreenPrefabs가 만든다. 다시 실행하면 같은 경로를 덮어쓰므로 GUID와 fileID가 그대로다. 배치 모드에서는 다음을
    /// 쓴다.
    /// <code>
    /// Unity -batchmode -quit -projectPath client
    ///   -executeMethod PortfolioIdleRpg.Editor.SkillPrefabs.Build
    /// </code>
    /// </summary>
    public static class SkillPrefabs
    {
        /// <summary>슬롯 줄의 높이.</summary>
        private const float SlotHeight = 150f;

        /// <summary>목록 칸의 높이.</summary>
        private const float CellHeight = 176f;

        /// <summary>칸 왼쪽 아이콘 칸의 한 변.</summary>
        private const float TileSize = 144f;

        /// <summary>칸의 글자가 시작하는 자리(아이콘 칸 오른쪽).</summary>
        private const float TextLeft = 172f;

        /// <summary>칸 오른쪽 버튼 하나의 너비.</summary>
        private const float ButtonWidth = 208f;

        /// <summary>칸 오른쪽 버튼 사이의 간격.</summary>
        private const float ButtonGap = 12f;

        /// <summary>SkillSlot.prefab, SkillCell.prefab과 그것을 쓰는 SkillScreen.prefab을 만든다.</summary>
        [MenuItem("Tools/UI/Build Skill Prefabs")]
        public static void Build()
        {
            BuildScreen(BuildSlot(), BuildCell());
            AssetDatabase.SaveAssets();
            Debug.Log($"[UI] Built the skill prefabs in {UiPrefabs.Folder}");
        }

        /// <summary>
        /// 슬롯 줄의 칸 하나: 칸 전체가 고르는 버튼이다. 아이콘 위에 슬롯 이름, 아래에 스킬 이름과 레벨을 따로 표시한다.
        /// 고른 슬롯이면 밝은 띠가 둘레에 켜진다. ViewRefs 항목은 labelText, nameText, levelText, icon, tint,
        /// selectedMark, selectButton이다.
        /// </summary>
        /// <returns>저장한 프리팹.</returns>
        private static GameObject BuildSlot()
        {
            UiTheme theme = UiTheme.Load();
            return UiPrefabs.SaveView("SkillSlot", new[] { typeof(Image), typeof(Button) }, root =>
            {
                // 칸 전체가 누르는 자리라 투명한 바탕이 탭을 받는다.
                var background = root.GetComponent<Image>();
                background.color = Color.clear;
                var button = root.GetComponent<Button>();

                TMP_Text label = UiPrefabs.AddText(root.transform, "Label", TextStyle.InkLabel, Vector2.up, Vector2.one);
                label.rectTransform.offsetMin = new Vector2(125f, -40f);
                Image selected = UiPrefabs.AddImage(root.transform, "SelectedMark", theme.Highlight);
                selected.raycastTarget = false;
                const float compactTile = 100f;
                UiPrefabs.Place(selected, new Vector2(0f, 1f), new Vector2(0f, -35f), new Vector2(120f, 120f));
                Image tile = UiParts.AddFrame(root.transform, "Tile", theme.TileSprite, theme.Elements[0]);
                UiPrefabs.Place(tile, new Vector2(0f, 1f), new Vector2(10f, -45f), Vector2.one * compactTile);
                TintView tint = UiParts.AddTint(tile, theme.Elements);
                button.targetGraphic = tile;
                IconView icon = UiIcons.Add(tile.transform, "Icon", small: true);
                TMP_Text level = UiPrefabs.AddText(root.transform, "Level", TextStyle.InkLabel, Vector2.zero, Vector2.right);
                level.rectTransform.offsetMin = new Vector2(125f, 10f);
                level.rectTransform.offsetMax = new Vector2(0f, 55f);
                TMP_Text skillName = UiPrefabs.AddText(root.transform, "Name", TextStyle.InkLabel, Vector2.zero, Vector2.right);
                skillName.rectTransform.offsetMin = new Vector2(125f, 55f);
                skillName.rectTransform.offsetMax = new Vector2(0f, 110f);
                skillName.color = theme.Ink;
                skillName.overflowMode = TextOverflowModes.Ellipsis;
                UiFont.FitToRect(skillName);

                return new (string Name, Object Target)[]
                {
                    ("labelText", label), ("nameText", skillName), ("levelText", level),
                    ("icon", icon), ("tint", tint), ("selectedMark", selected.gameObject), ("selectButton", button)
                };
            });
        }

        /// <summary>
        /// 스킬 목록의 칸 프리팹(철제 줄). 왼쪽에 속성 색 아이콘 칸, 그 오른쪽에 이름과 레벨, 상태와 다음 비용, 오른쪽 끝에 동작
        /// 버튼(배우기·장착·해제가 같은 자리에 겹쳐 하나만 보임)과 레벨업 버튼이 있다.
        /// </summary>
        /// <returns>저장한 프리팹의 ViewRefs.</returns>
        private static ViewRefs BuildCell()
        {
            UiTheme theme = UiTheme.Load();
            return UiPrefabs.SaveView("SkillCell", new[] { typeof(Image), typeof(LayoutElement) }, root =>
            {
                ((RectTransform)root.transform).sizeDelta = new Vector2(0f, CellHeight);
                root.GetComponent<LayoutElement>().preferredHeight = CellHeight;

                var background = root.GetComponent<Image>();
                UiParts.Paint(background, theme.CellSprite, theme.Cell);

                Image tile = UiParts.AddFrame(background.transform, "Tile", theme.SlotSprite, theme.Elements[0]);
                UiPrefabs.Place(tile, new Vector2(0f, 0.5f), new Vector2(16f, 0f), new Vector2(TileSize, TileSize));
                TintView tint = UiParts.AddTint(tile, theme.Elements);
                IconView icon = UiIcons.Add(tile.transform, "Icon");
                // 글자는 아이콘과 두 버튼 사이의 너비를 함께 쓴다. 이름 뒤의 두 줄에는 레벨·상태와 비용을 둔다.
                float textRight = -((2f * ButtonWidth) + ButtonGap + 28f);
                TMP_Text skillName = UiPrefabs.AddText(background.transform, "Name", TextStyle.InkLabel, Vector2.up, Vector2.one);
                skillName.rectTransform.offsetMin = new Vector2(TextLeft, -72f);
                skillName.rectTransform.offsetMax = new Vector2(textRight, -20f);
                skillName.color = theme.Ink;
                skillName.alignment = TextAlignmentOptions.MidlineLeft;
                skillName.overflowMode = TextOverflowModes.Ellipsis;
                TMP_Text level = UiPrefabs.AddText(background.transform, "Level", TextStyle.InkSmall, Vector2.up, Vector2.up);
                level.rectTransform.offsetMin = new Vector2(TextLeft, -116f);
                level.rectTransform.offsetMax = new Vector2(TextLeft + 180f, -72f);
                level.alignment = TextAlignmentOptions.MidlineLeft;
                TMP_Text state = UiPrefabs.AddText(background.transform, "State", TextStyle.InkSmall, Vector2.up, Vector2.one);
                state.rectTransform.offsetMin = new Vector2(TextLeft + 184f, -116f);
                state.rectTransform.offsetMax = new Vector2(textRight, -72f);
                state.alignment = TextAlignmentOptions.MidlineRight;
                state.overflowMode = TextOverflowModes.Ellipsis;
                state.color = theme.GoodInk;
                TMP_Text cost = UiPrefabs.AddText(background.transform, "Cost", TextStyle.InkSmall, Vector2.up, Vector2.one);
                cost.rectTransform.offsetMin = new Vector2(TextLeft, -160f);
                cost.rectTransform.offsetMax = new Vector2(textRight, -116f);
                cost.alignment = TextAlignmentOptions.MidlineLeft;
                cost.overflowMode = TextOverflowModes.Ellipsis;
                cost.color = theme.Ink;

                // 오른쪽 끝이 레벨업, 그 왼쪽이 동작 버튼 자리다.
                Button levelUp = AddButton(background.transform, "LevelUpButton", ButtonStyle.Positive, 0);
                Button learn = AddButton(background.transform, "LearnButton", ButtonStyle.Positive, 1);
                Button equip = AddButton(background.transform, "EquipButton", ButtonStyle.Primary, 1);
                Button unequip = AddButton(background.transform, "UnequipButton", ButtonStyle.Secondary, 1);

                return new (string Name, Object Target)[]
                {
                    ("icon", icon), ("tint", tint), ("nameText", skillName), ("levelText", level), ("stateText", state),
                    ("costText", cost),
                    ("learnButton", learn), ("learnLabel", UiPrefabs.LabelOf(learn)),
                    ("equipButton", equip), ("equipLabel", UiPrefabs.LabelOf(equip)),
                    ("unequipButton", unequip), ("unequipLabel", UiPrefabs.LabelOf(unequip)),
                    ("levelUpButton", levelUp), ("levelUpLabel", UiPrefabs.LabelOf(levelUp))
                };
            }).GetComponent<ViewRefs>();
        }

        /// <summary>칸의 오른쪽 끝에서 <paramref name="column"/>번째 자리에 버튼을 둔다.</summary>
        /// <param name="parent">칸.</param>
        /// <param name="name">오브젝트 이름.</param>
        /// <param name="style">버튼 종류.</param>
        /// <param name="column">오른쪽 끝에서 몇째 자리인지(0부터).</param>
        /// <returns>만든 버튼.</returns>
        private static Button AddButton(Transform parent, string name, ButtonStyle style, int column)
        {
            Button button = UiParts.AddButton(parent, name, style);
            float x = -16f - (column * (ButtonWidth + ButtonGap));
            UiPrefabs.Place(button, new Vector2(1f, 0.5f), new Vector2(x, 0f), new Vector2(ButtonWidth, 112f));
            UiTheme theme = UiTheme.Load();
            TMP_Text label = UiPrefabs.LabelOf(button);
            theme.ApplyFont(label, theme.LabelSize);
            label.color = theme.Text;
            label.rectTransform.offsetMin = new Vector2(12f, 16f);
            label.rectTransform.offsetMax = new Vector2(-12f, 0f);
            return button;
        }

        /// <summary>메인 화면 아래 탭 위의 판(제목, 슬롯 줄, 스킬 목록)을 만든다.</summary>
        /// <param name="slot">슬롯 줄의 칸 프리팹. 꺼 둔 틀로 넣는다.</param>
        /// <param name="cell">스킬 목록의 칸 프리팹.</param>
        private static void BuildScreen(GameObject slot, ViewRefs cell) =>
            UiSpec.Sheet("SkillScreen")
                .Header()
                .Row("slots", slot, SlotHeight)
                .List("skills", cell)
                .Save();
    }
}
