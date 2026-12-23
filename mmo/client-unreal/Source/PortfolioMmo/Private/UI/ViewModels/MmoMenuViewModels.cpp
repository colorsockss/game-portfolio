#include "UI/ViewModels/MmoMenuViewModels.h"
#include "Screen/MmoScreens.h"

#include "Engine/LocalPlayer.h"
#include "Game/MmoGameUserSettings.h"
#include "Net/MmoSession.h"
#include "Screen/MenuViews.h"
#include "UI/MmoText.h"
#include "UI/MmoUiFlow.h"
#include "UiScreenManager.h"

int32 UMmoConfirmViewModel::Ask(const FText& InMessage, TFunction<void()> OnYes, TFunction<void()> OnNo, const TCHAR* YesKey, const TCHAR* NoKey)
{
	const int32 Id = Queue.Push();
	Requests.Add(Id, { InMessage, MoveTemp(OnYes), MoveTemp(OnNo), YesKey, NoKey ? NoKey : TEXT("") });
	if (Queue.Front() == Id)
	{
		Show();
	}
	return Id;
}

void UMmoConfirmViewModel::Answer(bool bYes)
{
	const int32 Id = Queue.Front();
	if (Id == 0)
	{
		return;
	}
	FRequest Request = Requests.FindAndRemoveChecked(Id);
	Queue.Pop();
	Show();
	if (const TFunction<void()>& Action = bYes ? Request.OnYes : Request.OnNo)
	{
		Action();
	}
}

void UMmoConfirmViewModel::Dismiss()
{
	Remove(Queue.Front());
}

void UMmoConfirmViewModel::Remove(int32 Id)
{
	if (Id == 0)
	{
		return;
	}
	const bool bShown = Queue.Front() == Id;
	Queue.Remove(Id);
	Requests.Remove(Id);
	if (bShown)
	{
		Show();
	}
}

void UMmoConfirmViewModel::Clear()
{
	Queue.Clear();
	Requests.Empty();
}

void UMmoConfirmViewModel::Show()
{
	const FRequest* Request = Requests.Find(Queue.Front());
	if (!Request)
	{
		Ui().Close(MmoScreen::EScreen::Confirm);
		return;
	}
	UMmoSession& Net = Session();
	UI_SET_TEXT(Message, Request->Message);
	UI_SET_TEXT(YesLabel, MmoText::Get(&Net, Request->YesKey));
	UI_SET_TEXT(NoLabel, Request->NoKey.IsEmpty() ? FText::GetEmpty() : MmoText::Get(&Net, Request->NoKey));
	UI_SET(NoVisibility, Request->NoKey.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	Ui().Open(MmoScreen::EScreen::Confirm);
}

void UMmoQuantityViewModel::Ask(const FText& InTitle, int32 InMax, TFunction<void(int32)> InOnChosen, uint32 InUnitPrice)
{
	UI_SET_TEXT(Title, InTitle);
	Max = FMath::Max(InMax, 1);
	Current = 1;
	UnitPrice = InUnitPrice;
	OnChosen = MoveTemp(InOnChosen);
	UI_SET_TEXT(MaxText, FText::FromString(FString::Printf(TEXT("/ %d"), Max)));
	UI_SET(TotalVisibility, UnitPrice > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Settle();
	Ui().Open(MmoScreen::EScreen::Quantity);
}

void UMmoQuantityViewModel::Change(int32 Delta)
{
	Current = FMath::Clamp(Current + Delta, 1, Max);
	Settle();
}

void UMmoQuantityViewModel::Type(const FText& Typed)
{
	const int64 Number = FCString::Atoi64(*Typed.ToString());
	Current = static_cast<int32>(FMath::Clamp<int64>(Number, 1, Max));
	// 칸이 이미 보이는 글이다: 알리지 않고 맞춰 두어, 고쳐야 할 때만 칸을 다시 쓴다.
	Value = Typed;
	Number > Max ? Settle() : Show();
}

void UMmoQuantityViewModel::Settle()
{
	UI_SET_TEXT(Value, FText::FromString(FString::FromInt(Current)));
	Show();
}

void UMmoQuantityViewModel::Show()
{
	UI_SET_TEXT(Total, MmoText::Format(&Session(), TEXT("common.total"), { FText::AsNumber(static_cast<uint64>(UnitPrice) * Current).ToString() }));
	UI_SET(bCanDecrease, Current > 1);
	UI_SET(bCanIncrease, Current < Max);
}

void UMmoQuantityViewModel::Ok()
{
	TFunction<void(int32)> Action = MoveTemp(OnChosen);
	const int32 Chosen = Current;
	Ui().Close(MmoScreen::EScreen::Quantity);
	if (Action)
	{
		Action(Chosen);
	}
}

void UMmoQuantityViewModel::Cancel()
{
	Ui().Close(MmoScreen::EScreen::Quantity);
}

void UMmoDeathViewModel::Start()
{
	Session().OnPacket.AddUObject(this, &UMmoDeathViewModel::HandlePacket);
}

void UMmoDeathViewModel::Open()
{
	UI_SET(bReviveWaiting, false);
	ShowPenalty();
}

void UMmoDeathViewModel::Revive()
{
	UI_SET(bReviveWaiting, true);
	portfolio::mmo::Packet Packet;
	Packet.mutable_revive();
	Session().Send(Packet);
}

void UMmoDeathViewModel::HandlePacket(const portfolio::mmo::Packet& Packet)
{
	if (Packet.body_case() == portfolio::mmo::Packet::kActionFailed && Packet.action_failed().request() == portfolio::mmo::REQUEST_KIND_REVIVE)
	{
		UI_SET(bReviveWaiting, false);
	}
	else if (Packet.body_case() == portfolio::mmo::Packet::kDeathPenalty)
	{
		ShowPenalty();
	}
}

void UMmoDeathViewModel::ShowPenalty()
{
	UMmoSession& Net = Session();
	UI_SET_TEXT(ReviveLabel, MmoText::Get(&Net, Net.World().SelfState().Karma < 0 ? TEXT("death.reviveOutlaw") : TEXT("death.revive")));
	const std::optional<portfolio::mmo::DeathPenalty>& Lost = Net.World().SelfState().Penalty;
	if (!Lost)
	{
		UI_SET_TEXT(Penalty, FText::GetEmpty());
		return;
	}
	TArray<FString> Lines;
	if (Lost->exp_lost() > 0)
	{
		Lines.Add(MmoText::Format(&Net, TEXT("death.expLost"), { FString::FromInt(Lost->exp_lost()) }).ToString());
	}
	TArray<FString> Items;
	for (const portfolio::mmo::ItemSlot& Item : Lost->items())
	{
		const portfolio::mmo::data::ItemsRow* Row = Net.Data().Item(Item.item_id());
		FString Name = Row ? MmoText::Get(&Net, Row->name_key()).ToString() : FString();
		if (Item.enchant() > 0)
		{
			Name += FString::Printf(TEXT(" +%u"), Item.enchant());
		}
		if (Item.count() > 1)
		{
			Name += TEXT(" ") + MmoText::Format(&Net, TEXT("detail.count"), { FString::FromInt(Item.count()) }).ToString();
		}
		Items.Add(Name);
	}
	if (Items.Num() > 0)
	{
		Lines.Add(MmoText::Format(&Net, TEXT("death.dropped"), { FString::Join(Items, TEXT(", ")) }).ToString());
	}
	UI_SET_TEXT(Penalty, FText::FromString(FString::Join(Lines, TEXT("\n"))));
}

void UMmoSettingsViewModel::Refresh(UMmoSession& InSession)
{
	if (InSession.Strings().Version() != ShownLanguage || Flow().IsStatsShown() != bShownStats)
	{
		Show(InSession);
	}
}

void UMmoSettingsViewModel::SetEffectVolume(float Volume)
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	Settings.EffectVolume = Volume;
	Settings.ApplyMmo(Ui().GetLocalPlayer()->GetWorld());
	Show(Session());
}

void UMmoSettingsViewModel::SetMusicVolume(float Volume)
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	Settings.MusicVolume = Volume;
	Settings.ApplyMmo(Ui().GetLocalPlayer()->GetWorld());
	Show(Session());
}

void UMmoSettingsViewModel::Save()
{
	UMmoGameUserSettings::Get().SaveSettings();
}

void UMmoSettingsViewModel::StepQuality(int32 Direction)
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	Settings.SetQualityLevel(MmoScreen::StepOption(Settings.QualityLevel(), 3, Direction));
	Changed();
}

void UMmoSettingsViewModel::StepResolution(int32 Direction)
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	Settings.SetResolutionScaleValueEx(MmoScreen::StepResolution(FMath::RoundToInt(Settings.ScalabilityQuality.ResolutionQuality), Direction));
	Changed();
}

void UMmoSettingsViewModel::StepFrameCap(int32 Direction)
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	// 제한 없음은 PC만이다.
	Settings.FrameCap = MmoScreen::StepFrameCap(Settings.FrameCap, !(PLATFORM_ANDROID || PLATFORM_IOS), Direction);
	Changed();
}

void UMmoSettingsViewModel::ToggleLanguage()
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	Settings.Language = Settings.LanguageCode() == TEXT("ko") ? TEXT("en") : TEXT("ko");
	Session().SetLanguage(Settings.Language == TEXT("en") ? MmoData::ELanguage::English : MmoData::ELanguage::Korean);
	Changed();
}

void UMmoSettingsViewModel::ToggleShake()
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	Settings.bCameraShake = !Settings.bCameraShake;
	Changed();
}

void UMmoSettingsViewModel::ToggleStats()
{
	Flow().SetStatsShown(!Flow().IsStatsShown());
	Show(Session());
}

void UMmoSettingsViewModel::Changed()
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	Settings.ApplyMmo(Ui().GetLocalPlayer()->GetWorld());
	Settings.SaveSettings();
	Show(Session());
}

void UMmoSettingsViewModel::Show(const UMmoSession& InSession)
{
	ShownLanguage = InSession.Strings().Version();
	bShownStats = Flow().IsStatsShown();
	const UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	const auto Percent = [](float Ratio) { return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Ratio * 100.0f))); };
	const auto OnOff = [&InSession](bool bOn) { return MmoText::Get(&InSession, bOn ? TEXT("settings.on") : TEXT("settings.off")); };
	UI_SET(EffectVolume, Settings.EffectVolume);
	UI_SET_TEXT(EffectVolumeText, Percent(Settings.EffectVolume));
	UI_SET(MusicVolume, Settings.MusicVolume);
	UI_SET_TEXT(MusicVolumeText, Percent(Settings.MusicVolume));
	const TCHAR* const Qualities[] = { TEXT("settings.qualityLow"), TEXT("settings.qualityMedium"), TEXT("settings.qualityHigh") };
	UI_SET_TEXT(QualityText, MmoText::Get(&InSession, Qualities[Settings.QualityLevel()]));
	UI_SET_TEXT(ResolutionText, Percent(Settings.ScalabilityQuality.ResolutionQuality / 100.0f));
	UI_SET_TEXT(FrameText, Settings.FrameCap == 0 ? MmoText::Get(&InSession, TEXT("settings.frameUnlimited")) : FText::FromString(FString::FromInt(Settings.FrameCap)));
	UI_SET_TEXT(LanguageText, MmoText::Get(&InSession, Settings.LanguageCode() == TEXT("ko") ? TEXT("settings.languageKo") : TEXT("settings.languageEn")));
	UI_SET(bShake, Settings.bCameraShake);
	UI_SET_TEXT(ShakeText, OnOff(Settings.bCameraShake));
	UI_SET(bStats, bShownStats);
	UI_SET_TEXT(StatsText, OnOff(bShownStats));
}
