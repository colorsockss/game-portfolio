using System;
using PortfolioIdleRpg.Facades;
using TMPro;
using UnityEditor;
using UnityEngine;
using UnityEngine.TextCore.LowLevel;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>Galmuri와 UI용 Neo둥근모 Pro를 원래 픽셀 크기의 동적 TMP 글꼴과 재질로 만든다.</summary>
    public static class UiFont
    {
        /// <summary>Galmuri 원본과 TMP 에셋이 있는 폴더.</summary>
        private const string Folder = "Assets/Fonts/Galmuri";

        /// <summary>UI가 쓰는 Neo둥근모 Pro의 원본과 에셋 경로.</summary>
        private const string LoginFolder = "Assets/Fonts/NeoDunggeunmoPro";
        private const string LoginSource = LoginFolder + "/NeoDunggeunmoPro-Regular.ttf";
        private const string LoginAsset = LoginFolder + "/NeoDunggeunmoPro SDF";
        private const string LoginInk = LoginAsset + " - Ink.mat";
        private const string LoginOutline = LoginAsset + " - Outline.mat";

        /// <summary>UI와 월드 글자가 함께 쓰는 픽셀 텍스트 셰이더.</summary>
        private const string ShaderName = "PortfolioIdleRpg/UI/Pixel Text";

        /// <summary>전투 글자 획 둘레에 테두리를 그리는 셰이더 키워드.</summary>
        private const string BattleOutline = "BATTLE_OUTLINE_ON";

        /// <summary>전투 숫자와 배너가 쓰는 Galmuri의 굵은 원본.</summary>
        private const string BattleFace = "Galmuri11-Bold";

        /// <summary>동적 SDF와 획 아래 한 픽셀 그림자를 위한 아틀라스 여백.</summary>
        private const int Padding = 4;

        /// <summary>필요할 때 추가하는 Alpha8 아틀라스 한 장의 한 변.</summary>
        private const int AtlasSize = 1024;

        /// <summary>각 원본의 이름 번호와 TTF em당 원본 픽셀 수.</summary>
        internal static readonly (int Variant, int NativeSize)[] s_faces =
        {
            (7, 8),
            (9, 10),
            (11, 12),
            (14, 15),
        };

        /// <summary>글꼴과 재질을 만들고 TMP의 기본 글꼴을 Neo둥근모 Pro로 정한다.</summary>
        [MenuItem("Tools/UI/Build Font")]
        public static void Build()
        {
            Shader shader = Shader.Find(ShaderName);
            if (shader == null)
                throw new InvalidOperationException($"Missing shader {ShaderName}.");

            UiTheme theme = UiTheme.Load();
            foreach ((int variant, int nativeSize) in s_faces)
            {
                TMP_FontAsset asset = LoadOrCreateGalmuri($"Galmuri{variant}", nativeSize);
                SetMaterial(asset.material, asset, shader, theme, outlined: true);
                BuildMaterial(InkPath(variant), asset, shader, theme, outlined: false);
            }

            TMP_FontAsset login = LoadOrCreate(LoginSource, LoginAsset, UiTextPixels.NativeSize);
            SetMaterial(login.material, login, shader, theme, outlined: true);
            BuildMaterial(LoginInk, login, shader, theme, outlined: false);
            Material title = BuildMaterial(LoginOutline, login, shader, theme, outlined: true);
            SetFullOutline(title);

            Fields.Wire(TMP_Settings.instance, ("m_defaultFontAsset", login));
            AssetDatabase.SaveAssets();
            Debug.Log($"[UI] Built Galmuri fonts in {Folder} and NeoDunggeunmo Pro in {LoginFolder}");
        }

        /// <summary>빌더가 쓰는 동적 글꼴 에셋을 읽는다.</summary>
        internal static TMP_FontAsset GetAsset(int variant) =>
            GetAsset($"Galmuri{variant}");

        /// <summary>전투 글꼴의 동적 에셋을 읽는다.</summary>
        internal static TMP_FontAsset GetBattleAsset() => GetAsset(BattleFace);

        /// <summary>UI용 동적 글꼴을 읽는다.</summary>
        internal static TMP_FontAsset GetLoginAsset() =>
            AssetDatabase.LoadAssetAtPath<TMP_FontAsset>(LoginAsset + ".asset");

        /// <summary>UI의 외곽선 없는 재질을 읽는다.</summary>
        internal static Material GetInk() => AssetDatabase.LoadAssetAtPath<Material>(LoginInk);

        /// <summary>로그인 제목의 한 픽셀 외곽선 재질을 읽는다.</summary>
        internal static Material GetLoginOutline() => AssetDatabase.LoadAssetAtPath<Material>(LoginOutline);

        /// <summary>원본 이름과 같은 동적 에셋을 읽는다.</summary>
        private static TMP_FontAsset GetAsset(string faceName) =>
            AssetDatabase.LoadAssetAtPath<TMP_FontAsset>($"{Folder}/{faceName} SDF.asset");

        /// <summary>글자와 재질을 정하고, 기기에서 원본 픽셀의 배율을 정수로 맞춘다.</summary>
        internal static void Apply(TMP_Text text, float size, Material material = null)
        {
            TMP_FontAsset font = GetLoginAsset();
            if (font == null)
                throw new InvalidOperationException("Missing NeoDunggeunmo Pro font. Run Tools/UI/Build Font.");

            text.font = font;
            text.fontSharedMaterial = material != null ? material : font.material;
            text.enableAutoSizing = false;
            text.fontSize = size;

            var pixels = text.GetComponent<UiTextPixels>();
            if (pixels == null)
                pixels = text.gameObject.AddComponent<UiTextPixels>();
            Fields.Wire(pixels, ("_designSize", size));
            if (PrefabUtility.IsPartOfPrefabInstance(pixels))
                PrefabUtility.RecordPrefabInstancePropertyModifications(pixels);
        }

        /// <summary>글자가 좁은 상세 영역에 들어갈 때까지 정수 배율을 낮출 수 있게 한다.</summary>
        internal static void FitToRect(TMP_Text text) =>
            Fields.Wire(text.GetComponent<UiTextPixels>(), ("_fitToRect", true));

        /// <summary>전투 글꼴의 굵은 획과 한 픽셀 테두리를 준비한다.</summary>
        internal static TMP_FontAsset BuildBattleFont()
        {
            Shader shader = Shader.Find(ShaderName);
            if (shader == null)
                throw new InvalidOperationException($"Missing shader {ShaderName}.");

            TMP_FontAsset font = LoadOrCreateGalmuri(BattleFace, 12);
            SetMaterial(font.material, font, shader, UiTheme.Load(), outlined: true);
            SetFullOutline(font.material);
            return font;
        }

        /// <summary>획 아래의 그림자 대신 획 전체를 한 픽셀 테두리로 두른다.</summary>
        private static void SetFullOutline(Material material)
        {
            material.DisableKeyword(ShaderUtilities.Keyword_Outline);
            material.EnableKeyword(BattleOutline);
        }

        /// <summary>변형의 잉크 재질 경로.</summary>
        private static string InkPath(int variant) => $"{Folder}/Galmuri{variant} SDF - Ink.mat";

        /// <summary>원본과 에셋 이름이 같은 Galmuri 글꼴을 준비한다.</summary>
        private static TMP_FontAsset LoadOrCreateGalmuri(string faceName, int nativeSize) =>
            LoadOrCreate($"{Folder}/{faceName}.ttf", $"{Folder}/{faceName} SDF", nativeSize);

        /// <summary>동적 SDF를 만들고 기본 아틀라스와 재질을 글꼴의 하위 에셋으로 보관한다.</summary>
        private static TMP_FontAsset LoadOrCreate(string sourcePath, string assetStem, int nativeSize)
        {
            Font font = AssetDatabase.LoadAssetAtPath<Font>(sourcePath);
            if (font == null)
                throw new InvalidOperationException($"Missing source font at {sourcePath}.");

            string assetPath = assetStem + ".asset";
            TMP_FontAsset asset = AssetDatabase.LoadAssetAtPath<TMP_FontAsset>(assetPath);
            if (asset == null)
            {
                asset = TMP_FontAsset.CreateFontAsset(font, nativeSize, Padding, GlyphRenderMode.SDFAA,
                    AtlasSize, AtlasSize, AtlasPopulationMode.Dynamic, true);
                if (asset == null)
                    throw new InvalidOperationException($"Could not create the font asset at {assetPath}.");

                asset.name = System.IO.Path.GetFileName(assetStem);
                AssetDatabase.CreateAsset(asset, assetPath);
                asset.atlasTexture.name = $"{asset.name} Atlas";
                AssetDatabase.AddObjectToAsset(asset.atlasTexture, asset);
                asset.material.name = $"{asset.name} Material";
                AssetDatabase.AddObjectToAsset(asset.material, asset);
            }
            else
            {
                // 에셋의 GUID와 하위 재질을 유지하면서 원본에서 행 높이와 기준선을 다시 읽는다.
                if (FontEngine.LoadFontFace(font, nativeSize) != FontEngineError.Success)
                    throw new InvalidOperationException($"Could not load the source font at {sourcePath}.");
                asset.faceInfo = FontEngine.GetFaceInfo();
                asset.ReadFontAssetDefinition();
                EditorUtility.SetDirty(asset);
            }
            if (asset.faceInfo.pointSize != nativeSize)
                throw new InvalidOperationException($"{asset.name} must be sampled at {nativeSize} pixels.");

            asset.atlasTexture.filterMode = FilterMode.Point;
            EditorUtility.SetDirty(asset.atlasTexture);
            Fields.Wire(asset, ("m_ClearDynamicDataOnBuild", true));
            return asset;
        }

        /// <summary>글꼴의 아틀라스를 공유하는 별도 재질을 만든다.</summary>
        private static Material BuildMaterial(
            string path, TMP_FontAsset asset, Shader shader, UiTheme theme, bool outlined)
        {
            Material material = AssetDatabase.LoadAssetAtPath<Material>(path);
            if (material == null)
            {
                material = new Material(shader);
                AssetDatabase.CreateAsset(material, path);
            }
            SetMaterial(material, asset, shader, theme, outlined);
            return material;
        }

        /// <summary>같은 픽셀 셰이더에서 획 아래에 그림자를 켜거나 잉크 획만 표시한다.</summary>
        private static void SetMaterial(
            Material material, TMP_FontAsset asset, Shader shader, UiTheme theme, bool outlined)
        {
            material.shader = shader;
            material.SetTexture(ShaderUtilities.ID_MainTex, asset.atlasTexture);
            material.SetFloat(ShaderUtilities.ID_TextureWidth, asset.atlasWidth);
            material.SetFloat(ShaderUtilities.ID_TextureHeight, asset.atlasHeight);

            // TMP의 외곽선 두께에 그림자 너비를 적어 글자 메시의 여백을 확보한다.
            float gradient = asset.atlasPadding + 1f;
            material.SetFloat(ShaderUtilities.ID_GradientScale, gradient);
            material.SetFloat(ShaderUtilities.ID_WeightNormal, 0f);
            material.SetFloat(ShaderUtilities.ID_WeightBold, 0f);
            material.SetFloat(ShaderUtilities.ID_FaceDilate, 0f);
            material.SetFloat(ShaderUtilities.ID_OutlineSoftness, 0f);
            material.SetFloat(ShaderUtilities.ID_OutlineWidth, outlined ? 1f / gradient : 0f);
            material.SetFloat(ShaderUtilities.ID_UnderlayOffsetX, 0f);
            material.SetFloat(ShaderUtilities.ID_UnderlayOffsetY, 0f);
            material.SetFloat(ShaderUtilities.ID_UnderlayDilate, 0f);
            material.SetFloat(ShaderUtilities.ID_UnderlaySoftness, 0f);
            material.SetColor(ShaderUtilities.ID_FaceColor, Color.white);
            material.SetColor(ShaderUtilities.ID_OutlineColor, theme.Outline);
            material.shaderKeywords = outlined
                ? new[] { ShaderUtilities.Keyword_Outline, ShaderUtilities.Keyword_Ratios }
                : Array.Empty<string>();
            ShaderUtilities.UpdateShaderRatios(material);
            EditorUtility.SetDirty(material);
        }
    }

    /// <summary>플레이가 끝나면 동적 글꼴의 아틀라스를 비워 에디터에서 사용한 글자가 에셋에 남지 않게 한다.</summary>
    [InitializeOnLoad]
    internal static class DynamicFontReset
    {
        /// <summary>플레이 모드의 바뀜을 듣는다.</summary>
        static DynamicFontReset() => EditorApplication.playModeStateChanged += Reset;

        /// <summary>편집 모드로 돌아왔으면 글꼴별 동적 아틀라스를 비운다.</summary>
        private static void Reset(PlayModeStateChange change)
        {
            if (change != PlayModeStateChange.EnteredEditMode)
                return;

            foreach ((int variant, int _) in UiFont.s_faces)
                Clear(UiFont.GetAsset(variant));
            Clear(UiFont.GetBattleAsset());
            Clear(UiFont.GetLoginAsset());
        }

        /// <summary>동적 글꼴이 있으면 플레이 중 추가된 글리프를 비운다.</summary>
        private static void Clear(TMP_FontAsset asset)
        {
            if (asset == null)
                return;
            asset.ClearFontAssetData(true);
            AssetDatabase.SaveAssetIfDirty(asset);
        }
    }
}
