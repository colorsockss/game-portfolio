using PortfolioIdleRpg.Views;
using TMPro;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;
using Object = UnityEngine.Object;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// 공용 위젯의 프리팹(Remote/UI/CurrencySlot, CurrencyBar, RewardPopup, Toast, Loading)과 앱에 드는 부트의
    /// 패치 화면(Resources/UI/TransitionScreen, NoticePopup, ConfirmPopup)을 테마와 부품으로 만든다. 고정 글자는 비워 ViewRefs 항목(…Label)으로 내놓는다(TypeScript가
    /// 지금 언어로 채운다). 다시 실행하면 같은 경로를 덮어쓰므로 GUID와 fileID가 그대로다. 배치 모드에서는 다음을 쓴다.
    /// <code>
    /// Unity -batchmode -quit -projectPath client
    ///   -executeMethod PortfolioIdleRpg.Editor.WidgetPrefabs.Build
    /// </code>
    /// </summary>
    public static class WidgetPrefabs
    {
        /// <summary>재화 칸의 너비.</summary>
        private const float SlotWidth = 328f;

        /// <summary>재화 칸의 높이. 아이콘이 이만한 정사각형이다.</summary>
        private const float SlotHeight = 84f;

        /// <summary>위젯 프리팹을 모두 만든다.</summary>
        [MenuItem("Tools/UI/Build Widget Prefabs")]
        public static void Build()
        {
            UiTheme theme = UiTheme.Load();
            BuildCurrencyBar(BuildCurrencySlot(theme), theme);
            BuildConfirmPopup();
            BuildNoticePopup();
            BuildRewardPopup(theme);
            BuildToast(theme);
            BuildLoading(theme);
            BuildTransitionScreen(theme);
            AssetDatabase.SaveAssets();
            Debug.Log($"[UI] Built the widget prefabs in {UiPrefabs.Folder}");
        }

        /// <summary>
        /// 재화 바의 한 칸(어두운 알약, 왼쪽에 걸친 아이콘이나 이름표, 굴러가는 수량)을 만든다. 재화 바의 ViewList가 이것을 틀로
        /// 복제한다.
        /// </summary>
        /// <param name="theme">테마.</param>
        /// <returns>저장한 프리팹.</returns>
        private static GameObject BuildCurrencySlot(UiTheme theme)
        {
            return UiPrefabs.SaveView("CurrencySlot", new[] { typeof(LayoutElement) }, root =>
            {
                ((RectTransform)root.transform).sizeDelta = new Vector2(SlotWidth, SlotHeight);
                var element = root.GetComponent<LayoutElement>();
                element.preferredWidth = SlotWidth;
                element.preferredHeight = SlotHeight;

                // 알약은 칸의 위아래를 조금 비워 아이콘이 알약 밖으로 걸친다.
                Image pill = UiParts.AddFrame(root.transform, "Pill", theme.PillSprite, theme.Pill);
                UiPrefabs.Stretch(pill.rectTransform, new Vector2(20f, 0f), Vector2.zero);
                TMP_Text label = UiPrefabs.AddText(root.transform, "Name", TextStyle.Small, Vector2.zero, Vector2.up);
                label.rectTransform.offsetMin = new Vector2(36f, 0f);
                label.rectTransform.offsetMax = new Vector2(130f, 0f);
                label.alignment = TextAlignmentOptions.MidlineLeft;
                // 재화 바는 이름 대신 아이콘을, 장비의 능력치 칸은 아이콘 없이 이름을 보인다(같은 자리).
                IconView icon = UiIcons.Add(root.transform, "Icon", small: true);
                UiPrefabs.Place(icon, new Vector2(0f, 0.5f), new Vector2(8f, 2f), UiIcons.s_smallRect);

                TMP_Text amount = UiPrefabs.AddText(root.transform, "Amount", theme.LabelSize, Vector2.zero, Vector2.one);
                amount.rectTransform.offsetMin = new Vector2(110f, 0f);
                amount.rectTransform.offsetMax = new Vector2(-30f, 0f);
                amount.text = "0";
                amount.color = theme.Gold;
                amount.alignment = TextAlignmentOptions.MidlineRight;
                var rolling = amount.gameObject.AddComponent<RollingText>();
                Fields.Wire(rolling, ("_label", amount));

                return new (string Name, Object Target)[]
                {
                    ("nameText", label), ("icon", icon), ("amountText", rolling)
                };
            });
        }

        /// <summary>
        /// 재화마다 칸 하나를 오른쪽부터 가로로 늘어놓는 재화 바를 만든다. 다른 화면에 중첩해 쓰고, 피벗이 오른쪽이라
        /// 재화가 늘면 왼쪽으로 넓어진다.
        /// </summary>
        /// <param name="slot">칸 프리팹. 꺼 둔 틀로 넣는다.</param>
        /// <param name="theme">테마.</param>
        /// <returns>저장한 프리팹.</returns>
        private static GameObject BuildCurrencyBar(GameObject slot, UiTheme theme)
        {
            return UiPrefabs.SaveView("CurrencyBar", new[] { typeof(HorizontalLayoutGroup), typeof(ContentSizeFitter), typeof(ViewList) }, root =>
            {
                UiPrefabs.Place(root.transform, new Vector2(1f, 0.5f), Vector2.zero, new Vector2(SlotWidth, SlotHeight));
                var layout = root.GetComponent<HorizontalLayoutGroup>();
                layout.spacing = theme.Spacing;
                layout.childAlignment = TextAnchor.MiddleRight;
                layout.childControlWidth = true;
                layout.childControlHeight = true;
                layout.childForceExpandWidth = false;
                layout.childForceExpandHeight = true;
                root.GetComponent<ContentSizeFitter>().horizontalFit = ContentSizeFitter.FitMode.PreferredSize;

                ViewList list = UiPrefabs.SetTemplate(root.GetComponent<ViewList>(), slot);

                return new (string Name, Object Target)[]
                {
                    ("currencies", list)
                };
            });
        }

        /// <summary>
        /// 묻는 말과 취소·확인 버튼을 가진 팝업을 만든다. 부트가 새 앱의 설치 페이지를 열지 물을 때도 쓰므로 앱에 든다.
        /// </summary>
        private static void BuildConfirmPopup() =>
            UiSpec.Popup("ConfirmPopup", 840f, 520f)
                .Footer(120f, ("cancel", ButtonStyle.Secondary, 340f), ("ok", ButtonStyle.Positive, 340f))
                .Body("messageText", TextStyle.Ink, TextAlignmentOptions.Center)
                .Save(inApp: true);

        /// <summary>
        /// 알리는 말과 가운데의 확인 버튼 하나를 가진 팝업을 만든다. 부트가 패치를 받지 못했을 때 다시 시도를 기다리는 데
        /// 쓰므로 앱에 든다.
        /// </summary>
        private static void BuildNoticePopup() =>
            UiSpec.Popup("NoticePopup", 840f, 520f)
                .Footer(120f, ("ok", ButtonStyle.Positive, 360f))
                .Body("messageText", TextStyle.Ink, TextAlignmentOptions.Center)
                .Save(inApp: true);

        /// <summary>제목, 모은 시간, 오른 레벨, 받은 아이템 줄과 받기 버튼을 가진 보상 팝업을 만든다.</summary>
        /// <param name="theme">테마.</param>
        private static void BuildRewardPopup(UiTheme theme)
        {
            UiSpec spec = UiSpec.Popup("RewardPopup", UiTheme.RewardWidth, 0f);
            var layout = spec.Panel.gameObject.AddComponent<VerticalLayoutGroup>();
            int padding = Mathf.RoundToInt(theme.Padding);
            layout.padding = new RectOffset(padding, padding, 2 * padding, 2 * padding);
            layout.spacing = 2f * theme.Spacing;
            layout.childAlignment = TextAnchor.MiddleCenter;
            layout.childControlWidth = true;
            layout.childControlHeight = true;
            layout.childForceExpandWidth = false;
            layout.childForceExpandHeight = false;
            spec.Panel.gameObject.AddComponent<ContentSizeFitter>().verticalFit = ContentSizeFitter.FitMode.PreferredSize;

            TMP_Text title = AddRewardText(spec.Panel, "TitleLabel", TextStyle.Title);
            TMP_Text duration = AddRewardText(spec.Panel, "DurationText", TextStyle.InkLabel);
            TMP_Text level = AddRewardText(spec.Panel, "LevelText", TextStyle.Ink);
            theme.ApplyFont(level, theme.TitleSize, ink: true);
            level.color = theme.GoodInk;
            TMP_Text items = AddRewardText(spec.Panel, "ItemsText", TextStyle.Ink);
            items.textWrappingMode = TextWrappingModes.Normal;

            Button button = UiParts.AddButton(spec.Panel, "OkButton", ButtonStyle.Positive);
            var buttonSize = button.gameObject.AddComponent<LayoutElement>();
            buttonSize.preferredWidth = UiTheme.s_rewardButtonSize.x;
            buttonSize.preferredHeight = UiTheme.s_rewardButtonSize.y;
            spec.Ref("titleLabel", title).Ref("durationText", duration).Ref("levelText", level)
                .Ref("itemsText", items).Ref("okButton", button).Ref("okLabel", UiPrefabs.LabelOf(button)).Save();
        }

        /// <summary>줄의 너비를 먼저 정하고, 실제 글자와 줄바꿈을 재서 높이를 구한다.</summary>
        private static TMP_Text AddRewardText(Transform panel, string name, TextStyle style)
        {
            TMP_Text text = UiPrefabs.AddText(panel, name, style, Vector2.zero, Vector2.one);
            text.gameObject.AddComponent<LayoutElement>().flexibleWidth = 1f;
            return text;
        }

        /// <summary>
        /// 아래 패널 바로 위에 뜨는 토스트를 만든다. 처음에는 투명하고 탭을 받지 않아서, 앱 내내 열어 두어도 아래
        /// 화면을 가리지 않는다.
        /// </summary>
        /// <param name="theme">테마.</param>
        private static void BuildToast(UiTheme theme)
        {
            UiPrefabs.SaveView("Toast", new[] { typeof(CanvasGroup), typeof(Image), typeof(Toast) }, root =>
            {
                UiPrefabs.Place(
                    root.transform, new Vector2(0.5f, 0.45f), Vector2.zero, new Vector2(900f, 130f));
                var group = root.GetComponent<CanvasGroup>();
                group.alpha = 0f;
                group.blocksRaycasts = false;
                group.interactable = false;
                var background = root.GetComponent<Image>();
                UiParts.Paint(background, theme.PillSprite, theme.Pill);
                background.raycastTarget = false;

                TMP_Text label = UiPrefabs.AddText(root.transform, "Text", TextStyle.Body, Vector2.zero, Vector2.one);
                label.rectTransform.offsetMin = new Vector2(theme.Padding, 0f);
                label.rectTransform.offsetMax = new Vector2(-theme.Padding, 0f);
                label.textWrappingMode = TextWrappingModes.Normal;

                var toast = root.GetComponent<Toast>();
                Fields.Wire(toast, ("_group", group), ("_label", label));

                return new (string Name, Object Target)[]
                {
                    ("toast", toast)
                };
            });
        }

        /// <summary>
        /// 메인 화면의 스테이지 막대 바로 아래에 뜨는 로딩 표시(도는 금빛 고리 아이콘 ui_spinner와 문구)를 만든다. 스테이지 이름과
        /// 화살표를 가리지 않는다. 그동안의 탭은 UI 캔버스의 차단막이 막으므로
        /// 탭을 받지 않는다.
        /// </summary>
        /// <param name="theme">테마.</param>
        private static void BuildLoading(UiTheme theme)
        {
            UiPrefabs.SaveView("Loading", new[] { typeof(Image) }, root =>
            {
                UiPrefabs.Place(
                    root.transform, new Vector2(0.5f, 1f),
                    new Vector2(0f, -(ScreenPrefabs.HudHeight + ScreenPrefabs.StageBarHeight + 16f)), new Vector2(720f, 120f));
                var background = root.GetComponent<Image>();
                UiParts.Paint(background, theme.PillSprite, theme.Pill);
                background.raycastTarget = false;

                Image spinner = UiIcons.AddFixed(root.transform, "Spinner", UiIcons.Get("ui_spinner", small: true));
                UiPrefabs.Place(spinner, new Vector2(0f, 0.5f), new Vector2(60f, 2f), UiIcons.s_smallRect);
                // 가운데를 축으로 돈다.
                spinner.rectTransform.pivot = new Vector2(0.5f, 0.5f);
                UiParts.AddPixelSpin(spinner, "LoadingSpinner", 0.25f);

                TMP_Text message = UiPrefabs.AddText(root.transform, "Message", TextStyle.Body, Vector2.zero, Vector2.one);
                message.rectTransform.offsetMin = new Vector2(124f, 0f);
                message.rectTransform.offsetMax = new Vector2(-theme.Padding, 0f);
                message.alignment = TextAlignmentOptions.Left;
                message.textWrappingMode = TextWrappingModes.Normal;

                return new (string Name, Object Target)[]
                {
                    ("messageText", message)
                };
            });
        }

        /// <summary>
        /// 화면 전체를 가리는 전환 화면(바탕, 가운데 문구, 그 아래 업데이트 진행 막대)을 만든다. 앱이 가린 채로 시작하므로
        /// 처음에는 불투명하다. 탭은 받지 않고, 가린 동안의 입력은 UI 캔버스의 차단막이 막는다. 진행 막대는 꺼 두고
        /// 업데이트를 받는 동안만 TypeScript가 켠다.
        /// </summary>
        /// <param name="theme">테마.</param>
        private static void BuildTransitionScreen(UiTheme theme)
        {
            // 부트의 패치 화면이라 앱에 든다.
            UiPrefabs.SaveView("TransitionScreen", new[] { typeof(CanvasGroup), typeof(Image), typeof(Fade) }, root =>
            {
                UiPrefabs.Bleed((RectTransform)root.transform);
                var group = root.GetComponent<CanvasGroup>();
                group.alpha = 1f;
                group.blocksRaycasts = false;
                group.interactable = false;
                var background = root.GetComponent<Image>();
                background.color = theme.Backdrop;
                background.raycastTarget = false;

                TMP_Text message = UiPrefabs.AddText(root.transform, "Message", TextStyle.Label, Vector2.zero, Vector2.one);
                theme.ApplyFont(message, theme.BodySize);
                UiPrefabs.Place(message, new Vector2(0.5f, 0.5f), new Vector2(0f, 40f), new Vector2(900f, 160f));
                message.textWrappingMode = TextWrappingModes.Normal;

                (Image track, Image fill) = UiParts.AddGauge(root.transform, "ProgressBar");
                UiPrefabs.Place(track, new Vector2(0.5f, 0.5f), new Vector2(0f, -80f), new Vector2(720f, 40f));
                track.gameObject.SetActive(false);

                var fade = root.GetComponent<Fade>();
                Fields.Wire(fade, ("_group", group));

                return new (string Name, Object Target)[]
                {
                    ("fade", fade), ("messageText", message), ("progressBar", track.gameObject), ("progressFill", fill)
                };
            }, inApp: true);
        }
    }
}
