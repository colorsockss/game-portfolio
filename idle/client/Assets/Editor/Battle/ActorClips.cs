using System.Collections.Generic;
using System.IO;
using System.Linq;
using PortfolioIdleRpg.Views;
using UnityEditor;
using UnityEngine;
using Object = UnityEngine.Object;

namespace PortfolioIdleRpg.Editor
{
    /// <summary>
    /// 배우의 클립 묶음(Assets/Battle/Clips의 hero, monster, boss, summon 등)을 만든다. 그림
    /// (ActorArt, Assets/Battle/Actors/묶음 이름)이 있는 묶음은 그 그림의 프레임을 쓰고, 없는 묶음은 그림이 생기기 전(62–63)까지
    /// 쓰는 임시 클립을 코드로 그린다. Names에 없는 그림 폴더에는 걷기를 포함하고, special.png가 있으면 보스 전용 공격도
    /// 더한다. 임시 그림 한 프레임은 24×24 픽셀이고 대기의 몸이 약 14픽셀이다. 흰 몸에 어두운 눈과 표시를 그려 ActorView가 입히는
    /// 색이 몸에만 보이게 한다. 텍스처와 스프라이트는 묶음 에셋의 하위 에셋이다. 다시 실행하면 같은 경로의
    /// 묶음을 다시 그리며 이름·크기·밀도가 맞는 하위 에셋과 묶음의 GUID를 유지한다.
    /// </summary>
    internal static class ActorClips
    {
        /// <summary>묶음을 두는 폴더.</summary>
        internal const string Folder = "Assets/Battle/Clips";

        /// <summary>프레임 한 변의 픽셀 수. 몸 밖의 휘두름 자국이 들어갈 만큼 몸보다 크다.</summary>
        private const int FrameSize = 24;

        /// <summary>아래에서 센 몸의 바닥이자 세로 피벗의 픽셀 줄.</summary>
        private const int Ground = 6;

        /// <summary>몸의 테두리 색.</summary>
        private static readonly Color s_outline = new Color(0.55f, 0.55f, 0.55f, 1f);

        /// <summary>눈과 입의 색.</summary>
        private static readonly Color s_feature = new Color(0.1f, 0.1f, 0.12f, 1f);

        /// <summary>
        /// 만드는 묶음의 이름. 묶음 에셋의 이름이 곧 TS가 ActorView.Setup에 넘기는 키이고, 0번이 키가 맞는 묶음이
        /// 없을 때 쓰는 묶음이다.
        /// </summary>
        internal static readonly string[] Names = { "hero", "monster", "boss", "summon" };

        /// <summary>걷기 한 바퀴의 기본 시간(초).</summary>
        private const float WalkSeconds = 0.5f;

        /// <summary>느리고 보폭이 큰 배우의 걷기 한 바퀴(초). 이동 속도와 맞아야 발이 미끄러지지 않는다.</summary>
        private static readonly Dictionary<string, float> s_slowWalkSeconds = new Dictionary<string, float>
        {
            ["rock_golem"] = 1f,
            ["ogre_chief"] = 0.75f,
        };

        /// <summary>눈의 모양.</summary>
        private enum Eyes
        {
            /// <summary>뜬 눈.</summary>
            Open,

            /// <summary>감은 눈(가로줄).</summary>
            Closed,

            /// <summary>쓰러진 눈(X).</summary>
            Cross,

            /// <summary>눈 없음.</summary>
            None,
        }

        /// <summary>몸 밖에 더 그리는 표시.</summary>
        private enum Mark
        {
            /// <summary>표시 없음.</summary>
            None,

            /// <summary>앞쪽의 휘두름 자국.</summary>
            Swipe,

            /// <summary>머리 위의 가시(보스 전용).</summary>
            Spikes,

            /// <summary>벌린 입과 휘두름 자국(보스 전용 타격).</summary>
            Roar,
        }

        /// <summary>Tools/Battle/Build Prefabs가 프리팹보다 먼저 부른다.</summary>
        /// <returns>Names 순서의 배우 묶음 뒤에 몬스터 그림의 묶음.</returns>
        internal static SpriteClipSet[] Build()
        {
            CreateFolders(Folder);
            var sets = new List<SpriteClipSet>
            {
                SaveArt("hero", Hero()),
                Save("monster", Monster()),
                Save("boss", Boss()),
                Save("summon", Monster()),
            };
            foreach (string name in ActorArt.Sets().Where(name => !Names.Contains(name)))
            {
                List<ClipSpec> clips = File.Exists($"{ActorArt.Folder}/{name}/special.png") ? Boss() : Monster();
                clips.Add(Walk(name));
                sets.Add(SaveArt(name, clips));
            }
            return sets.ToArray();
        }

        /// <summary>외부 시트에서 임포트한 클립을 저장한다. 기존 묶음의 GUID를 유지한다.</summary>
        internal static SpriteClipSet SaveImported(string name, SpriteClip[] clips)
        {
            SpriteClipSet set = Prepare(name);
            var serialized = new SerializedObject(set);
            SerializedProperty list = serialized.FindProperty("_clips");
            list.arraySize = clips.Length;
            for (var i = 0; i < clips.Length; i++)
            {
                SpriteClip clip = clips[i];
                SetClip(list.GetArrayElementAtIndex(i), clip.Name, clip.FramesPerSecond, clip.Loop,
                    clip.ImpactFrame, clip.Frames, clip._launchPoints);
            }
            serialized.ApplyModifiedPropertiesWithoutUndo();
            return set;
        }

        /// <summary>
        /// 영웅: 대기, 걷기, 공격, 시전, 피격, 사망. 언제나 그림을 쓰므로 프레임 수만 정한다. 화면 밖에서 나오지 않아 등장
        /// 클립이 없다.
        /// </summary>
        /// <returns>클립의 명세.</returns>
        private static List<ClipSpec> Hero() => new List<ClipSpec>
        {
            new ClipSpec("idle", 5f, true, -1, 4),
            new ClipSpec("walk", 12f, true, -1, 6),
            new ClipSpec("attack", 12f, false, 2, 5),
            new ClipSpec("cast", 10f, false, 2, 5),
            new ClipSpec("hit", 12f, false, -1, 2),
            new ClipSpec("die", 8f, false, -1, 4),
        };

        /// <summary>몬스터: 등장(뛰어 옴. 걷기도 이것으로 대신한다), 공격, 피격, 사망. 시전은 공격으로 대신한다.</summary>
        /// <returns>클립의 명세.</returns>
        private static List<ClipSpec> Monster() => new List<ClipSpec>
        {
            Idle(),
            Enter(),
            Attack(),
            Hit(),
            Die(),
        };

        /// <summary>보스: 몬스터의 클립에 보스 전용(special) 포효 공격을 더한다.</summary>
        /// <returns>클립의 명세.</returns>
        private static List<ClipSpec> Boss()
        {
            List<ClipSpec> clips = Monster();
            clips.Add(new ClipSpec("special", 8f, false, 3)
            {
                new Frame(15, 15, 0, 0, Eyes.Open, Mark.Spikes),
                new Frame(16, 16, -1, 0, Eyes.Open, Mark.Spikes),
                new Frame(17, 16, -1, 0, Eyes.Closed, Mark.Spikes),
                new Frame(18, 12, 1, 0, Eyes.Open, Mark.Roar),
                new Frame(15, 13, 0, 0, Eyes.Open, Mark.None),
            });
            return clips;
        }

        /// <summary>숨 쉬듯 커졌다 작아지는 대기(반복).</summary>
        /// <returns>클립의 명세.</returns>
        private static ClipSpec Idle() => new ClipSpec("idle", 4f, true, -1)
        {
            new Frame(14, 13, 0, 0, Eyes.Open, Mark.None),
            new Frame(14, 14, 0, 0, Eyes.Open, Mark.None),
        };

        /// <summary>시트의 모든 프레임으로 좌우 한 걸음씩을 도는 걷기(반복). 한 바퀴의 시간은 프레임 수가 아니라 배우가 정한다.</summary>
        /// <param name="name">묶음의 이름.</param>
        /// <returns>클립의 명세.</returns>
        private static ClipSpec Walk(string name)
        {
            int frames = ActorArt.FrameCount(name, "walk");
            float seconds = s_slowWalkSeconds.TryGetValue(name, out float slow) ? slow : WalkSeconds;
            return new ClipSpec("walk", frames / seconds, true, -1, frames);
        }

        /// <summary>깡충 뛰며 오는 등장(반복).</summary>
        /// <returns>클립의 명세.</returns>
        private static ClipSpec Enter() => new ClipSpec("enter", 8f, true, -1)
        {
            new Frame(13, 14, 0, 2, Eyes.Open, Mark.None),
            new Frame(15, 12, 0, 0, Eyes.Open, Mark.None),
        };

        /// <summary>뒤로 움츠렸다가 앞으로 늘어나며 휘두르는 공격. 타격은 2번 프레임(선딜레이 1/6초)이다.</summary>
        /// <returns>클립의 명세.</returns>
        private static ClipSpec Attack() => new ClipSpec("attack", 12f, false, 2)
        {
            new Frame(13, 14, -1, 0, Eyes.Open, Mark.None),
            new Frame(12, 14, -2, 0, Eyes.Closed, Mark.None),
            new Frame(16, 12, 1, 0, Eyes.Open, Mark.Swipe),
            new Frame(15, 13, 1, 0, Eyes.Open, Mark.None),
        };

        /// <summary>납작하게 눌렸다 돌아오는 피격.</summary>
        /// <returns>클립의 명세.</returns>
        private static ClipSpec Hit() => new ClipSpec("hit", 12f, false, -1)
        {
            new Frame(16, 11, -1, 0, Eyes.Closed, Mark.None),
            new Frame(15, 12, 0, 0, Eyes.Closed, Mark.None),
        };

        /// <summary>바닥으로 퍼지는 사망. 마지막 프레임에 멈춘다.</summary>
        /// <returns>클립의 명세.</returns>
        private static ClipSpec Die() => new ClipSpec("die", 10f, false, -1)
        {
            new Frame(15, 12, 0, 0, Eyes.Cross, Mark.None),
            new Frame(17, 8, 0, 0, Eyes.Cross, Mark.None),
            new Frame(18, 4, 0, 0, Eyes.None, Mark.None),
        };

        /// <summary>오른쪽을 보는 원본으로 묶음 하나를 그려 에셋으로 저장한다.</summary>
        /// <param name="name">묶음(에셋)의 이름.</param>
        /// <param name="clips">클립의 명세.</param>
        /// <returns>저장한 묶음.</returns>
        private static SpriteClipSet Save(string name, List<ClipSpec> clips)
        {
            SpriteClipSet set = Prepare(name, clearSubAssets: false);
            Object[] existing = AssetDatabase.LoadAllAssetRepresentationsAtPath(AssetDatabase.GetAssetPath(set));
            var unused = new HashSet<Object>(existing);
            int count = 0;
            foreach (ClipSpec clip in clips)
                count += clip.Frames.Count;
            int width = FrameSize * count;
            Texture2D texture = existing.OfType<Texture2D>().FirstOrDefault(candidate =>
                (candidate.width == width) && (candidate.height == FrameSize) && candidate.isReadable);
            if (texture == null)
            {
                texture = new Texture2D(width, FrameSize, TextureFormat.RGBA32, false) { name = name };
                AssetDatabase.AddObjectToAsset(texture, set);
            }
            unused.Remove(texture);
            texture.filterMode = FilterMode.Point;
            texture.wrapMode = TextureWrapMode.Clamp;
            texture.SetPixels32(new Color32[texture.width * texture.height]);
            ILookup<string, Sprite> existingSprites = existing.OfType<Sprite>().ToLookup(sprite => sprite.name);
            var pivot = new Vector2(FrameSize * 0.5f, Ground);

            var serialized = new SerializedObject(set);
            SerializedProperty list = serialized.FindProperty("_clips");
            list.arraySize = clips.Count;
            int column = 0;
            for (int c = 0; c < clips.Count; c++)
            {
                ClipSpec clip = clips[c];
                var sprites = new Sprite[clip.Frames.Count];
                for (int f = 0; f < clip.Frames.Count; f++)
                {
                    int left = column * FrameSize;
                    Draw(texture, left, clip.Frames[f]);
                    var rect = new Rect(left, 0f, FrameSize, FrameSize);
                    string spriteName = $"{name}_{clip.Name}_{f}";
                    Sprite sprite = existingSprites[spriteName].FirstOrDefault(candidate =>
                        (candidate.texture == texture) && (candidate.rect == rect)
                        && (candidate.pixelsPerUnit == BattleArt.WorldPixelsPerUnit) && (candidate.pivot == pivot));
                    if (sprite == null)
                    {
                        sprite = Sprite.Create(texture, rect, pivot / FrameSize,
                            BattleArt.WorldPixelsPerUnit, 0, SpriteMeshType.FullRect);
                        sprite.name = spriteName;
                        AssetDatabase.AddObjectToAsset(sprite, set);
                    }
                    unused.Remove(sprite);
                    sprites[f] = sprite;
                    column++;
                }
                SetClip(list.GetArrayElementAtIndex(c), clip, sprites);
            }
            texture.Apply();
            serialized.ApplyModifiedPropertiesWithoutUndo();
            RemoveSubAssets(unused);
            EditorUtility.SetDirty(texture);
            EditorUtility.SetDirty(set);
            AssetDatabase.SaveAssets();
            return set;
        }

        /// <summary>
        /// 그림(ActorArt)의 프레임으로 묶음을 저장한다. 클립의 이름, 초당 프레임, 반복, 타격 프레임은 임시 클립의 명세와 같고
        /// 프레임 수가 다르면 ActorArt가 던진다.
        /// </summary>
        /// <param name="name">묶음(에셋)의 이름이자 그림 폴더의 이름.</param>
        /// <param name="clips">클립의 명세. 프레임의 모양은 쓰지 않고 수만 쓴다.</param>
        /// <returns>저장한 묶음.</returns>
        private static SpriteClipSet SaveArt(string name, List<ClipSpec> clips)
        {
            int groundRow = ActorArt.ReadGroundRow(name);
            SpriteClipSet set = Prepare(name);
            var serialized = new SerializedObject(set);
            SerializedProperty list = serialized.FindProperty("_clips");
            list.arraySize = clips.Count;
            for (int c = 0; c < clips.Count; c++)
            {
                ClipSpec clip = clips[c];
                Sprite[] frames = ActorArt.Import(name, clip.Name, clip.Frames.Count, groundRow);
                SetClip(list.GetArrayElementAtIndex(c), clip, frames, ReadLaunchPoints(name, clip.Name, frames),
                    ReadWeapons(name, clip.Name, frames));
            }
            serialized.ApplyModifiedPropertiesWithoutUndo();
            EditorUtility.SetDirty(set);
            AssetDatabase.SaveAssets();
            return set;
        }

        /// <summary>경로의 묶음을 불러오거나 만들고, 필요하면 전에 그린 하위 에셋을 지운다.</summary>
        /// <param name="name">묶음(에셋)의 이름.</param>
        /// <param name="clearSubAssets">외부 시트를 읽을 때 임시 그림을 지운다.</param>
        /// <returns>저장할 묶음.</returns>
        private static SpriteClipSet Prepare(string name, bool clearSubAssets = true)
        {
            string path = $"{Folder}/{name}.asset";
            var set = AssetDatabase.LoadAssetAtPath<SpriteClipSet>(path);
            if (set == null)
            {
                set = ScriptableObject.CreateInstance<SpriteClipSet>();
                AssetDatabase.CreateAsset(set, path);
            }
            if (clearSubAssets)
                RemoveSubAssets(AssetDatabase.LoadAllAssetRepresentationsAtPath(path));
            return set;
        }

        /// <summary>묶음에서 더 이상 참조하지 않는 하위 에셋을 지운다.</summary>
        private static void RemoveSubAssets(IEnumerable<Object> assets)
        {
            foreach (Object old in assets)
            {
                AssetDatabase.RemoveObjectFromAsset(old);
                Object.DestroyImmediate(old, true);
            }
        }

        /// <summary>묶음의 클립 칸 하나를 명세와 프레임으로 채운다.</summary>
        /// <param name="entry">묶음의 _clips 원소.</param>
        /// <param name="clip">클립의 명세.</param>
        /// <param name="sprites">프레임 스프라이트.</param>
        /// <param name="launchPoints">프레임별 손 위치. 없으면 대기 실루엣에서 정한다.</param>
        /// <param name="weapons">프레임별로 손에 든 무기. 없으면 무기 없이 보인다.</param>
        private static void SetClip(
            SerializedProperty entry, ClipSpec clip, Sprite[] sprites, SpriteClip.LaunchPoint[] launchPoints = null,
            SpriteClip.WeaponPose[] weapons = null) =>
            SetClip(entry, clip.Name, clip.FramesPerSecond, clip.Loop, clip.ImpactFrame, sprites, launchPoints, weapons);

        /// <summary>배우와 시트에서 임포트한 효과가 같은 직렬화 형식으로 저장된다.</summary>
        private static void SetClip(
            SerializedProperty entry, string name, float framesPerSecond, bool loop, int impactFrame,
            Sprite[] sprites, SpriteClip.LaunchPoint[] launchPoints, SpriteClip.WeaponPose[] weapons = null)
        {
            entry.FindPropertyRelative("Name").stringValue = name;
            entry.FindPropertyRelative("FramesPerSecond").floatValue = framesPerSecond;
            entry.FindPropertyRelative("Loop").boolValue = loop;
            entry.FindPropertyRelative("ImpactFrame").intValue = impactFrame;
            Fields.Set(entry.FindPropertyRelative("Frames"), sprites);
            SerializedProperty points = entry.FindPropertyRelative(nameof(SpriteClip._launchPoints));
            points.arraySize = launchPoints?.Length ?? 0;
            for (int i = 0; i < points.arraySize; i++)
            {
                SerializedProperty point = points.GetArrayElementAtIndex(i);
                point.FindPropertyRelative(nameof(SpriteClip.LaunchPoint.Frame)).intValue = launchPoints[i].Frame;
                point.FindPropertyRelative(nameof(SpriteClip.LaunchPoint.X)).intValue = launchPoints[i].X;
                point.FindPropertyRelative(nameof(SpriteClip.LaunchPoint.Y)).intValue = launchPoints[i].Y;
            }
            SerializedProperty poses = entry.FindPropertyRelative(nameof(SpriteClip._weapons));
            poses.arraySize = weapons?.Length ?? 0;
            for (int i = 0; i < poses.arraySize; i++)
                poses.GetArrayElementAtIndex(i).boxedValue = weapons[i];
        }

        /// <summary>시트와 같은 폴더의 선택적인 손 좌표를 읽고 프레임 범위와 픽셀 위치를 확인한다.</summary>
        private static SpriteClip.LaunchPoint[] ReadLaunchPoints(string actor, string clip, Sprite[] frames)
        {
            string path = $"{ActorArt.Folder}/{actor}/{clip}.launch.json";
            if (!File.Exists(path))
                return null;
            ActorLaunchData data = JsonUtility.FromJson<ActorLaunchData>(File.ReadAllText(path));
            if (data?.Points == null)
                throw new InvalidDataException($"Missing launch points in {path}.");

            var seen = new HashSet<int>();
            foreach (SpriteClip.LaunchPoint point in data.Points)
            {
                if ((point.Frame < 0) || (point.Frame >= frames.Length) || !seen.Add(point.Frame))
                    throw new InvalidDataException($"Invalid or duplicate launch frame {point.Frame} in {path}.");
                Rect cell = frames[point.Frame].rect;
                if ((point.X < 0) || (point.Y < 0) || (point.X >= cell.width) || (point.Y >= cell.height))
                    throw new InvalidDataException($"Launch pixel outside frame {point.Frame} in {path}.");
            }
            return data.Points;
        }

        /// <summary>시트와 같은 폴더의 선택적인 무기 좌표를 읽는다. 프레임마다 하나씩 차례로 있어야 한다.</summary>
        private static SpriteClip.WeaponPose[] ReadWeapons(string actor, string clip, Sprite[] frames)
        {
            string path = $"{ActorArt.Folder}/{actor}/{clip}.weapon.json";
            if (!File.Exists(path))
                return null;
            ActorWeaponData data = JsonUtility.FromJson<ActorWeaponData>(File.ReadAllText(path));
            if (data?.Points?.Length != frames.Length)
                throw new InvalidDataException($"{path} needs one weapon point for each of the {frames.Length} frames.");
            Dictionary<string, Sprite> weapons = data.Points.Select(point => point.Sprite).Distinct()
                .ToDictionary(sprite => sprite, ActorArt.ImportWeapon);
            return data.Points.Select(point => new SpriteClip.WeaponPose
            {
                Sprite = weapons[point.Sprite],
                X = point.X,
                Y = point.Y,
                FlipX = point.FlipX,
                FlipY = point.FlipY,
            }).ToArray();
        }

        /// <summary>프레임마다 손에 든 무기의 목록.</summary>
        [System.Serializable]
        private sealed class ActorWeaponData
        {
            /// <summary>클립의 프레임 순서대로 하나씩인 무기 자리.</summary>
            public WeaponPoint[] Points = null;

            /// <summary>무기 그림의 경로(sword/27 등)와 자루를 쥔 픽셀, 뒤집는 방향.</summary>
            [System.Serializable]
            public struct WeaponPoint
            {
                public string Sprite;
                public int X;
                public int Y;
                public bool FlipX;
                public bool FlipY;
            }
        }

        /// <summary>손 위치가 지정된 프레임의 목록.</summary>
        [System.Serializable]
        private sealed class ActorLaunchData
        {
            /// <summary>클립에 저장할 프레임별 손 위치.</summary>
            public SpriteClip.LaunchPoint[] Points = null;
        }

        /// <summary>프레임 하나를 텍스처의 <paramref name="left"/> 열부터 그린다.</summary>
        /// <param name="texture">그릴 텍스처.</param>
        /// <param name="left">프레임의 왼쪽 픽셀 열.</param>
        /// <param name="frame">프레임의 명세.</param>
        private static void Draw(Texture2D texture, int left, Frame frame)
        {
            // 몸은 가운데에서 오른쪽으로 dx만큼 옮긴 사각형이고 모서리 한 픽셀씩을 깎는다.
            int x0 = left + ((FrameSize - frame.Width) / 2) + frame.DeltaX;
            int y0 = Ground + frame.DeltaY;
            int x1 = x0 + frame.Width - 1;
            int y1 = y0 + frame.Height - 1;
            for (int x = x0; x <= x1; x++)
            {
                for (int y = y0; y <= y1; y++)
                {
                    bool corner = ((x == x0) || (x == x1)) && ((y == y0) || (y == y1));
                    if (corner)
                        continue;
                    bool edge = (x == x0) || (x == x1) || (y == y0) || (y == y1);
                    Put(texture, left, x, y, edge ? s_outline : Color.white);
                }
            }

            // 눈은 바라보는 쪽 위에 두 개다.
            int eyeY = y1 - 3;
            int front = x1 - 3;
            int back = front - 3;
            foreach (int eyeX in new[] { front, back })
            {
                switch (frame.Eyes)
                {
                    case Eyes.Open:
                        Put(texture, left, eyeX, eyeY, s_feature);
                        Put(texture, left, eyeX, eyeY + 1, s_feature);
                        break;
                    case Eyes.Closed:
                        Put(texture, left, eyeX - 1, eyeY, s_feature);
                        Put(texture, left, eyeX, eyeY, s_feature);
                        break;
                    case Eyes.Cross:
                        Put(texture, left, eyeX - 1, eyeY - 1, s_feature);
                        Put(texture, left, eyeX + 1, eyeY + 1, s_feature);
                        Put(texture, left, eyeX - 1, eyeY + 1, s_feature);
                        Put(texture, left, eyeX + 1, eyeY - 1, s_feature);
                        Put(texture, left, eyeX, eyeY, s_feature);
                        break;
                }
            }

            int tip = x1 + 1;
            switch (frame.Mark)
            {
                case Mark.Swipe:
                case Mark.Roar:
                    // 앞쪽에 위에서 아래로 휘는 호.
                    int[] bulge = { 0, 1, 2, 2, 2, 1, 0 };
                    for (int step = 0; step < bulge.Length; step++)
                        Put(texture, left, tip + bulge[step], y1 + 1 - step, Color.white);
                    if (frame.Mark == Mark.Roar)
                    {
                        for (int x = front - 2; x <= front + 1; x++)
                            Put(texture, left, x, eyeY - 3, s_feature);
                    }
                    break;
                case Mark.Spikes:
                    for (int x = x0 + 2; x <= x1 - 2; x += 3)
                        Put(texture, left, x, y1 + 1, s_outline);
                    break;
            }
        }

        /// <summary>프레임 안의 픽셀 하나를 칠한다. 프레임 밖이면 칠하지 않는다.</summary>
        /// <param name="texture">그릴 텍스처.</param>
        /// <param name="left">프레임의 왼쪽 픽셀 열.</param>
        /// <param name="x">텍스처의 픽셀 열.</param>
        /// <param name="y">텍스처의 픽셀 줄.</param>
        /// <param name="color">칠할 색.</param>
        private static void Put(Texture2D texture, int left, int x, int y, Color color)
        {
            if ((x < left) || (x >= left + FrameSize) || (y < 0) || (y >= FrameSize))
                return;
            texture.SetPixel(x, y, color);
        }

        /// <summary><paramref name="path"/>의 폴더를 차례로 만든다.</summary>
        /// <param name="path">Assets로 시작하는 폴더 경로.</param>
        private static void CreateFolders(string path)
        {
            string parent = "Assets";
            foreach (string part in path.Substring("Assets/".Length).Split('/'))
            {
                string folder = $"{parent}/{part}";
                if (!AssetDatabase.IsValidFolder(folder))
                    AssetDatabase.CreateFolder(parent, part);
                parent = folder;
            }
        }

        /// <summary>클립 하나의 명세. 컬렉션 초기화로 프레임을 차례로 적는다.</summary>
        private sealed class ClipSpec : IEnumerable<Frame>
        {
            /// <summary>클립을 만든다.</summary>
            /// <param name="name">상태 이름.</param>
            /// <param name="framesPerSecond">초당 프레임 수.</param>
            /// <param name="loop">반복하는지.</param>
            /// <param name="impactFrame">타격 프레임 번호. 타격이 없으면 -1이다.</param>
            /// <param name="artFrames">임시 그림 없이 시트만 쓰는 클립의 프레임 수.</param>
            public ClipSpec(string name, float framesPerSecond, bool loop, int impactFrame, int artFrames = 0)
            {
                Name = name;
                FramesPerSecond = framesPerSecond;
                Loop = loop;
                ImpactFrame = impactFrame;
                Frames.AddRange(new Frame[artFrames]);
            }

            /// <summary>상태 이름.</summary>
            public string Name { get; }

            /// <summary>초당 프레임 수.</summary>
            public float FramesPerSecond { get; }

            /// <summary>반복하는지.</summary>
            public bool Loop { get; }

            /// <summary>타격 프레임 번호. 타격이 없으면 -1이다.</summary>
            public int ImpactFrame { get; }

            /// <summary>차례로 보일 프레임.</summary>
            public List<Frame> Frames { get; } = new List<Frame>();

            /// <summary>프레임을 더한다(컬렉션 초기화).</summary>
            /// <param name="frame">더할 프레임.</param>
            public void Add(Frame frame) => Frames.Add(frame);

            /// <inheritdoc/>
            public IEnumerator<Frame> GetEnumerator() => Frames.GetEnumerator();

            /// <inheritdoc/>
            System.Collections.IEnumerator System.Collections.IEnumerable.GetEnumerator() =>
                GetEnumerator();
        }

        /// <summary>프레임 하나의 명세: 몸의 크기와 옮김, 눈, 표시.</summary>
        private readonly struct Frame
        {
            /// <summary>프레임을 만든다.</summary>
            /// <param name="width">몸의 너비(픽셀).</param>
            /// <param name="height">몸의 높이(픽셀).</param>
            /// <param name="deltaX">바라보는 쪽으로 옮긴 픽셀 수.</param>
            /// <param name="deltaY">위로 옮긴 픽셀 수.</param>
            /// <param name="eyes">눈의 모양.</param>
            /// <param name="mark">더 그리는 표시.</param>
            public Frame(int width, int height, int deltaX, int deltaY, Eyes eyes, Mark mark)
            {
                Width = width;
                Height = height;
                DeltaX = deltaX;
                DeltaY = deltaY;
                Eyes = eyes;
                Mark = mark;
            }

            /// <summary>몸의 너비(픽셀).</summary>
            public int Width { get; }

            /// <summary>몸의 높이(픽셀).</summary>
            public int Height { get; }

            /// <summary>바라보는 쪽으로 옮긴 픽셀 수.</summary>
            public int DeltaX { get; }

            /// <summary>위로 옮긴 픽셀 수.</summary>
            public int DeltaY { get; }

            /// <summary>눈의 모양.</summary>
            public Eyes Eyes { get; }

            /// <summary>더 그리는 표시.</summary>
            public Mark Mark { get; }
        }
    }
}
