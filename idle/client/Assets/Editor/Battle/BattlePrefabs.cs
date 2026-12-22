using System;
using System.IO;
using System.Linq;
using PortfolioIdleRpg.Views;
using TMPro;
using UnityEditor;
using UnityEngine;
using Object = UnityEngine.Object;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// 전투 월드의 프리팹(Remote/Battle)을 코드로 만든다. 배우의 클립 묶음(ActorClips)을 먼저 그리고 스테이지
    /// 배경(Backgrounds)을 임포트한다. 다시 실행하면 같은 경로의 프리팹을 덮어쓰므로 GUID와 참조가 그대로다. 그림자와 HP 바
    /// 도형의 스프라이트는 프리팹에 담기지 않고 ActorView가 실행 중에 넣는다. 배치 모드에서는 다음을 쓴다.
    /// <code>
    /// Unity -batchmode -quit -projectPath client
    ///   -executeMethod PortfolioIdleRpg.Editor.BattlePrefabs.Build
    /// </code>
    /// </summary>
    public static class BattlePrefabs
    {
        /// <summary>프리팹을 만드는 폴더의 부모. 패치로 받는 Addressables 원격 그룹이다.</summary>
        private const string ParentFolder = "Assets/Remote";

        /// <summary>프리팹을 만드는 폴더의 이름.</summary>
        private const string FolderName = "Battle";

        /// <summary>발밑 그림자 너비를 잴 때 발부터 읽는 행 수.</summary>
        private const int FootRows = 3;

        /// <summary>배우 하나가 보이는 효과 칸의 최대 수.</summary>
        private const int EffectSlots = 4;

        /// <summary>효과 칸의 아이콘 그림을 두는 폴더. 파일 이름이 Effects.icon이다.</summary>
        private const string EffectIconFolder = "Assets/Battle/EffectIcons";

        /// <summary>효과 칸 아이콘 임포트 크기의 상한(픽셀).</summary>
        private const int EffectIconMaxSize = 128;

        /// <summary>전투의 색을 조명의 유무와 관계없이 그리는 URP 스프라이트 재질.</summary>
        private const string UnlitSpriteMaterialPath =
            "Packages/com.unity.render-pipelines.universal/Runtime/Materials/Sprite-Unlit-Default.mat";

        /// <summary>배우 발밑 그림자의 그리는 순서. 모든 배우의 몸(0) 아래, 배경 근경(-10) 위다.</summary>
        private const int ShadowOrder = -3;

        /// <summary>배경 근경의 그리는 순서. 배우(0~4)보다 아래다.</summary>
        private const int NearOrder = -10;

        /// <summary>배경 원경의 그리는 순서. 근경 아래다.</summary>
        private const int FarOrder = -11;

        /// <summary>무대를 덮는 막의 그리는 순서. 배우의 효과 위, 배너 효과와 글자 아래다.</summary>
        private const int CoverOrder = 8;

        /// <summary>
        /// 클립 묶음과 배경을 그리고 Actor, Projectile, DamageText, Effect, Stage 프리팹을 만들거나 덮어쓴다.
        /// </summary>
        [MenuItem("Tools/Battle/Build Prefabs")]
        public static void Build()
        {
            AssetDatabase.Refresh(ImportAssetOptions.ForceSynchronousImport);
            TMP_FontAsset font = UiFont.GetLoginAsset();
            Material outline = UiFont.GetLoginOutline();
            if ((font == null) || (outline == null))
                throw new InvalidOperationException("Run Tools/UI/Build Font to prepare the NeoDunggeunmo Pro outline.");

            SpriteClipSet[] actorClips = ActorClips.Build();
            (SpriteClipSet projectileClips, SpriteClipSet effectClips) = FxArt.Build();
            (Sprite[] far, Sprite[] near) = Backgrounds.Build();
            Sprite[] effectIcons = ImportEffectIcons();
            if (!AssetDatabase.IsValidFolder($"{ParentFolder}/{FolderName}"))
                AssetDatabase.CreateFolder(ParentFolder, FolderName);
            BuildActor(actorClips, effectIcons);
            BuildProjectile(projectileClips);
            BuildDamageText(font, outline);
            BuildStage(far, near, effectClips, BuildEffect());
            AssetDatabase.SaveAssets();
            Debug.Log($"[Battle] Built the prefabs in {ParentFolder}/{FolderName}");
        }

        /// <summary>이전 시험 메뉴에서도 현재 전투 아트와 프리팹을 같은 설정으로 빌드한다.</summary>
        [MenuItem("Tools/Battle/Import Pixel Perfect Test Art")]
        public static void ImportPixelPerfectTestArt() => Build();

        /// <summary>
        /// 루트에 ViewRefs와 ActorView를 두고 그림자, 몸(SpriteAnimator), HP 바, 효과 칸(EffectIcons)을 자식으로 둔 배우 프리팹을
        /// 만든다. ViewRefs 항목은 actor와 effects다.
        /// </summary>
        /// <param name="clipSets">ActorView가 이름으로 고르는 클립 묶음. 0번이 기본이다.</param>
        /// <param name="effectIcons">효과 칸이 이름으로 고르는 아이콘.</param>
        private static void BuildActor(SpriteClipSet[] clipSets, Sprite[] effectIcons)
        {
            var root = new GameObject("Actor", typeof(ViewRefs), typeof(ActorView));
            try
            {
                SpriteRenderer shadow = AddSprite(root.transform, "Shadow", new Color(0f, 0f, 0f, 0.5f), ShadowOrder);
                SpriteRenderer body = AddSprite(root.transform, "Body", Color.white, 0);
                SpriteRenderer hpBack = AddSprite(root.transform, "HpBack", Color.white, 1);
                SpriteRenderer hpFill = AddSprite(
                    root.transform, "HpFill", new Color(0.35f, 0.85f, 0.35f), 2);
                var animator = body.gameObject.AddComponent<SpriteAnimator>();
                // 영웅 뒤에 서는 소환수의 몸(-2)보다는 앞이다.
                SpriteRenderer weapon = AddSprite(body.transform, "Weapon", Color.white, -1);
                Fields.Wire(animator, ("_renderer", body), ("_weapon", weapon));

                var view = root.GetComponent<ActorView>();
                EffectIcons effects = AddEffectIcons(root.transform, effectIcons);
                Fields.Wire(
                    view, ("_body", body), ("_weapon", weapon), ("_animator", animator), ("_clipSets", clipSets),
                    ("_effects", effects), ("_shadow", shadow), ("_hpBack", hpBack), ("_hpFill", hpFill));
                using var serialized = new SerializedObject(view);
                SerializedProperty silhouettes = serialized.FindProperty("_silhouettes");
                silhouettes.arraySize = clipSets.Length;
                for (int i = 0; i < clipSets.Length; i++)
                    silhouettes.GetArrayElementAtIndex(i).boxedValue = ReadSilhouette(clipSets[i].Find("idle").Frames[0]);
                serialized.ApplyModifiedPropertiesWithoutUndo();

                UiPrefabs.SetRefs(root.GetComponent<ViewRefs>(), ("actor", view), ("effects", effects));
                Save(root, "Actor");
            }
            finally
            {
                Object.DestroyImmediate(root);
            }
        }

        /// <summary>임시 그림은 텍스처를 바로 읽고, 임포트한 그림은 원본 PNG에서 읽는다.</summary>
        private static ActorSilhouette ReadSilhouette(Sprite idle)
        {
            Rect rect = idle.rect;
            var frame = new RectInt(Mathf.RoundToInt(rect.x), Mathf.RoundToInt(rect.y),
                Mathf.RoundToInt(rect.width), Mathf.RoundToInt(rect.height));
            Texture2D texture = idle.texture;
            if (texture.isReadable && !idle.packed)
                return MeasureSilhouette(texture.GetPixels32(), texture.width, frame, idle.pivot);

            string path = AssetDatabase.GetAssetPath(idle);
            var decoded = new Texture2D(2, 2);
            try
            {
                if (!decoded.LoadImage(File.ReadAllBytes(path)) || (frame.xMax > decoded.width) || (frame.yMax > decoded.height))
                    throw new InvalidDataException($"Cannot read idle sprite {idle.name} at {path}.");
                return MeasureSilhouette(decoded.GetPixels32(), decoded.width, frame, idle.pivot);
            }
            finally
            {
                Object.DestroyImmediate(decoded);
            }
        }

        /// <summary>시트 좌표에서 대기 프레임의 실루엣 경계와 바닥에서 세 행의 발 너비를 잰다.</summary>
        internal static ActorSilhouette MeasureSilhouette(Color32[] pixels, int stride, RectInt frame, Vector2 pivot)
        {
            int top = 0;
            int bottom = frame.height;
            int left = frame.width;
            int right = 0;
            int footLeft = frame.width;
            int footRight = 0;
            for (int y = 0; y < frame.height; y++)
            {
                for (int x = 0; x < frame.width; x++)
                {
                    if (pixels[((frame.y + y) * stride) + frame.x + x].a < 128)
                        continue;
                    bottom = Math.Min(bottom, y);
                    top = y + 1;
                    left = Math.Min(left, x);
                    right = Math.Max(right, x + 1);
                    if (y < bottom + FootRows)
                    {
                        footLeft = Math.Min(footLeft, x);
                        footRight = Math.Max(footRight, x + 1);
                    }
                }
            }
            if (footRight <= footLeft)
                throw new InvalidDataException("The first idle frame has no opaque pixels.");
            return new ActorSilhouette
            {
                Top = top - pivot.y,
                Bottom = bottom - pivot.y,
                Center = ((left + right) * 0.5f) - pivot.x,
                Width = right - left,
                FootCenter = ((footLeft + footRight) * 0.5f) - pivot.x,
                FootWidth = footRight - footLeft,
            };
        }

        /// <summary>화면 해상도의 캔버스에서 그릴 전투 글자 프리팹을 만든다.</summary>
        private static void BuildDamageText(TMP_FontAsset font, Material outline)
        {
            var root = new GameObject(
                "DamageText", typeof(RectTransform), typeof(ViewRefs), typeof(FloatingText), typeof(TextMeshProUGUI));
            try
            {
                var label = root.GetComponent<TextMeshProUGUI>();
                label.text = string.Empty;
                label.font = font;
                label.fontSharedMaterial = outline;
                label.isOrthographic = true;
                label.enableAutoSizing = false;
                // TMP의 직교 글리프 배율은 fontSize / pointSize × faceInfo.scale이다.
                float nativeSize = font.faceInfo.pointSize / font.faceInfo.scale;
                label.fontSize = nativeSize * BattleTextCanvas.GlyphScale(1080, number: true);
                // TMP의 자간은 em의 1/100 단위다. 두 픽셀 더 벌려 획 둘레의 테두리 사이에 틈을 남긴다.
                label.characterSpacing = 200f / nativeSize;
                label.fontStyle = FontStyles.Normal;
                label.alignment = TextAlignmentOptions.Center;
                label.textWrappingMode = TextWrappingModes.Normal;
                label.raycastTarget = false;

                var view = root.GetComponent<FloatingText>();
                Fields.Wire(view, ("_label", label));

                UiPrefabs.SetRefs(root.GetComponent<ViewRefs>(), ("text", view));
                Save(root, "DamageText");
            }
            finally
            {
                Object.DestroyImmediate(root);
            }
        }

        /// <summary>
        /// 루트에 ViewRefs, ProjectileView, SpriteRenderer, SpriteAnimator를 둔 발사체 프리팹을 만든다. ViewRefs 항목은
        /// projectile이다. 배우(정렬 순서 0~4) 위, 글자 아래에 그려진다.
        /// </summary>
        /// <param name="clips">발사체 클립 묶음.</param>
        private static void BuildProjectile(SpriteClipSet clips)
        {
            var root = new GameObject(
                "Projectile", typeof(ViewRefs), typeof(ProjectileView), typeof(SpriteRenderer), typeof(SpriteAnimator));
            try
            {
                var sprite = root.GetComponent<SpriteRenderer>();
                sprite.sortingOrder = 5;
                var animator = root.GetComponent<SpriteAnimator>();
                Fields.Wire(animator, ("_renderer", sprite));

                var view = root.GetComponent<ProjectileView>();
                Fields.Wire(view, ("_animator", animator), ("_clips", clips));

                UiPrefabs.SetRefs(root.GetComponent<ViewRefs>(), ("projectile", view));
                Save(root, "Projectile");
            }
            finally
            {
                Object.DestroyImmediate(root);
            }
        }

        /// <summary>StageView의 풀이 복제하는 비활성 효과 프리팹을 만든다.</summary>
        private static EffectView BuildEffect()
        {
            var root = new GameObject("Effect", typeof(EffectView), typeof(SpriteRenderer));
            try
            {
                var view = root.GetComponent<EffectView>();
                Fields.Wire(view, ("_renderer", root.GetComponent<SpriteRenderer>()));
                root.SetActive(false);
                ApplyUnlitSpriteMaterial(root);
                return PrefabIds.Save(root, $"{ActorClips.Folder}/Effect.prefab").GetComponent<EffectView>();
            }
            finally
            {
                Object.DestroyImmediate(root);
            }
        }

        /// <summary>두 겹의 배경과 덮개, 효과 풀의 프리팹과 클립 묶음을 무대에 연결한다.</summary>
        private static void BuildStage(Sprite[] far, Sprite[] near, SpriteClipSet effectClips, EffectView effectPrefab)
        {
            var root = new GameObject("Stage", typeof(ViewRefs), typeof(StageView));
            try
            {
                SpriteRenderer farLayer = AddLayer(root.transform, "Far", far[0], FarOrder);
                SpriteRenderer nearLayer = AddLayer(root.transform, "Near", near[0], NearOrder);
                SpriteRenderer cover = AddSprite(root.transform, "Cover", Color.clear, CoverOrder);

                var view = root.GetComponent<StageView>();
                Fields.Wire(
                    view, ("_far", farLayer), ("_near", nearLayer), ("_fars", far), ("_nears", near),
                    ("_cover", cover), ("_effectClips", effectClips), ("_effectPrefab", effectPrefab));

                UiPrefabs.SetRefs(root.GetComponent<ViewRefs>(), ("stage", view));
                Save(root, "Stage");
            }
            finally
            {
                Object.DestroyImmediate(root);
            }
        }

        /// <summary>효과 칸과 그 아래의 남은 시간 막대 EffectSlots쌍을 가진 Effects 자식을 만든다.</summary>
        /// <param name="parent">배우의 루트.</param>
        /// <param name="sprites">칸이 이름으로 고르는 아이콘.</param>
        /// <returns>만든 EffectIcons.</returns>
        private static EffectIcons AddEffectIcons(Transform parent, Sprite[] sprites)
        {
            var child = new GameObject("Effects", typeof(EffectIcons));
            child.transform.SetParent(parent, false);
            var effects = child.GetComponent<EffectIcons>();
            var icons = new SpriteRenderer[EffectSlots];
            var bars = new SpriteRenderer[EffectSlots];
            for (int i = 0; i < EffectSlots; i++)
            {
                icons[i] = AddSprite(child.transform, $"Icon{i}", Color.white, 3);
                bars[i] = AddSprite(child.transform, $"Bar{i}", Color.white, 4);
            }
            Fields.Wire(effects, ("_sprites", sprites), ("_icons", icons), ("_bars", bars));
            return effects;
        }

        /// <summary>
        /// 효과 칸의 10×10 원본 아이콘을 월드 픽셀 밀도로 임포트한다.
        /// </summary>
        /// <returns>이름순의 아이콘.</returns>
        private static Sprite[] ImportEffectIcons()
        {
            string[] paths = Directory.GetFiles(EffectIconFolder, "*.png")
                .OrderBy(path => path, System.StringComparer.Ordinal)
                .ToArray();
            foreach (string path in paths)
            {
                var importer = (TextureImporter)AssetImporter.GetAtPath(path);
                importer.GetSourceTextureWidthAndHeight(out int width, out int height);
                if ((width != EffectIcons.IconPixels) || (height != EffectIcons.IconPixels))
                    throw new InvalidDataException($"Expected a {EffectIcons.IconPixels}×{EffectIcons.IconPixels} effect icon at {path}");
                importer.textureType = TextureImporterType.Sprite;
                importer.spriteImportMode = SpriteImportMode.Single;
                importer.spritePixelsPerUnit = BattleArt.WorldPixelsPerUnit;
                importer.maxTextureSize = EffectIconMaxSize;
                importer.npotScale = TextureImporterNPOTScale.None;
                importer.mipmapEnabled = false;
                importer.alphaIsTransparency = true;
                importer.wrapMode = TextureWrapMode.Clamp;
                importer.filterMode = FilterMode.Point;
                importer.textureCompression = TextureImporterCompression.Uncompressed;
                importer.SaveAndReimport();
            }
            return paths.Select(path => AssetDatabase.LoadAssetAtPath<Sprite>(path)).ToArray();
        }

        /// <summary>
        /// 배경의 한 겹을 그리는 자식을 만든다. 그림 세 장을 가로로 이어, StageView.Scroll이 반 장까지 밀어도 넓은 화면의
        /// 양옆이 비지 않게 한다.
        /// </summary>
        /// <param name="parent">무대의 루트.</param>
        /// <param name="name">오브젝트 이름.</param>
        /// <param name="sprite">처음 그림.</param>
        /// <param name="sortingOrder">그리는 순서.</param>
        /// <returns>만든 SpriteRenderer.</returns>
        private static SpriteRenderer AddLayer(Transform parent, string name, Sprite sprite, int sortingOrder)
        {
            SpriteRenderer layer = AddSprite(parent, name, Color.white, sortingOrder);
            layer.drawMode = SpriteDrawMode.Tiled;
            StageView.SetLayer(layer, sprite);
            return layer;
        }

        /// <summary>SpriteRenderer 하나를 가진 자식 오브젝트를 만든다.</summary>
        /// <param name="parent">부모 Transform.</param>
        /// <param name="name">오브젝트 이름.</param>
        /// <param name="color">스프라이트의 색.</param>
        /// <param name="sortingOrder">그리는 순서. 클수록 위에 그려진다.</param>
        /// <returns>만든 SpriteRenderer.</returns>
        private static SpriteRenderer AddSprite(
            Transform parent, string name, Color color, int sortingOrder)
        {
            var child = new GameObject(name, typeof(SpriteRenderer));
            child.transform.SetParent(parent, false);
            var sprite = child.GetComponent<SpriteRenderer>();
            sprite.color = color;
            sprite.sortingOrder = sortingOrder;
            return sprite;
        }

        /// <summary>전투 스프라이트가 2D Renderer에서 조명 없이 원래 색으로 보이게 한다.</summary>
        private static void ApplyUnlitSpriteMaterial(GameObject root)
        {
            SpriteRenderer[] sprites = root.GetComponentsInChildren<SpriteRenderer>(true);
            if (sprites.Length == 0)
                return;
            Material material = AssetDatabase.LoadAssetAtPath<Material>(UnlitSpriteMaterialPath);
            if (material == null)
                throw new FileNotFoundException($"No URP sprite material at {UnlitSpriteMaterialPath}");
            foreach (SpriteRenderer sprite in sprites)
                sprite.sharedMaterial = material;
        }

        /// <summary>오브젝트를 폴더의 프리팹으로 저장한다. 있으면 덮어쓰고 지난 파일의 fileID를 그대로 둔다.</summary>
        /// <param name="root">프리팹의 루트.</param>
        /// <param name="name">프리팹 이름(확장자 제외).</param>
        private static void Save(GameObject root, string name)
        {
            ApplyUnlitSpriteMaterial(root);
            PrefabIds.Save(root, $"{ParentFolder}/{FolderName}/{name}.prefab");
        }
    }
}
