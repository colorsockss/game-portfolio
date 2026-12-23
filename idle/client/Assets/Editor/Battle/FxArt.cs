using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using PortfolioIdleRpg.Views;
using UnityEditor;
using UnityEditor.U2D.Sprites;
using UnityEngine;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>pixelfx로 그린 아틀라스의 배치·피벗·FPS를 전투 클립으로 굽는다.</summary>
    internal static class FxArt
    {
        /// <summary>시트 내보내기 스크립트가 아틀라스와 배치를 쓰는 경로.</summary>
        private const string AtlasPath = "Assets/Battle/Fx/Atlas";

        /// <summary>발사체가 쓰는 클립. 0번은 데이터에 없는 발사체를 대신하는 구다.</summary>
        private static readonly string[] s_projectileNames = { "orb", "arrow", "blob", "rock" };

        /// <summary>발사체와 나머지 전투 효과 클립을 같은 월드 밀도의 텍스처에서 만든다.</summary>
        internal static (SpriteClipSet Projectiles, SpriteClipSet Effects) Build()
        {
            AtlasData layout = JsonUtility.FromJson<AtlasData>(File.ReadAllText($"{AtlasPath}.json"));
            string texturePath = $"{AtlasPath}.png";
            var importer = AssetImporter.GetAtPath(texturePath) as TextureImporter;
            if (importer == null)
                throw new FileNotFoundException($"No battle effect atlas at {texturePath}");
            importer.GetSourceTextureWidthAndHeight(out int width, out int height);
            if ((width != layout.width) || (height != layout.height))
                throw new InvalidDataException($"Battle effect atlas dimensions do not match {AtlasPath}.json");

            importer.textureType = TextureImporterType.Sprite;
            importer.textureShape = TextureImporterShape.Texture2D;
            importer.spriteImportMode = SpriteImportMode.Multiple;
            importer.spritePixelsPerUnit = BattleArt.WorldPixelsPerUnit;
            importer.maxTextureSize = Mathf.Max(width, height);
            importer.npotScale = TextureImporterNPOTScale.None;
            importer.mipmapEnabled = false;
            importer.isReadable = false;
            importer.alphaIsTransparency = true;
            importer.wrapMode = TextureWrapMode.Clamp;
            importer.filterMode = FilterMode.Point;
            importer.textureCompression = TextureImporterCompression.Uncompressed;
            var settings = new TextureImporterSettings();
            importer.ReadTextureSettings(settings);
            settings.spriteMeshType = SpriteMeshType.FullRect;
            importer.SetTextureSettings(settings);
            Slice(importer, layout);

            Dictionary<string, Sprite> sprites = AssetDatabase.LoadAllAssetsAtPath(texturePath).OfType<Sprite>()
                .ToDictionary(sprite => sprite.name, StringComparer.Ordinal);
            Dictionary<string, SpriteClip> clips = layout.clips.ToDictionary(clip => clip.id, clip => new SpriteClip
            {
                Name = clip.id,
                FramesPerSecond = clip.fps,
                Loop = clip.loop,
                Frames = clip.frames.Select((_, index) => sprites[FrameName(clip.id, index)]).ToArray(),
            }, StringComparer.Ordinal);
            return (
                ActorClips.SaveImported("projectiles", s_projectileNames.Select(name => clips[name]).ToArray()),
                ActorClips.SaveImported("effects", clips.Values.Where(clip => !s_projectileNames.Contains(clip.Name)).ToArray()));
        }

        /// <summary>위에서 아래로 적힌 내보내기 좌표를 Unity 좌표로 바꾸고, 이름이 같은 스프라이트의 ID를 유지한다.</summary>
        private static void Slice(TextureImporter importer, AtlasData layout)
        {
            var factory = new SpriteDataProviderFactories();
            factory.Init();
            ISpriteEditorDataProvider provider = factory.GetSpriteEditorDataProviderFromObject(importer);
            provider.InitSpriteEditorDataProvider();
            var capability = provider.GetDataProvider<ISpriteFrameEditCapability>();
            if ((capability == null)
                || !capability.GetEditCapability().HasCapability(EEditCapability.CreateAndDeleteSprite))
                throw new InvalidOperationException($"{importer.assetPath} cannot be sliced");

            Dictionary<string, GUID> ids = provider.GetSpriteRects()
                .ToDictionary(rect => rect.name, rect => rect.spriteID, StringComparer.Ordinal);
            SpriteRect[] rects = layout.clips.SelectMany(clip => clip.frames.Select((frame, index) =>
            {
                string name = FrameName(clip.id, index);
                return new SpriteRect
                {
                    name = name,
                    rect = new Rect(frame.x, layout.height - frame.y - frame.h, frame.w, frame.h),
                    alignment = SpriteAlignment.Custom,
                    pivot = new Vector2(frame.pivotX / (float)frame.w, 1f - (frame.pivotY / (float)frame.h)),
                    spriteID = ids.TryGetValue(name, out GUID id) ? id : GUID.Generate(),
                };
            })).ToArray();
            provider.SetSpriteRects(rects);
            provider.GetDataProvider<ISpriteNameFileIdDataProvider>()?.SetNameFileIdPairs(
                rects.Select(rect => new SpriteNameFileIdPair(rect.name, rect.spriteID)).ToList());
            provider.Apply();
            importer.SaveAndReimport();
        }

        /// <summary>클립 안에서 스프라이트 프레임을 찾는 이름.</summary>
        private static string FrameName(string name, int index) => $"{name}_{index}";

        /// <summary>내보낸 아틀라스의 크기와 클립 목록.</summary>
        [Serializable]
        private sealed class AtlasData
        {
            public int width;
            public int height;
            public ClipData[] clips;
        }

        /// <summary>클립 하나의 내보낸 메타데이터.</summary>
        [Serializable]
        private sealed class ClipData
        {
            public string id;
            public float fps;
            public bool loop;
            public FrameData[] frames;
        }

        /// <summary>프레임의 사각형과 프레임 안 피벗. 둘 다 왼쪽 위에서 픽셀 수로 쓴다.</summary>
        [Serializable]
        private sealed class FrameData
        {
            public int x;
            public int y;
            public int w;
            public int h;
            public int pivotX;
            public int pivotY;
        }
    }
}
