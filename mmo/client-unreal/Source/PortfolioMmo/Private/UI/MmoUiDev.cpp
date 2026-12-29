#include "UI/MmoUiFlow.h"
#include "Screen/MmoScreens.h"

#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/MmoDev.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Net/MmoSession.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "TimerManager.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoChatWidget.h"
#include "UI/MmoHudWidget.h"
#include "UI/MmoText.h"
#include "UiScreenManager.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"
#include "World/DevCommand.h"

using MmoScreen::EScreen;

// 개발용 명령줄 옵션(-MmoShot, -MmoKey, -MmoTour, -MmoTourDir, -MmoOpen, -MmoOpenAfter)으로 입력 없이 화면을 열고 찍는다. MmoDev로 읽어 Shipping에서는 빠진다.
void UMmoUiFlow::OpenFromCommandLine()
{
#if !UE_BUILD_SHIPPING
	ShootFromCommandLine(5.0f);
	// 키 하나를 뷰포트에 눌렀다 뗀다(입력 장치 없이 키가 가는 길을 확인. Escape는 CommonUI의 뒤로 가기).
	const auto Press = [this](const FString& KeyName)
	{
		UGameViewportClient* Client = GetLocalPlayer()->ViewportClient;
		for (const EInputEvent Event : { IE_Pressed, IE_Released })
		{
			Client->InputKey(FInputKeyEventArgs::CreateSimulated(FKey(*KeyName), Event, 1.0f, 1, FInputDeviceId::CreateFromInternalId(0), false, Client->Viewport));
		}
	};
	// 개발용: -MmoKey=<키 이름>이면 처음 월드에 들어가고 4초 뒤에 그 키를 뷰포트에 한 번 누른다.
	static bool bKeyed = false;
	if (FString KeyName; !bKeyed && MmoDev::Value(TEXT("MmoKey="), KeyName))
	{
		bKeyed = true;
		FTimerHandle Handle;
		GetLocalPlayer()->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [Press, KeyName] { Press(KeyName); }), 4.0f, false);
	}
	// 개발용: -MmoTour=<폴더>면 처음 월드에 들어간 뒤 HUD, 월드의 창과 팝업(화면 표의 Window 범위)을 하나씩, 이어서 키 세 가지(HUD에서 Esc → 설정이 열림,
	// 설정에서 Esc → 닫힘, I → 가방이 열림)를 차례로 해 보며 <폴더>/<이름>.png로 찍고 게임을 끝낸다. 한 번의 실행으로 모든 화면을 본다.
	static bool bToured = false;
	FString TourDir;
	MmoDev::Value(TEXT("MmoTourDir="), TourDir);
	if (FString Folder; !bToured && TourDir.IsEmpty() && MmoDev::Value(TEXT("MmoTour="), Folder))
	{
		bToured = true;
		TArray<TFunction<void()>> Steps;
		const auto Shot = [&Steps, Folder](const FString& Name)
		{
			Steps.Add([File = Folder / Name + TEXT(".png")] { FScreenshotRequest::RequestScreenshot(File, true, false); });
		};
		// 월드와 HUD가 다 뜰 때까지 두 걸음 쉰다.
		Steps.Add([] {});
		Steps.Add([] {});
		Shot(TEXT("Hud"));
		for (const MmoScreen::FScreen& Row : MmoScreen::Screens)
		{
			if (Row.Scope == MmoScreen::EScope::Window)
			{
				const FString Name = FPaths::GetBaseFilename(UTF8_TO_TCHAR(Row.Rule.Asset)).RightChop(4);
				Steps.Add([this, Name] { CloseFor(MmoScreen::ELeave::Died); OpenNamed(Name); });
				Shot(Name);
			}
		}
		// 창을 닫은 프레임에 누른 키는 닫히는 창으로 가므로(사람은 그렇게 누르지 못한다) 한 걸음 뒤에 누른다.
		Steps.Add([this] { CloseFor(MmoScreen::ELeave::Died); });
		Steps.Add([Press] { Press(TEXT("Escape")); });
		Shot(TEXT("HudEsc"));
		Steps.Add([Press] { Press(TEXT("Escape")); });
		Shot(TEXT("SettingsEsc"));
		Steps.Add([Press] { Press(TEXT("I")); });
		Shot(TEXT("HudI"));
		Steps.Add([] { FPlatformMisc::RequestExit(false); });
		FTimerHandle Handle;
		GetLocalPlayer()->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [Steps = MoveTemp(Steps), Index = 0]() mutable
		{
			if (Steps.IsValidIndex(Index))
			{
				Steps[Index++]();
			}
		}), 1.5f, true);
	}
	// 개발용: 위와 달리 -MmoTourDir를 함께 주면 -MmoTour는 들를 곳의 목록이다. -MmoTour="0 0;47 -97;@Skills" -MmoTourDir=<폴더>면 그 자리(x z)를 5초마다 옮겨 다니며 UI 없는 화면을 00.png부터 찍고 끝낸다(--dev 서버. 아트를 고치기 전후로 같은 자리를 비교).
	// @로 시작하면 -MmoOpen의 화면을 열어 UI까지 찍는다. @만 적으면 HUD다. 뒤에 !x,y(화면의 비율 0–1)를 붙이면 1.5초 뒤부터 1초마다 그 자리를 차례로 누른다. @+는 열린 것을 그대로 두고 누르기만 한다.
	FString Places;
	if (!bToured && !TourDir.IsEmpty() && MmoDev::List(TEXT("MmoTour="), Places))
	{
		bToured = true;
		TArray<FString> Stops;
		Places.ParseIntoArray(Stops, TEXT(";"));
		FTimerManager& Timers = GetLocalPlayer()->GetWorld()->GetTimerManager();
		for (int32 I = 0; I < Stops.Num(); ++I)
		{
			FTimerHandle Move, Shoot;
			const bool bScreen = Stops[I].StartsWith(TEXT("@"));
			Timers.SetTimer(Move, FTimerDelegate::CreateWeakLambda(this, [this, bScreen, Stop = Stops[I]]
			{
				if (bScreen)
				{
					TArray<FString> Parts;
					Stop.Mid(1).ParseIntoArray(Parts, TEXT("!"), false);
					const FString Name = Parts.IsEmpty() ? FString() : Parts[0];
					if (Name != TEXT("+"))
					{
						CloseFor(MmoScreen::ELeave::Died);
						OpenNamed(Name);
					}
					for (int32 Tap = 1; Tap < Parts.Num(); ++Tap)
					{
						FString X, Y;
						Parts[Tap].Split(TEXT(","), &X, &Y);
						const auto Send = [this, At = FVector2D(FCString::Atod(*X), FCString::Atod(*Y))](bool bPress, bool bRelease)
						{
							const FGeometry& View = GetLocalPlayer()->ViewportClient->GetGameViewportWidget()->GetCachedGeometry();
							const FVector2D Point = View.LocalToAbsolute(View.GetLocalSize() * At);
							FSlateApplication& Slate = FSlateApplication::Get();
							const auto Event = [&](bool bDown)
							{
								return UMmoButtonWidget::IsTouchDevice() ? FPointerEvent(0, 1, Point, Point, bDown ? 1.f : 0.f, true)
									: FPointerEvent(FSlateApplication::CursorPointerIndex, Point, Point, bDown ? TSet<FKey>{ EKeys::LeftMouseButton } : TSet<FKey>(), EKeys::LeftMouseButton, 0.f, {});
							};
							// 위젯에 바로 전한다: Process…로 보내면 맥은 뒤에 있는 창의 누름을 창을 켜는 데 쓴다.
							const FWidgetPath Path = Slate.LocateWindowUnderMouse(Point, Slate.GetInteractiveTopLevelWindows());
							if (bPress)
							{
								Slate.RoutePointerMoveEvent(Path, Event(false), false);
								Slate.RoutePointerDownEvent(Path, Event(true));
							}
							if (bRelease)
							{
								Slate.RoutePointerUpEvent(Path, Event(false));
							}
						};
						// 마우스는 실제 커서가 사이에 끼지 않게 한 프레임에 누르고 뗀다. 터치는 카메라가 프레임마다 손가락의 상태를 읽으므로 조금 뒤에 뗀다.
						const bool bTouch = UMmoButtonWidget::IsTouchDevice();
						FTimerManager& Timers = GetLocalPlayer()->GetWorld()->GetTimerManager();
						FTimerHandle Press, Release;
						Timers.SetTimer(Press, FTimerDelegate::CreateWeakLambda(this, [Send, bTouch] { Send(true, !bTouch); }), .5f + Tap, false);
						if (bTouch)
						{
							Timers.SetTimer(Release, FTimerDelegate::CreateWeakLambda(this, [Send] { Send(false, true); }), .6f + Tap, false);
						}
					}
					return;
				}
				Session().Send(MmoWorld::DevCommandPacket(TCHAR_TO_UTF8(*(TEXT("tp ") + Stop))));
			}), 5.f * I + .1f, false);
			Timers.SetTimer(Shoot, FTimerDelegate::CreateWeakLambda(this, [bScreen, File = TourDir / FString::Printf(TEXT("%02d.png"), I)]
			{
				FScreenshotRequest::RequestScreenshot(File, bScreen, false);
			}), 5.f * I + 4.8f, false);
		}
		FTimerHandle Quit;
		Timers.SetTimer(Quit, FTimerDelegate::CreateLambda([] { FPlatformMisc::RequestExit(false); }), 5.f * Stops.Num() + 1.f, false);
	}
#endif
	// 개발용: -MmoOpen=<화면 이름>(Settings, Inventory 등 화면 표의 이름. Notice도)이면 처음 월드에 들어간 뒤 한 번 그 화면을 연다(화면 크기마다의 배치를 클릭 없이 봄).
	static bool bOpened = false;
	FString Screen;
	if (bOpened || !MmoDev::Value(TEXT("MmoOpen="), Screen))
	{
		return;
	}
	// 개발용: -MmoOpenAfter=<초>면 그만큼 기다렸다가 연다(여는 프레임의 비용을 입장하는 프레임과 떼어 잼. CSV 프로파일러에는 MmoOpen 이벤트가 남음).
	static bool bWaited = false;
	if (float Seconds = 0.0f; !bWaited && MmoDev::Value(TEXT("MmoOpenAfter="), Seconds) && Seconds > 0.0f)
	{
		bWaited = true;
		FTimerHandle Timer;
		PlayerController()->GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(this, &UMmoUiFlow::OpenFromCommandLine), Seconds, false);
		return;
	}
	bOpened = true;
	CSV_EVENT_GLOBAL(TEXT("MmoOpen"));
	OpenNamed(Screen);
}

// 이름으로 화면을 연다(화면 표의 이름. 미리 보기용 Notice도). 손으로 열 때와 같은 길로 연다.
void UMmoUiFlow::OpenNamed(const FString& Screen)
{
	if (Screen == TEXT("Confirm"))
	{
		Confirm(MmoText::Get(GetLocalPlayer(), TEXT("dev.previewConfirm")), nullptr);
	}
	else if (Screen == TEXT("Quantity"))
	{
		Quantity(MmoText::Get(GetLocalPlayer(), TEXT("dev.previewQuantity")), 99, nullptr, 40);
	}
	else if (Screen == TEXT("Storage"))
	{
		// NPC에게 말을 걸 때와 같이 창고를 열어 달라고 보낸다. 창고 NPC 곁이어야 서버가 Storage로 답하고 그때 창이 열린다(75).
		portfolio::mmo::Packet Request;
		Request.mutable_storage_open();
		Session().Send(Request);
	}
	else if (Screen == TEXT("Enchant"))
	{
		ShowEnchant(2006);
	}
	else if (Screen.StartsWith(TEXT("ItemDetail")))
	{
		// 뒤에 붙은 수는 가방의 칸이다(ItemDetail12). 없으면 첫 칸.
		ShowItemDetail(FCString::Atoi(*Screen.RightChop(10)));
	}
	else if (Screen == TEXT("Whisper"))
	{
		// 귓속말의 네 칸을 언어와 화면 크기별로 확인한다. 받는 사람은 비워 두고 보내지 않는다.
		if (UMmoHudWidget* Hud = Cast<UMmoHudWidget>(Ui->Widget(EScreen::Hud)); Hud && Hud->Chat())
		{
			Hud->Chat()->StartWhisper(FString());
		}
	}
	else if (Screen == TEXT("Notice"))
	{
		// 줄이 이어 와 쌓이고 3초 뒤에 사라지는 것을 보도록 1초마다 한 줄을 더한다.
		FTimerHandle Timer;
		PlayerController()->GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, Count = 0]() mutable
		{
			ShowNotice(MmoText::Format(GetLocalPlayer(), TEXT("dev.previewNotice"), { FString::FromInt(++Count) }));
		}), 1.0f, true);
	}
	else
	{
		// 그 밖의 이름은 화면 표에서 찾아 그대로 연다(에셋 이름 WBP_<이름>의 <이름>).
		for (const MmoScreen::FScreen& Row : MmoScreen::Screens)
		{
			if (FPaths::GetBaseFilename(UTF8_TO_TCHAR(Row.Rule.Asset)) == TEXT("WBP_") + Screen)
			{
				Ui->Open(Row.Screen);
			}
		}
	}
}

#if !UE_BUILD_SHIPPING
namespace
{
	/** 개발 빌드의 콘솔 명령: 화면 표의 이름으로 창을 연다(-MmoOpen과 같은 이름). 예: Mmo.Open Enchant */
	FAutoConsoleCommandWithWorldAndArgs GMmoOpenCommand(
		TEXT("Mmo.Open"),
		TEXT("Open a screen by its name in the screen table, e.g. 'Mmo.Open Enchant'."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
		{
			const ULocalPlayer* Player = World ? World->GetFirstLocalPlayerFromController() : nullptr;
			if (UMmoUiFlow* Flow = Player && Args.Num() > 0 ? Player->GetSubsystem<UMmoUiFlow>() : nullptr)
			{
				Flow->OpenNamed(Args[0]);
			}
		}));
}
#endif

void UMmoUiFlow::ShootFromCommandLine(float Delay)
{
#if !UE_BUILD_SHIPPING
	// 개발용: -MmoShot=<파일>이면 UI까지 든 화면을 그 파일로 한 번 찍는다(화면 녹화 권한 없이 배치를 확인). 명령줄이 멈추는 화면에서 찍는다:
	// -MmoLogin이 없으면 로그인, -MmoEnter가 없으면 캐릭터 선택, 둘 다 있으면 월드.
	static bool bShot = false;
	if (FString File; !bShot && MmoDev::Value(TEXT("MmoShot="), File))
	{
		bShot = true;
		FTimerHandle Handle;
		GetLocalPlayer()->GetWorld()->GetTimerManager().SetTimer(Handle, [File] { FScreenshotRequest::RequestScreenshot(File, true, false); }, Delay, false);
	}
#endif
}
