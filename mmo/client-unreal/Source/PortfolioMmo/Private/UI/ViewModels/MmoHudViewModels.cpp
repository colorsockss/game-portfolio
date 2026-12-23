#include "UI/ViewModels/MmoHudViewModels.h"

#include "Engine/Texture2D.h"
#include "Game/MmoCoordinates.h"
#include "Game/MmoPlayerController.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"
#include "Net/MmoConnection.h"
#include "Net/MmoSession.h"
#include "Screen/HudViews.h"
#include "UI/MmoIcons.h"
#include "UI/MmoText.h"
#include "UI/MmoUiManager.h"
#include "World/CombatState.h"
#include "World/Units.h"

namespace
{
	uint64 Pair(uint32 Value, uint32 Max)
	{
		return static_cast<uint64>(Value) << 32 | Max;
	}

	float Ratio(uint32 Value, uint32 Max)
	{
		return Max == 0 ? 0.0f : static_cast<float>(Value) / Max;
	}

	FText BarText(uint32 Value, uint32 Max)
	{
		return FText::FromString(FString::Printf(TEXT("%u / %u"), Value, Max));
	}

	ESlateVisibility Shown(bool bShown, ESlateVisibility Visible)
	{
		return bShown ? Visible : ESlateVisibility::Collapsed;
	}

	/** 남은 시간(초). 끝났으면 0. */
	double SecondsLeft(double EndTick, double ServerTick)
	{
		return FMath::Max(0.0, (EndTick - ServerTick) / MmoWorld::Units::TicksPerSecond);
	}

	/** 효과의 글자 아이콘의 Strings 키(그림이 없는 효과). */
	const TCHAR* EffectKey(portfolio::mmo::data::EffectKind Kind)
	{
		switch (Kind)
		{
		case portfolio::mmo::data::EFFECT_KIND_STUN: return TEXT("effect.stun");
		case portfolio::mmo::data::EFFECT_KIND_SLOW: return TEXT("effect.slow");
		case portfolio::mmo::data::EFFECT_KIND_ATTACK_UP: return TEXT("effect.attackUp");
		case portfolio::mmo::data::EFFECT_KIND_DEFENSE_UP: return TEXT("effect.defenseUp");
		default: return TEXT("?");
		}
	}

	FText NameOf(UMmoSession& Session, const std::string& Key)
	{
		return MmoText::Get(&Session, UTF8_TO_TCHAR(Key.c_str()));
	}
}

void UMmoVitalsViewModel::Refresh(UMmoSession& InSession)
{
	const MmoWorld::FSelfState& Vitals = InSession.World().SelfState();
	if (const uint64 Hp = Pair(Vitals.Hp, Vitals.MaxHp); Hp != ShownHp)
	{
		ShownHp = Hp;
		MMO_SET(HpPercent, Ratio(Vitals.Hp, Vitals.MaxHp));
		MMO_SET_TEXT(HpText, BarText(Vitals.Hp, Vitals.MaxHp));
	}
	if (const uint64 Mp = Pair(Vitals.Mp, Vitals.MaxMp); Mp != ShownMp)
	{
		ShownMp = Mp;
		MMO_SET(MpPercent, Ratio(Vitals.Mp, Vitals.MaxMp));
		MMO_SET_TEXT(MpText, BarText(Vitals.Mp, Vitals.MaxMp));
	}

	if (InSession.Strings().Version() != ShownLanguage)
	{
		ShownLanguage = InSession.Strings().Version();
		ShownExp = MAX_uint32;
		ShownLevel = MAX_uint32;
	}
	const double Exp = InSession.World().ExpRatio(InSession.Data());
	const MmoWorld::FEntity* Me = InSession.World().SelfEntity();
	const bool bMax = Me && !InSession.Data().Level(static_cast<uint32>(Me->Info.character_class()), Me->Info.level() + 1);
	if (const uint32 Now = Me ? Me->Info.level() : 0; Now != ShownLevel)
	{
		ShownLevel = Now;
		MMO_SET_TEXT(Level, MmoText::Format(&InSession, TEXT("hud.myLevel"), { FString::FromInt(Now) }));
	}
	// 천분율로 견줘 바뀔 때만 채운다. 최대 레벨은 따로 둔다(비율이 같은 1이라도 글이 다름).
	if (const uint32 Permille = bMax ? 1001 : static_cast<uint32>(Exp * 1000); Permille != ShownExp)
	{
		ShownExp = Permille;
		MMO_SET(ExpPercent, static_cast<float>(Exp));
		MMO_SET_TEXT(ExpText, bMax ? MmoText::Get(&InSession, TEXT("hud.expMax")) : FText::FromString(FString::Printf(TEXT("%.1f%%"), Exp * 100.0)));
	}
}

void UMmoTargetViewModel::Refresh(UMmoSession& InSession)
{
	const bool bLanguage = InSession.Strings().Version() != ShownLanguage;
	ShownLanguage = InSession.Strings().Version();
	const auto& Entities = InSession.World().Entities();
	const MmoScreen::FHudTargets Now = MmoScreen::HudTargets(InSession.World(), InSession.Data(), InSession.Party(), InSession.Combat().Target());

	// 시야 안의 보스의 이름과 체력(Damaged와 EntityVitals가 월드의 체력을 맞춤. 43).
	if (Now.Boss != ShownBoss || bLanguage)
	{
		ShownBoss = Now.Boss;
		ShownBossHp = MAX_uint64;
		MMO_SET(BossVisibility, Shown(Now.Boss != 0, ESlateVisibility::HitTestInvisible));
		const portfolio::mmo::data::MonstersRow* Row = Now.Boss != 0 ? InSession.Data().Monster(Entities.at(Now.Boss).Info.template_id()) : nullptr;
		MMO_SET_TEXT(BossName, Row ? MmoText::Format(&InSession, TEXT("hud.level"),
			{ NameOf(InSession, Row->name_key()).ToString(), FString::FromInt(Row->level()) }) : FText::GetEmpty());
	}
	if (Now.Boss != 0)
	{
		const portfolio::mmo::EntityEnter& Info = Entities.at(Now.Boss).Info;
		if (const uint64 Hp = Pair(Info.hp(), Info.max_hp()); Hp != ShownBossHp)
		{
			ShownBossHp = Hp;
			MMO_SET(BossHpPercent, Ratio(Info.hp(), Info.max_hp()));
			MMO_SET_TEXT(BossHpText, BarText(Info.hp(), Info.max_hp()));
		}
	}

	if (Now.Target != ShownTarget || bLanguage)
	{
		ShownTarget = Now.Target;
		ShownTargetHp = MAX_uint64;
		// 귓속말·초대 버튼만 누를 수 있게 칸은 자식만 입력을 받는다(41).
		MMO_SET(TargetVisibility, Shown(Now.Target != 0, ESlateVisibility::SelfHitTestInvisible));
		if (Now.Target != 0)
		{
			const portfolio::mmo::EntityEnter& Info = Entities.at(Now.Target).Info;
			const portfolio::mmo::data::MonstersRow* Row = Info.kind() == portfolio::mmo::ENTITY_KIND_MONSTER || Info.kind() == portfolio::mmo::ENTITY_KIND_SUMMON
				? InSession.Data().Monster(Info.template_id()) : nullptr;
			FString Name = UTF8_TO_TCHAR(Info.name().c_str());
			if (Info.kind() == portfolio::mmo::ENTITY_KIND_SUMMON)
			{
				// 소환수(95)는 이름만(레벨이 없음).
				Name = Row ? NameOf(InSession, Row->name_key()).ToString() : FString();
			}
			else if (Row)
			{
				Name = MmoText::Format(&InSession, TEXT("hud.level"), { NameOf(InSession, Row->name_key()).ToString(), FString::FromInt(Row->level()) }).ToString();
			}
			else if (Info.kind() == portfolio::mmo::ENTITY_KIND_PLAYER)
			{
				Name = MmoText::Format(&InSession, TEXT("hud.level"), { Name, FString::FromInt(Info.level()) }).ToString();
			}
			MMO_SET_TEXT(TargetName, FText::FromString(Name));
		}
	}
	if (Now.Target != 0)
	{
		// 초대 버튼은 파티가 바뀌어도 맞게 프레임마다 정한다(42).
		MMO_SET(WhisperVisibility, Shown(Now.bWhisper, ESlateVisibility::Visible));
		MMO_SET(InviteVisibility, Shown(Now.bInvite, ESlateVisibility::Visible));
		const portfolio::mmo::EntityEnter& Info = Entities.at(Now.Target).Info;
		if (const uint64 Hp = Pair(Info.hp(), Info.max_hp()); Hp != ShownTargetHp)
		{
			ShownTargetHp = Hp;
			MMO_SET(TargetHpPercent, Ratio(Info.hp(), Info.max_hp()));
			MMO_SET_TEXT(TargetHpText, BarText(Info.hp(), Info.max_hp()));
		}
	}
}

void UMmoTargetViewModel::Invite()
{
	portfolio::mmo::Packet Packet;
	Packet.mutable_party_invite()->set_target_id(ShownTarget);
	Session().Send(Packet);
}

FString UMmoTargetViewModel::WhisperName() const
{
	const auto& Entities = Session().World().Entities();
	const auto Found = Entities.find(ShownTarget);
	return Found != Entities.end() ? FString(UTF8_TO_TCHAR(Found->second.Info.name().c_str())) : FString();
}

void UMmoQuickslotViewModel::Set(UTexture2D* InIcon, const FText& InLabel)
{
	if (Icon != InIcon)
	{
		Icon = InIcon;
		MMO_NOTIFY(Icon);
	}
	MMO_SET_TEXT(Label, InLabel);
}

void UMmoQuickslotViewModel::SetCooldown(float Remaining, uint32 CooldownMs)
{
	MMO_SET(Cooldown, Remaining);
	if (const int32 Seconds = FMath::CeilToInt32(Remaining * CooldownMs / 1000.0f); Seconds != ShownSeconds)
	{
		ShownSeconds = Seconds;
		MMO_SET_TEXT(CooldownText, Seconds > 0 ? FText::AsNumber(Seconds) : FText::GetEmpty());
	}
}

void UMmoQuickslotViewModel::SetShortOfMana(bool bShort)
{
	MMO_SET(ShortVisibility, Shown(bShort, ESlateVisibility::HitTestInvisible));
}

void UMmoQuickslotsViewModel::Refresh(UMmoSession& InSession)
{
	if (Cells.IsEmpty())
	{
		for (int32 Index = 0; Index < portfolio::mmo::CONSTANT_QUICKSLOT_COUNT; ++Index)
		{
			Cells.Add(NewObject<UMmoQuickslotViewModel>(this));
		}
		Shown.Init(MAX_uint64, Cells.Num());
		Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
	}
	if (InSession.Strings().Version() != ShownLanguage)
	{
		ShownLanguage = InSession.Strings().Version();
		Shown.Init(MAX_uint64, Cells.Num());
	}

	// 서버의 퀵슬롯 배치(36). 스킬은 아이콘과 쿨다운, 물약(32)은 아이콘과 가진 수의 합, 쓰는 종류의 쿨다운.
	const double ServerTick = InSession.World().Clock().Now(FPlatformTime::Seconds());
	const std::vector<portfolio::mmo::Quickslot>& Bar = InSession.Skills().Slots();
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const portfolio::mmo::Quickslot Slot = Index < static_cast<int32>(Bar.size()) ? Bar[Index] : portfolio::mmo::Quickslot();
		const portfolio::mmo::data::SkillsRow* Skill = Slot.kind() == portfolio::mmo::QUICKSLOT_KIND_SKILL ? InSession.Data().Skill(Slot.id()) : nullptr;
		const portfolio::mmo::data::ItemsRow* Potion = Slot.kind() == portfolio::mmo::QUICKSLOT_KIND_ITEM ? InSession.Data().Item(Slot.id()) : nullptr;
		const uint32 Count = Potion ? InSession.Inventory().CountOf(Potion->id()) : 0;
		if (const uint64 Now = static_cast<uint64>(Slot.kind()) << 56 | static_cast<uint64>(Slot.id()) << 24 | Count; Now != Shown[Index])
		{
			Shown[Index] = Now;
			const FString Name = Skill ? NameOf(InSession, Skill->name_key()).ToString() : Potion ? NameOf(InSession, Potion->name_key()).ToString() : FString();
			UTexture2D* Icon = !Icons ? nullptr : Skill ? Icons->Load(EMmoIconKind::Skill, Skill->id()) : Potion ? Icons->Load(EMmoIconKind::Item, Potion->id()) : nullptr;
			// 그림이 있으면 물약의 개수만, 없으면 이름의 첫 글자(물약은 개수도)를 쓴다(91).
			Cells[Index]->Set(Icon, Potion ? (Icon ? FText::AsNumber(Count) : FText::FromString(FString::Printf(TEXT("%s %u"), *Name.Left(1), Count)))
				: Icon ? FText::GetEmpty() : FText::FromString(Name.Left(1)));
		}
		Cells[Index]->SetCooldown(Skill ? static_cast<float>(InSession.Combat().Cooldowns().Remaining(Skill->id(), Skill->cooldown_ms(), ServerTick))
			: Potion ? static_cast<float>(InSession.Combat().Cooldowns().Remaining(MmoWorld::FCooldowns::PotionKey(Potion->use()), Potion->cooldown_ms(), ServerTick))
			: 0.0f, Skill ? Skill->cooldown_ms() : Potion ? Potion->cooldown_ms() : 0);
		Cells[Index]->SetShortOfMana(Skill && InSession.World().SelfState().Mp < Skill->mp());
	}
}

void UMmoEffectViewModel::Set(UTexture2D* Texture, int32 Seconds)
{
	MMO_SET(Visibility, Shown(Texture != nullptr, ESlateVisibility::HitTestInvisible));
	if (!Texture)
	{
		return;
	}
	if (Texture != ShownTexture)
	{
		ShownTexture = Texture;
		Icon.SetResourceObject(Texture);
		MMO_NOTIFY(Icon);
	}
	if (Seconds != ShownSeconds)
	{
		ShownSeconds = Seconds;
		MMO_SET_TEXT(Time, FText::AsNumber(Seconds));
	}
}

void UMmoEffectsViewModel::Refresh(UMmoSession& InSession)
{
	if (Cells.IsEmpty())
	{
		for (int32 Index = 0; Index < CellCount; ++Index)
		{
			Cells.Add(NewObject<UMmoEffectViewModel>(this));
		}
		Icons = LoadObject<UMmoIcons>(nullptr, UMmoIcons::Path);
	}

	const MmoWorld::FWorldState& World = InSession.World();
	const double ServerTick = World.Clock().Now(FPlatformTime::Seconds());
	FString Line;
	const auto Add = [&](const FText& Label, double EndTick)
	{
		Line += FString::Printf(TEXT("%s%s %.1f"), Line.IsEmpty() ? TEXT("") : TEXT("   ·   "), *Label.ToString(), SecondsLeft(EndTick, ServerTick));
	};
	if (ServerTick < World.SelfState().CombatEndTick)
	{
		Add(MmoText::Get(&InSession, TEXT("hud.combat")), World.SelfState().CombatEndTick);
	}
	// 내 소환수(95)의 체력과 남은 시간.
	const MmoWorld::FEntity* Summon = World.MySummon();
	Summon = Summon && !Summon->Info.dead() ? Summon : nullptr;
	MMO_SET(SummonVisibility, Shown(Summon != nullptr, ESlateVisibility::HitTestInvisible));
	if (Summon)
	{
		const portfolio::mmo::data::MonstersRow* Row = InSession.Data().Monster(Summon->Info.template_id());
		MMO_SET(SummonHpPercent, Ratio(Summon->Info.hp(), Summon->Info.max_hp()));
		MMO_SET_TEXT(SummonText, MmoText::Format(&InSession, TEXT("hud.summon"), { Row ? NameOf(InSession, Row->name_key()).ToString() : FString(),
			FString::FromInt(Summon->Info.hp()), FString::FromInt(Summon->Info.max_hp()),
			FString::Printf(TEXT("%.0f"), SecondsLeft(Summon->Info.summon_end_tick(), ServerTick)) }));
	}
	// 선공 표시(44)도 효과처럼 남은 시간과 함께 보인다.
	if (ServerTick < World.SelfState().AggressorEndTick)
	{
		Add(MmoText::Get(&InSession, TEXT("effect.aggressor")), World.SelfState().AggressorEndTick);
	}

	// 걸린 효과는 아이콘 칸에 그림과 남은 초로(100), 그림이 없거나 칸이 모자라면 글 줄에 쓴다.
	int32 Used = 0;
	const MmoWorld::FEntity* Me = World.SelfEntity();
	for (int32 Index = 0; Me && Index < Me->Info.effects_size(); ++Index)
	{
		const portfolio::mmo::EffectState& Effect = Me->Info.effects(Index);
		if (const portfolio::mmo::data::EffectsRow* Row = InSession.Data().Effect(Effect.effect_id()))
		{
			if (UTexture2D* Icon = Icons && Used < Cells.Num() ? Icons->Load(EMmoIconKind::Effect, static_cast<int32>(Row->id())) : nullptr)
			{
				Cells[Used++]->Set(Icon, FMath::CeilToInt32(SecondsLeft(Effect.end_tick(), ServerTick)));
			}
			else
			{
				Add(MmoText::Get(&InSession, EffectKey(Row->kind())), Effect.end_tick());
			}
		}
	}
	for (; Used < Cells.Num(); ++Used)
	{
		Cells[Used]->Set(nullptr, 0);
	}
	MMO_SET_TEXT(Text, FText::FromString(Line));
}

void UMmoProgressViewModel::Refresh(UMmoSession& InSession)
{
	const MmoWorld::FEntity* Me = InSession.World().SelfEntity();
	const std::optional<double> Now = Me ? InSession.World().ProgressRatio(*Me, InSession.Data(), FPlatformTime::Seconds()) : std::nullopt;
	if (const uint32 Permille = Now ? static_cast<uint32>(*Now * 1000) : MAX_uint32 - 1; Permille != ShownPermille)
	{
		ShownPermille = Permille;
		MMO_SET(Visibility, Shown(Now.has_value(), ESlateVisibility::HitTestInvisible));
		if (Now)
		{
			MMO_SET(Percent, static_cast<float>(*Now));
		}
	}
	if (!Now)
	{
		ShownWork = MAX_uint64;
		return;
	}

	const portfolio::mmo::ProgressState& Work = Me->Info.progress();
	const uint64 Key = static_cast<uint64>(Work.kind()) << 32 | Work.id();
	if (Key == ShownWork && InSession.Strings().Version() == ShownLanguage)
	{
		return;
	}
	ShownWork = Key;
	ShownLanguage = InSession.Strings().Version();
	const portfolio::mmo::data::SkillsRow* Skill = Work.kind() == portfolio::mmo::PROGRESS_KIND_CAST ? InSession.Data().Skill(Work.id()) : nullptr;
	// 채집(47)은 채집물의 이름을, 제작(48)은 만드는 것의 이름(장비는 그 종의 일반 등급의 이름)을 보인다.
	const portfolio::mmo::data::GatherNodesRow* Node = Work.kind() == portfolio::mmo::PROGRESS_KIND_GATHER ? InSession.Data().GatherNode(Work.id()) : nullptr;
	const portfolio::mmo::data::RecipesRow* Recipe = Work.kind() == portfolio::mmo::PROGRESS_KIND_CRAFT ? InSession.Data().Recipe(Work.id()) : nullptr;
	const portfolio::mmo::data::ItemsRow* Crafted = Recipe ? InSession.Data().RecipeItem(*Recipe) : nullptr;
	MMO_SET_TEXT(Label, Skill ? NameOf(InSession, Skill->name_key())
		: Work.kind() == portfolio::mmo::PROGRESS_KIND_RECALL ? MmoText::Get(&InSession, TEXT("progress.recall"))
		: Node ? NameOf(InSession, Node->name_key())
		: Crafted ? NameOf(InSession, Crafted->name_key()) : FText::GetEmpty());
}

void UMmoHudViewModel::Refresh(UMmoSession& InSession)
{
	const AMmoPlayerController* Player = Controller();
	MMO_SET(bAutoHunt, Player && Player->IsAutoHunting());
	MMO_SET(bForceAttack, InSession.Combat().IsForceAttack());
	MMO_SET(bCanInteract, Player && Player->InteractCandidate().has_value());

	// 내 캐릭터는 이동 컴포넌트가 옮기므로 월드 모델이 아니라 액터의 자리로 구역을 구한다.
	const MmoWorld::FFieldMap* Field = InSession.Field();
	const APawn* Self = Player ? Player->GetPawn() : nullptr;
	const uint32 Now = Field && Self ? Field->ZoneAt(MmoCoordinates::ToX(Self->GetActorLocation()), MmoCoordinates::ToZ(Self->GetActorLocation())) : 0;
	if (Now != ShownZone || InSession.Strings().Version() != ShownLanguage)
	{
		ShownZone = Now;
		ShownLanguage = InSession.Strings().Version();
		const portfolio::mmo::data::ZonesRow* Row = nullptr;
		for (const portfolio::mmo::data::ZonesRow& Candidate : InSession.Data().Zones.rows())
		{
			Row = Candidate.id() == Now ? &Candidate : Row;
		}
		const FText Name = Row ? NameOf(InSession, Row->name_key()) : FText::GetEmpty();
		MMO_SET_TEXT(Zone, Row && Row->has_min_level() && Row->has_max_level()
			? MmoText::Format(&InSession, TEXT("hud.zone"), { Name.ToString(), FString::FromInt(Row->min_level()), FString::FromInt(Row->max_level()) })
			: Name);
		MMO_SET(SafeZoneVisibility, Shown(Row && Row->safe(), ESlateVisibility::HitTestInvisible));
	}

	// 시연 표시: 켰으면 프레임, 보이는 캐릭터 수(시야 안의 다른 플레이어), 지연을 0.5초마다 고친다.
	const bool bStats = Ui().IsStatsShown();
	MMO_SET(StatsVisibility, Shown(bStats, ESlateVisibility::HitTestInvisible));
	StatsSeconds += static_cast<float>(FApp::GetDeltaTime());
	++StatsFrames;
	if (!bStats || StatsSeconds < 0.5f)
	{
		return;
	}
	const MmoWorld::FWorldState& World = InSession.World();
	int32 Players = 0;
	for (const auto& [Id, Entity] : World.Entities())
	{
		Players += Id != World.SelfId() && Entity.Info.kind() == portfolio::mmo::ENTITY_KIND_PLAYER ? 1 : 0;
	}
	const std::optional<double> Latency = InSession.GetGameInstance()->GetSubsystem<UMmoConnection>()->Latency().Milliseconds();
	MMO_SET_TEXT(Stats, MmoText::Format(&InSession, TEXT("hud.stats"), { FString::Printf(TEXT("%.0f"), StatsFrames / StatsSeconds), FString::FromInt(Players),
		Latency ? MmoText::Format(&InSession, TEXT("hud.latency"), { FString::Printf(TEXT("%.0f"), *Latency) }).ToString() : MmoText::Get(&InSession, TEXT("hud.latencyUnknown")).ToString() }));
	StatsSeconds = 0.0f;
	StatsFrames = 0;
}
