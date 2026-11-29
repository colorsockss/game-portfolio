using System;
using PortfolioIdleRpg.Facades;
using TMPro;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// UI 빌더가 읽는 테마: 색, 글자 크기, 간격, 스프라이트, 글꼴 재질. 빌더는 이 값으로 프리팹을 굽고 런타임은 테마를 모른다
    /// (등급·속성 색표는 빌더가 TintView에 넣는다). 그림체는 짙은 외곽선과 철판의 반사광이고, 회색조 부품에 테마 색을 입히고, 청동 장식 판이나 철제 줄에는
    /// 원본 색을 쓴다(idle/art/source/ui-kit/draw.py). 그림을
    /// 바꾸려면 이 에셋의 스프라이트를 바꾸고 Tools/UI/Build All Prefabs를 다시 돌린다. 에셋이 없으면 기본값으로 만든다.
    /// </summary>
    internal sealed class UiTheme : ScriptableObject
    {
        /// <summary>테마 에셋의 경로.</summary>
        internal const string AssetPath = "Assets/Editor/UI/UiTheme.asset";

        /// <summary>로그인·전환 화면처럼 화면 전체를 덮는 어두운 바탕.</summary>
        public Color Backdrop = new Color32(21, 28, 32, 255);

        /// <summary>로그인 초원의 그림 위에 얹는 옅은 그늘.</summary>
        internal Color LoginShade => new Color(Backdrop.r, Backdrop.g, Backdrop.b, 0.26f);

        /// <summary>화면이 아주 길 때 초원의 하늘 끝을 이어 채우는 색.</summary>
        internal static readonly Color s_loginSky = new Color32(38, 49, 54, 255);

        /// <summary>로그인 풍경의 그림 한 픽셀에 대응하는 캔버스 단위. 월드와 같은 크기로 그린다.</summary>
        internal const float LoginArtPixel = UiRoot.ArtPixel;

        /// <summary>로그인 영웅, 제목의 중앙과 카드의 위쪽 가장자리.</summary>
        internal const float LoginHeroY = 160f;
        internal const float LoginTitleY = 450f;
        internal const float LoginCardTop = -20f;
        internal const float LoginCardWidth = 800f;
        internal static readonly Vector2 s_loginTitleSize = new Vector2(940f, 200f);

        /// <summary>로그인 카드의 입력란·버튼 높이.</summary>
        internal const float LoginControlHeight = 110f;

        /// <summary>설정 채널의 음소거 상자와 본문 크기 글자를 놓을 너비.</summary>
        internal const float SettingsMuteWidth = 28f * UiRoot.ArtPixel;

        /// <summary>위쪽 HUD와 아래 탭 막대(띠 그림)의 청회색.</summary>
        public Color Bar = new Color32(49, 60, 66, 255);

        /// <summary>메인 화면 영웅 띠(띠 그림)의 바랜 철색.</summary>
        public Color Wood = new Color32(61, 72, 74, 255);

        /// <summary>판(팝업, 아래 판, 대사 창)에 곱하는 색. 판에 그린 철과 청동의 색을 유지한다.</summary>
        public Color Panel = Color.white;

        /// <summary>
        /// 아래 탭과 영웅 띠 사이를 채우는 청회색 철판 면.
        /// </summary>
        public Color Sheet = new Color32(36, 44, 48, 255);

        /// <summary>판 안의 줄과 칸(줄 그림)에 곱하는 색.</summary>
        public Color Cell = Color.white;

        /// <summary>재화·능력치 알약과 게이지 바탕(알약 그림)에 곱하는 색.</summary>
        public Color Pill = Color.white;

        /// <summary>팝업 뒤와 튜토리얼 막의 어두운 바탕.</summary>
        public Color Dim = new Color32(12, 16, 21, 168);

        /// <summary>고른 탭과 슬라이더 채움의 주황.</summary>
        public Color Accent = new Color32(209, 146, 77, 255);

        /// <summary>주 버튼(장착, 로그인).</summary>
        public Color Primary = new Color32(237, 141, 79, 255);

        /// <summary>보조 버튼(닫기, 취소, 설정).</summary>
        public Color Secondary = new Color32(124, 169, 192, 255);

        /// <summary>긍정 버튼(강화, 레벨업, 배우기).</summary>
        public Color Positive = new Color32(99, 182, 165, 255);

        /// <summary>위험 버튼(환생).</summary>
        public Color Danger = new Color32(221, 120, 108, 255);

        /// <summary>강조 버튼(보스 도전, 합성)과 고른 아래 탭의 청동색.</summary>
        public Color Special = new Color32(210, 172, 105, 255);

        /// <summary>알림 뱃지(빨간 점).</summary>
        public Color Badge = new Color32(238, 103, 81, 255);

        /// <summary>어두운 바탕 위의 글자. 기본 글꼴 재질의 외곽선과 그림자가 함께 그려진다.</summary>
        public Color Text = new Color32(255, 240, 210, 255);

        /// <summary>어두운 바탕 위의 흐린 글자(이름표, 안내).</summary>
        public Color Muted = new Color32(194, 208, 205, 255);

        /// <summary>철제 판 위의 글자(외곽선 없는 재질).</summary>
        public Color Ink = new Color32(241, 230, 207, 255);

        /// <summary>철제 판 위의 흐린 글자.</summary>
        public Color InkMuted = new Color32(195, 204, 199, 255);

        /// <summary>판의 머리와 내용 사이 구분선.</summary>
        public Color Rule = new Color32(114, 92, 70, 255);

        /// <summary>재화 수량.</summary>
        public Color Gold = new Color32(242, 202, 130, 255);

        /// <summary>철제 판 위의 황금색 강조 글자.</summary>
        public Color GoldInk = new Color32(240, 195, 120, 255);

        /// <summary>어두운 바탕 위의 좋은 소식(경험치, 레벨업, 착용 중)의 초록.</summary>
        public Color Good = new Color32(156, 229, 188, 255);

        /// <summary>철제 판 위의 좋은 소식(다음 수치)의 초록.</summary>
        public Color GoodInk = new Color32(166, 216, 190, 255);

        /// <summary>튜토리얼 대상 테두리처럼 눈에 띄어야 하는 노랑.</summary>
        public Color Highlight = new Color32(239, 196, 125, 255);

        /// <summary>영웅 HP 막대의 채움.</summary>
        public Color Hp = new Color32(207, 103, 87, 255);

        /// <summary>스킬 칸이 재사용 대기 동안 덮이는 어두운 막.</summary>
        public Color Cooldown = new Color32(17, 20, 24, 179);

        /// <summary>세그먼트 탭(TabBar)의 칸을 누르는 동안 옅게 비치는 색. 누르지 않으면 칸이 보이지 않는다.</summary>
        public Color TabPressed = new Color(1f, 1f, 1f, 0.25f);

        /// <summary>글자의 외곽선과 그림자 색. UI 그림의 외곽선(draw.py의 OUTLINE)과 같다.</summary>
        public Color Outline = new Color32(17, 20, 24, 255);

        /// <summary>입력란의 바탕.</summary>
        public Color InputBackground = Color.white;

        /// <summary>입력란의 글자. 안내 글자는 이 색의 반투명이다.</summary>
        public Color InputText = new Color32(255, 242, 215, 255);

        /// <summary>장비 등급 칸의 색. 번호가 Items.grade이고 0번은 등급이 없는 것이다.</summary>
        public Color[] Grades =
        {
            new Color(0.62f, 0.66f, 0.76f, 1f),
            new Color(0.76f, 0.79f, 0.84f, 1f),
            new Color(0.56f, 0.87f, 0.37f, 1f),
            new Color(0.39f, 0.72f, 1f, 1f),
            new Color(0.77f, 0.51f, 1f, 1f),
            new Color(1f, 0.76f, 0.25f, 1f),
        };

        /// <summary>
        /// 스킬 칸의 속성 색. 번호는 SkillElement의 선언 순서(Enums.xlsx: 물리, 독, 불, 얼음, 신성)에 1을 더한 것이고 0번은
        /// 잠긴 스킬이다(presentation/view-models/skills.ts의 elementTint).
        /// </summary>
        public Color[] Elements =
        {
            new Color(0.35f, 0.37f, 0.49f, 1f),
            new Color(0.62f, 0.69f, 0.8f, 1f),
            new Color(0.68f, 0.5f, 0.95f, 1f),
            new Color(1f, 0.6f, 0.3f, 1f),
            new Color(0.45f, 0.82f, 1f, 1f),
            new Color(1f, 0.85f, 0.35f, 1f),
        };

        /// <summary>버튼, 탭, 고른 아래 탭(9-slice, 아래 턱). 누르는 것에만 쓴다.</summary>
        public Sprite ButtonSprite;

        /// <summary>팝업, 아래 판, 대사 창의 철제 판(9-slice, 아래 그림자).</summary>
        public Sprite PanelSprite;

        /// <summary>여러 줄 안내에 쓰는 양피지 판.</summary>
        public Sprite ParchmentSprite;

        internal static readonly Color s_parchmentInk = new Color32(42, 31, 24, 255);
        internal static readonly Color s_parchmentMuted = new Color32(70, 50, 37, 255);

        /// <summary>누르는 칸(9-slice, 위 밝고 아래 어두운 두 단): 장비 칸, 스킬 슬롯.</summary>
        public Sprite TileSprite;

        /// <summary>
        /// 보기만 하는 칸(9-slice, 위쪽 안에 그림자가 진 오목한 칸): 강화·스킬 줄의 아이콘, 영웅 띠의 스킬, 가방. 누르는 칸은 볼록한
        /// <see cref="TileSprite"/>라서 둘이 구별된다.
        /// </summary>
        public Sprite SlotSprite;

        /// <summary>세그먼트 탭의 고른 칸(9-slice, 아래 턱 없이 납작함). 탭 막대가 주황을 입힌다.</summary>
        public Sprite ChipSprite;

        /// <summary>활성 효과의 빛살(도는 그림). 도전할 수 있는 보스 해골 뒤에 돈다.</summary>
        public Sprite RaysSprite;

        /// <summary>판 안의 줄(9-slice, 청회색의 얕은 면).</summary>
        public Sprite CellSprite;

        /// <summary>위쪽 HUD, 아래 탭 막대, 영웅 띠(위아래 외곽선의 두 단, 세로 9-slice).</summary>
        public Sprite BandSprite;

        /// <summary>재화·능력치 알약과 게이지 바탕(9-slice, 어두운 철색).</summary>
        public Sprite PillSprite;

        /// <summary>게이지(경험치, 진행 막대)의 채움 스프라이트. Filled라서 반드시 있어야 한다.</summary>
        public Sprite GaugeSprite;

        /// <summary>알림 뱃지와 슬라이더 손잡이, 진행 점의 동그라미.</summary>
        public Sprite DotSprite;

        /// <summary>토글의 체크 표시.</summary>
        public Sprite CheckSprite;

        /// <summary>입력란의 바탕(9-slice).</summary>
        public Sprite InputSprite;

        /// <summary>제목.</summary>
        public float TitleSize = 48f;

        /// <summary>본문, 버튼 글자.</summary>
        public float BodySize = 48f;

        /// <summary>이름표, 설명.</summary>
        public float LabelSize = 32f;

        /// <summary>안내, 결과 줄 같은 작은 글자.</summary>
        public float SmallSize = 32f;

        /// <summary>로그인 제목처럼 화면을 대표하는 가장 큰 글자.</summary>
        public float DisplaySize = 96f;

        /// <summary>막대 안의 수치, 칸 아래 이름 같은 작은 글자.</summary>
        public float CaptionSize = 32f;

        /// <summary>장착 현황에서 아이콘 아래 차례로 놓는 단계와 이름의 높이.</summary>
        internal const float LoadoutLevelHeight = 3f * UiRoot.ArtPixel;

        /// <summary>공용 알림 점의 5×5 원본 크기.</summary>
        internal const float BadgeSize = 5f * UiRoot.ArtPixel;

        /// <summary>탭 글자 양옆의 여백과 오른쪽 위 알림 점의 위치.</summary>
        internal const float TabLabelInset = 4f * UiRoot.ArtPixel;
        internal static readonly Vector2 s_tabBadgeOffset = new Vector2(2f, 1f) * UiRoot.ArtPixel;

        /// <summary>장비 칸의 원본 픽셀 기준 크기와 아래쪽 합성 수량 줄의 높이.</summary>
        internal const float EquipmentTileWidth = 23f * UiRoot.ArtPixel;
        internal const float EquipmentTileInset = UiRoot.ArtPixel;
        internal const float EquipmentCountHeight = 4f * UiRoot.ArtPixel;
        internal const float EquipmentTileHeight = UiIcons.SmallSize + EquipmentCountHeight + (2f * EquipmentTileInset);

        /// <summary>오프라인 보상 팝업의 너비와 받기 버튼 크기.</summary>
        internal const float RewardWidth = 90f * UiRoot.ArtPixel;
        internal static readonly Vector2 s_rewardButtonSize = new Vector2(40f, 13f) * UiRoot.ArtPixel;

        /// <summary>메인 HUD의 경험치 막대와 비율 칩 크기.</summary>
        internal static readonly Vector2 s_experienceBarSize = new Vector2(200f, 50f);
        internal const float ExperiencePercentWidth = 120f;
        internal const float ExperiencePercentGap = 10f;

        /// <summary>요소 사이의 간격.</summary>
        public float Spacing = 10f;

        /// <summary>패널 가장자리에서 내용까지의 여백.</summary>
        public float Padding = 30f;

        /// <summary>팝업 머리(제목과 닫기)의 높이.</summary>
        public float HeaderHeight = 70f;

        /// <summary>탭 막대의 높이.</summary>
        public float TabHeight = 70f;

        /// <summary>버튼 색의 변화(누름, 비활성). 비활성은 회색으로 바래게 해 살 수 없는 줄이 한눈에 보인다.</summary>
        public ColorBlock ButtonColors = new ColorBlock
        {
            normalColor = Color.white,
            highlightedColor = new Color(0.96f, 0.96f, 0.96f, 1f),
            pressedColor = new Color(0.8f, 0.8f, 0.8f, 1f),
            selectedColor = Color.white,
            disabledColor = new Color(0.62f, 0.62f, 0.66f, 1f),
            colorMultiplier = 1f,
            fadeDuration = 0.08f,
        };

        /// <summary>테마를 읽는다. 없으면 기본값으로 만든다(스프라이트는 비어 사각형이 된다).</summary>
        /// <returns>테마.</returns>
        internal static UiTheme Load()
        {
            var theme = AssetDatabase.LoadAssetAtPath<UiTheme>(AssetPath);
            if (theme != null)
                return theme;
            theme = CreateInstance<UiTheme>();
            AssetDatabase.CreateAsset(theme, AssetPath);
            AssetDatabase.SaveAssets();
            return theme;
        }

        /// <summary>글자 모양의 크기와 색.</summary>
        /// <param name="style">글자 모양.</param>
        /// <returns>크기와 색.</returns>
        internal (float Size, Color Color) Of(TextStyle style) => style switch
        {
            TextStyle.Title => (TitleSize, Text),
            TextStyle.Body => (BodySize, Text),
            TextStyle.Label => (LabelSize, Muted),
            TextStyle.Small => (SmallSize, Muted),
            TextStyle.Ink => (BodySize, Ink),
            TextStyle.InkLabel => (LabelSize, InkMuted),
            TextStyle.InkSmall => (SmallSize, InkMuted),
            _ => throw new ArgumentOutOfRangeException(nameof(style)),
        };

        /// <summary>철제 판 위의 글자 모양인지. 그러면 외곽선 없는 재질을 쓴다.</summary>
        /// <param name="style">글자 모양.</param>
        /// <returns>판 위의 글자면 true.</returns>
        internal static bool IsInk(TextStyle style) =>
            (style == TextStyle.Ink) || (style == TextStyle.InkLabel) || (style == TextStyle.InkSmall);

        /// <summary>버튼 모양의 바탕색.</summary>
        /// <param name="style">버튼 모양.</param>
        /// <returns>바탕색.</returns>
        internal Color Of(ButtonStyle style) => style switch
        {
            ButtonStyle.Primary => Primary,
            ButtonStyle.Secondary => Secondary,
            ButtonStyle.Positive => Positive,
            ButtonStyle.Danger => Danger,
            ButtonStyle.Special => Special,
            _ => throw new ArgumentOutOfRangeException(nameof(style)),
        };

        /// <summary>Neo둥근모 Pro와 같은 아틀라스를 쓰는 재질을 넣는다.</summary>
        internal void ApplyFont(TMP_Text text, float size, bool ink = false) =>
            UiFont.Apply(text, size, ink ? UiFont.GetInk() : null);

        /// <summary>글자를 철제 판 위의 글자로 바꾼다: 외곽선 없는 재질과 그 색.</summary>
        /// <param name="text">글자.</param>
        /// <param name="color">색. 보통 <see cref="Ink"/>나 <see cref="InkMuted"/>다.</param>
        internal void Inked(TMP_Text text, Color color)
        {
            ApplyFont(text, text.fontSize, ink: true);
            text.color = color;
        }
    }

    /// <summary>글자 모양. 크기와 색은 테마가 정한다. Ink로 시작하는 것은 철제 판 위의 글자다.</summary>
    internal enum TextStyle
    {
        /// <summary>팝업 제목.</summary>
        Title,

        /// <summary>본문.</summary>
        Body,

        /// <summary>흐린 이름표.</summary>
        Label,

        /// <summary>흐린 작은 글자.</summary>
        Small,

        /// <summary>판 위의 본문.</summary>
        Ink,

        /// <summary>판 위의 흐린 이름표.</summary>
        InkLabel,

        /// <summary>판 위의 흐린 작은 글자.</summary>
        InkSmall,
    }

    /// <summary>버튼 모양. 바탕색은 테마가 정한다.</summary>
    internal enum ButtonStyle
    {
        /// <summary>주 버튼(장착, 로그인).</summary>
        Primary,

        /// <summary>보조 버튼(닫기, 취소, 설정).</summary>
        Secondary,

        /// <summary>긍정 버튼(강화, 레벨업).</summary>
        Positive,

        /// <summary>위험 버튼(환생).</summary>
        Danger,

        /// <summary>강조 버튼(보스 도전, 합성).</summary>
        Special,
    }
}
