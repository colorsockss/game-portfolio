// 그래픽 품질(UMmoGameUserSettings)을 엔진 안에서 확인하는 자동 테스트: 세 단계가 Config의 scalability 파일에 적은 값으로 적용되는지.
// `UnrealEditor-Cmd … -ExecCmds="Automation RunTests Mmo; Quit"`로 돌린다(mmo/MANUAL.md의 명령 표).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Game/MmoGameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoSettingsQualityTest, "Mmo.Settings.Quality", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoSettingsQualityTest::RunTest(const FString& Parameters)
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	const Scalability::FQualityLevels Before = Settings.ScalabilityQuality;
	const auto Value = [](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleVariable(Name)->GetFloat(); };
	// 이 Mac의 값(Config/DefaultScalability.ini). 선명도와 텍스처의 밉 치우침까지 본다(뒤의 것은 엔진의 값 그대로).
	struct FExpected
	{
		float Screen, View, Shadow, Ssr, Bloom, Sharpen, MipBias;
	};
	const FExpected Expected[3] = {
		{ 70.0f, 0.72f, 0.0f, 0.0f, 3.0f, 0.51f, 1.0f },
		{ 85.0f, 0.87f, 1.0f, 1.0f, 4.0f, 0.51f, 0.0f },
		{ 100.0f, 1.0f, 5.0f, 2.0f, 4.0f, 0.54f, 0.0f },
	};
	// 높음에서 낮음으로 내려갔다가 다시 올라가, 앞 단계의 값이 남는 키가 없는지도 본다.
	for (const int32 Level : { 2, 0, 1, 2 })
	{
		Settings.SetQualityLevel(Level);
		Scalability::SetQualityLevels(Settings.ScalabilityQuality, true);
		TestEqual(TEXT("The chosen level is read back"), Settings.QualityLevel(), Level);
		const FExpected& Want = Expected[Level];
		const FString Name = FString::Printf(TEXT("Level %d "), Level);
		TestEqual(Name + TEXT("screen percentage"), Value(TEXT("r.ScreenPercentage")), Want.Screen);
		TestEqual(Name + TEXT("view distance"), Value(TEXT("r.ViewDistanceScale")), Want.View);
		TestEqual(Name + TEXT("shadow quality"), Value(TEXT("r.ShadowQuality")), Want.Shadow);
		TestEqual(Name + TEXT("SSR quality"), Value(TEXT("r.SSR.Quality")), Want.Ssr);
		TestEqual(Name + TEXT("bloom quality"), Value(TEXT("r.BloomQuality")), Want.Bloom);
		TestEqual(Name + TEXT("sharpen"), Value(TEXT("r.Tonemapper.Sharpen")), Want.Sharpen);
		TestEqual(Name + TEXT("mip bias"), Value(TEXT("r.Streaming.MipBias")), Want.MipBias);
		TestEqual(Name + TEXT("player texture scale"), UMmoGameUserSettings::Levels[Level].PlayerTextureScale, float(1 << Level));
	}
	// 기기 프로파일이 그룹마다 다른 단계를 준 처음(엔진의 Android_Low: 0과 1이 섞임)은 가장 낮은 그룹으로 보고, 엔진의 0단계도 낮음이다.
	Settings.ScalabilityQuality.SetFromSingleQualityLevel(3);
	Settings.ScalabilityQuality.SetShadowQuality(1);
	TestEqual(TEXT("Mixed groups read as the lowest one"), Settings.QualityLevel(), 0);
	Settings.ScalabilityQuality.SetFromSingleQualityLevel(0);
	TestEqual(TEXT("Engine level 0 reads as low"), Settings.QualityLevel(), 0);

	// 따로 고른 해상도 배율은 적용해도 남고, 품질을 고르면 그 단계의 값으로 돌아간다. 고른 적이 없으면(0) 단계의 값이다.
	Settings.SetQualityLevel(2);
	Settings.SetResolutionScaleValueEx(75.0f);
	Settings.ApplyMmo(nullptr);
	TestEqual(TEXT("A chosen resolution is applied"), Value(TEXT("r.ScreenPercentage")), 75.0f);
	TestEqual(TEXT("A chosen resolution keeps the quality level"), Settings.QualityLevel(), 2);
	Settings.SetQualityLevel(1);
	Settings.ApplyMmo(nullptr);
	TestEqual(TEXT("Choosing a quality level resets the resolution"), Value(TEXT("r.ScreenPercentage")), 85.0f);
	Settings.ScalabilityQuality.ResolutionQuality = 0.0f;
	Settings.ApplyMmo(nullptr);
	TestEqual(TEXT("An unset resolution follows the quality level"), Value(TEXT("r.ScreenPercentage")), 85.0f);

	Settings.ScalabilityQuality = Before;
	Scalability::SetQualityLevels(Before, true);
	return true;
}

#endif
