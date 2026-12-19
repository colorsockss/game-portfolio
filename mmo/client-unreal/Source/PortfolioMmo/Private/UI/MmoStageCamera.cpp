#include "UI/MmoStageCamera.h"

#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/MmoStage.h"

AMmoStageCamera::AMmoStageCamera()
{
	// 카메라 매니저는 ACameraActor의 CalcCamera를 건너뛰므로 일반 액터에 전용 카메라를 둔다.
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("StageCamera"));
	SetRootComponent(Camera);
}

void AMmoStageCamera::FrameHero(int32 Key, UMaterialInstanceDynamic* Background)
{
	Gallery = Background;
	PreviousShift = -1.f;
	// 카메라 중심부터 무기 끝까지 필요한 폭을 화면 높이 단위로 잰다. 여기에는 왼쪽 여백도 포함한다.
	LeftExtent = Key == UMmoEntityVisuals::MageKey() ? .884 : Key == UMmoEntityVisuals::KnightKey() ? .665 : .554;
}

void AMmoStageCamera::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Camera->GetCameraView(DeltaTime, OutResult);
	const UGameViewportClient* Screen = GetWorld()->GetGameViewport();
	if (!Screen || !Gallery.IsValid())
	{
		return;
	}
	FVector2D Size;
	Screen->GetViewportSize(Size);
	if (Size.X <= 0. || Size.Y <= 0.)
	{
		return;
	}
	const double Ratio = Size.X / Size.Y;
	const double Scale = FMath::Clamp(Ratio * .75, .65, 1.);
	const double Shift = FMath::Max(0., LeftExtent * Scale - Ratio * .5);
	// 시점과 조명을 그대로 두고 투영 중심만 이동한다. 4:3보다 좁아지면 발이 단상 위에 남도록 화각도 보정한다.
	OutResult.OffCenterProjectionOffset.X -= 2. * Shift / Ratio;
	if (Scale < 1.)
	{
		const double HalfAngle = FMath::DegreesToRadians(.5 * OutResult.FOV);
		OutResult.FOV = 2. * FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(HalfAngle) / Scale));
		OutResult.OffCenterProjectionOffset.Y += .59 * (1. - Scale);
	}
	const float Center = static_cast<float>(Shift + .31 * (1. - Scale));
	if (!FMath::IsNearlyEqual(Center, PreviousShift))
	{
		Gallery->SetScalarParameterValue(TEXT("PlinthShift"), Center);
		PreviousShift = Center;
	}
}
