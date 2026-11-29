using UnityEngine;

namespace PortfolioIdleRpg.Views
{
    /// <summary>전투 카메라와 에셋이 공유하는 픽셀 밀도.</summary>
    internal static class BattleArt
    {
        /// <summary>모든 전투 월드 스프라이트가 쓰는 유닛당 원본 픽셀 수.</summary>
        internal const int WorldPixelsPerUnit = 18;

        /// <summary>새 초원 그림에서 가운데 줄의 발이 닿는 행의 경계. 위쪽이 0이다.</summary>
        internal const int MeadowGroundRow = 86;

        /// <summary>초원 맨 아래 행의 주된 색. 타일 아래의 바탕에 쓴다.</summary>
        internal static readonly Color32 s_meadowGround = new Color32(31, 44, 45, 255);

        /// <summary>원본 그림이 왼쪽을 보는 배우인지.</summary>
        internal static bool FacesLeft(string actor) => actor == "green_slime";

        /// <summary>표시 위치를 아트 픽셀 격자에 맞춘다.</summary>
        internal static Vector3 Snap(Vector3 position) => new Vector3(
            Mathf.Round(position.x * WorldPixelsPerUnit) / WorldPixelsPerUnit,
            Mathf.Round(position.y * WorldPixelsPerUnit) / WorldPixelsPerUnit,
            position.z);
    }
}
