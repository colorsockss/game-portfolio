using TMPro;
using UnityEditor;
using UnityEngine;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// 환생 화면의 프리팹(Remote/UI/RebirthScreen)을 테마, 부품, 팝업 명세로 만든다. 메인 화면의 환생 버튼은
    /// ScreenPrefabs가 만든다. 다시 실행하면 같은 경로를 덮어쓰므로 GUID와 fileID가 그대로다. 배치 모드에서는 다음을 쓴다.
    /// <code>
    /// Unity -batchmode -quit -projectPath client
    ///   -executeMethod PortfolioIdleRpg.Editor.RebirthPrefabs.Build
    /// </code>
    /// </summary>
    public static class RebirthPrefabs
    {
        /// <summary>RebirthScreen.prefab을 만든다.</summary>
        [MenuItem("Tools/UI/Build Rebirth Prefabs")]
        public static void Build()
        {
            BuildScreen();
            AssetDatabase.SaveAssets();
            Debug.Log($"[UI] Built the rebirth prefab in {UiPrefabs.Folder}");
        }

        /// <summary>
        /// 위에서부터 환생 횟수, 지금 배율, 받을 것(여러 줄)을 쌓고, 아래쪽에 환생 버튼과 그 위의 "남는 것" 문구를 두며, 그
        /// 사이를 처음으로 돌아가는 것의 목록(여러 줄 본문)이 채우는 아래 판이다.
        /// </summary>
        private static void BuildScreen()
        {
            UiTheme theme = UiTheme.Load();
            UiSpec spec = UiSpec.Sheet("RebirthScreen")
                .Header()
                .Text("countText", TextStyle.InkSmall, 40f, gap: 10f, configure: text =>
                {
                    text.rectTransform.anchorMax = new Vector2(0.5f, 1f);
                    text.alignment = TextAlignmentOptions.MidlineRight;
                })
                .Text("gainText", TextStyle.InkSmall, 90f, gap: 0f,
                    configure: text =>
                    {
                        text.textWrappingMode = TextWrappingModes.Normal;
                        text.lineSpacing = -10f;
                        UiFont.FitToRect(text);
                    })
                .Footer(80f, ("rebirth", ButtonStyle.Danger, 640f));
            TMP_Text rate = UiPrefabs.AddText(
                spec.Panel, "Rate", TextStyle.InkSmall, new Vector2(0.5f, 1f), Vector2.one);
            rate.rectTransform.offsetMin = new Vector2(10f, -theme.HeaderHeight - 50f);
            rate.rectTransform.offsetMax = new Vector2(-theme.Padding, -theme.HeaderHeight - 10f);
            rate.alignment = TextAlignmentOptions.MidlineLeft;
            rate.color = theme.GoldInk;
            float buttonGap = 2f * theme.Spacing;
            spec.Ref("rateText", rate).Dock("keeps", 90f + buttonGap, dock => AddKeeps(spec, dock, buttonGap))
                .Body("resetsText", TextStyle.InkSmall, TextAlignmentOptions.Center, text =>
                {
                    // 되돌아가는 것을 한 칸에 묶어 위아래 안내와 나눈다.
                    RectTransform cell = UiParts.AddFrame(spec.Panel, "ResetsCell", theme.CellSprite, theme.Cell).rectTransform;
                    UiPrefabs.Stretch(cell, text.rectTransform.offsetMin, text.rectTransform.offsetMax);
                    cell.SetSiblingIndex(text.transform.GetSiblingIndex());
                    text.paragraphSpacing = -12f;
                    UiFont.FitToRect(text);
                })
                .Save();
        }

        /// <summary>환생 버튼 위에 남는 것(스킬, 장비, 재료)과 배율이 곱해지는 곳을 적는다.</summary>
        /// <param name="spec">항목을 더할 명세.</param>
        /// <param name="dock">채울 판.</param>
        /// <param name="buttonGap">안내와 버튼 사이에 더할 높이.</param>
        private static void AddKeeps(UiSpec spec, RectTransform dock, float buttonGap)
        {
            TMP_Text keeps = UiPrefabs.AddText(dock, "Keeps", TextStyle.InkSmall, Vector2.zero, Vector2.one);
            keeps.rectTransform.offsetMin = Vector2.up * buttonGap;
            keeps.textWrappingMode = TextWrappingModes.Normal;
            keeps.lineSpacing = -10f;
            UiFont.FitToRect(keeps);
            spec.Ref("keepsLabel", keeps);
        }
    }
}
