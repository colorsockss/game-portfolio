using System.Collections.Generic;
using System.IO;
using System.Linq;
using PortfolioIdleRpg.Views;
using UnityEditor;
using UnityEditor.U2D.Sprites;
using UnityEngine;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// 배우의 그림(Assets/Battle/Actors/묶음 이름/클립 이름.png)을 클립 프레임으로 임포트한다. 그림은 정사각 프레임을 왼쪽부터
    /// 가로로 이은 픽셀 아트 시트다. 가로 피벗은 가운데, 세로 피벗은 첫 대기 프레임의 접지선에 둔다.
    /// </summary>
    internal static class ActorArt
    {
        /// <summary>그림 폴더. 하위 폴더 이름이 클립 묶음의 이름(hero 등)이다.</summary>
        internal const string Folder = "Assets/Battle/Actors";

        /// <summary>프레임 한 변의 최소 픽셀 수. 가로로 넓은 동작은 더 큰 정사각 여백을 쓴다.</summary>
        private const int MinimumFrameSize = 16;

        /// <summary>손에 드는 무기의 그림 폴더. 하위 폴더가 무기 하나이고 파일 이름이 그린 각도다.</summary>
        internal const string WeaponFolder = "Assets/Battle/Weapons";

        /// <summary>그림이 있는 묶음의 이름(그림 폴더의 하위 폴더 이름).</summary>
        /// <returns>묶음의 이름. 그림 폴더가 없으면 비어 있다.</returns>
        internal static IEnumerable<string> Sets() => AssetDatabase.IsValidFolder(Folder)
            ? AssetDatabase.GetSubFolders(Folder).Select(Path.GetFileName)
            : Enumerable.Empty<string>();

        /// <summary>첫 대기 프레임의 가장 낮은 불투명 행 아래 경계를 시트 위에서 센다.</summary>
        internal static int ReadGroundRow(string set)
        {
            string path = $"{Folder}/{set}/idle.png";
            var texture = new Texture2D(2, 2);
            try
            {
                if (!texture.LoadImage(File.ReadAllBytes(path)) || (texture.width < texture.height))
                    throw new InvalidDataException($"Cannot read actor idle sheet {path}.");

                Color32[] pixels = texture.GetPixels32();
                for (int row = 0; row < texture.height; row++)
                {
                    for (int column = 0; column < texture.height; column++)
                    {
                        if (pixels[(row * texture.width) + column].a >= 128)
                            return texture.height - row;
                    }
                }
                throw new InvalidDataException($"The first idle frame in {path} has no opaque pixels.");
            }
            finally
            {
                Object.DestroyImmediate(texture);
            }
        }

        /// <summary>시트의 너비와 높이로 센 정사각 프레임의 수.</summary>
        internal static int FrameCount(string set, string clip)
        {
            string path = $"{Folder}/{set}/{clip}.png";
            var importer = AssetImporter.GetAtPath(path) as TextureImporter;
            if (importer == null)
                throw new FileNotFoundException($"No actor picture {path}");
            importer.GetSourceTextureWidthAndHeight(out int width, out int height);
            return width / height;
        }

        /// <summary>
        /// 클립 하나의 그림을 임포트 설정과 프레임 자르기까지 맞추고 프레임을 차례로 돌려준다. 다시 해도 같은 이름의 프레임은
        /// 같은 스프라이트 ID를 써서 묶음의 참조가 그대로다.
        /// </summary>
        /// <param name="set">클립 묶음의 이름.</param>
        /// <param name="clip">클립 이름(파일 이름).</param>
        /// <param name="frames">프레임 수. 그림의 너비가 이것과 맞지 않으면 던진다.</param>
        /// <param name="groundRow">시트 위에서 센 이 배우의 공용 접지선.</param>
        /// <returns>프레임 스프라이트.</returns>
        internal static Sprite[] Import(string set, string clip, int frames, int groundRow)
        {
            string path = $"{Folder}/{set}/{clip}.png";
            var importer = AssetImporter.GetAtPath(path) as TextureImporter;
            if (importer == null)
                throw new FileNotFoundException($"No actor picture {path}");
            importer.GetSourceTextureWidthAndHeight(out int width, out int height);
            int frameSize = height;
            if ((frameSize < MinimumFrameSize) || (width != frameSize * frames))
                throw new InvalidDataException($"{path} is {width}x{height}, expected {frames} square frames of at least {MinimumFrameSize}px");
            if (groundRow > frameSize)
                throw new InvalidDataException($"Idle ground row {groundRow} is outside {path}.");

            Configure(importer, SpriteImportMode.Multiple);
            Slice(importer, set, clip, frames, frameSize, groundRow);
            importer.SaveAndReimport();

            Dictionary<string, Sprite> sprites = AssetDatabase.LoadAllAssetsAtPath(path).OfType<Sprite>()
                .ToDictionary(sprite => sprite.name);
            return Enumerable.Range(0, frames).Select(i => sprites[FrameName(set, clip, i)]).ToArray();
        }

        /// <summary>무기 그림 한 장을 배우와 같은 격자로 임포트한다. 자루를 쥐는 칸이 정가운데인 홀수 정사각형이다.</summary>
        /// <param name="name">무기 폴더 아래의 경로(sword/27 등). 확장자는 뺀다.</param>
        /// <returns>피벗이 자루에 있는 스프라이트.</returns>
        internal static Sprite ImportWeapon(string name)
        {
            string path = $"{WeaponFolder}/{name}.png";
            var importer = AssetImporter.GetAtPath(path) as TextureImporter;
            if (importer == null)
                throw new FileNotFoundException($"No weapon picture {path}");
            importer.GetSourceTextureWidthAndHeight(out int width, out int height);
            if ((width != height) || (width % 2 == 0))
                throw new InvalidDataException($"{path} is {width}x{height}, expected an odd square centered on the grip");

            Configure(importer, SpriteImportMode.Single);
            importer.spritePivot = new Vector2(0.5f, 0.5f);
            importer.SaveAndReimport();
            return AssetDatabase.LoadAssetAtPath<Sprite>(path);
        }

        /// <summary>배우와 무기의 픽셀 아트가 함께 쓰는 임포트 설정.</summary>
        private static void Configure(TextureImporter importer, SpriteImportMode mode)
        {
            importer.textureType = TextureImporterType.Sprite;
            importer.spriteImportMode = mode;
            importer.spritePixelsPerUnit = BattleArt.WorldPixelsPerUnit;
            importer.npotScale = TextureImporterNPOTScale.None;
            importer.mipmapEnabled = false;
            importer.alphaIsTransparency = true;
            importer.wrapMode = TextureWrapMode.Clamp;
            importer.filterMode = FilterMode.Point;
            // 작은 픽셀 아트 시트의 색과 외곽선을 보존한다.
            importer.textureCompression = TextureImporterCompression.Uncompressed;
        }

        /// <summary>그림을 왼쪽부터 프레임 칸으로 자르고 피벗을 픽셀 경계에 둔다.</summary>
        /// <param name="importer">그림의 임포터.</param>
        /// <param name="set">클립 묶음의 이름.</param>
        /// <param name="clip">클립 이름.</param>
        /// <param name="frames">프레임 수.</param>
        /// <param name="frameSize">시트 높이로 정한 정사각 프레임의 한 변.</param>
        /// <param name="groundRow">모든 클립이 공유하는 접지선.</param>
        private static void Slice(TextureImporter importer, string set, string clip, int frames, int frameSize, int groundRow)
        {
            var factory = new SpriteDataProviderFactories();
            factory.Init();
            ISpriteEditorDataProvider provider = factory.GetSpriteEditorDataProviderFromObject(importer);
            provider.InitSpriteEditorDataProvider();
            var capability = provider.GetDataProvider<ISpriteFrameEditCapability>();
            if ((capability == null) || !capability.GetEditCapability().HasCapability(EEditCapability.CreateAndDeleteSprite))
                throw new System.InvalidOperationException($"{importer.assetPath} cannot be sliced");

            // 이름이 같은 프레임은 전의 ID를 그대로 써서, 묶음이 가리키는 스프라이트가 바뀌지 않게 한다.
            Dictionary<string, GUID> ids = provider.GetSpriteRects().ToDictionary(rect => rect.name, rect => rect.spriteID);
            float center = (frameSize / 2) / (float)frameSize;
            float pivotY = (frameSize - groundRow) / (float)frameSize;
            SpriteRect[] rects = Enumerable.Range(0, frames).Select(i =>
            {
                string name = FrameName(set, clip, i);
                return new SpriteRect
                {
                    name = name,
                    rect = new Rect(i * frameSize, 0f, frameSize, frameSize),
                    alignment = SpriteAlignment.Custom,
                    pivot = new Vector2(center, pivotY),
                    spriteID = ids.TryGetValue(name, out GUID id) ? id : GUID.Generate(),
                };
            }).ToArray();
            provider.SetSpriteRects(rects);
            provider.GetDataProvider<ISpriteNameFileIdDataProvider>()?.SetNameFileIdPairs(
                rects.Select(rect => new SpriteNameFileIdPair(rect.name, rect.spriteID)).ToList());
            provider.Apply();
        }

        /// <summary>프레임 스프라이트의 이름. 임시 그림의 하위 스프라이트와 같은 모양이다.</summary>
        /// <param name="set">클립 묶음의 이름.</param>
        /// <param name="clip">클립 이름.</param>
        /// <param name="index">프레임 번호.</param>
        /// <returns>이름.</returns>
        private static string FrameName(string set, string clip, int index) => $"{set}_{clip}_{index}";
    }
}
