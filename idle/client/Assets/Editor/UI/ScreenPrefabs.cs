using System.Collections.Generic;
using System.Linq;
using PortfolioIdleRpg.Views;
using TMPro;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;
using Object = UnityEngine.Object;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// 화면 레이어의 두 화면(Remote/UI/MainScreen, LoginScreen)과 메인 화면 스킬 바·장착 현황의 칸(SkillBarSlot, LoadoutSlot)을 테마와 부품으로
    /// 처음부터 만든다. 메인 화면은 위에서부터 HUD(레벨, 이름, 경험치, 재화, 설정), 스테이지 막대(이름과 화살표, 웨이브 진행과
    /// 보스 해골 버튼), 그 아래로 비치는 전투, 아래쪽의 영웅 띠(HP, 공격, 치명, 장착 스킬과 재사용 대기), 어두운 아래 영역과
    /// 장착 현황 판, 아래 탭(강화, 스킬, 장비, 가방, 환생)이다. 탭을 누르면 그 화면이 아래 탭 위의 판(UiSpec.Sheet)으로 열리고,
    /// 영웅 띠의 위는 세이프 에어리어의 세로 가운데에 붙고, 아래 탭까지 열린 판이 채운다. 로그인 화면은 초원 풍경, 제목,
    /// 영웅, 로그인 카드로 이뤄진다. 바탕과 띠는
    /// 세이프 에어리어 밖까지 늘이고, 고정 글자는 비워 ViewRefs 항목(…Label)으로 내놓는다. 재화 바를 품으므로 위젯 빌더
    /// 다음에 돈다. 배치 모드에서는 다음을 쓴다.
    /// <code>
    /// Unity -batchmode -quit -projectPath client
    ///   -executeMethod PortfolioIdleRpg.Editor.ScreenPrefabs.Build
    /// </code>
    /// </summary>
    public static class ScreenPrefabs
    {
        /// <summary>위쪽 HUD의 높이.</summary>
        internal const float HudHeight = 150f;

        /// <summary>
        /// HUD 아래 스테이지 막대(이름과 화살표, 웨이브 진행, 보스 해골)의 높이. 전투 띠(BattleFrame)의 천장이 그 아래
        /// 가장자리다.
        /// </summary>
        internal const float StageBarHeight = 160f;

        /// <summary>아래 탭 막대의 높이. 아래 판은 이 위에 붙는다(UiSpec.Sheet).</summary>
        internal const float NavHeight = 170f;

        /// <summary>영웅 띠와 아래 판이 공유하는 세로 가운데 앵커.</summary>
        internal const float StripAnchor = 0.5f;

        /// <summary>영웅 띠의 높이.</summary>
        internal const float StripHeight = 110f;

        /// <summary>장착 현황 판 칸(등급·속성 색 칸)의 한 변.</summary>
        private const float LoadoutSize = 190f;

        /// <summary>장착 현황 판 칸 아래 이름 줄의 높이.</summary>
        private const float LoadoutNameHeight = 40f;

        /// <summary>장착 현황 판 줄의 이름표 높이와 칸을 포함한 줄 전체 높이.</summary>
        private const float LoadoutLabelHeight = 40f;
        private const float LoadoutSlotHeight = LoadoutSize + UiTheme.LoadoutLevelHeight + LoadoutNameHeight;
        private const float LoadoutRowHeight = LoadoutLabelHeight + LoadoutSlotHeight;

        /// <summary>영웅 띠의 아이콘이 수치 칩에 걸치는 너비. 수치는 그 오른쪽에 놓는다.</summary>
        private const float MetricIconOverlap = 30f;

        /// <summary>스킬 바 칸의 한 변.</summary>
        private const float SkillSize = 100f;

        /// <summary>스테이지 화살표의 누르는 칸.</summary>
        private static readonly Vector2 s_arrowButtonSize = new Vector2(100f, 80f);

        /// <summary>오른쪽 위 설정 버튼(아이콘만)의 한 변.</summary>
        private const float SettingsButtonSize = UiIcons.MainSize;

        /// <summary>설정 버튼과 오른쪽 가장자리 사이의 틈.</summary>
        private const float SettingsButtonInset = 10f;

        /// <summary>설정 버튼이 오른쪽 가장자리에서 차지하는 너비.</summary>
        private const float SettingsButtonReach = SettingsButtonInset + SettingsButtonSize;

        /// <summary>아래 탭의 순서: 오브젝트 이름의 앞과 항목 이름(TS의 MainTab)의 앞이자 아이콘 이름의 뒤.</summary>
        private static readonly (string Object, string Name)[] s_tabs =
        {
            ("Upgrade", "upgrade"), ("Skills", "skills"), ("Equipment", "equipment"),
            ("Inventory", "inventory"), ("Rebirth", "rebirth"),
        };

        /// <summary>스킬 바의 칸, 메인 화면, 로그인 화면을 만든다.</summary>
        [MenuItem("Tools/UI/Build Screen Prefabs")]
        public static void Build()
        {
            UiTheme theme = UiTheme.Load();
            BuildMainScreen(theme, BuildSkillBarSlot(theme), BuildLoadoutSlot(theme));
            BuildLoginScreen(theme);
            AssetDatabase.SaveAssets();
            Debug.Log($"[UI] Built the main and login screens in {UiPrefabs.Folder}");
        }

        /// <summary>현재 초원과 영웅 그림으로 로그인 프리팹만 다시 만든다.</summary>
        [MenuItem("Tools/UI/Build Login Screen Prefab")]
        public static void BuildLogin()
        {
            BuildLoginScreen(UiTheme.Load());
            AssetDatabase.SaveAssets();
            Debug.Log($"[UI] Built the login screen in {UiPrefabs.Folder}");
        }

        /// <summary>
        /// 스킬 바의 칸 하나: 속성 색 칸 안의 아이콘과, 그 위를 시계처럼 덮는 재사용 대기(어두운 Filled 이미지)와 남은 초.
        /// ViewRefs 항목은 icon, tint, cooldownFill, cooldownText이다.
        /// </summary>
        /// <param name="theme">테마.</param>
        /// <returns>저장한 프리팹.</returns>
        private static GameObject BuildSkillBarSlot(UiTheme theme)
        {
            return UiPrefabs.SaveView("SkillBarSlot", new[] { typeof(LayoutElement) }, root =>
            {
                ((RectTransform)root.transform).sizeDelta = new Vector2(SkillSize, SkillSize);
                var element = root.GetComponent<LayoutElement>();
                element.preferredWidth = SkillSize;
                element.preferredHeight = SkillSize;
                Image tile = UiParts.AddFrame(root.transform, "Tile", theme.SlotSprite, theme.Elements[0]);
                UiPrefabs.Stretch(tile.rectTransform, Vector2.zero, Vector2.zero);
                TintView tint = UiParts.AddTint(tile, theme.Elements);
                IconView icon = UiIcons.Add(tile.transform, "Icon", small: true);
                // 재사용 대기: 남은 비율만큼 위에서부터 시계 방향으로 덮인다.
                Image cooldown = UiPrefabs.AddImage(tile.transform, "Cooldown", theme.Cooldown);
                cooldown.raycastTarget = false;
                cooldown.material = null;
                cooldown.sprite = theme.TileSprite;
                cooldown.type = Image.Type.Filled;
                cooldown.fillMethod = Image.FillMethod.Radial360;
                cooldown.fillOrigin = (int)Image.Origin360.Top;
                cooldown.fillClockwise = false;
                cooldown.fillAmount = 0f;
                UiPrefabs.Stretch(cooldown.rectTransform, new Vector2(8f, 8f), new Vector2(-8f, -8f));
                TMP_Text seconds = UiPrefabs.AddText(tile.transform, "Seconds", theme.LabelSize, Vector2.zero, Vector2.one);
                // 밝은 아이콘 위에서도 읽히도록 글자를 외곽선으로 두른다.
                UiFont.Apply(seconds, theme.LabelSize, UiFont.GetLoginOutline());

                return new (string Name, Object Target)[]
                {
                    ("icon", icon), ("tint", tint), ("cooldownFill", cooldown),
                    ("cooldownText", seconds)
                };
            });
        }

        /// <summary>
        /// 장착 현황 판의 칸 하나(LoadoutSlot). 등급·속성 색 칸 안에 아이콘을 두고 아래에 이름과 단계를 표시한다.
        /// 아이콘 칸을 누르면 해당 메뉴가 열린다. ViewRefs 항목은 tint, icon, levelText, nameText, openButton이다.
        /// </summary>
        /// <param name="theme">테마.</param>
        /// <returns>저장한 프리팹.</returns>
        private static GameObject BuildLoadoutSlot(UiTheme theme)
        {
            return UiPrefabs.SaveView("LoadoutSlot", new[] { typeof(LayoutElement) }, root =>
            {
                ((RectTransform)root.transform).sizeDelta = new Vector2(LoadoutSize, LoadoutSlotHeight);
                var element = root.GetComponent<LayoutElement>();
                element.preferredWidth = LoadoutSize;
                element.preferredHeight = LoadoutSlotHeight;
                Image tile = UiParts.AddFrame(root.transform, "Tile", theme.TileSprite, theme.Grades[0]);
                UiPrefabs.Place(tile, new Vector2(0.5f, 1f), Vector2.zero, new Vector2(LoadoutSize, LoadoutSize));
                tile.raycastTarget = true;
                TintView tint = UiParts.AddTint(tile, theme.Grades);
                var button = tile.gameObject.AddComponent<Button>();
                button.targetGraphic = tile;
                button.colors = theme.ButtonColors;
                IconView icon = UiIcons.Add(tile.transform, "Icon");
                TMP_Text level = UiPrefabs.AddText(root.transform, "Level", TextStyle.InkSmall, Vector2.zero, Vector2.right);
                level.rectTransform.offsetMin = new Vector2(0f, LoadoutNameHeight);
                level.rectTransform.offsetMax = new Vector2(0f, LoadoutNameHeight + UiTheme.LoadoutLevelHeight);
                TMP_Text name = UiPrefabs.AddText(root.transform, "Name", TextStyle.InkSmall, Vector2.zero, Vector2.right);
                name.rectTransform.offsetMax = new Vector2(0f, LoadoutNameHeight);
                name.color = theme.Ink;
                name.overflowMode = TextOverflowModes.Ellipsis;

                return new (string Name, Object Target)[]
                {
                    ("tint", tint), ("icon", icon), ("levelText", level), ("nameText", name),
                    ("openButton", button)
                };
            });
        }

        /// <summary>메인 화면을 만든다. 전투 월드가 뒤에 비치도록 루트 바탕은 투명하다.</summary>
        /// <param name="theme">테마.</param>
        /// <param name="skillSlot">스킬 바의 칸 프리팹. 꺼 둔 틀로 넣는다.</param>
        /// <param name="loadoutSlot">장착 현황 판의 칸 프리팹. 꺼 둔 틀로 넣는다.</param>
        private static void BuildMainScreen(UiTheme theme, GameObject skillSlot, GameObject loadoutSlot)
        {
            UiPrefabs.SaveView("MainScreen", new[] { typeof(Image) }, root =>
            {
                UiPrefabs.Stretch((RectTransform)root.transform, Vector2.zero, Vector2.zero);
                root.GetComponent<Image>().color = Color.clear;
                var refs = new List<(string Name, Object Target)>();
                DockView strip = AddStripDock(root.transform, theme);
                refs.Add(("heroStrip", strip));
                refs.AddRange(AddHomePanel(root.transform, theme, loadoutSlot));
                refs.AddRange(AddHud(root.transform, theme));
                refs.AddRange(AddStageBar(root.transform, theme));
                refs.AddRange(AddStrip(strip.transform, theme, skillSlot));
                refs.AddRange(AddNav(root.transform, theme));
                AddBattleFrame(root, strip);

                return refs;
            });
        }

        /// <summary>
        /// 전투 띠(BattleFrame)를 루트에 둔다. 천장은 스테이지 막대 자리의 빈 칸(StageBarArea)이고 바닥은 영웅 띠의 위다.
        /// </summary>
        /// <param name="root">메인 화면의 루트.</param>
        /// <param name="strip">영웅 띠의 자리.</param>
        private static void AddBattleFrame(GameObject root, DockView strip)
        {
            var ceiling = new GameObject("StageBarArea", typeof(RectTransform));
            ceiling.transform.SetParent(root.transform, false);
            var rect = (RectTransform)ceiling.transform;
            rect.anchorMin = Vector2.up;
            rect.anchorMax = Vector2.one;
            rect.offsetMin = new Vector2(0f, -(HudHeight + StageBarHeight));
            rect.offsetMax = new Vector2(0f, -HudHeight);
            Fields.Wire(root.AddComponent<BattleFrame>(), ("_ceiling", rect), ("_floor", strip.transform));
        }

        /// <summary>
        /// 위쪽 HUD: 철제 띠 위에 왼쪽의 레벨 별(안에 레벨), 이름과 그 아래 경험치 막대(안에 비율), 오른쪽의 재화 바와 설정
        /// 버튼. 띠는 위와 양옆으로 세이프 에어리어 밖까지 늘이고, 내용은 루트에 붙여 늘이지 않는다.
        /// </summary>
        /// <param name="root">메인 화면의 루트.</param>
        /// <param name="theme">테마.</param>
        /// <returns>ViewRefs 항목.</returns>
        private static IEnumerable<(string Name, Object Target)> AddHud(Transform root, UiTheme theme)
        {
            Image bar = UiParts.AddFrame(root, "TopBar", theme.BandSprite, theme.Bar);
            bar.rectTransform.anchorMin = new Vector2(0f, 1f);
            bar.rectTransform.anchorMax = Vector2.one;
            bar.rectTransform.offsetMin = new Vector2(-UiPrefabs.BleedMargin, -HudHeight);
            bar.rectTransform.offsetMax = new Vector2(UiPrefabs.BleedMargin, 0f);
            // 띠 위쪽의 외곽선까지 덮어 노치 쪽으로 같은 색이 이어진다.
            Image bleed = UiPrefabs.AddImage(bar.transform, "TopBleed", theme.Bar);
            bleed.raycastTarget = false;
            bleed.rectTransform.anchorMin = Vector2.up;
            bleed.rectTransform.anchorMax = Vector2.one;
            bleed.rectTransform.offsetMin = new Vector2(0f, -10f);
            bleed.rectTransform.offsetMax = new Vector2(0f, UiPrefabs.BleedMargin);

            Image star = UiIcons.AddFixed(root, "LevelBadge", UiIcons.Get("ui_level"));
            UiPrefabs.Place(star, Vector2.up, new Vector2(10f, -10f), UiIcons.s_mainRect);
            TMP_Text level = UiPrefabs.AddText(star.transform, "Level", theme.LabelSize, Vector2.zero, Vector2.one);
            theme.ApplyFont(level, theme.SmallSize);
            level.rectTransform.offsetMin = new Vector2(0f, 6f);

            TMP_Text name = UiPrefabs.AddText(root, "Name", theme.LabelSize, Vector2.zero, Vector2.one);
            UiPrefabs.Place(name, Vector2.up, new Vector2(140f, -10f), new Vector2(320f, 60f));
            name.alignment = TextAlignmentOptions.MidlineLeft;
            name.overflowMode = TextOverflowModes.Ellipsis;
            (Image track, Image fill) = UiParts.AddGauge(root, "ExpBar");
            var experiencePosition = new Vector2(140f, -80f);
            UiPrefabs.Place(track, Vector2.up, experiencePosition, UiTheme.s_experienceBarSize);
            Image percentage = UiParts.AddFrame(root, "ExpPercent", theme.PillSprite, theme.Pill);
            float percentOffset = UiTheme.s_experienceBarSize.x + UiTheme.ExperiencePercentGap;
            UiPrefabs.Place(percentage, Vector2.up, experiencePosition + (Vector2.right * percentOffset),
                new Vector2(UiTheme.ExperiencePercentWidth, UiTheme.s_experienceBarSize.y));
            TMP_Text exp = UiPrefabs.AddText(percentage.transform, "ExpText", theme.CaptionSize, Vector2.zero, Vector2.one);
            exp.rectTransform.offsetMin = new Vector2(0f, 4f);

            var currencyBar = (GameObject)PrefabUtility.InstantiatePrefab(
                AssetDatabase.LoadAssetAtPath<GameObject>($"{UiPrefabs.Folder}/CurrencyBar.prefab"), root);
            UiPrefabs.Place(
                currencyBar.transform, Vector2.one, new Vector2(-(SettingsButtonReach + 16f), -(HudHeight - 84f) / 2f),
                new Vector2(328f, 84f));

            Button settings = AddIconButton(root, theme, "SettingsButton", "main_settings", Vector2.one,
                new Vector2(-SettingsButtonInset, -(HudHeight - SettingsButtonSize) / 2f), UiIcons.s_mainRect, small: false);

            return new (string Name, Object Target)[]
            {
                ("levelText", level), ("nameText", name), ("expBar", fill), ("expText", exp),
                ("currencyBar", currencyBar.GetComponent<ViewRefs>()), ("settingsButton", settings),
            };
        }

        /// <summary>
        /// HUD 아래의 스테이지 막대: 가운데 스테이지 이름 알약과 양옆의 이전·다음 스테이지 화살표, 그 아래 가운데의 웨이브 진행
        /// 막대, 왼쪽의 웨이브 수 알약("2/3"), 오른쪽 끝에 붙은 보스 해골 버튼과 보스 중의 남은 시간. 해골은 도전할 수 있을 때만 눌리고, 그동안 뒤에서 빛살(bossGlow)이
        /// 돈다. 바탕 없이 전투 위에 뜬다.
        /// </summary>
        /// <param name="root">메인 화면의 루트.</param>
        /// <param name="theme">테마.</param>
        /// <returns>ViewRefs 항목.</returns>
        private static IEnumerable<(string Name, Object Target)> AddStageBar(Transform root, UiTheme theme)
        {
            var top = new Vector2(0.5f, 1f);
            Image pill = UiParts.AddFrame(root, "StagePill", theme.PillSprite, theme.Pill);
            UiPrefabs.Place(pill, top, new Vector2(0f, -(HudHeight + 8f)), new Vector2(460f, 72f));
            TMP_Text stage = UiPrefabs.AddText(pill.transform, "Stage", theme.LabelSize, Vector2.zero, Vector2.one);
            UiPrefabs.Stretch(stage.rectTransform, new Vector2(20f, 10f), new Vector2(-20f, -10f));
            stage.overflowMode = TextOverflowModes.Ellipsis;
            Button prev = AddIconButton(root, theme, "PrevStageButton", "ui_prev", top,
                new Vector2(-280f, -(HudHeight + 8f)), s_arrowButtonSize);
            Button next = AddIconButton(root, theme, "NextStageButton", "ui_next", top,
                new Vector2(280f, -(HudHeight + 8f)), s_arrowButtonSize);

            // 해골은 진행 막대의 오른쪽 끝에 걸쳐 있고, 탭을 받는 칸을 그림보다 크게 둔다.
            const float bossHitSize = 100f;
            const float waveWidth = 100f;
            const float waveGap = 10f;
            const float skullOverhang = 20f;
            var trackSize = new Vector2(220f, 40f);
            // 해골과 웨이브 칩을 함께 가운데에 둔다.
            float skullVisibleHalf = UiIcons.s_smallRect.x / 2f;
            float rowWidth = waveWidth + waveGap + trackSize.x + skullOverhang + skullVisibleHalf;
            float waveLeft = -rowWidth / 2f;
            float trackLeft = waveLeft + waveWidth + waveGap;
            float trackTop = HudHeight + 90f;
            (Image track, Image fill) = UiParts.AddGauge(root, "StageProgress");
            fill.color = theme.Special;
            UiPrefabs.Place(track, top, new Vector2(trackLeft + (trackSize.x / 2f), -trackTop), trackSize);
            Image wavePill = UiParts.AddFrame(root, "WaveCount", theme.PillSprite, theme.Pill);
            UiPrefabs.Place(wavePill, top, new Vector2(waveLeft + (waveWidth / 2f), -trackTop),
                new Vector2(waveWidth, trackSize.y));
            TMP_Text waves = UiPrefabs.AddText(wavePill.transform, "Waves", theme.CaptionSize, Vector2.zero, Vector2.one);
            // 빛살은 해골보다 먼저 놓아 뒤에 그리고 탭은 받지 않는다.
            var skullCenter = new Vector2(trackLeft + trackSize.x + skullOverhang, -(trackTop + (trackSize.y / 2f)));
            Image glow = UiParts.AddFrame(root, "BossGlow", theme.RaysSprite, theme.Special);
            glow.rectTransform.anchorMin = top;
            glow.rectTransform.anchorMax = top;
            glow.rectTransform.anchoredPosition = skullCenter;
            glow.rectTransform.sizeDelta = UiIcons.s_mainRect;
            UiParts.AddPixelSpin(glow, "BossRays", 0.2f);
            glow.gameObject.SetActive(false);
            Image hit = UiPrefabs.AddImage(root, "BossButton", Color.clear);
            UiPrefabs.Place(hit, top, skullCenter + new Vector2(0f, bossHitSize / 2f),
                new Vector2(bossHitSize, bossHitSize));
            Image skull = UiIcons.AddFixed(hit.transform, "Icon", UiIcons.Get("ui_boss", small: true));
            UiPrefabs.Place(skull, new Vector2(0.5f, 0.5f), Vector2.zero, UiIcons.s_smallRect);
            var boss = hit.gameObject.AddComponent<Button>();
            boss.targetGraphic = skull;
            // 도전할 수 없을 때는 비활성 색으로 흐려서, 밝은 해골과 빛살이 누를 때를 알린다.
            boss.colors = theme.ButtonColors;
            TMP_Text bossTime = UiPrefabs.AddText(root, "BossTime", theme.LabelSize, Vector2.zero, Vector2.one);
            UiPrefabs.Place(bossTime, top, new Vector2(330f, -(HudHeight + 80f)), new Vector2(160f, 60f));
            bossTime.color = theme.Gold;

            return new (string Name, Object Target)[]
            {
                ("stageText", stage), ("prevStageButton", prev), ("nextStageButton", next), ("stageProgress", fill),
                ("wavesText", waves), ("bossTimeText", bossTime), ("bossButton", boss), ("bossGlow", glow.gameObject),
            };
        }

        /// <summary>
        /// 영웅 띠의 자리(heroStrip). 모든 DockView 키는 세이프 에어리어 가운데에서 같은 위쪽 가장자리를 쓴다.
        /// 어두운 바탕은 그 아래로 화면 밖까지 깔아 판을 바꾸는 동안 전투가 비치지 않게 한다.
        /// </summary>
        /// <param name="root">메인 화면의 루트.</param>
        /// <param name="theme">테마.</param>
        /// <returns>띠의 자리.</returns>
        private static DockView AddStripDock(Transform root, UiTheme theme)
        {
            Image backdrop = UiPrefabs.AddImage(root, "Backdrop", theme.Backdrop);
            backdrop.rectTransform.anchorMin = Vector2.zero;
            backdrop.rectTransform.anchorMax = new Vector2(1f, StripAnchor);
            backdrop.rectTransform.offsetMin = new Vector2(-UiPrefabs.BleedMargin, -UiPrefabs.BleedMargin);
            backdrop.rectTransform.offsetMax = new Vector2(UiPrefabs.BleedMargin, -StripHeight);

            var strip = new GameObject("HeroStrip", typeof(RectTransform), typeof(DockView));
            strip.transform.SetParent(root, false);
            var rect = (RectTransform)strip.transform;
            rect.anchorMin = new Vector2(0f, StripAnchor);
            rect.anchorMax = new Vector2(1f, StripAnchor);
            rect.pivot = new Vector2(0.5f, 1f);
            rect.offsetMin = new Vector2(0f, -StripHeight);
            rect.offsetMax = Vector2.zero;

            var dock = strip.GetComponent<DockView>();
            string[] keys = s_tabs.Select(tab => tab.Name).Prepend("").ToArray();
            Fields.Wire(dock, ("_keys", keys), ("_positions", new float[keys.Length]));
            return dock;
        }

        /// <summary>
        /// 탭을 모두 껐을 때 아래 탭 위에 보이는 장착 현황 판(homePanel). 탭이 여는 판과 같은 자리이고 위에서부터 장비
        /// 줄(loadoutEquipment)과 스킬 줄(loadoutSkills)이며, 칸을 누르면 그 메뉴가 열린다(슬레이어 키우기는 메뉴를 닫으면 아래에
        /// 장착 스킬 덱을 보인다).
        /// </summary>
        /// <param name="root">메인 화면의 루트.</param>
        /// <param name="theme">테마.</param>
        /// <param name="loadoutSlot">장착 현황 판의 칸 프리팹.</param>
        /// <returns>ViewRefs 항목.</returns>
        private static IEnumerable<(string Name, Object Target)> AddHomePanel(Transform root, UiTheme theme, GameObject loadoutSlot)
        {
            RectTransform panel = UiParts.AddSheet(root, theme, "HomePanel");
            RectTransform rows = UiPrefabs.AddRect(panel, "Rows");
            // 두 줄 높이를 먼저 뺀 공간을 세 등분해 위, 가운데, 아래 여백을 같게 한다.
            UiPrefabs.Stretch(rows, new Vector2(theme.Padding, LoadoutRowHeight),
                new Vector2(-theme.Padding, -LoadoutRowHeight));
            ViewList equipment = AddLoadoutRow(rows, "Equipment", 2f / 3f, 0f, loadoutSlot);
            ViewList skills = AddLoadoutRow(rows, "Skills", 1f / 3f, -LoadoutRowHeight, loadoutSlot);
            return new (string Name, Object Target)[]
            {
                ("homePanel", panel.gameObject), ("loadoutEquipment", equipment), ("loadoutSkills", skills),
                ("loadoutEquipmentLabel", equipment.transform.parent.Find("Label").GetComponent<TMP_Text>()),
                ("loadoutSkillsLabel", skills.transform.parent.Find("Label").GetComponent<TMP_Text>()),
            };
        }

        /// <summary>
        /// 장착 현황 판의 한 줄. 이름표와 칸을 한 묶음으로 놓는다.
        /// </summary>
        /// <param name="rows">두 줄을 뺀 뒤 남는 세로 공간.</param>
        /// <param name="name">줄의 오브젝트 이름.</param>
        /// <param name="anchor">남는 공간을 나누는 앵커.</param>
        /// <param name="bottom">앵커에서 줄의 아래쪽 가장자리까지의 오프셋.</param>
        /// <param name="slot">칸 프리팹.</param>
        /// <returns>칸을 늘어놓는 목록.</returns>
        private static ViewList AddLoadoutRow(Transform rows, string name, float anchor, float bottom, GameObject slot)
        {
            RectTransform row = UiPrefabs.AddRect(rows, $"{name}Row");
            row.anchorMin = new Vector2(0f, anchor);
            row.anchorMax = new Vector2(1f, anchor);
            row.offsetMin = new Vector2(0f, bottom);
            row.offsetMax = new Vector2(0f, bottom + LoadoutRowHeight);
            TMP_Text label = UiPrefabs.AddText(row, "Label", TextStyle.InkLabel, new Vector2(0f, 1f), Vector2.one);
            label.rectTransform.offsetMin = new Vector2(8f, -LoadoutLabelHeight);
            label.alignment = TextAlignmentOptions.MidlineLeft;

            var go = new GameObject("Slots", typeof(RectTransform), typeof(HorizontalLayoutGroup), typeof(ViewList));
            go.transform.SetParent(row, false);
            UiPrefabs.Stretch((RectTransform)go.transform, Vector2.zero, new Vector2(0f, -LoadoutLabelHeight));
            var layout = go.GetComponent<HorizontalLayoutGroup>();
            layout.spacing = 30f;
            layout.childAlignment = TextAnchor.MiddleCenter;
            layout.childControlWidth = true;
            layout.childControlHeight = true;
            layout.childForceExpandWidth = true;
            layout.childForceExpandHeight = false;
            return UiPrefabs.SetTemplate(go.GetComponent<ViewList>(), slot);
        }

        /// <summary>틀 없이 아이콘만 보이는 버튼을 놓는다(스테이지 화살표, 설정). 누르는 칸은 아이콘보다 클 수 있다.</summary>
        /// <param name="root">부모.</param>
        /// <param name="theme">테마.</param>
        /// <param name="name">오브젝트 이름.</param>
        /// <param name="icon">아이콘 이름.</param>
        /// <param name="anchor">앵커이자 피벗.</param>
        /// <param name="position">앵커에서의 자리.</param>
        /// <param name="size">누르는 칸의 크기.</param>
        /// <param name="small">소형 아이콘을 쓰는지.</param>
        /// <returns>버튼.</returns>
        private static Button AddIconButton(
            Transform root, UiTheme theme, string name, string icon, Vector2 anchor, Vector2 position, Vector2 size,
            bool small = true)
        {
            Image hit = UiPrefabs.AddImage(root, name, Color.clear);
            UiPrefabs.Place(hit, anchor, position, size);
            Image image = UiIcons.AddFixed(hit.transform, "Icon", UiIcons.Get(icon, small));
            UiPrefabs.Place(image, new Vector2(0.5f, 0.5f), Vector2.zero, small ? UiIcons.s_smallRect : UiIcons.s_mainRect);
            var button = hit.gameObject.AddComponent<Button>();
            button.targetGraphic = image;
            button.colors = theme.ButtonColors;
            return button;
        }

        /// <summary>
        /// 세이프 에어리어 가운데의 영웅 띠. 왼쪽은 HP·공격·치명, 오른쪽은 장착한 스킬과 재사용 대기 표시다.
        /// 띠의 바탕은 양옆의 세이프 에어리어 밖에도 깔린다.
        /// </summary>
        /// <param name="root">띠의 자리(AddStripDock).</param>
        /// <param name="theme">테마.</param>
        /// <param name="skillSlot">스킬 바의 칸 프리팹.</param>
        /// <returns>ViewRefs 항목.</returns>
        private static IEnumerable<(string Name, Object Target)> AddStrip(Transform root, UiTheme theme, GameObject skillSlot)
        {
            Image band = UiParts.AddFrame(root, "Band", theme.BandSprite, theme.Wood);
            UiPrefabs.Stretch(band.rectTransform, new Vector2(-UiPrefabs.BleedMargin, 0f), new Vector2(UiPrefabs.BleedMargin, 0f));

            (Image hpTrack, Image hpFill) = UiParts.AddGauge(root, "HpBar");
            hpFill.color = theme.Hp;
            UiPrefabs.Place(hpTrack, Vector2.zero, new Vector2(60f, 20f), new Vector2(260f, 60f));
            TMP_Text hp = UiPrefabs.AddText(hpTrack.transform, "HpText", theme.CaptionSize, Vector2.zero, Vector2.one);
            hp.rectTransform.offsetMin = Vector2.right * MetricIconOverlap;
            AddMetricIcon(root, "HpIcon", "stat_maxHp", 10f);

            TMP_Text attack = AddStatPill(root, theme, "Attack", "stat_attack", 330f, 130f);
            attack.color = theme.Gold;
            TMP_Text crit = AddStatPill(root, theme, "Crit", "stat_critChance", 520f, 130f);

            var skills = new GameObject("Skills", typeof(RectTransform), typeof(HorizontalLayoutGroup), typeof(ViewList));
            skills.transform.SetParent(root, false);
            UiPrefabs.Place(
                skills.transform, Vector2.right, new Vector2(-10f, 0f),
                new Vector2((3f * SkillSize) + 20f, SkillSize));
            var layout = skills.GetComponent<HorizontalLayoutGroup>();
            layout.spacing = 10f;
            layout.childAlignment = TextAnchor.MiddleRight;
            layout.childControlWidth = true;
            layout.childControlHeight = true;
            layout.childForceExpandWidth = false;
            layout.childForceExpandHeight = false;
            ViewList list = UiPrefabs.SetTemplate(skills.GetComponent<ViewList>(), skillSlot);

            return new (string Name, Object Target)[]
            {
                ("hpBar", hpFill), ("hpText", hp), ("attackText", attack), ("critText", crit), ("skills", list),
            };
        }

        /// <summary>영웅 띠에 아이콘과 수치를 나란히 놓은 능력치 칩. 아이콘이 알약의 왼쪽 끝에 걸친다.</summary>
        /// <param name="root">띠의 자리.</param>
        /// <param name="theme">테마.</param>
        /// <param name="name">오브젝트 이름.</param>
        /// <param name="icon">아이콘 이름.</param>
        /// <param name="x">아이콘의 왼쪽 가장자리.</param>
        /// <param name="width">알약의 너비.</param>
        /// <returns>수치 글자.</returns>
        private static TMP_Text AddStatPill(Transform root, UiTheme theme, string name, string icon, float x, float width)
        {
            Image pill = UiParts.AddFrame(root, $"{name}Pill", theme.PillSprite, theme.Pill);
            UiPrefabs.Place(pill, Vector2.zero, new Vector2(x + UiIcons.SmallSize - MetricIconOverlap, 20f), new Vector2(width, 60f));
            TMP_Text value = UiPrefabs.AddText(pill.transform, name, theme.SmallSize, Vector2.zero, Vector2.one);
            value.rectTransform.offsetMin = Vector2.right * MetricIconOverlap;
            // 720 너비에서는 글자 배율이 커져 16.5% 같은 값이 스킬 칸에 가리므로 칸에 맞게 줄인다.
            UiFont.FitToRect(value);
            AddMetricIcon(root, $"{name}Icon", icon, x);
            return value;
        }

        /// <summary>영웅 띠의 칩 왼쪽 끝에 소형 아이콘을 놓는다.</summary>
        private static void AddMetricIcon(Transform root, string name, string icon, float x)
        {
            Image image = UiIcons.AddFixed(root, name, UiIcons.Get(icon, small: true));
            UiPrefabs.Place(image, Vector2.zero, new Vector2(x, 10f), UiIcons.s_smallRect);
        }

        /// <summary>
        /// 아래 탭 막대: 철제 띠 위에 탭 다섯(강화, 스킬, 장비, 가방, 환생). 탭은 투명한 버튼 위의 아이콘과 이름이고, 고른 탭은
        /// 뒤에 청동색 판(…Selected)이 켜진다. 장비 탭에는 더 좋은 장비의 알림 뱃지가 있다. 항목은 탭마다 …Button, …Label,
        /// …Selected이다.
        /// </summary>
        /// <param name="root">메인 화면의 루트.</param>
        /// <param name="theme">테마.</param>
        /// <returns>ViewRefs 항목.</returns>
        private static IEnumerable<(string Name, Object Target)> AddNav(Transform root, UiTheme theme)
        {
            Image band = UiParts.AddFrame(root, "Nav", theme.BandSprite, theme.Bar);
            band.raycastTarget = true;
            band.rectTransform.anchorMin = Vector2.zero;
            band.rectTransform.anchorMax = Vector2.right;
            band.rectTransform.offsetMin = new Vector2(-UiPrefabs.BleedMargin, -UiPrefabs.BleedMargin);
            band.rectTransform.offsetMax = new Vector2(UiPrefabs.BleedMargin, NavHeight);

            var refs = new List<(string Name, Object Target)>();
            for (var i = 0; i < s_tabs.Length; i++)
            {
                (string objectName, string name) = s_tabs[i];
                var tab = new GameObject($"{objectName}Button", typeof(RectTransform), typeof(Image), typeof(Button));
                tab.transform.SetParent(root, false);
                var hit = tab.GetComponent<Image>();
                hit.color = Color.clear;
                var button = tab.GetComponent<Button>();
                button.transition = Selectable.Transition.None;
                var rect = (RectTransform)tab.transform;
                rect.anchorMin = new Vector2((float)i / s_tabs.Length, 0f);
                rect.anchorMax = new Vector2((float)(i + 1) / s_tabs.Length, 0f);
                rect.offsetMin = new Vector2(5f, 0f);
                rect.offsetMax = new Vector2(-5f, NavHeight);

                Image selected = UiParts.AddFrame(tab.transform, "Selected", theme.ChipSprite, theme.Special);
                // 아래 판이 아래 탭 바로 위에서 시작하고 판이 메인 화면 위에 그려지므로, 띠 위로 솟지 않고 띠 안에 둔다.
                UiPrefabs.Stretch(selected.rectTransform, new Vector2(0f, 0f), new Vector2(0f, -10f));
                selected.gameObject.SetActive(false);
                Image icon = UiIcons.AddFixed(tab.transform, "Icon", UiIcons.Get($"main_{name}"));
                UiPrefabs.Place(icon, new Vector2(0.5f, 0f), new Vector2(0f, 38f), UiIcons.s_mainRect);
                TMP_Text label = UiPrefabs.AddText(tab.transform, "Label", theme.SmallSize, Vector2.zero, Vector2.right);
                label.rectTransform.offsetMin = new Vector2(0f, 6f);
                label.rectTransform.offsetMax = new Vector2(0f, 38f);

                refs.Add(($"{name}Button", button));
                refs.Add(($"{name}Label", label));
                refs.Add(($"{name}Selected", selected.gameObject));
                if (name == "equipment")
                {
                    // 탭의 모서리가 아니라 아이콘의 어깨에 붙여 옆 탭의 것으로 보이지 않게 한다.
                    GameObject badge = UiParts.AddBadge(tab.transform);
                    UiPrefabs.Place(badge.transform, new Vector2(0.5f, 0f), new Vector2(55f, 98f), Vector2.one * UiTheme.BadgeSize);
                    refs.Add(("equipmentBadge", badge));
                }
            }
            return refs;
        }

        /// <summary>로그인 화면을 만든다. 초원과 대기 자세의 영웅을 배경으로 제목과 로그인 카드를 놓는다.</summary>
        /// <param name="theme">테마.</param>
        private static void BuildLoginScreen(UiTheme theme)
        {
            TMP_FontAsset font = UiFont.GetLoginAsset();
            Material ink = UiFont.GetInk();
            Material outline = UiFont.GetLoginOutline();
            if ((font == null) || (ink == null) || (outline == null))
                throw new System.InvalidOperationException("Missing login font or materials. Run Tools/UI/Build Font.");

            UiPrefabs.SaveView("LoginScreen", new[] { typeof(Image) }, root =>
            {
                UiPrefabs.Bleed((RectTransform)root.transform);
                root.GetComponent<Image>().color = UiTheme.s_loginSky;
                AddLoginScenery(root.transform, theme);

                TMP_Text title = UiPrefabs.AddText(root.transform, "Title", theme.DisplaySize, Vector2.zero, Vector2.one);
                UiFont.Apply(title, theme.DisplaySize, outline);
                title.color = theme.Gold;
                title.textWrappingMode = TextWrappingModes.Normal;
                UiPrefabs.Place(title, Vector2.one * 0.5f, new Vector2(0f, UiTheme.LoginTitleY), UiTheme.s_loginTitleSize);

                Image card = UiParts.AddFrame(root.transform, "Card", theme.PanelSprite, theme.Panel);
                card.raycastTarget = true;
                UiPrefabs.Place(card, Vector2.one * 0.5f, new Vector2(0f, UiTheme.LoginCardTop),
                    new Vector2(UiTheme.LoginCardWidth, 0f));
                // 상태 문구가 나타나도 입력란과 버튼은 같은 자리에 남는다.
                card.rectTransform.pivot = new Vector2(0.5f, 1f);
                var layout = card.gameObject.AddComponent<VerticalLayoutGroup>();
                int padding = Mathf.RoundToInt(theme.Padding);
                layout.padding = new RectOffset(padding, padding, padding, padding);
                layout.spacing = theme.Spacing;
                layout.childControlWidth = true;
                layout.childControlHeight = true;
                layout.childForceExpandWidth = true;
                layout.childForceExpandHeight = false;
                card.gameObject.AddComponent<ContentSizeFitter>().verticalFit = ContentSizeFitter.FitMode.PreferredSize;

                TMP_InputField input = UiParts.AddInput(card.transform, "IdInput");
                input.gameObject.AddComponent<LayoutElement>().preferredHeight = UiTheme.LoginControlHeight;
                input.characterLimit = 16;
                input.fontAsset = font;
                input.pointSize = theme.BodySize;
                PrefabUtility.RecordPrefabInstancePropertyModifications(input);

                UiFont.Apply(input.textComponent, theme.BodySize, ink);
                PrefabUtility.RecordPrefabInstancePropertyModifications(input.textComponent);

                var placeholder = (TMP_Text)input.placeholder;
                UiFont.Apply(placeholder, theme.BodySize, ink);
                placeholder.color = theme.InkMuted;
                PrefabUtility.RecordPrefabInstancePropertyModifications(placeholder);

                Button login = UiParts.AddButton(card.transform, "LoginButton", ButtonStyle.Primary);
                login.gameObject.AddComponent<LayoutElement>().preferredHeight = UiTheme.LoginControlHeight;
                TMP_Text loginLabel = UiPrefabs.LabelOf(login);

                TMP_Text status = UiPrefabs.AddText(card.transform, "Status", TextStyle.InkLabel, Vector2.zero, Vector2.one);
                status.textWrappingMode = TextWrappingModes.Normal;
                status.gameObject.SetActive(false);

                return new (string Name, Object Target)[]
                {
                    ("idInput", input), ("loginButton", login), ("statusText", status), ("titleLabel", title),
                    ("statusRow", status.gameObject),
                    ("loginLabel", loginLabel), ("idPlaceholder", placeholder)
                };
            });
        }

        /// <summary>전투의 초원 두 겹, 맨 아래의 수풀, 영웅 대기 클립을 로그인 캔버스에 얹는다.</summary>
        private static void AddLoginScenery(Transform root, UiTheme theme)
        {
            Sprite far = AssetDatabase.LoadAssetAtPath<Sprite>($"{Backgrounds.Folder}/Far/meadow.png");
            Sprite near = AssetDatabase.LoadAssetAtPath<Sprite>($"{Backgrounds.Folder}/Near/meadow.png");
            SpriteClipSet hero = AssetDatabase.LoadAssetAtPath<SpriteClipSet>($"{ActorClips.Folder}/hero.asset");
            Sprite front = AssetDatabase.LoadAssetAtPath<Sprite>($"{Backgrounds.Folder}/Front/login.png");
            if ((far == null) || (near == null) || (front == null) || (hero == null))
                throw new System.InvalidOperationException("Missing login scenery. Run Tools/Battle/Build Prefabs.");

            SpriteClip idle = hero.Find("idle");
            Sprite standing = idle.Frames[0];
            float artPixel = UiTheme.LoginArtPixel;
            float feet = UiTheme.LoginHeroY + (standing.pivot.y - (standing.rect.height * 0.5f)) * artPixel;
            float sceneryBottom = feet - (far.rect.height - BattleArt.MeadowGroundRow) * artPixel;
            Image ground = UiPrefabs.AddImage(root, "GroundExtension", BattleArt.s_meadowGround);
            ground.raycastTarget = false;
            ground.rectTransform.anchorMin = Vector2.zero;
            ground.rectTransform.anchorMax = new Vector2(1f, 0.5f);
            ground.rectTransform.offsetMin = Vector2.zero;
            ground.rectTransform.offsetMax = new Vector2(0f, sceneryBottom);

            float center = sceneryBottom + (far.rect.height * artPixel * 0.5f);
            AddLoginLayer(root, "MeadowFar", far, center);
            AddLoginLayer(root, "MeadowNear", near, center);
            // 화면 비율과 관계없이 맨 아래를 수풀로 막고, 세이프 에어리어 밖은 수풀의 그늘색으로 잇는다.
            RectTransform hedge = AddLoginLayer(root, "HedgeFront", front, UiPrefabs.BleedMargin);
            hedge.anchorMin = Vector2.zero;
            hedge.anchorMax = Vector2.right;
            hedge.pivot = new Vector2(0.5f, 0f);
            Image hedgeShade = UiPrefabs.AddImage(root, "HedgeExtension", UiTheme.s_loginHedge);
            hedgeShade.raycastTarget = false;
            hedgeShade.rectTransform.anchorMin = Vector2.zero;
            hedgeShade.rectTransform.anchorMax = Vector2.right;
            hedgeShade.rectTransform.offsetMin = Vector2.zero;
            hedgeShade.rectTransform.offsetMax = new Vector2(0f, UiPrefabs.BleedMargin);
            Image shade = UiPrefabs.AddImage(root, "SceneryShade", theme.LoginShade);
            shade.raycastTarget = false;
            UiPrefabs.Stretch(shade.rectTransform, Vector2.zero, Vector2.zero);

            Image weapon = UiPrefabs.AddImage(root, "IdleHeroWeapon", Color.white);
            weapon.raycastTarget = false;
            Image image = UiPrefabs.AddImage(root, "IdleHero", Color.white);
            image.raycastTarget = false;
            image.sprite = standing;
            UiPrefabs.Place(image, Vector2.one * 0.5f, new Vector2(0f, UiTheme.LoginHeroY),
                image.sprite.rect.size * artPixel);
            var view = image.gameObject.AddComponent<LoginHero>();
            Fields.Wire(view, ("_image", image), ("_weapon", weapon));
            using var serialized = new SerializedObject(view);
            serialized.FindProperty("_idle").boxedValue = idle;
            serialized.ApplyModifiedPropertiesWithoutUndo();
        }

        /// <summary>원본 한 픽셀을 UI 격자 한 칸에 맞추고 풍경을 옆으로만 반복한다.</summary>
        private static RectTransform AddLoginLayer(Transform root, string name, Sprite picture, float center)
        {
            Image layer = UiPrefabs.AddImage(root, name, Color.white);
            layer.raycastTarget = false;
            layer.sprite = picture;
            layer.type = Image.Type.Tiled;
            layer.pixelsPerUnitMultiplier = 100f / (picture.pixelsPerUnit * UiTheme.LoginArtPixel);
            layer.rectTransform.anchorMin = new Vector2(0f, 0.5f);
            layer.rectTransform.anchorMax = new Vector2(1f, 0.5f);
            layer.rectTransform.sizeDelta = new Vector2(0f, picture.rect.height * UiTheme.LoginArtPixel);
            layer.rectTransform.anchoredPosition = new Vector2(0f, center);
            return layer.rectTransform;
        }
    }
}
