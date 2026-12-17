using UnrealBuildTool;

/// <summary>
/// UI 프레임워크의 에디터 모듈. 위젯 블루프린트를 코드로 만들어 컴파일하고 저장하는 빌더가 있다.
/// 모양(색, 글꼴, 버튼)은 모른다: 게임의 생성기가 빌더를 상속해 자기 스타일을 붙인다.
/// </summary>
public class PortfolioUiEditor : ModuleRules
{
    /// <summary>
    /// 에디터 모듈의 의존성.
    /// </summary>
    public PortfolioUiEditor(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "UMG",
            "UMGEditor",
        });
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "AssetRegistry",
            "UnrealEd",
        });
    }
}
