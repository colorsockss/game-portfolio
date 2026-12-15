#include "UI/ViewModels/MmoMenuViewModels.h"

#include "Engine/LocalPlayer.h"
#include "Game/MmoGameUserSettings.h"
#include "Net/MmoSession.h"
#include "Screen/MenuViews.h"
#include "UI/MmoText.h"
#include "UI/MmoUiManager.h"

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
	MMO_SET_TEXT(Message, Request->Message);
	MMO_SET_TEXT(YesLabel, MmoText::Get(&Net, Request->YesKey));
	MMO_SET_TEXT(NoLabel, Request->NoKey.IsEmpty() ? FText::GetEmpty() : MmoText::Get(&Net, Request->NoKey));
	UE_MVVM_SET_PROPERTY_VALUE(NoVisibility, Request->NoKey.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	Ui().Open(MmoScreen::EScreen::Confirm);
}

void UMmoQuantityViewModel::Ask(const FText& InTitle, int32 InMax, TFunction<void(int32)> InOnChosen)
{
	MMO_SET_TEXT(Title, InTitle);
	Max = FMath::Max(InMax, 1);
	Current = 1;
	OnChosen = MoveTemp(InOnChosen);
	Show();
	Ui().Open(MmoScreen::EScreen::Quantity);
}

void UMmoQuantityViewModel::Change(int32 Delta)
{
	Current = FMath::Clamp(Current + Delta, 1, Max);
	Show();
}

void UMmoQuantityViewModel::Show()
{
	MMO_SET_TEXT(Value, MmoText::Format(&Session(), TEXT("common.quantity"), { FString::FromInt(Current), FString::FromInt(Max) }));
	UE_MVVM_SET_PROPERTY_VALUE(bCanDecrease, Current > 1);
	UE_MVVM_SET_PROPERTY_VALUE(bCanIncrease, Current < Max);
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
	UE_MVVM_SET_PROPERTY_VALUE(bReviveWaiting, false);
	ShowPenalty();
}

void UMmoDeathViewModel::Revive()
{
	UE_MVVM_SET_PROPERTY_VALUE(bReviveWaiting, true);
	portfolio::mmo::Packet Packet;
	Packet.mutable_revive();
	Session().Send(Packet);
}

void UMmoDeathViewModel::HandlePacket(const portfolio::mmo::Packet& Packet)
{
	if (Packet.body_case() == portfolio::mmo::Packet::kActionFailed && Packet.action_failed().request() == portfolio::mmo::REQUEST_KIND_REVIVE)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bReviveWaiting, false);
	}
	else if (Packet.body_case() == portfolio::mmo::Packet::kDeathPenalty)
	{
		ShowPenalty();
	}
}

void UMmoDeathViewModel::ShowPenalty()
{
	UMmoSession& Net = Session();
	const std::optional<portfolio::mmo::DeathPenalty>& Lost = Net.World().SelfState().Penalty;
	if (!Lost)
	{
		MMO_SET_TEXT(Penalty, FText::GetEmpty());
		return;
	}
	FString Text = MmoText::Format(&Net, TEXT("death.expLost"), { FString::FromInt(Lost->exp_lost()) }).ToString();
	TArray<FString> Items;
	for (const portfolio::mmo::ItemSlot& Item : Lost->items())
	{
		const portfolio::mmo::data::ItemsRow* Row = Net.Data().Item(Item.item_id());
		FString Name = Row ? Named(Net, Row->name_key()).ToString() : FString();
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
		Text += TEXT("\n") + MmoText::Format(&Net, TEXT("death.dropped"), { FString::Join(Items, TEXT(", ")) }).ToString();
	}
	MMO_SET_TEXT(Penalty, FText::FromString(Text));
}

void UMmoSettingsViewModel::Refresh(UMmoSession& InSession)
{
	if (InSession.Strings().Version() != ShownLanguage || Ui().IsStatsShown() != bShownStats)
	{
		Show(InSession);
	}
}

void UMmoSettingsViewModel::NextEffectVolume()
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	Settings.EffectVolume = MmoScreen::NextVolume(Settings.EffectVolume);
	Changed();
}

void UMmoSettingsViewModel::NextMusicVolume()
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	Settings.MusicVolume = MmoScreen::NextVolume(Settings.MusicVolume);
	Changed();
}

void UMmoSettingsViewModel::NextQuality()
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	Settings.Quality = (Settings.QualityLevel() + 1) % 3;
	Changed();
}

void UMmoSettingsViewModel::NextFrameCap()
{
	UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	// 제한 없음은 PC만이다.
	Settings.FrameCap = MmoScreen::NextFrameCap(Settings.FrameCap, !(PLATFORM_ANDROID || PLATFORM_IOS));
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
	Ui().SetStatsShown(!Ui().IsStatsShown());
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
	bShownStats = Ui().IsStatsShown();
	const UMmoGameUserSettings& Settings = UMmoGameUserSettings::Get();
	const auto Percent = [](float Volume) { return FString::FromInt(FMath::RoundToInt(Volume * 100.0f)); };
	MMO_SET_TEXT(EffectVolumeLabel, MmoText::Format(&InSession, TEXT("settings.effectVolume"), { Percent(Settings.EffectVolume) }));
	MMO_SET_TEXT(MusicVolumeLabel, MmoText::Format(&InSession, TEXT("settings.musicVolume"), { Percent(Settings.MusicVolume) }));
	const TCHAR* const Qualities[] = { TEXT("settings.qualityLow"), TEXT("settings.qualityMedium"), TEXT("settings.qualityHigh") };
	MMO_SET_TEXT(QualityLabel, MmoText::Format(&InSession, TEXT("settings.quality"), { MmoText::Get(&InSession, Qualities[Settings.QualityLevel()]).ToString() }));
	MMO_SET_TEXT(FrameLabel, MmoText::Format(&InSession, TEXT("settings.frameLimit"),
		{ Settings.FrameCap == 0 ? MmoText::Get(&InSession, TEXT("settings.frameUnlimited")).ToString() : FString::FromInt(Settings.FrameCap) }));
	MMO_SET_TEXT(LanguageLabel, MmoText::Format(&InSession, TEXT("settings.language"),
		{ MmoText::Get(&InSession, Settings.LanguageCode() == TEXT("ko") ? TEXT("settings.languageKo") : TEXT("settings.languageEn")).ToString() }));
	MMO_SET_TEXT(ShakeLabel, MmoText::Get(&InSession, Settings.bCameraShake ? TEXT("settings.shakeOn") : TEXT("settings.shakeOff")));
	MMO_SET_TEXT(StatsLabel, MmoText::Get(&InSession, bShownStats ? TEXT("settings.statsOn") : TEXT("settings.statsOff")));
}
