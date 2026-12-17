using UnrealBuildTool;

/// <summary>
/// 게임을 모르는 UI 프레임워크. 화면 스택과 화면 관리자, 뷰모델 기반, 화면 위젯 기반, 터치 소유권이 있다.
/// 게임 모듈(PortfolioMmo)에 기대지 않는다: 게임이 화면 표와 화면 위젯을 주고 이 모듈을 쓴다.
/// UiCore/는 UE 타입 없이 표준 C++만 써서 Tests/run.mjs가 엔진 없이 컴파일해 테스트한다.
/// </summary>
public class PortfolioUi : ModuleRules
{
    /// <summary>
    /// 프레임워크 모듈의 의존성.
    /// </summary>
    public PortfolioUi(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "UMG",
            "FieldNotification",
            "CommonUI",
            "CommonInput",
        });
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "InputCore",
            "EnhancedInput",
            "Slate",
            "SlateCore",
        });
    }
}
