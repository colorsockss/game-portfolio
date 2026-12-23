using System.Runtime.CompilerServices;

// 월드 카메라(Facades의 CameraFraming)가 전투 띠(BattleFrame)를 읽는다. TypeScript에는 내놓지 않는다.
[assembly: InternalsVisibleTo("PortfolioIdleRpg.Facades")]

// 임포터는 전투 스프라이트와 글꼴의 픽셀 밀도를 런타임과 같이 쓴다.
[assembly: InternalsVisibleTo("PortfolioIdleRpg.Editor")]

// 편집 모드 테스트가 대기 프레임의 실루엣과 화면 글자의 배율을 검사한다.
[assembly: InternalsVisibleTo("PortfolioIdleRpg.Editor.Tests")]
