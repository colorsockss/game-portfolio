#include "Game/MmoEntityVisuals.h"

#include "Protocol/MmoPackets.h"

TArray<FSoftObjectPath> FMmoEntityVisual::Paths() const
{
	TArray<FSoftObjectPath> All{ Mesh.ToSoftObjectPath(), Animation.ToSoftObjectPath(), SelectionIdle.ToSoftObjectPath(), Attack.ToSoftObjectPath(), Hit.ToSoftObjectPath(), Death.ToSoftObjectPath(),
		Skill.ToSoftObjectPath(), Cast.ToSoftObjectPath(), Gather.ToSoftObjectPath(), Prop.ToSoftObjectPath() };
	for (const auto& Motion : SkillMotions)
	{
		All.Add(Motion.Value.ToSoftObjectPath());
	}
	All.RemoveAll([](const FSoftObjectPath& Path) { return Path.IsNull(); });
	return All;
}

const FMmoEntityVisual* UMmoEntityVisuals::Find(int32 Kind, int32 Key) const
{
	const FMmoEntityVisual* Found = Rows.FindByPredicate([Kind, Key](const FMmoEntityVisual& Row) { return Row.Kind == Kind && Row.Key == Key; });
	return Found ? Found : Rows.FindByPredicate([Kind](const FMmoEntityVisual& Row) { return Row.Kind == Kind && Row.Key == 0; });
}

const FMmoPlaceholder* UMmoEntityVisuals::PlaceholderOf(int32 Kind) const
{
	const FMmoPlaceholder* Found = Placeholders.FindByPredicate([Kind](const FMmoPlaceholder& Row) { return Row.Kind == Kind; });
	return Found ? Found : (Placeholders.IsEmpty() ? nullptr : &Placeholders[0]);
}

int32 UMmoEntityVisuals::PlayerKind()
{
	return portfolio::mmo::ENTITY_KIND_PLAYER;
}

int32 UMmoEntityVisuals::MonsterKind()
{
	return portfolio::mmo::ENTITY_KIND_MONSTER;
}

int32 UMmoEntityVisuals::NpcKind()
{
	return portfolio::mmo::ENTITY_KIND_NPC;
}

int32 UMmoEntityVisuals::GatherNodeKind()
{
	return portfolio::mmo::ENTITY_KIND_GATHER_NODE;
}

int32 UMmoEntityVisuals::GroundItemKind()
{
	return portfolio::mmo::ENTITY_KIND_GROUND_ITEM;
}

int32 UMmoEntityVisuals::SummonKind()
{
	return portfolio::mmo::ENTITY_KIND_SUMMON;
}

int32 UMmoEntityVisuals::PetKind()
{
	return -1;
}

int32 UMmoEntityVisuals::KnightKey()
{
	return portfolio::mmo::CHARACTER_CLASS_KNIGHT;
}

int32 UMmoEntityVisuals::MageKey()
{
	return portfolio::mmo::CHARACTER_CLASS_MAGE;
}

int32 UMmoEntityVisuals::ArcherKey()
{
	return portfolio::mmo::CHARACTER_CLASS_ARCHER;
}

float UMmoEntityVisuals::WalkSpeed(int32 ClassKey)
{
	return ClassKey == KnightKey() ? 130.f : 200.f;
}
