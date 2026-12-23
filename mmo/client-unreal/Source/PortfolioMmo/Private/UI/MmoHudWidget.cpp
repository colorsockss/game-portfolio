#include "UI/MmoHudWidget.h"

#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "UI/MmoTextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/MmoCoordinates.h"
#include "Game/MmoEntitySubsystem.h"
#include "Game/MmoPlayerController.h"
#include "GameFramework/Pawn.h"
#include "Input/MmoKeys.h"
#include "Net/MmoSession.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoChatWidget.h"
#include "UI/MmoJoystickWidget.h"
#include "UI/MmoMapDrawing.h"
#include "UI/MmoHudTrim.h"
#include "UI/MmoText.h"
#include "UI/MmoUiManager.h"
#include "UI/ViewModels/MmoHudViewModels.h"
#include "UI/ViewModels/MmoPartyViewModel.h"
#include "UI/ViewModels/MmoQuestViewModel.h"
#include "World/CombatState.h"

namespace
{
	/** 퀘스트의 목표(50)를 지도 모델의 (X, Z)로. 없으면 nullopt. */
	std::optional<std::pair<int32_t, int32_t>> QuestGoalOf(const UMmoSession& Session, const FVector& Location)
	{
		const std::optional<MmoWorld::FPoint> Goal = Session.QuestGoal(MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location));
		return Goal ? std::optional<std::pair<int32_t, int32_t>>(std::make_pair(Goal->X, Goal->Z)) : std::nullopt;
	}
}

int32 UMmoHudWidget::QuickslotCount()
{
	return portfolio::mmo::CONSTANT_QUICKSLOT_COUNT;
}

int32 UMmoHudWidget::PartySlotCount()
{
	return portfolio::mmo::CONSTANT_MAX_PARTY_SIZE - 1;
}

void UMmoHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// 그리는 값은 뷰모델의 필드에 묶여 있다(생성기의 바인딩). 여기서는 뷰모델을 자리에 넣고 버튼을 명령에 잇기만 한다.
	UMmoUiManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>();
	UMmoTargetViewModel* Target = Ui->ViewModel<UMmoTargetViewModel>();
	UMmoEffectsViewModel* Effects = Ui->ViewModel<UMmoEffectsViewModel>();
	Bind(*Ui->ViewModel<UMmoVitalsViewModel>());
	Bind(*Target);
	Bind(*Effects);
	Bind(*Ui->ViewModel<UMmoProgressViewModel>());
	Bind(*Ui->ViewModel<UMmoQuestViewModel>());
	Bind(*Ui->ViewModel<UMmoHudViewModel>());
	for (int32 Index = 0; Index < Effects->GetCells().Num(); ++Index)
	{
		Bind(*Effects->GetCells()[Index], Index);
	}

	AttackButton->OnClicked().AddUObject(this, &UMmoHudWidget::HandleAttackClicked);
	MinimapButton->OnClicked.AddDynamic(this, &UMmoHudWidget::HandleMinimapClicked);
	QuestLineButton->OnClicked.AddDynamic(this, &UMmoHudWidget::HandleQuestLineClicked);
	AutoButton->SetMenuKey(MmoKeys::Hint(EMmoAction::AutoHunt));
	AutoButton->OnClicked().AddWeakLambda(this, [this]
	{
		if (AMmoPlayerController* Controller = GetOwningPlayer<AMmoPlayerController>())
		{
			Controller->ToggleAutoHunt();
		}
	});
	TargetButton->OnClicked().AddUObject(this, &UMmoHudWidget::HandleTargetClicked);
	ForceButton->OnClicked().AddWeakLambda(this, [this]
	{
		MmoWorld::FCombatState& Combat = GetGameInstance()->GetSubsystem<UMmoSession>()->Combat();
		Combat.SetForceAttack(!Combat.IsForceAttack());
	});
	PartyInviteButton->OnClicked().AddWeakLambda(Target, [Target] { Target->Invite(); });
	WhisperButton->OnClicked().AddWeakLambda(this, [this, Target]
	{
		if (const FString Name = Target->WhisperName(); !Name.IsEmpty())
		{
			ChatBox->StartWhisper(Name);
		}
	});
	PartyButton->OnClicked().AddWeakLambda(Ui, [Ui] { Ui->TogglePartyWindow(); });
	// 파티원 칸(이름 버튼 PartyMember<n>): 누르면 그 파티원이 시야 안일 때만 대상이 된다(42).
	const TArray<TObjectPtr<UMmoPartyMemberViewModel>>& Members = Ui->ViewModel<UMmoPartyViewModel>()->GetCells();
	for (int32 Index = 0; Index < Members.Num(); ++Index)
	{
		UMmoPartyMemberViewModel* Member = Members[Index];
		Bind(*Member, Index);
		WidgetTree->FindWidget<UMmoButtonWidget>(*FString::Printf(TEXT("PartyMember%d"), Index))->OnClicked().AddWeakLambda(Member, [Member] { Member->Target(); });
	}
	InteractButton->OnClicked().AddUObject(this, &UMmoHudWidget::HandleInteractClicked);
	SettingsButton->OnClicked().AddUObject(this, &UMmoHudWidget::HandleSettingsClicked);
	CharacterButton->OnClicked().AddWeakLambda(Ui, [Ui] { Ui->ToggleCharacter(); });
	BagButton->OnClicked().AddWeakLambda(Ui, [Ui] { Ui->ToggleInventory(); });
	SkillsButton->OnClicked().AddWeakLambda(Ui, [Ui] { Ui->ToggleSkills(); });
	QuestButton->OnClicked().AddWeakLambda(Ui, [Ui] { Ui->ToggleQuest(); });
	// 메뉴의 키 표시는 키 표의 키다(설정 창은 뒤로 가기의 키가 연다).
	const TPair<UMmoButtonWidget*, EMmoAction> Menus[] = {
		{ BagButton, EMmoAction::Bag }, { CharacterButton, EMmoAction::Character }, { SkillsButton, EMmoAction::Skills },
		{ QuestButton, EMmoAction::Quest }, { SettingsButton, EMmoAction::Back },
	};
	for (const TPair<UMmoButtonWidget*, EMmoAction>& Menu : Menus)
	{
		Menu.Key->SetMenuKey(MmoKeys::Hint(Menu.Value));
	}
	// 퀵슬롯 칸(버튼 Slot<n>): 누르면 PC의 1–8 키와 같은 일을 한다. 키 표시는 PC만(크기와 규칙은 93).
	const TArray<TObjectPtr<UMmoQuickslotViewModel>>& Cells = Ui->ViewModel<UMmoQuickslotsViewModel>()->GetCells();
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		Bind(*Cells[Index], Index);
		UMmoButtonWidget* Slot = WidgetTree->FindWidget<UMmoButtonWidget>(*FString::Printf(TEXT("Slot%d"), Index));
		Slot->SetHudSlotKey(MmoKeys::Hint(MmoKeys::Slot(Index)));
		Slot->OnClicked().AddWeakLambda(this, [this, Index]
		{
			if (AMmoPlayerController* Controller = GetOwningPlayer<AMmoPlayerController>())
			{
				Controller->UseQuickslot(Index);
			}
		});
	}
}

void UMmoHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// 조이스틱은 터치 기기(와 Mac에서 -faketouches로 시험할 때)에만 보인다.
	const bool bTouch = FPlatformMisc::SupportsTouchInput() || FSlateApplication::Get().IsFakingTouchEvents();
	Joystick->SetVisibility(bTouch ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bTouch)
	{
		// 양옆의 묶음을 키운 만큼 가운데 칸을 좁힌다.
		UCanvasPanelSlot* Middle = CastChecked<UCanvasPanelSlot>(GetWidgetFromName(TEXT("TopCenter"))->Slot);
		FMargin Room = Middle->GetOffsets();
		Room.Left = Room.Right = TouchGuard;
		Middle->SetOffsets(Room);
	}
	else
	{
		// 조이스틱 없는 환경에서는 입력줄을 퀵슬롯 바로 위까지 내린다(41).
		UCanvasPanelSlot* Input = CastChecked<UCanvasPanelSlot>(ChatBox->GetParent()->Slot);
		Input->SetPosition(FVector2D(Input->GetPosition().X, -ChatBox->ChatPointerInset));
	}
	if (UMmoEntitySubsystem* Entities = GetWorld()->GetSubsystem<UMmoEntitySubsystem>())
	{
		GrowthHandle = Entities->OnGrowthEvent.AddUObject(this, &UMmoHudWidget::HandleGrowthEvent);
	}
}

uint32 UMmoHudWidget::DisplayedTarget() const
{
	const UMmoTargetViewModel* Model = Targets.Get();
	return Model && GetParent() && IsVisible() ? Model->VisibleTarget() : 0;
}

uint32 UMmoHudWidget::DisplayedBoss() const
{
	const UMmoTargetViewModel* Model = Targets.Get();
	return Model && GetParent() && IsVisible() ? Model->VisibleBoss() : 0;
}

void UMmoHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	ShowMinimap(FPlatformTime::Seconds());
	// 이름표와 같은 시간 동안 잃은 부분만 남긴다. 보스가 바뀌면 앞 보스의 피해를 넘기지 않는다.
	const uint32 Boss = DisplayedBoss();
	if (Boss != PreviousBoss)
	{
		BossBars = {};
		PreviousBoss = Boss;
	}
	if (UProgressBar* Wound = BossWound.Get(); Boss && Wound)
	{
		BossBars.Update(Targets->BossHpPercent, -1.f, false, true, InDeltaTime);
		Wound->SetPercent(BossBars.Trail > BossBars.Health ? BossBars.Trail : 0.f);
	}
}

void UMmoHudWidget::HandleQuestLineClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ViewModel<UMmoQuestViewModel>()->FollowLine();
}

void UMmoHudWidget::HandleMinimapClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->ToggleMap();
}

void UMmoHudWidget::ShowMinimap(double Now)
{
	UMmoSession* Session = GetGameInstance()->GetSubsystem<UMmoSession>();
	const MmoWorld::FFieldMap* Field = Session->Field();
	const APawn* Self = GetOwningPlayerPawn();
	if (!Field || !Self || Now < NextMinimap)
	{
		return;
	}
	NextMinimap = Now + 0.2;
	if (!MinimapTexture)
	{
		MinimapNorth = NewObject<UTextBlock>(MinimapDots);
		MinimapNorth->SetText(FText::AsCultureInvariant(TEXT("N")));
		FSlateFontInfo Font = MinimapNorth->GetFont();
		Font.OutlineSettings.OutlineColor = FLinearColor(0.012f, 0.007f, 0.005f);
		Font.Size = 9;
		Font.OutlineSettings.OutlineSize = 1;
		MinimapNorth->SetFont(Font);
		MinimapNorth->SetColorAndOpacity(FLinearColor(1.0f, 0.76f, 0.37f));
		MinimapNorth->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* NorthSlot = MinimapDots->AddChildToCanvas(MinimapNorth);
		NorthSlot->SetAutoSize(true);
		NorthSlot->SetAlignment(FVector2D(0.5, 0.5));
		MinimapTexture = MmoMapDrawing::MakeTexture(this, *Field);
	}
	const FVector Location = Self->GetActorLocation();
	const std::vector<MmoWorld::FMapPoint> Points = MmoWorld::FMapView::Points(*Field, Session->Data(), MmoCoordinates::ToX(Location), MmoCoordinates::ToZ(Location),
		MmoCoordinates::ToYaw(Self->GetActorRotation()), Session->Party().Positions(Session->World()), Session->Bosses().Positions(), QuestGoalOf(*Session, Location));
	// 화면과 같은 방향으로 돌린다(97: 카메라가 북동쪽을 위로 봄). 돌린 사각형이 틀을 다 덮도록 Cover배 넓은 범위를 그려 Cover배 키우고
	// 틀 밖은 자른다(축척은 그대로). 점은 바탕과 같은 변환을 받고, 화살표는 내 방향에서 카메라의 방위를 뺀다.
	constexpr double Cover = 1.45;
	const float CameraYaw = GetOwningPlayer() ? static_cast<float>(GetOwningPlayer()->GetControlRotation().Yaw) : 0.0f;
	const double Span = MinimapMeters / Field->GridSize() * Cover;
	const double MinU = Points[0].U - Span / 2;
	const double MinV = Points[0].V - Span / 2;
	FSlateBrush Brush;
	Brush.SetResourceObject(MinimapTexture);
	Brush.ImageSize = FVector2D(MinimapSize, MinimapSize);
	Brush.SetUVRegion(FBox2f(FVector2f(MinU, MinV), FVector2f(MinU + Span, MinV + Span)));
	MinimapImage->SetBrush(Brush);
	MmoMapDrawing::PlaceDots(*MinimapDots, MinimapDotPool, Points, MinU, MinV, Span, MinimapSize);
	const FWidgetTransform Turned(FVector2D::ZeroVector, FVector2D(Cover, Cover), FVector2D::ZeroVector, -CameraYaw);
	MinimapImage->SetRenderTransform(Turned);
	MinimapDots->SetRenderTransform(Turned);
	MinimapNorth->SetRenderTransformAngle(CameraYaw);
	CastChecked<UCanvasPanelSlot>(MinimapNorth->Slot)->SetPosition(FVector2D(MinimapSize / 2, MinimapSize / 2 - (MinimapSize / 2 - 15) / Cover));
	if (UPanelWidget* Stack = MinimapImage->GetParent())
	{
		Stack->SetClipping(EWidgetClipping::ClipToBounds);
	}
	MinimapArrow->SetRenderTransformAngle(static_cast<float>(Points[0].YawDegrees) - CameraYaw);
}

void UMmoHudWidget::HandleAttackClicked()
{
	if (AMmoPlayerController* Controller = GetOwningPlayer<AMmoPlayerController>())
	{
		Controller->AttackOrTargetNearest();
	}
}

void UMmoHudWidget::HandleTargetClicked()
{
	if (AMmoPlayerController* Controller = GetOwningPlayer<AMmoPlayerController>())
	{
		Controller->TargetNearest();
	}
}

void UMmoHudWidget::HandleInteractClicked()
{
	if (AMmoPlayerController* Controller = GetOwningPlayer<AMmoPlayerController>())
	{
		Controller->Interact();
	}
}

void UMmoHudWidget::HandleSettingsClicked()
{
	GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>()->Open(MmoScreen::EScreen::Settings);
}

void UMmoHudWidget::NativeDestruct()
{
	if (UMmoEntitySubsystem* Entities = GetWorld() ? GetWorld()->GetSubsystem<UMmoEntitySubsystem>() : nullptr)
	{
		Entities->OnGrowthEvent.Remove(GrowthHandle);
	}
	Super::NativeDestruct();
}

void UMmoHudWidget::HandleGrowthEvent(const MmoWorld::FGrowthEvent& Event)
{
	UMmoUiManager* Ui = GetOwningLocalPlayer()->GetSubsystem<UMmoUiManager>();
	if (Event.Kind == MmoWorld::FGrowthEvent::EKind::ExpGained)
	{
		Ui->ShowNotice(MmoText::Format(this, TEXT("notice.exp"), { FString::FromInt(Event.Value) }), EMmoNoticeTone::Reward);
	}
	else if (Event.bMine)
	{
		Ui->ShowNotice(MmoText::Format(this, TEXT("notice.levelUp"), { FString::FromInt(Event.Value) }), EMmoNoticeTone::Reward);
	}
}

void UMmoHudWidget::Bind(UMmoVitalsViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Level, MmoBind::Find<UTextBlock>(*this, TEXT("LevelText")), SetText);
	MMO_BIND(Model, HpPercent, MmoBind::Find<UProgressBar>(*this, TEXT("HpBar")), SetPercent);
	MMO_BIND(Model, HpText, MmoBind::Find<UTextBlock>(*this, TEXT("HpText")), SetText);
	MMO_BIND(Model, MpPercent, MmoBind::Find<UProgressBar>(*this, TEXT("MpBar")), SetPercent);
	MMO_BIND(Model, MpText, MmoBind::Find<UTextBlock>(*this, TEXT("MpText")), SetText);
	MMO_BIND(Model, ExpPercent, MmoBind::Find<UProgressBar>(*this, TEXT("ExpBar")), SetPercent);
	MMO_BIND(Model, ExpText, MmoBind::Find<UTextBlock>(*this, TEXT("ExpText")), SetText);
}

void UMmoHudWidget::Bind(UMmoTargetViewModel& Model)
{
	Targets = &Model;
	BossWound = WidgetTree->FindWidget<UProgressBar>(TEXT("BossWound"));
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, TargetVisibility, MmoBind::Find<UVerticalBox>(*this, TEXT("TargetPanel")), SetVisibility);
	MMO_BIND(Model, TargetName, MmoBind::Find<UTextBlock>(*this, TEXT("TargetNameText")), SetText);
	MMO_BIND(Model, TargetHpPercent, MmoBind::Find<UProgressBar>(*this, TEXT("TargetHpBar")), SetPercent);
	MMO_BIND(Model, TargetHpText, MmoBind::Find<UTextBlock>(*this, TEXT("TargetHpText")), SetText);
	MMO_BIND(Model, WhisperVisibility, WhisperButton, SetVisibility);
	MMO_BIND(Model, InviteVisibility, PartyInviteButton, SetVisibility);
	MMO_BIND(Model, BossVisibility, MmoBind::Find<UVerticalBox>(*this, TEXT("BossPanel")), SetVisibility);
	MMO_BIND(Model, BossName, MmoBind::Find<UTextBlock>(*this, TEXT("BossNameText")), SetText);
	MMO_BIND(Model, BossHpPercent, MmoBind::Find<UProgressBar>(*this, TEXT("BossHpBar")), SetPercent);
	MMO_BIND(Model, BossHpText, MmoBind::Find<UTextBlock>(*this, TEXT("BossHpText")), SetText);
}

void UMmoHudWidget::Bind(UMmoEffectsViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Text, MmoBind::Find<UTextBlock>(*this, TEXT("EffectsText")), SetText);
	MMO_BIND(Model, SummonVisibility, MmoBind::Find<UVerticalBox>(*this, TEXT("SummonPanel")), SetVisibility);
	MMO_BIND(Model, SummonText, MmoBind::Find<UTextBlock>(*this, TEXT("SummonText")), SetText);
	MMO_BIND(Model, SummonHpPercent, MmoBind::Find<UProgressBar>(*this, TEXT("SummonHpBar")), SetPercent);
}

void UMmoHudWidget::Bind(UMmoEffectViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Visibility, MmoBind::Find<USizeBox>(*this, *FString::Printf(TEXT("Effect%d"), Index)), SetVisibility);
	MMO_BIND(Model, Icon, MmoBind::Find<UImage>(*this, *FString::Printf(TEXT("Effect%dIcon"), Index)), SetBrush);
	MMO_BIND(Model, Time, MmoBind::Find<UTextBlock>(*this, *FString::Printf(TEXT("Effect%dTime"), Index)), SetText);
}

void UMmoHudWidget::Bind(UMmoProgressViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Visibility, MmoBind::Find<UVerticalBox>(*this, TEXT("CastPanel")), SetVisibility);
	MMO_BIND(Model, Percent, MmoBind::Find<UProgressBar>(*this, TEXT("CastBar")), SetPercent);
	MMO_BIND(Model, Label, MmoBind::Find<UTextBlock>(*this, TEXT("CastText")), SetText);
}

void UMmoHudWidget::Bind(UMmoPartyMemberViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Visibility, MmoBind::Find<UVerticalBox>(*this, *FString::Printf(TEXT("PartyMember%dBox"), Index)), SetVisibility);
	MMO_BIND(Model, Name, MmoBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("PartyMember%d"), Index)), SetLabel);
	MMO_BIND(Model, HpPercent, MmoBind::Find<UProgressBar>(*this, *FString::Printf(TEXT("PartyMember%dHpBar"), Index)), SetPercent);
}

void UMmoHudWidget::Bind(UMmoQuickslotViewModel& Model, int32 Index)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Icon, MmoBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%d"), Index)), SetShownIcon);
	MMO_BIND(Model, Label, MmoBind::Find<UMmoButtonWidget>(*this, *FString::Printf(TEXT("Slot%d"), Index)), SetLabel);
	MMO_BIND(Model, Cooldown, MmoBind::Find<UProgressBar>(*this, *FString::Printf(TEXT("Slot%dCooldown"), Index)), SetPercent);
	MMO_BIND(Model, CooldownText, MmoBind::Find<UTextBlock>(*this, *FString::Printf(TEXT("Slot%dSeconds"), Index)), SetText);
	MMO_BIND(Model, ShortVisibility, MmoBind::Find<UImage>(*this, *FString::Printf(TEXT("Slot%dShort"), Index)), SetVisibility);
}

void UMmoHudWidget::Bind(UMmoQuestViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Line, MmoBind::Find<UTextBlock>(*this, TEXT("QuestText")), SetText);
	MMO_BIND(Model, LineColor, MmoBind::Find<UTextBlock>(*this, TEXT("QuestText")), SetColorAndOpacity);
	MMO_BIND(Model, LineVisibility, QuestLineButton, SetVisibility);
}

void UMmoHudWidget::Bind(UMmoHudViewModel& Model)
{
	Model.RemoveAllFieldValueChangedDelegates(this);
	MMO_BIND(Model, Zone, MmoBind::Find<UTextBlock>(*this, TEXT("ZoneText")), SetText);
	MMO_BIND(Model, SafeZoneVisibility, MmoBind::Find<UMmoTextBlock>(*this, TEXT("SafeZoneText")), SetVisibility);
	MMO_BIND(Model, bAutoHunt, AutoButton, SetSelected);
	MMO_BIND(Model, bForceAttack, ForceButton, SetSelected);
	MMO_BIND(Model, bCanInteract, InteractButton, SetAllowed);
	MMO_BIND(Model, StatsVisibility, MmoBind::Find<UTextBlock>(*this, TEXT("StatsText")), SetVisibility);
	MMO_BIND(Model, Stats, MmoBind::Find<UTextBlock>(*this, TEXT("StatsText")), SetText);
}
