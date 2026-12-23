using System.IO;
using System.Linq;
using PortfolioIdleRpg.Facades;
using PortfolioIdleRpg.Views;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// UI 아이콘(Assets/UI/Sprites/Icons): 임포트 설정을 맞추고, 데이터가 이름으로 고르는 묶음(Icons.asset)을 채우고,
    /// 빌더가 아이콘 칸을 놓는다. 그림을 더하거나 바꾸면 Tools/UI/Build All Prefabs가 이것부터 다시 한다.
    /// </summary>
    internal static class UiIcons
    {
        /// <summary>아이콘 그림의 폴더. 파일 이름이 아이콘 이름(Strings.icon)이다.</summary>
        internal const string Folder = "Assets/UI/Sprites/Icons";

        /// <summary>아이콘 묶음 에셋의 경로.</summary>
        private const string SetPath = "Assets/UI/Icons.asset";

        /// <summary>아이콘 임포트 크기의 상한(픽셀).</summary>
        private const int MaxSize = 128;

        /// <summary>UI 아트 픽셀 한 변에 들어가는 아이콘 픽셀 수. 아이콘만 두 배 촘촘하다.</summary>
        private const int Detail = 2;

        /// <summary>100 PPU 캔버스에서 아이콘 픽셀이 아트 픽셀의 절반으로 그려지는 밀도.</summary>
        private const int PixelsPerUnit = (int)(100f * Detail / UiRoot.ArtPixel);

        /// <summary>24×24 아이콘이 보이는 사각형(아트 픽셀 12칸).</summary>
        internal const float MainSize = 12f * UiRoot.ArtPixel;

        /// <summary>16×16 소형 아이콘이 보이는 사각형(아트 픽셀 8칸).</summary>
        internal const float SmallSize = 8f * UiRoot.ArtPixel;

        /// <summary>24×24 아이콘의 고정 크기.</summary>
        internal static readonly Vector2 s_mainRect = Vector2.one * MainSize;

        /// <summary>16×16 아이콘의 고정 크기.</summary>
        internal static readonly Vector2 s_smallRect = Vector2.one * SmallSize;

        /// <summary>폴더의 그림을 아이콘으로 임포트하고 묶음을 이름 순서로 다시 채운다.</summary>
        internal static void Build()
        {
            AssetDatabase.Refresh();
            string[] paths = Directory.GetFiles(Folder, "*.png")
                .Select(path => path.Replace('\\', '/'))
                .OrderBy(path => path, System.StringComparer.Ordinal)
                .ToArray();
            foreach (string path in paths)
                Import(path);

            var set = AssetDatabase.LoadAssetAtPath<IconSet>(SetPath);
            if (set == null)
            {
                set = ScriptableObject.CreateInstance<IconSet>();
                AssetDatabase.CreateAsset(set, SetPath);
            }
            Fields.Wire(set, ("_icons", paths.Select(path => (Object)Get(Path.GetFileNameWithoutExtension(path))).ToArray()));
            AssetDatabase.SaveAssets();
            Debug.Log($"[UI] Built {paths.Length} icons in {SetPath}");
        }

        /// <summary>이름이 <paramref name="name"/>인 아이콘. 빌더가 고정된 아이콘(메인 버튼)을 넣을 때 쓴다.</summary>
        /// <param name="name">아이콘 이름(확장자 없는 파일 이름).</param>
        /// <param name="small">소형 변형을 먼저 읽을지.</param>
        /// <returns>아이콘.</returns>
        internal static Sprite Get(string name, bool small = false)
        {
            if (small)
            {
                Sprite variant = AssetDatabase.LoadAssetAtPath<Sprite>($"{Folder}/{name}_s.png");
                if (variant != null)
                    return variant;
            }

            Sprite icon = AssetDatabase.LoadAssetAtPath<Sprite>($"{Folder}/{name}.png");
            if (icon == null)
                throw new FileNotFoundException($"No icon {Folder}/{name}.png");
            return icon;
        }

        /// <summary>
        /// TypeScript가 이름으로 고르는 아이콘 칸을 놓는다. 처음에는 숨어 있다. 자리는 부르는 쪽이 정한다.
        /// </summary>
        /// <param name="parent">부모.</param>
        /// <param name="name">오브젝트 이름.</param>
        /// <param name="small">소형 아이콘용 자리인지. 뷰에서는 소형을 먼저 찾는다.</param>
        /// <returns>아이콘 칸.</returns>
        internal static IconView Add(Transform parent, string name, bool small = false)
        {
            Image image = AddFixed(parent, name, null);
            UiPrefabs.Place(image, new Vector2(0.5f, 0.5f), Vector2.zero, small ? s_smallRect : s_mainRect);
            var icon = image.gameObject.AddComponent<IconView>();
            Fields.Wire(icon, ("_icons", AssetDatabase.LoadAssetAtPath<IconSet>(SetPath)));
            image.gameObject.SetActive(false);
            return icon;
        }

        /// <summary>정해진 아이콘을 보이는 이미지를 놓는다. 비율을 지키고 탭은 받지 않는다.</summary>
        /// <param name="parent">부모.</param>
        /// <param name="name">오브젝트 이름.</param>
        /// <param name="icon">아이콘. null이면 TypeScript가 정한다.</param>
        /// <returns>이미지.</returns>
        internal static Image AddFixed(Transform parent, string name, Sprite icon)
        {
            Image image = UiPrefabs.AddImage(parent, name, Color.white);
            image.sprite = icon;
            image.preserveAspect = true;
            image.raycastTarget = false;
            return image;
        }

        /// <summary>그림 하나를 UI 아이콘으로 임포트한다. 설정이 같으면 다시 임포트하지 않는다.</summary>
        /// <param name="path">그림 경로.</param>
        private static void Import(string path)
        {
            var importer = (TextureImporter)AssetImporter.GetAtPath(path);
            importer.GetSourceTextureWidthAndHeight(out int width, out int height);
            int size = Path.GetFileNameWithoutExtension(path).EndsWith("_s", System.StringComparison.Ordinal)
                ? (int)(SmallSize * Detail / UiRoot.ArtPixel)
                : (int)(MainSize * Detail / UiRoot.ArtPixel);
            if ((width != size) || (height != size))
                throw new InvalidDataException($"Icon {path} must be {size}x{size}; found {width}x{height}.");

            var settings = new TextureImporterSettings();
            importer.ReadTextureSettings(settings);
            if ((settings.spriteMeshType == SpriteMeshType.FullRect) &&
                (importer.textureType == TextureImporterType.Sprite) &&
                (importer.spriteImportMode == SpriteImportMode.Single) &&
                (importer.spritePixelsPerUnit == PixelsPerUnit) &&
                (importer.maxTextureSize == MaxSize) &&
                (importer.filterMode == FilterMode.Point) &&
                (importer.textureCompression == TextureImporterCompression.Uncompressed) &&
                (importer.wrapMode == TextureWrapMode.Clamp) &&
                importer.alphaIsTransparency &&
                !importer.mipmapEnabled)
                return;
            settings.spriteMeshType = SpriteMeshType.FullRect;
            importer.SetTextureSettings(settings);
            importer.textureType = TextureImporterType.Sprite;
            importer.spriteImportMode = SpriteImportMode.Single;
            importer.spritePixelsPerUnit = PixelsPerUnit;
            importer.mipmapEnabled = false;
            importer.alphaIsTransparency = true;
            importer.wrapMode = TextureWrapMode.Clamp;
            importer.filterMode = FilterMode.Point;
            importer.maxTextureSize = MaxSize;
            // 원본과 패킹된 아틀라스 모두 픽셀 색을 보존한다.
            importer.textureCompression = TextureImporterCompression.Uncompressed;
            importer.SaveAndReimport();
        }
    }
}
