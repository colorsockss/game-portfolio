using System;
using UnityEngine;

namespace PortfolioIdleRpg.Views
{
    /// <summary>
    /// 스프라이트 프레임을 차례로 보이는 클립 하나. 이름은 배우의 상태(idle, enter, attack, cast, hit,
    /// die, special)이고 SpriteClipSet이 이름으로 찾는다.
    /// </summary>
    [Serializable]
    public sealed class SpriteClip
    {
        /// <summary>상태 이름.</summary>
        public string Name;

        /// <summary>차례로 보일 프레임.</summary>
        public Sprite[] Frames;

        /// <summary>초당 프레임 수.</summary>
        public float FramesPerSecond = 10f;

        /// <summary>끝나면 처음으로 돌아가는지. 아니면 마지막 프레임에 멈춘다.</summary>
        public bool Loop;

        /// <summary>타격이 닿는 프레임의 번호. 타격이 없는 클립은 -1이다.</summary>
        public int ImpactFrame = -1;

        /// <summary>손 위치가 있는 프레임만 저장한다.</summary>
        [SerializeField]
        internal LaunchPoint[] _launchPoints;

        /// <summary>프레임마다 손에 든 무기. 비어 있으면 무기 없이 보인다.</summary>
        [SerializeField]
        internal WeaponPose[] _weapons;

        /// <summary>한 바퀴의 길이(초).</summary>
        public float Duration => Frames.Length / FramesPerSecond;

        /// <summary>처음부터 타격 프레임까지의 시간(초), 곧 선딜레이. 타격이 없으면 0이다.</summary>
        public float Windup => (ImpactFrame < 0) ? 0f : (ImpactFrame / FramesPerSecond);

        /// <summary>재생을 시작하고 <paramref name="time"/>초 지난 때의 프레임 번호.</summary>
        /// <param name="time">재생 시작부터 지난 시간(초).</param>
        /// <returns>Frames의 번호.</returns>
        public int FrameAt(float time)
        {
            int frame = Mathf.Max(0, Mathf.FloorToInt(time * FramesPerSecond));
            return Loop ? (frame % Frames.Length) : Mathf.Min(frame, Frames.Length - 1);
        }

        /// <summary>프레임의 손 위치를 원본 픽셀에서 스프라이트 피벗 기준 유닛으로 바꾼다.</summary>
        internal bool TryGetLaunchOffset(int frame, out Vector2 offset)
        {
            if ((_launchPoints != null) && (frame >= 0) && (frame < Frames.Length))
            {
                foreach (LaunchPoint point in _launchPoints)
                {
                    if (point.Frame != frame)
                        continue;
                    offset = PixelOffset(Frames[frame], point.X, point.Y);
                    return true;
                }
            }
            offset = default;
            return false;
        }

        /// <summary>프레임에서 손에 든 무기와, 자루를 쥔 칸의 스프라이트 피벗 기준 위치(유닛)를 읽는다.</summary>
        internal bool TryGetWeapon(int frame, out WeaponPose pose, out Vector2 offset)
        {
            if ((_weapons == null) || (frame < 0) || (frame >= _weapons.Length))
            {
                pose = default;
                offset = default;
                return false;
            }
            pose = _weapons[frame];
            offset = PixelOffset(Frames[frame], pose.X, pose.Y);
            return true;
        }

        /// <summary>프레임 왼쪽 위에서 센 픽셀의 가운데를 스프라이트 피벗 기준 유닛으로 바꾼다.</summary>
        private static Vector2 PixelOffset(Sprite sprite, int x, int y) =>
            (new Vector2(x + 0.5f, sprite.rect.height - y - 0.5f) - sprite.pivot) / sprite.pixelsPerUnit;

        /// <summary>프레임 한 장에서 손에 든 무기.</summary>
        [Serializable]
        internal struct WeaponPose
        {
            /// <summary>그 각도로 그린 무기. 자루를 쥐는 칸이 피벗이다.</summary>
            public Sprite Sprite;

            /// <summary>자루를 쥔 픽셀. 프레임 왼쪽 위에서 0부터 센 열과 행이다.</summary>
            public int X;
            public int Y;

            /// <summary>무기 그림을 뒤집는 방향.</summary>
            public bool FlipX;
            public bool FlipY;
        }

        /// <summary>프레임 한 장의 발사점.</summary>
        [Serializable]
        internal struct LaunchPoint
        {
            /// <summary>클립 안에서 0부터 센 프레임 번호.</summary>
            public int Frame;

            /// <summary>프레임 왼쪽 위에서 0부터 센 픽셀의 열과 행.</summary>
            public int X;
            public int Y;
        }
    }
}
