#include "Game/MmoPlayerController.h"
#include "Screen/MmoScreens.h"

#include "CommonInputSettings.h"
#include "ICommonInputModule.h"
#include "Game/MmoDev.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/DirectionalLight.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Game/MmoCharacter.h"
#include "Game/MmoCoordinates.h"
#include "Game/MmoCueSubsystem.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Game/MmoEntityActor.h"
#include "Game/MmoEntitySubsystem.h"
#include "Game/MmoEntityVisuals.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformTime.h"
#include "InputAction.h"
#include "Kismet/KismetSystemLibrary.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Input/MmoKeys.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "Framework/Application/SlateApplication.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"

namespace
{
	/** 휠 한 칸에 당기는 거리(언리얼 단위). */
	constexpr float WheelZoomStep = 100.0f;
	// 대각선 시점을 고정해 캐릭터 앞뒤의 지면과 주변 개체가 함께 보이게 한다.
	constexpr float DefaultPitch = -41.5f;
	constexpr float DefaultYaw = 45.0f;
	/** 자유 카메라가 이동 입력으로 움직이는 빠르기(언리얼 단위/초)와 휠 한 칸의 거리. */
	constexpr float FreeCameraSpeed = 2000.0f;
	constexpr float FreeCameraWheelStep = 300.0f;
}

AMmoPlayerController::AMmoPlayerController()
{
	bShowMouseCursor = true;
}

void AMmoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Enhanced = CastChecked<UEnhancedInputComponent>(InputComponent);
	Mapping = NewObject<UInputMappingContext>(this, TEXT("Mapping"));
	// 액션을 만들어 키에 묶는다. 키는 키 표(MmoKeys)에서 읽는다. 액션은 매핑이 쥔다.
	auto Make = [this](const TCHAR* Name, EInputActionValueType Type, const FKey& Key)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		Mapping->MapKey(Action, Key);
		return Action;
	};

	// 값이 있는 입력: 이동, 카메라.
	// 이동은 (x: 오른쪽, y: 앞). 키 하나의 값은 x로 들어오므로 앞뒤 키는 y로 옮기고(Swizzle) 반대쪽 키는 뒤집는다(Negate).
	// 게임패드의 왼쪽 스틱은 이미 (오른쪽, 앞)이다. 화면의 가상 조이스틱은 InjectMove로 같은 액션에 넣는다.
	MoveAction = Make(TEXT("Move"), EInputActionValueType::Axis2D, EKeys::Gamepad_Left2D);
	auto MapMoveKey = [this](EMmoAction Key, bool bForward, bool bNegate)
	{
		FEnhancedActionKeyMapping& KeyMapping = Mapping->MapKey(MoveAction, MmoKeys::KeyOf(Key));
		if (bForward)
		{
			KeyMapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
		}
		if (bNegate)
		{
			KeyMapping.Modifiers.Add(NewObject<UInputModifierNegate>(this));
		}
	};
	MapMoveKey(EMmoAction::MoveForward, true, false);
	MapMoveKey(EMmoAction::MoveBack, true, true);
	MapMoveKey(EMmoAction::MoveRight, false, false);
	MapMoveKey(EMmoAction::MoveLeft, false, true);
	Enhanced->BindAction(MoveAction.Get(), ETriggerEvent::Triggered, this, &AMmoPlayerController::HandleMove);
	Enhanced->BindAction(Make(TEXT("Look"), EInputActionValueType::Axis2D, EKeys::Mouse2D), ETriggerEvent::Triggered, this, &AMmoPlayerController::HandleLook);
	Enhanced->BindAction(Make(TEXT("Zoom"), EInputActionValueType::Axis1D, MmoKeys::KeyOf(EMmoAction::CameraZoom)), ETriggerEvent::Triggered, this, &AMmoPlayerController::HandleZoom);

	// 뒤로 가기는 CommonUI의 액션이다(UUiInputData). 여기서는 키만 묶고, 눌리면 CommonUI가 맨 위 화면에 준다.
	const UInputAction* BackAction = ICommonInputModule::GetSettings().GetEnhancedInputBackAction();
	checkf(BackAction, TEXT("CommonInputSettings.InputData is not set (DefaultGame.ini)."));
	Mapping->MapKey(BackAction, MmoKeys::KeyOf(EMmoAction::Back));
	// Android의 뒤로 버튼은 PC의 키가 아니라 표에 두지 않는다.
	Mapping->MapKey(BackAction, EKeys::Android_Back);

	// 누르면 함수 하나를 부르는 키(118). 키를 더하려면 줄 하나를 더한다.
	struct FPress
	{
		const TCHAR* Name;
		EMmoAction Key;
		void (AMmoPlayerController::*Handler)();
	};
	static const FPress Presses[] =
	{
		{ TEXT("Click"), EMmoAction::Click, &AMmoPlayerController::HandleClick },
		{ TEXT("Attack"), EMmoAction::Attack, &AMmoPlayerController::AttackOrTargetNearest },
		{ TEXT("Target"), EMmoAction::TargetNearest, &AMmoPlayerController::TargetNearest },
		{ TEXT("Interact"), EMmoAction::Interact, &AMmoPlayerController::Interact },
		{ TEXT("AutoHunt"), EMmoAction::AutoHunt, &AMmoPlayerController::ToggleAutoHunt },
#if !UE_BUILD_SHIPPING
		// 시연 영상의 UI 숨기기와 자유 카메라는 개발 빌드만 듣는다.
		{ TEXT("HideUi"), EMmoAction::HideUi, &AMmoPlayerController::ToggleHideUi },
		{ TEXT("FreeCamera"), EMmoAction::FreeCamera, &AMmoPlayerController::ToggleFreeCamera },
#endif
	};
	for (const FPress& Row : Presses)
	{
		Enhanced->BindAction(Make(Row.Name, EInputActionValueType::Boolean, MmoKeys::KeyOf(Row.Key)), ETriggerEvent::Started, this, Row.Handler);
	}

	// 창을 여닫는 키(118).
	struct FWindowKey
	{
		const TCHAR* Name;
		EMmoAction Key;
		MmoScreen::EScreen Screen;
	};
	static const FWindowKey Windows[] =
	{
		{ TEXT("Bag"), EMmoAction::Bag, MmoScreen::EScreen::Inventory },
		{ TEXT("Character"), EMmoAction::Character, MmoScreen::EScreen::Character },
		{ TEXT("Skills"), EMmoAction::Skills, MmoScreen::EScreen::Skills },
		{ TEXT("Quest"), EMmoAction::Quest, MmoScreen::EScreen::Quest },
		{ TEXT("Map"), EMmoAction::Map, MmoScreen::EScreen::Map },
	};
	for (const FWindowKey& Row : Windows)
	{
		Enhanced->BindActionValueLambda(Make(Row.Name, EInputActionValueType::Boolean, MmoKeys::KeyOf(Row.Key)), ETriggerEvent::Started,
			[this, Screen = Row.Screen](const FInputActionValue&) { GetLocalPlayer()->GetSubsystem<UMmoUiFlow>()->Toggle(Screen); });
	}
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Enhanced->BindActionValueLambda(Make(*FString::Printf(TEXT("Slot%d"), Index), EInputActionValueType::Boolean, MmoKeys::KeyOf(MmoKeys::Slot(Index))), ETriggerEvent::Started,
			[this, Index](const FInputActionValue&) { UseQuickslot(Index); });
	}
	Enhanced->BindActionValueLambda(Make(TEXT("Chat"), EInputActionValueType::Boolean, MmoKeys::KeyOf(EMmoAction::Chat)), ETriggerEvent::Started,
		[this](const FInputActionValue&) { GetLocalPlayer()->GetSubsystem<UMmoUiFlow>()->FocusChat(); });
	// 강제 공격은 Ctrl을 누르고 있는 동안 켜진다(모바일은 HUD의 켜고 끄는 버튼).
	const UInputAction* ForceAttack = Make(TEXT("ForceAttack"), EInputActionValueType::Boolean, MmoKeys::KeyOf(EMmoAction::ForceAttack));
	Enhanced->BindActionValueLambda(ForceAttack, ETriggerEvent::Started, [this](const FInputActionValue&) { Session().Combat().SetForceAttack(true); });
	Enhanced->BindActionValueLambda(ForceAttack, ETriggerEvent::Completed, [this](const FInputActionValue&) { Session().Combat().SetForceAttack(false); });
#if !UE_BUILD_SHIPPING
	Enhanced->BindActionValueLambda(Make(TEXT("DevOverlay"), EInputActionValueType::Boolean, MmoKeys::KeyOf(EMmoAction::DevOverlay)), ETriggerEvent::Started,
		[this](const FInputActionValue&) { bDevOverlay = !bDevOverlay; });
#endif

	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->AddMappingContext(Mapping, 0);
	}
}

void AMmoPlayerController::DrawDevOverlay()
{
#if ENABLE_DRAW_DEBUG
	UWorld* World = GetWorld();
	const MmoWorld::FWorldState& State = Session().World();
	const FVector Chest(0.0, 0.0, 100.0);
	// 다른 개체: 마지막으로 받은 서버 위치(빨강)와 보간해 그린 위치(초록). 둘 사이의 선이 보간의 늦음이다.
	if (const UMmoEntitySubsystem* Entities = World->GetSubsystem<UMmoEntitySubsystem>())
	{
		for (const auto& [Id, Entity] : State.Entities())
		{
			const AActor* Actor = Id != State.SelfId() ? Entities->FindActor(Id) : nullptr;
			if (!Actor)
			{
				continue;
			}
			const FVector Server = MmoCoordinates::ToWorld(Entity.X, Entity.Z) + Chest;
			const FVector Drawn = Actor->GetActorLocation() + Chest;
			// 메시 안에 가리지 않게 앞에 그린다.
			DrawDebugSphere(World, Server, 20.0f, 8, FColor::Red, false, -1.0f, SDPG_Foreground);
			DrawDebugSphere(World, Drawn, 20.0f, 8, FColor::Green, false, -1.0f, SDPG_Foreground);
			DrawDebugLine(World, Server, Drawn, FColor::White, false, -1.0f, SDPG_Foreground);
		}
	}
	// 내 길찾기 경로(꺾이는 점).
	const std::vector<MmoWorld::FPoint>& Path = Intent.Path();
	for (size_t Index = 1; Index < Path.size(); ++Index)
	{
		DrawDebugLine(World, MmoCoordinates::ToWorld(Path[Index - 1].X, Path[Index - 1].Z) + FVector(0.0, 0.0, 20.0),
			MmoCoordinates::ToWorld(Path[Index].X, Path[Index].Z) + FVector(0.0, 0.0, 20.0), FColor::Yellow, false, -1.0f, 0, 4.0f);
	}
	// 둘레 8 m의 막힌 칸.
	const APawn* Self = GetPawn();
	const MmoWorld::FFieldMap* Field = Session().Field();
	if (Self && Field)
	{
		const int32 CellX = FMath::FloorToInt32(MmoCoordinates::ToX(Self->GetActorLocation()) / static_cast<double>(MmoWorld::Units::PerMeter));
		const int32 CellZ = FMath::FloorToInt32(MmoCoordinates::ToZ(Self->GetActorLocation()) / static_cast<double>(MmoWorld::Units::PerMeter));
		for (int32 X = CellX - 8; X <= CellX + 8; ++X)
		{
			for (int32 Z = CellZ - 8; Z <= CellZ + 8; ++Z)
			{
				if (!Field->CanWalkCell(X, Z))
				{
					const FVector Center = MmoCoordinates::ToWorld((X * 2 + 1) * MmoWorld::Units::PerMeter / 2, (Z * 2 + 1) * MmoWorld::Units::PerMeter / 2);
					DrawDebugBox(World, Center + FVector(0.0, 0.0, 5.0), FVector(50.0, 50.0, 5.0), FColor::Orange);
				}
			}
		}
	}
	// 넣은 지연.
	if (GEngine)
	{
		const UMmoConnection* Connection = GetGameInstance()->GetSubsystem<UMmoConnection>();
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(reinterpret_cast<UPTRINT>(this)), 0.0f, FColor::Cyan,
			FString::Printf(TEXT("Injected lag %.0f ms, stalls %.2f/s"), Connection->InjectedLagMs(), Connection->InjectedLoss()));
	}
#endif
}

void AMmoPlayerController::ToggleHideUi()
{
	GetLocalPlayer()->GetSubsystem<UUiScreenManager>()->ToggleHidden();
}

void AMmoPlayerController::ToggleFreeCamera()
{
	if (FreeCamera)
	{
		SetViewTarget(GetPawn());
		FreeCamera->Destroy();
		FreeCamera = nullptr;
		return;
	}
	if (!PlayerCameraManager)
	{
		return;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FreeCamera = GetWorld()->SpawnActor<ACameraActor>(PlayerCameraManager->GetCameraLocation(), PlayerCameraManager->GetCameraRotation(), Spawn);
	// 카메라 액터의 기본 화면비 고정을 풀어 창의 비율 그대로 그린다.
	FreeCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
	FreeCamera->GetCameraComponent()->SetFieldOfView(PlayerCameraManager->GetFOVAngle());
	SetViewTarget(FreeCamera);
}

bool AMmoPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	// 글 상자가 받은 키도 뷰포트로 올라오므로, 글을 입력하는 동안은 키보드의 키를 게임에 넘기지 않는다(마우스와 터치는 넘김).
	if (Params.Key.IsValid() && !Params.Key.IsMouseButton() && !Params.Key.IsTouch() && !Params.Key.IsGamepadKey() && Params.Event != IE_Released && MmoKeys::IsTyping())
	{
		return false;
	}
	return Super::InputKey(Params);
}

void AMmoPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (PlayerCameraManager)
	{
		// 시점은 고정이다(97).
		PlayerCameraManager->ViewPitchMin = DefaultPitch;
		PlayerCameraManager->ViewPitchMax = DefaultPitch;
	}
	PacketHandle = GetGameInstance()->GetSubsystem<UMmoSession>()->OnPacket.AddUObject(this, &AMmoPlayerController::HandlePacket);
	ReconnectHandle = GetGameInstance()->GetSubsystem<UMmoSession>()->OnReconnecting.AddUObject(this, &AMmoPlayerController::HandleReconnecting);
	Intent.OnPath = [](MmoWorld::FPoint From, MmoWorld::FPoint To, int32_t PointCount, int32_t ClosedCells)
	{
		if (PointCount < 0)
		{
			UE_LOG(LogMmoNet, Display, TEXT("No path from (%d, %d) to (%d, %d), closed %d cells"), From.X, From.Z, To.X, To.Z, ClosedCells);
		}
		else
		{
			UE_LOG(LogMmoNet, Display, TEXT("Walking from (%d, %d) to (%d, %d) through %d points"), From.X, From.Z, To.X, To.Z, PointCount);
		}
	};
	// 개발용: -MmoDevOverlay면 개발용 표시(F3)를 켠 채 시작한다.
	bDevOverlay = MmoDev::Has(TEXT("MmoDevOverlay"));
}

void AMmoPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMmoSession* Session = GetGameInstance()->GetSubsystem<UMmoSession>())
	{
		Session->OnPacket.Remove(PacketHandle);
		Session->OnReconnecting.Remove(ReconnectHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AMmoPlayerController::HandleReconnecting(bool bReconnecting)
{
	if (!bReconnecting)
	{
		return;
	}
	if (AutoHunt.IsOn())
	{
		SetAutoHunt(false);
	}
	// 하던 일(경로, 공격하러 가기)도 그만둔다: 그대로 걸으면 서버가 모르는 걸음이 된다.
	Intent.Stop(Session().Combat());
}

void AMmoPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	// 소리의 크기는 카메라가 아니라 내 캐릭터에서 잰다. 카메라에서 재면 기본 거리(36.5 m)에서 19%, 보스전(47.5 m)에서는 0이 된다. 좌우는 그대로 카메라를 따른다.
	SetAudioListenerAttenuationOverride(InPawn->GetRootComponent(), FVector::ZeroVector);
	MoveSender.Reset();
	// 캐릭터가 보던 쪽과 상관없이 북동쪽이 화면 위인 대각선 시점이다(97. 미니맵은 북쪽이 위라 45° 어긋남).
	SetControlRotation(FRotator(DefaultPitch, DefaultYaw, 0.0));
}

void AMmoPlayerController::RestSky()
{
	// 하늘과 해는 움직이지 않는다. 첫 프레임들이 하늘빛을 찍고 나면 대기 계산과 캡처를 끄고 그 결과를 계속 쓴다.
	// Galaxy Z Flip5에서 GPU 2~3%, 렌더 스레드 1.5 ms가 줄었다(2027-01-01). 햇빛이 대기를 지나며 잃는 몫은 상수라 색에 곱한다.
	// 안개가 받는 하늘빛은 field_light.py가 안개 색에 넣어 둔다.
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	TActorIterator<ASkyAtmosphere> Sky(GetWorld());
	TActorIterator<ADirectionalLight> Sun(GetWorld());
	if (Viewport && Sky && Sun)
	{
		ULightComponent& Light = *Sun->GetLightComponent();
		Light.SetLightColor(Light.GetLightColor() * Sky->GetComponent()->GetAtmosphereTransmitanceOnGroundAtPlanetTop(Cast<UDirectionalLightComponent>(&Light)));
		Viewport->EngineShowFlags.SetAtmosphere(false);
	}
}

void AMmoPlayerController::PlayerTick(float DeltaTime)
{
	// 엔진은 첫 두 프레임에 하늘을 통째로 찍는다. 넉넉히 기다린다.
	constexpr int32 SkyFrames = 30;
	if (DrawnFrames < SkyFrames && ++DrawnFrames == SkyFrames)
	{
		RestSky();
	}
	// 회전 입력은 Super::PlayerTick 안에서 적용되고 액터 틱 끝에 지워지므로, 그 앞에서 넣어야 한다.
	UpdateTouchCamera();
	if (AutoHunt.IsOn())
	{
		UpdateAutoHunt();
	}
	UpdateIntent();
	if (bDevOverlay)
	{
		DrawDevOverlay();
	}
	Super::PlayerTick(DeltaTime);
	// 이번 프레임에 이동 입력이 없었으면 시전 때 쥐고 있던 입력을 놓은 것이다.
	if (!bMoveInput)
	{
		Session().Combat().AllowMove(false);
	}
	const bool bWalking = bMoveInput && IsInputKeyDown(MmoKeys::KeyOf(EMmoAction::Walk));
	bMoveInput = false;

	const APawn* Self = GetPawn();
	// 개발용: -MmoWalkTo=x,z(m)면 들어온 뒤 한 번 땅을 누른 것처럼 그곳까지 걷는다(눌러서 이동을 키 입력 없이 확인).
	static bool bWalkedFromCommandLine = false;
	FString WalkTo;
	if (Self && !bWalkedFromCommandLine && MmoDev::List(TEXT("MmoWalkTo="), WalkTo))
	{
		bWalkedFromCommandLine = true;
		FString X, Z;
		if (WalkTo.Split(TEXT(","), &X, &Z))
		{
			this->WalkTo(MmoCoordinates::ToWorld(FCString::Atod(*X) * MmoWorld::Units::PerMeter, FCString::Atod(*Z) * MmoWorld::Units::PerMeter));
		}
	}
	// 월드 밖(LeaveWorld를 보낸 뒤, 다시 붙어 들어가기 전)에는 월드의 요청을 만들지 않는다(서버는 월드 밖의 Move를 잘못된 패킷으로 끊음).
	if (!Self || Session().Phase() != MmoWorld::ESessionPhase::InWorld)
	{
		return;
	}

	// 죽은 동안에는 이동과 행동의 요청을 만들지 않는다(사망 화면이 손 조작을 막음). 부활의 PositionReset 뒤에 다시 보낸다.
	if (Session().World().SelfState().bDead)
	{
		Intent.Stop(Session().Combat());
		return;
	}

	// 내게 걸린 감속은 최대 속도에 반영해 서버의 이동 예산과 맞춘다(되돌려지지 않게).
	if (UCharacterMovementComponent* Movement = GetPawn<ACharacter>() ? GetPawn<ACharacter>()->GetCharacterMovement() : nullptr)
	{
		const uint32 Slow = Session().World().SelfEffect(Session().Data(), portfolio::mmo::data::EFFECT_KIND_SLOW, FPlatformTime::Seconds()).value_or(0);
		// 걷기는 이동 블렌드의 걷기 표본과 같은 빠르기다. 감속 중에는 서버의 상한도 지킨다.
		constexpr double RunSpeed = MmoWorld::Units::MaxSpeedMetersPerSecond * 100.0;
		const double Limit = RunSpeed * (100 - FMath::Min<uint32>(Slow, 100)) / 100.0;
		const MmoWorld::FEntity* Me = Session().World().SelfEntity();
		const double WalkSpeed = UMmoEntityVisuals::WalkSpeed(Me ? static_cast<int32>(Me->Info.character_class()) : 0);
		Movement->MaxWalkSpeed = bWalking ? FMath::Min(WalkSpeed, Limit) : Limit;
	}

	// 개발용: -MmoAttack이면 걷기가 끝난 뒤 대상이 없을 때마다 가장 가까운 적에게 공격하러 간다(키 입력 없이 전투를 확인).
	if (Intent.IsIdle() && Session().Combat().Target() == 0 && MmoDev::Has(TEXT("MmoAttack")))
	{
		AttackOrTargetNearest();
	}

	// 개발용: 대상이 있으면 2초마다 스킬이 오른 퀵슬롯을 차례대로 누른다(키 입력 없이 스킬을 확인). -MmoSkills=N이면 N번 칸만 누른다.
	static double NextSkillSeconds = 0;
	static int32 NextSlot = 0;
	int32 OnlySlot = 0;
	const bool bOnly = MmoDev::Value(TEXT("MmoSkills="), OnlySlot);
	if (Session().Combat().Target() != 0 && (bOnly || MmoDev::Has(TEXT("MmoSkills"))) && FPlatformTime::Seconds() >= NextSkillSeconds)
	{
		NextSkillSeconds = FPlatformTime::Seconds() + 2.0;
		const std::vector<portfolio::mmo::Quickslot>& Slots = Session().Skills().Slots();
		for (int32 Tried = 0; !bOnly && Tried < static_cast<int32>(Slots.size()) && Slots[NextSlot].kind() != portfolio::mmo::QUICKSLOT_KIND_SKILL; ++Tried)
		{
			NextSlot = (NextSlot + 1) % Slots.size();
		}
		UseQuickslot(bOnly ? OnlySlot - 1 : NextSlot);
		NextSlot = (NextSlot + 1) % Slots.size();
	}

	const FVector Location = Self->GetActorLocation();
	portfolio::mmo::Packet Packet;
	const uint32 Ack = GetGameInstance()->GetSubsystem<UMmoSession>()->World().Ack();
	if (MoveSender.Update(DeltaTime, MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location), MmoCoordinates::ToYaw(Self->GetActorRotation()), IsWalking(), Ack, *Packet.mutable_move()))
	{
		Session().Send(Packet);
	}
}

void AMmoPlayerController::InjectMove(const FVector2D& Axis)
{
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->InjectInputForAction(MoveAction, FInputActionValue(Axis), {}, {});
	}
}

bool AMmoPlayerController::WalkToQuestGoal()
{
	const APawn* Self = GetPawn();
	// 퀘스트 창과 지도에서 누르므로 창이 막지 않는다(경로는 창이 열려도 이어 걷는다).
	if (!May(MmoWorld::EControl::Path))
	{
		return false;
	}
	const FVector Location = Self->GetActorLocation();
	const std::optional<MmoWorld::FPoint> Goal = Session().QuestGoal(MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location));
	if (!Goal)
	{
		return false;
	}
	// 눌러서 이동(88)과 같다: 대상에게 가던 것과 상호작용을 그만두고 걷는다. 목표가 NPC면 앞에 서서 말한다.
	const MmoWorld::FFieldMap* Field = Session().Field();
	const bool bWalking = Field && Intent.WalkToGoal(*Field, { MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location) }, *Goal, Session().Combat());
	if (bWalking && AutoHunt.IsOn())
	{
		// 켠 채로 두면 길에서 만난 몬스터를 치느라 목표에 가지 못한다.
		SetAutoHunt(false);
	}
	return bWalking;
}

bool AMmoPlayerController::WalkTo(const FVector& Ground)
{
	const APawn* Self = GetPawn();
	const MmoWorld::FFieldMap* Field = Session().Field();
	if (!Field || !May(MmoWorld::EControl::Path))
	{
		return false;
	}
	const FVector Location = Self->GetActorLocation();
	return Intent.WalkTo(*Field, { MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location) }, { MmoCoordinates::ToX(Ground), MmoCoordinates::ToZ(Ground) }, Session().Combat());
}

bool AMmoPlayerController::TeleportOnMap(int32 X, int32 Z)
{
	// 휴대폰의 지도에서 손가락의 폭은 10 m쯤이다. 나무나 벽을 눌러도 그 곁으로 간다.
	constexpr int32 Reach = 10;
	const MmoWorld::FFieldMap* Field = Session().Field();
	if (!Field || !May(MmoWorld::EControl::Path) || !Field->ToWalkable(X, Z, Reach))
	{
		return false;
	}
	// 걷던 길과 자동 사냥은 떠나는 자리의 것이다.
	Intent.Stop(Session().Combat());
	if (AutoHunt.IsOn())
	{
		SetAutoHunt(false);
	}
	portfolio::mmo::Packet Request;
	Request.mutable_map_teleport()->set_x(X);
	Request.mutable_map_teleport()->set_z(Z);
	Session().Send(Request);
	return true;
}

void AMmoPlayerController::UpdateIntent()
{
	UMmoSession& Net = Session();
	ACharacter* Self = GetPawn<ACharacter>();
	const MmoWorld::FFieldMap* Field = Net.Field();
	if (!Self || !Field)
	{
		Intent.Stop(Net.Combat());
		return;
	}
	const FVector Location = Self->GetActorLocation();
	const int32 X = MmoCoordinates::ToX(Location);
	const int32 Z = MmoCoordinates::ToZ(Location);
	const MmoWorld::FIntentStep Step = Intent.Update({ Net.World(), Net.Combat(), *Field, Net.Data(), MoveSender, &Net.Party(), X, Z,
		MmoCoordinates::ToYaw(Self->GetActorRotation()), IsWalking(), IsStunned(), FPlatformTime::Seconds() });
	if (Step.bStopNow)
	{
		Self->GetCharacterMovement()->StopMovementImmediately();
	}
	for (const portfolio::mmo::Packet& Packet : Step.Packets)
	{
		Net.Send(Packet);
	}
	if (Step.Act)
	{
		Act(*Step.Act);
	}
	if (Step.Direction)
	{
		// 패킷의 z(앞)가 Unreal의 X, x(오른쪽)가 Y다.
		Self->AddMovementInput(FVector(Step.Direction->second, Step.Direction->first, 0.0));
	}
	else if (Step.bArrived)
	{
		UE_LOG(LogMmoNet, Display, TEXT("Reached the end of the path at (%d, %d)"), X, Z);
	}
}

UMmoSession& AMmoPlayerController::Session() const
{
	return *GetGameInstance()->GetSubsystem<UMmoSession>();
}

bool AMmoPlayerController::IsStunned() const
{
	return Session().World().SelfEffect(Session().Data(), portfolio::mmo::data::EFFECT_KIND_STUN, FPlatformTime::Seconds()).has_value();
}

bool AMmoPlayerController::May(MmoWorld::EControl Control) const
{
	const UMmoSession& Net = Session();
	return MmoWorld::MayControl(Control, { GetPawn() && Net.Phase() == MmoWorld::ESessionPhase::InWorld, Net.World().SelfState().bDead, IsStunned(), bManualMoveBlocked });
}

bool AMmoPlayerController::IsWalking() const
{
	// 출발과 멈춤이 한 프레임이라(AMmoCharacter) 속도는 0이거나 최대 속도에 감속을 곱한 값이다. 벽에 정면으로 막히면 0이 된다.
	const APawn* Self = GetPawn();
	return Self && Self->GetVelocity().Size2D() > 1.0;
}

void AMmoPlayerController::UseQuickslot(int32 Index)
{
	NoteManual();
	const std::vector<portfolio::mmo::Quickslot>& Slots = Session().Skills().Slots();
	if (!May(MmoWorld::EControl::Quickslot) || Index < 0 || Index >= static_cast<int32>(Slots.size()))
	{
		return;
	}
	// 서버의 퀵슬롯 배치(36)를 따른다. 물약이 오른 자리는 그 물약이 든 첫 인벤토리 칸으로 UseItem을 보낸다(32). 실패의 이유는 인벤토리 모델이 사건으로 쌓고 HUD가 띄운다.
	const portfolio::mmo::Quickslot& Slot = Slots[Index];
	if (Slot.kind() == portfolio::mmo::QUICKSLOT_KIND_ITEM)
	{
		if (const std::optional<uint32_t> ItemSlot = Session().Inventory().FirstSlotOf(Slot.id()))
		{
			PrepareUse(Slot.id());
			Session().Send(Session().Inventory().UseItem(*ItemSlot));
		}
		return;
	}
	if (Slot.kind() != portfolio::mmo::QUICKSLOT_KIND_SKILL)
	{
		return;
	}
	// 대상에게 쓰는 스킬을 대상 없이 누르면 공격 버튼처럼 가장 가까운 적을 잡는다. 코앞의 적을 두고 허공에 쏘거나 "대상이 없습니다"로 끝나지 않게.
	const portfolio::mmo::data::SkillsRow* Skill = Session().Data().Skill(Slot.id());
	if (Skill && MmoWorld::FCombatState::TargetsOther(*Skill) && Session().Combat().Target() == 0)
	{
		TargetNearest();
	}
	// 실패의 이유는 전투 모델이 알림으로 쌓고 HUD가 띄운다.
	const portfolio::mmo::FailReason Reason = Session().Combat().PressSkill(Slot.id(), Session().World(), Session().Data(), FPlatformTime::Seconds());
	if (Reason != portfolio::mmo::FAIL_REASON_NONE)
	{
		UE_LOG(LogMmoNet, Display, TEXT("Skill %u is not ready: %s"), Slot.id(), UTF8_TO_TCHAR(portfolio::mmo::FailReason_Name(Reason).c_str()));
	}
}

void AMmoPlayerController::SelectTarget(uint32 Id)
{
	if (const std::optional<portfolio::mmo::Packet> Stop = Intent.SelectTarget(Id, Session().Combat(), Session().World()))
	{
		Session().Send(*Stop);
	}
}

void AMmoPlayerController::PickTarget(uint32 Id)
{
	NoteManual();
	SelectTarget(Id);
}

void AMmoPlayerController::Engage()
{
	// 플레이어는 강제 공격을 켠 채일 때만 다가가 공격한다(44. 아니면 알림만).
	Intent.Engage(Session().World(), Session().Combat(), &Session().Party());
}

void AMmoPlayerController::AttackOrTargetNearest()
{
	NoteManual();
	if (!May(MmoWorld::EControl::Attack))
	{
		return;
	}
	if (Session().Combat().Target() == 0)
	{
		TargetNearest();
	}
	Engage();
}

void AMmoPlayerController::TargetNearest()
{
	NoteManual();
	const APawn* Self = GetPawn();
	if (!May(MmoWorld::EControl::Target))
	{
		return;
	}
	const FVector Location = Self->GetActorLocation();
	SelectTarget(MmoWorld::FCombatState::NearestEnemy(Session().World(), MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location)));
}

void AMmoPlayerController::HandleClick()
{
	// 터치 기기에서는 탭이 누르기다(UpdateTouchCamera). 이동은 조이스틱만 쓴다.
	FVector2D Mouse;
	if (!UMmoButtonWidget::IsTouchDevice() && GetMousePosition(Mouse.X, Mouse.Y))
	{
		PressAt(Mouse, true);
	}
}

void AMmoPlayerController::PressAt(const FVector2D& ScreenPosition, bool bWalk)
{
	NoteManual();
	// 창이 열린 동안은 손 조작을 막는다.
	if (!May(MmoWorld::EControl::Target))
	{
		return;
	}

	// 상호작용할 수 있는 개체(NPC, 채집물, 바닥 아이템)는 대상이 되지 않고 걸어가 상호작용한다. 다른 개체를 누르면 대상이 되고, 이미 대상인
	// 몬스터나 플레이어를 다시 누르면 공격하러 간다(플레이어는 강제 공격을 켠 채일 때만. 44). 경비병(44)은 빈 땅을 누른 것과 같다.
	FHitResult Hit;
	const AMmoEntityActor* Picked = GetHitResultAtScreenPosition(ScreenPosition, ECC_Visibility, false, Hit) ? Cast<AMmoEntityActor>(Hit.GetActor()) : nullptr;
	const auto& Entities = Session().World().Entities();
	const auto Found = Picked ? Entities.find(Picked->EntityId) : Entities.end();
	const bool bGuard = Found != Entities.end() && Found->second.Info.kind() == portfolio::mmo::ENTITY_KIND_NPC
		&& MmoWorld::FInteraction::KindOf(Found->second, Session().Data()) == MmoWorld::EInteractKind::None;
	if (Picked && !bGuard)
	{
		const MmoWorld::EInteractKind Kind = Found != Entities.end() ? MmoWorld::FInteraction::KindOf(Found->second, Session().Data()) : MmoWorld::EInteractKind::None;
		if (Kind != MmoWorld::EInteractKind::None)
		{
			Intent.Interact({ Picked->EntityId, Kind }, Session().Combat());
		}
		else if (Found != Entities.end() && Picked->EntityId == Session().Combat().Target()
			&& (Found->second.Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER || Found->second.Info.kind() == portfolio::mmo::ENTITY_KIND_PLAYER
				|| Found->second.Info.kind() == portfolio::mmo::ENTITY_KIND_SUMMON))
		{
			Engage();
		}
		else
		{
			SelectTarget(Picked->EntityId);
		}
		return;
	}

	// 터치의 빈 곳은 대상을 푼다(이동은 조이스틱만).
	if (!bWalk)
	{
		SelectTarget(0);
		return;
	}

	// 화면의 광선이 땅에 닿는 곳이다(높이 0의 평면과 만나는 곳에서 시작해 그 자리의 땅 높이의 평면으로 몇 번 고쳐 감. 땅의 비탈은 완만해
	// 몇 번이면 맞음. 106). 맵의 것(건물 등)을 눌러도 그 뒤의 땅이다. 대상은 그대로다.
	// 여기까지 왔으면 남은 까닭은 기절뿐이다: 걷던 것도 세운다.
	if (!May(MmoWorld::EControl::WalkTo))
	{
		Intent.Stop(Session().Combat());
		return;
	}
	FVector Origin, Direction;
	if (!DeprojectScreenPositionToWorld(ScreenPosition.X, ScreenPosition.Y, Origin, Direction) || Direction.Z >= -KINDA_SMALL_NUMBER)
	{
		return;
	}
	FVector Ground = Origin + Direction * (-Origin.Z / Direction.Z);
	for (int32 Step = 0; Step < 4; ++Step)
	{
		Ground = Origin + Direction * ((AMmoTerrain::GroundZ(Ground.X, Ground.Y) - Origin.Z) / Direction.Z);
	}
	if (WalkTo(Ground))
	{
		Ground.Z = AMmoTerrain::GroundZ(Ground.X, Ground.Y) + 100.;
		GetWorld()->GetSubsystem<UMmoCueSubsystem>()->Play(EMmoCue::MoveMark, 0, 0, Ground);
	}
}

std::optional<MmoWorld::FInteractTarget> AMmoPlayerController::InteractCandidate() const
{
	const APawn* Self = GetPawn();
	if (!Self)
	{
		return std::nullopt;
	}
	const FVector Location = Self->GetActorLocation();
	// 바닥 아이템은 내가 지금 주울 수 있는 것만 고른다(33).
	const MmoWorld::FWorldState& World = Session().World();
	const double ServerTick = World.Clock().Now(FPlatformTime::Seconds());
	return MmoWorld::FInteraction::Nearest(World, MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location), Session().Data().Constants.interact_pick_range(),
		[&World, &Data = Session().Data(), ServerTick, PartyId = Session().Party().Id()](const MmoWorld::FEntity& Entity)
		{
			const MmoWorld::EInteractKind Kind = MmoWorld::FInteraction::KindOf(Entity, Data);
			return Kind == MmoWorld::EInteractKind::PickUp && !MmoWorld::FInteraction::CanPickUp(Entity.Info, World.SelfId(), ServerTick, PartyId) ? MmoWorld::EInteractKind::None : Kind;
		});
}

void AMmoPlayerController::Interact()
{
	NoteManual();
	if (!May(MmoWorld::EControl::Interact))
	{
		return;
	}
	if (const std::optional<MmoWorld::FInteractTarget> Candidate = InteractCandidate())
	{
		Intent.Interact(*Candidate, Session().Combat());
	}
}

void AMmoPlayerController::StandStill()
{
	// 그 자리에 바로 서고(감속으로 미끄러지면 다음 Move가 시작한 자리를 벗어나 서버가 채집을 취소함), 선 자리를 행동보다 먼저 보낸다
	// (다음 이동 틱을 기다리면 서버가 한 틱 전 자리로 거리를 보고 "사거리 밖"으로 답함). 둘 다 47에서 봄.
	if (APawn* Self = GetPawn())
	{
		if (UPawnMovementComponent* Movement = Self->GetMovementComponent())
		{
			Movement->StopMovementImmediately();
		}
		// 이번 프레임에 길을 따라 이미 넣은 입력도 버린다. 남기면 한 걸음 더 가서 서버가 취소한다.
		Self->ConsumeMovementInputVector();
		const FVector Location = Self->GetActorLocation();
		portfolio::mmo::Packet Move;
		if (MoveSender.Flush(MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location), MmoCoordinates::ToYaw(Self->GetActorRotation()), false, Session().World().Ack(), *Move.mutable_move()))
		{
			Session().Send(Move);
		}
	}
}

void AMmoPlayerController::PrepareUse(uint32 ItemId)
{
	const portfolio::mmo::data::ItemsRow* Item = Session().Data().Item(ItemId);
	if (Item && Item->use_ms() > 0)
	{
		Intent.Stop(Session().Combat());
		StandStill();
	}
}

void AMmoPlayerController::Act(const MmoWorld::FInteractTarget& Target)
{
	UE_LOG(LogMmoNet, Display, TEXT("Interact with %u (kind %d)"), Target.Id, static_cast<int32>(Target.Kind));
	StandStill();
	if (Target.Kind == MmoWorld::EInteractKind::PickUp)
	{
		// 실패(남의 것, 이미 없음, 가득)는 인벤토리 모델이 사건으로 쌓고 HUD가 띄운다.
		Session().Send(Session().Inventory().PickUp(Target.Id));
	}
	else if (Target.Kind == MmoWorld::EInteractKind::Gather)
	{
		// 필요 레벨이 모자라면 보내지 않고 알린다(서버의 "레벨 부족"과 같은 글). 나머지 실패는 ActionFailed와 ProgressCancelled가 알린다(47).
		const MmoWorld::FWorldState& World = Session().World();
		const auto Found = World.Entities().find(Target.Id);
		const MmoWorld::FEntity* Me = World.SelfEntity();
		if (Found != World.Entities().end() && Me && !MmoWorld::FInteraction::CanGather(Found->second.Info, Session().Data(), Me->Info.level()))
		{
			Session().Combat().Notify(portfolio::mmo::FAIL_REASON_LEVEL_TOO_LOW);
			return;
		}
		portfolio::mmo::Packet Gather;
		Gather.mutable_gather()->set_entity_id(Target.Id);
		Session().Send(Gather);
	}
	else if (Target.Kind == MmoWorld::EInteractKind::Talk)
	{
		// NPC의 역할에 맞는 창을 연다(상점 37. 제작 48, 퀘스트 50, 창고 75가 더함).
		const auto Found = Session().World().Entities().find(Target.Id);
		const portfolio::mmo::data::NpcsRow* Npc = Found != Session().World().Entities().end() ? Session().Data().Npc(Found->second.Info.template_id()) : nullptr;
		if (Npc && Npc->role() == portfolio::mmo::data::NPC_ROLE_SHOP)
		{
			GetLocalPlayer()->GetSubsystem<UMmoUiFlow>()->OpenInWorld(MmoScreen::EScreen::Shop);
		}
		else if (Npc && Npc->role() == portfolio::mmo::data::NPC_ROLE_QUEST)
		{
			GetLocalPlayer()->GetSubsystem<UMmoUiFlow>()->OpenInWorld(MmoScreen::EScreen::Quest);
		}
		else if (Npc && Npc->role() == portfolio::mmo::data::NPC_ROLE_CRAFT)
		{
			GetLocalPlayer()->GetSubsystem<UMmoUiFlow>()->OpenInWorld(MmoScreen::EScreen::Craft);
		}
		else if (Npc && Npc->role() == portfolio::mmo::data::NPC_ROLE_STORAGE)
		{
			// 창고의 내용은 서버가 Storage로 보내고, 화면 흐름이 그것을 받아 창고 창을 연다(75).
			portfolio::mmo::Packet Open;
			Open.mutable_storage_open();
			Session().Send(Open);
		}
	}
}

void AMmoPlayerController::HandleMove(const FInputActionValue& Value)
{
	APawn* Self = GetPawn();
	// 카메라가 보는 쪽이 앞이다. 손으로 걸으면 따라가던 경로와 누른 스킬을 버린다.
	const FVector2D Axis = Value.Get<FVector2D>();
	if (FreeCamera)
	{
		// 자유 카메라는 보는 쪽(땅과 나란히)으로 옮기고 캐릭터는 세워 둔다.
		const FRotationMatrix CameraFacing(FRotator(0.0, FreeCamera->GetActorRotation().Yaw, 0.0));
		const FVector Step = CameraFacing.GetUnitAxis(EAxis::X) * Axis.Y + CameraFacing.GetUnitAxis(EAxis::Y) * Axis.X;
		FreeCamera->AddActorWorldOffset(Step * FreeCameraSpeed * GetWorld()->GetDeltaSeconds());
		return;
	}
	bMoveInput |= !Axis.IsNearlyZero();
	// 시전 시간이 있는 스킬을 보낼 때 쥐고 있던 입력은 한 번 놓을 때까지 쓰지 않는다(그대로 걸으면 시전이 바로 취소됨).
	if (!May(MmoWorld::EControl::Move) || !Session().Combat().AllowMove(!Axis.IsNearlyZero()))
	{
		return;
	}
	if (!Axis.IsNearlyZero())
	{
		NoteManual();
		Intent.Steer(Session().Combat());
	}
	const FRotationMatrix Facing(FRotator(0.0, GetControlRotation().Yaw, 0.0));
	Self->AddMovementInput(Facing.GetUnitAxis(EAxis::X), Axis.Y);
	Self->AddMovementInput(Facing.GetUnitAxis(EAxis::Y), Axis.X);
}

void AMmoPlayerController::HandleLook(const FInputActionValue& Value)
{
	// 마우스는 오른쪽 버튼을 누른 동안만 카메라를 돌린다. 왼쪽 버튼과 커서는 대상 고르기(backlog 24)에 남긴다.
	if (!IsInputKeyDown(MmoKeys::KeyOf(EMmoAction::CameraDrag)))
	{
		return;
	}
	const FVector2D Delta = Value.Get<FVector2D>();
	if (FreeCamera)
	{
		FRotator Rotation = FreeCamera->GetActorRotation();
		Rotation.Yaw += Delta.X;
		Rotation.Pitch = FMath::Clamp(Rotation.Pitch + Delta.Y, -89.0, 89.0);
		FreeCamera->SetActorRotation(Rotation);
		return;
	}
	// 플레이어의 시점은 리니지처럼 고정이라 돌리지 않는다(97). 자유 카메라만 돈다.
}

void AMmoPlayerController::HandleZoom(const FInputActionValue& Value)
{
	if (FreeCamera)
	{
		FreeCamera->AddActorWorldOffset(FreeCamera->GetActorForwardVector() * Value.Get<float>() * FreeCameraWheelStep);
		return;
	}
	if (AMmoCharacter* Self = GetPawn<AMmoCharacter>())
	{
		Self->Zoom(Value.Get<float>() * WheelZoomStep);
	}
}

void AMmoPlayerController::UpdateTouchCamera()
{
	// 개발용 디버그 카메라로 전환하면 기존 컨트롤러는 로컬 플레이어 없이 틱을 받는다.
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (!LocalPlayer)
	{
		return;
	}

	// 손가락마다 주인이 하나다(조이스틱, 버튼, 카메라. UiCore::FTouchOwners). 조이스틱과 버튼은 누른 순간 가져가고 그 터치는 뷰포트에
	// 오지 않으므로, 여기서 눌린 것으로 보이고 주인이 없는 손가락은 카메라가 가진다. 카메라의 손가락만 돌리고 당기는 데 쓴다.
	UiCore::FTouchOwners& Owners = LocalPlayer->GetSubsystem<UUiScreenManager>()->TouchOwners();
	int32 CameraFingers[2];
	int32 CameraCount = 0;
	FVector2D Now[UiCore::FTouchOwners::MaxFingers];
	bool bDown[UiCore::FTouchOwners::MaxFingers];
	for (int32 Finger = 0; Finger < UiCore::FTouchOwners::MaxFingers; ++Finger)
	{
		float X, Y;
		GetInputTouchState(static_cast<ETouchIndex::Type>(Finger), X, Y, bDown[Finger]);
		Now[Finger] = FVector2D(X, Y);
		if (bDown[Finger] && Owners.Claim(Finger, UiCore::ETouchOwner::Camera) && CameraCount < 2)
		{
			CameraFingers[CameraCount++] = Finger;
		}
	}

	// 카메라의 손가락마다 탭과 끌기를 가른다. 끌기가 된 뒤에만 돌리고, 끌기가 되지 않은 채 짧게 뗀 손가락은 그 자리를 누른 것이다.
	const double NowSeconds = FPlatformTime::Seconds();
	for (int32 Finger = 0; Finger < UiCore::FTouchOwners::MaxFingers; ++Finger)
	{
		const bool bCamera = bDown[Finger] && Owners.OwnerOf(Finger) == UiCore::ETouchOwner::Camera;
		if (bCamera && !bTouchWasDown[Finger])
		{
			Gestures.Down(Finger, Now[Finger].X, Now[Finger].Y, NowSeconds);
		}
		else if (bCamera)
		{
			Gestures.Move(Finger, Now[Finger].X, Now[Finger].Y);
		}
		double TapX = 0;
		double TapY = 0;
		if (!bDown[Finger] && bTouchWasDown[Finger] && bCameraFinger[Finger] && Gestures.Up(Finger, NowSeconds, TapX, TapY))
		{
			PressAt(FVector2D(TapX, TapY), false);
		}
		bCameraFinger[Finger] = bCamera;
	}

	// 같은 손가락이 지난 프레임에도 닿아 있었을 때만 움직인 만큼 쓴다(새로 닿은 손가락은 튀지 않게 건너뛴다).
	const auto Held = [this, &bDown](int32 Finger) { return bDown[Finger] && bTouchWasDown[Finger]; };
	if (CameraCount == 2 && Held(CameraFingers[0]) && Held(CameraFingers[1]))
	{
		Gestures.MarkDrag(CameraFingers[0]);
		Gestures.MarkDrag(CameraFingers[1]);
		// 두 손가락 사이가 벌어진 만큼 당긴다.
		const int32 A = CameraFingers[0];
		const int32 B = CameraFingers[1];
		const double Spread = FVector2D::Distance(Now[A], Now[B]) - FVector2D::Distance(TouchWas[A], TouchWas[B]);
		if (AMmoCharacter* Self = GetPawn<AMmoCharacter>())
		{
			Self->Zoom(Spread * 2.0);
		}
	}
	else if (CameraCount == 1 && Held(CameraFingers[0]) && Gestures.Move(CameraFingers[0], Now[CameraFingers[0]].X, Now[CameraFingers[0]].Y))
	{
		// 화면 좌표는 아래가 +y다. 끄는 쪽으로 화면이 따라오게 돌린다(DefaultInput.ini에서 옛 입력 배율을 꺼 값이 곧 각도다).
		// 시점은 리니지처럼 고정이라 한 손가락으로 끌어도 돌리지 않는다(97). 끄는 손가락은 계속 카메라의 것으로 잡아 둔다.
	}

	for (int32 Finger = 0; Finger < UiCore::FTouchOwners::MaxFingers; ++Finger)
	{
		TouchWas[Finger] = Now[Finger];
		bTouchWasDown[Finger] = bDown[Finger];
	}
}

void AMmoPlayerController::HandlePacket(const portfolio::mmo::Packet& Packet)
{
	if (AutoHunt.IsOn())
	{
		// "공격할 수 없는 대상"의 실패와 같은 이유의 시전 취소는 그때의 대상을 후보에서 뺀다. 내가 죽으면 끈다(40).
		AutoHunt.OnPacket(Packet, Session().World().SelfId(), Session().Combat().Target(), FPlatformTime::Seconds(), Session().Data().Constants.auto_hunt_exclude_ms() / 1000.0);
		if (Packet.body_case() == portfolio::mmo::Packet::kDied && Packet.died().id() == Session().World().SelfId())
		{
			SetAutoHunt(false);
		}
	}
	if (Packet.body_case() == portfolio::mmo::Packet::kActionFailed && Packet.action_failed().request() == portfolio::mmo::REQUEST_KIND_ATTACK)
	{
		Intent.Refuse(Packet.action_failed().reason());
	}
	if (Packet.body_case() != portfolio::mmo::Packet::kPositionReset)
	{
		return;
	}
	if (AMmoCharacter* Self = GetPawn<AMmoCharacter>())
	{
		const portfolio::mmo::PositionReset& Reset = Packet.position_reset();
		UE_LOG(LogMmoNet, Display, TEXT("PositionReset to (%d, %d), ack %u"), Reset.x(), Reset.z(), Reset.ack());
		const FVector Spot = MmoCoordinates::ToWorld(Reset.x(), Reset.z());
		// 어긋난 이동의 되돌림은 몇 m 안이고, 부활에는 제 연출이 있다.
		constexpr double Far = 1000.;
		const bool bArrives = FVector::Dist2D(Self->GetActorLocation(), Spot) > Far && !Session().World().SelfState().bDead;
		Self->Teleport(Spot);
		if (bArrives)
		{
			GetWorld()->GetSubsystem<UMmoCueSubsystem>()->Play(EMmoCue::Arrive, 0, 0, Spot + FVector(0., 0., 100.));
		}
		// 귀환처럼 사냥하던 자리에서 멀리 옮겨지면 끈다. 켠 채로 두면 둘레에 후보가 없어 켜진 표시만 남는다.
		const MmoWorld::FPoint Origin = AutoHunt.Origin();
		if (AutoHunt.IsOn() && FVector2D::Distance(FVector2D(Reset.x(), Reset.z()), FVector2D(Origin.X, Origin.Z)) > Session().Data().Constants.auto_hunt_range() * MmoWorld::Units::PerMeter)
		{
			SetAutoHunt(false);
		}
	}
}

void AMmoPlayerController::ToggleAutoHunt()
{
	if (!May(MmoWorld::EControl::AutoHunt))
	{
		return;
	}
	SetAutoHunt(!AutoHunt.IsOn());
}

void AMmoPlayerController::SetAutoHunt(bool bOn)
{
	if (bOn)
	{
		const FVector Location = GetPawn()->GetActorLocation();
		AutoHunt.Start({ MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location) });
		NextAutoSeconds = 0;
		ManualUntil = 0;
		Intent.TakePathFailed();
		AutoGoal = 0;
	}
	else
	{
		AutoHunt.Stop();
	}
	// 자동 사냥 중에는 기기의 화면이 꺼지지 않게 한다.
	UKismetSystemLibrary::ControlScreensaver(!bOn);
	UE_LOG(LogMmoNet, Display, TEXT("Auto hunt %s"), bOn ? TEXT("on") : TEXT("off"));
}

void AMmoPlayerController::NoteManual()
{
	ManualUntil = FPlatformTime::Seconds() + Session().Data().Constants.auto_hunt_manual_pause_ms() / 1000.0;
}

void AMmoPlayerController::UpdateAutoHunt()
{
	const double Now = FPlatformTime::Seconds();
	if (Now < NextAutoSeconds || Now < ManualUntil)
	{
		return;
	}
	NextAutoSeconds = Now + 0.2;
	UMmoSession& Net = Session();
	const APawn* Self = GetPawn();
	const MmoWorld::FFieldMap* Field = Net.Field();
	if (!Self || !Field || !Net.World().SelfEntity())
	{
		SetAutoHunt(false);
		return;
	}
	const portfolio::mmo::data::Constants& Constants = Net.Data().Constants;
	const double ExcludeSeconds = Constants.auto_hunt_exclude_ms() / 1000.0;
	if (Intent.TakePathFailed())
	{
		// 걸어갈 길이 없는 몬스터와 바닥 아이템은 잠시 후보에서 뺀다(그 일은 이미 그만뒀다).
		AutoHunt.Exclude(AutoGoal, Now, ExcludeSeconds);
	}
	const FVector Location = Self->GetActorLocation();
	const MmoWorld::FPoint Here{ MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location) };
	MmoWorld::FCombatState& Combat = Net.Combat();
	const MmoWorld::FAutoHuntInput Input{ Net.World(), Net.Data(), *Field, Net.Inventory(), Net.Skills(), Combat.Cooldowns(), Here, AutoHunt.Origin(), Combat.Target(),
		Combat.IsAttacking(), Combat.IsSkillBusy() || Net.Inventory().HasWaiting(), Now, Net.World().Clock().Now(Now), AutoHunt.Excluded(Now), Net.Party().Id(),
		Combat.IsActing(Net.World(), Now) };
	const MmoWorld::FAutoDecision Decision = MmoWorld::FAutoHunt::Decide(Input);

	const auto Target = Net.World().Entities().find(Decision.Id);
	const double Distance = Target != Net.World().Entities().end() ? FMath::Sqrt(FMath::Square(static_cast<double>(Target->second.X) - Here.X) + FMath::Square(static_cast<double>(Target->second.Z) - Here.Z)) : 0.0;
	if (AutoHunt.Observe(Decision, Distance, Now, Constants.auto_hunt_stall_ms() / 1000.0, ExcludeSeconds))
	{
		// 가까워지지 못한 대상은 뺐다. 다음 판단이 다른 대상을 고른다.
		Intent.Stop(Combat);
		return;
	}

	switch (Decision.Kind)
	{
	case MmoWorld::EAutoAction::Stop:
		SetAutoHunt(false);
		break;
	case MmoWorld::EAutoAction::UsePotion:
		if (const std::optional<uint32_t> Slot = Net.Inventory().FirstSlotOf(Decision.Id))
		{
			Net.Send(Net.Inventory().UseItem(*Slot));
		}
		break;
	case MmoWorld::EAutoAction::UseSkill:
		// 손으로 쓸 때와 같은 길(누른 스킬을 UpdateSkillUse가 다가가거나 보냄)이다.
		Combat.PressSkill(Decision.Id, Net.World(), Net.Data(), Now);
		break;
	case MmoWorld::EAutoAction::PickUp:
		// 이미 가는 중이면 그대로 둔다. 판단마다 새로 시작하면 길을 그때마다 다시 찾는다.
		if (Intent.Kind() != MmoWorld::EIntent::Interact || AutoGoal != Decision.Id)
		{
			AutoGoal = Decision.Id;
			Intent.Interact({ Decision.Id, MmoWorld::EInteractKind::PickUp }, Combat);
		}
		break;
	case MmoWorld::EAutoAction::SelectTarget:
		SelectTarget(Decision.Id);
		break;
	case MmoWorld::EAutoAction::Approach:
	case MmoWorld::EAutoAction::Attack:
		AutoGoal = Decision.Id;
		if (Intent.Kind() != MmoWorld::EIntent::Engage)
		{
			Engage();
		}
		break;
	case MmoWorld::EAutoAction::Wait:
		break;
	}
}
