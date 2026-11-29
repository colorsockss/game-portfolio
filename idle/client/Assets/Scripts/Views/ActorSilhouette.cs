using System;

namespace PortfolioIdleRpg.Views
{
    /// <summary>첫 대기 프레임의 불투명 픽셀에서 잰 위치와 너비. 단위는 스프라이트 원본 픽셀이다.</summary>
    [Serializable]
    internal struct ActorSilhouette
    {
        /// <summary>피벗에서 불투명 영역의 위아래 경계까지의 거리.</summary>
        public float Top;
        public float Bottom;

        /// <summary>피벗에서 실루엣과 접지 띠의 가로 가운데까지의 거리.</summary>
        public float Center;
        public float FootCenter;

        /// <summary>첫 대기 프레임의 불투명 영역 전체 너비.</summary>
        public int Width;

        /// <summary>접지 띠의 가장 왼쪽부터 가장 오른쪽까지의 너비.</summary>
        public int FootWidth;
    }
}
