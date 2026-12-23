#include "Game/MmoGameUserSettings.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Game/MmoCueSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Net/MmoConnection.h"
#include "Scalability.h"

const UMmoGameUserSettings::FLevel UMmoGameUserSettings::Levels[3] = {
	{ 0, 20, 50, 1.f },
	{ 1, 40, 100, 2.f },
	{ 2, 80, 200, 4.f },
};

UMmoGameUserSettings& UMmoGameUserSettings::Get()
{
	return *CastChecked<UMmoGameUserSettings>(GEngine->GetGameUserSettings());
}

int32 UMmoGameUserSettings::QualityLevel() const
{
	return FMath::Clamp(ScalabilityQuality.GetMinQualityLevel() - 1, 0, static_cast<int32>(UE_ARRAY_COUNT(Levels)) - 1);
}

void UMmoGameUserSettings::SetQualityLevel(int32 Level)
{
	SetOverallScalabilityLevel(Level + 1);
}

FString UMmoGameUserSettings::LanguageCode() const
{
	if (Language == TEXT("ko") || Language == TEXT("en"))
	{
		return Language;
	}
	// 엔진의 문화가 아니라 기기(OS)의 언어를 본다(예: "ko-KR").
	return FPlatformMisc::GetDefaultLanguage().StartsWith(TEXT("ko")) ? TEXT("ko") : TEXT("en");
}

void UMmoGameUserSettings::ApplyMmo(UWorld* World)
{
	// 세 단계 가운데 하나만 쓴다. 기기 프로파일이 그룹마다 다른 단계를 주었거나 해상도 배율을 정하지 않은(0) 처음에는 그 기기의 단계로 맞춘다.
	// 설정 창에서 따로 고른 해상도 배율은 단계의 값과 달라도 그대로 둔다.
	Scalability::FQualityLevels Whole;
	Whole.SetFromSingleQualityLevel(QualityLevel() + 1);
	Whole.ResolutionQuality = ScalabilityQuality.ResolutionQuality;
	if (ScalabilityQuality.ResolutionQuality <= 0.0f || ScalabilityQuality != Whole)
	{
		SetQualityLevel(QualityLevel());
	}
	const FLevel& Level = Levels[QualityLevel()];
	// 제한 없음은 PC만이다. 모바일에서 0이 남아 있으면 60으로 둔다.
	SetFrameRateLimit(FrameCap == 0 && (PLATFORM_ANDROID || PLATFORM_IOS) ? 60.0f : static_cast<float>(FrameCap));
	ApplyNonResolutionSettings();
	// 엔진은 초기화가 끝난 뒤에만 scalability를 적용한다. 시작할 때 맞춘 단계(해상도 배율)가 로그인 화면부터 들도록 직접 적용한다.
	Scalability::SetQualityLevels(ScalabilityQuality);
	const auto Value = [](const TCHAR* Name)
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		return Variable ? Variable->GetFloat() : -1.0f;
	};
	// 기기에서 단계의 값이 어느 설정 파일에서 왔는지 볼 수 있게 남긴다(Android는 엔진의 값이 프로젝트의 기본 파일을 덮는다).
	UE_LOG(LogMmoNet, Display, TEXT("Quality %d: screen %.0f%%, view distance %.2f, shadow %.0f, SSR %.0f, bloom %.0f, sharpen %.2f, mip bias %.0f"), QualityLevel(),
		Value(TEXT("r.ScreenPercentage")), Value(TEXT("r.ViewDistanceScale")), Value(TEXT("r.ShadowQuality")), Value(TEXT("r.SSR.Quality")),
		Value(TEXT("r.BloomQuality")), Value(TEXT("r.Tonemapper.Sharpen")), Value(TEXT("r.Streaming.MipBias")));
	if (IConsoleVariable* Shake = IConsoleManager::Get().FindConsoleVariable(TEXT("Mmo.CameraShake")))
	{
		Shake->Set(bCameraShake ? 1.0f : 0.0f, ECVF_SetByGameSetting);
	}
	if (UMmoCueSubsystem* Cues = World ? World->GetSubsystem<UMmoCueSubsystem>() : nullptr)
	{
		Cues->SetVolume(EMmoSoundGroup::Effects, EffectVolume);
		Cues->SetVolume(EMmoSoundGroup::Music, MusicVolume);
		Cues->SetEffectLimit(Level.MaxEffects);
	}
}
