// 스킬마다의 조합. 시각은 동작에 맞춘다: 기사는 0.28초에 베고, 궁수는 0.5초에 놓고, 마법사는 0.56초에 내지르거나 시전이 끝날 때 터뜨린다.
// SkillCast는 동작의 시작(시전이 있으면 시전의 끝)에 시전자에게서, SkillHit는 맞는 순간 대상에서 난다. X는 시전자가 대상을 보는 쪽이다.
// 스킬마다 이름과 설명이 그대로 보이는 모양 하나(MmoSkillVfx.inl)와 색 하나만 둔다. 거드는 겹은 그 모양이 부딪혀 생기는 것(흙, 피, 잎, 불티)뿐이다.
// 흰 심은 0.1초 안팎이고 0.5초쯤이면 비운다. 둥근 섬광, 빛 웅덩이, 도형(마법진, 닫힌 고리)은 쓰지 않는다.

FMmoCueRow* RowOf(UMmoCues& Cues, EMmoCue Cue, int32 Kind, int32 Key)
{
	return Cues.Rows.FindByPredicate([&](const FMmoCueRow& Item) { return Item.Cue == Cue && Item.Kind == Kind && Item.Key == Key; });
}

/** 한 줄의 겹과 빛을 새로 쓴다. 소리는 남기고 옛 파티클은 뺀다. */
void SetVfx(UMmoCues& Cues, EMmoCue Cue, int32 Kind, int32 Key, const TArray<FVfx>& Layers, const FLinearColor& Color = FLinearColor::Black,
	float Intensity = 0.f, float Radius = 5.f, float Duration = .5f, float Delay = 0.f, float Shake = 0.f)
{
	FMmoCueRow* Row = RowOf(Cues, Cue, Kind, Key);
	if (!Row)
	{
		// 전용 줄이 없던 스킬은 공용 줄의 소리로 들렸다.
		const FMmoCueRow* Shared = Cues.Find(Cue, Kind, Key);
		const auto Sound = Shared ? Shared->Sound : decltype(Shared->Sound)();
		Row = &Cues.Rows.AddDefaulted_GetRef();
		Row->Cue = Cue;
		Row->Kind = Kind;
		Row->Key = Key;
		Row->Sound = Sound;
	}
	Row->Effect.Reset();
	Row->Layers.Reset();
	for (const FVfx& Item : Layers)
	{
		Row->Layers.Add(Item.Layer);
	}
	Row->Light = FMmoFxLight();
	if (Intensity > 0.f)
	{
		// 타격을 비추는 만큼만 둔다. 더 세면 맞은 자리가 아니라 그 아래의 땅에 색 웅덩이가 생긴다.
		const bool bStrong = Cue == EMmoCue::SkillHit || Cue == EMmoCue::SkillCast || Cue == EMmoCue::Critical;
		Row->Light = FMmoFxLight{ Color / Color.GetMax(), Intensity * (bStrong ? 2.6f : 1.4f), Radius * 1.25f, Delay, Duration };
	}
	Row->Shake = Shake;
}

// 가장 센 성분이 세기(6이 기준)이고 나머지가 색이다. 약한 빛은 재질이 더 짙게 누르고 센 빛은 희게 태우므로(HeatRamp) 원색으로 적지 않는다.
// 금빛과 불빛의 초록은 빨강의 0.3배 언저리다. 더 올리면 밝은 심이 레몬색으로 잘리고, 내리면 둘레가 분홍으로 번진다.
namespace VfxColor
{
	const FLinearColor Gold(6.f, 2.3f, 1.05f);
	/** 둘레로 넓게 번져도 금빛으로 남는 빛. Gold는 심이 흴 때 어울리고, 번지면 살구빛이 된다. */
	const FLinearColor Blaze(6.f, 3.f, .95f);
	const FLinearColor Crimson(6.f, 1.25f, .32f);
	// 금빛의 둘레로 번지는 빛. 금빛 그대로 번지면 풀밭에서 연둣빛이 된다.
	const FLinearColor Amber(6.f, 1.9f, .6f);
	const FLinearColor Blood(6.f, .62f, .55f);
	const FLinearColor Azure(1.1f, 4.1f, 6.f);
	const FLinearColor Dust(.62f, .5f, .36f);
	const FLinearColor Jade(1.75f, 6.f, 4.5f);
	const FLinearColor Leaf(1.5f, 5.8f, 2.f);
	const FLinearColor Sky(1.7f, 4.f, 6.f);
	const FLinearColor Star(6.f, 4.7f, 3.4f);
	/** 하늘에서 내려오는 햇빛(치유의 기둥, 화살비). 흰색에 가까우면 옅은 곳이 분홍빛 회색으로 보이므로 금빛을 남긴다. */
	const FLinearColor Dawn(6.8f, 5.2f, 1.7f);
	const FLinearColor Moon(3.1f, 2.1f, 6.f);
	const FLinearColor Arcane(3.5f, 1.5f, 6.f);
	const FLinearColor Deep(.55f, 1.5f, 6.f);
	const FLinearColor Fire(6.f, 1.85f, .42f);
	const FLinearColor Ice(2.7f, 4.7f, 6.f);
	const FLinearColor Life(2.7f, 6.f, 3.3f);
	const FLinearColor Spirit(1.4f, 5.f, 6.f);
	// 청록 빛은 풀밭에서만 초록 얼룩으로 반사된다. 땅은 옅은 달빛으로 비춘다.
	const FLinearColor SpiritGlow(1.5f, 2.6f, 4.1f);
}

/** 때리는 방식. 맞은 자리의 모양을 정한다. */
enum class EBlow { Cut, Bite, Blunt, Pierce, Magic };

/** 평타와 치명타가 맞은 자리의 겹. Size 1이 평타이고 첫 겹이 섬광이다. */
TArray<FVfx> Blow(const FVfxKit& Kit, EBlow Kind, const FLinearColor& Color, const FLinearColor& Second, double Size)
{
	using namespace VfxColor;
	switch (Kind)
	{
	case EBlow::Cut:
		// 무기는 모두 어깨 위에서 가파르게 내려온다. 흰 선이 몸을 가르고, 불티는 맞은 겉면에서 때린 쪽으로 튄다. 등 뒤로 뿜으면 엉뚱한 곳이 터진 것으로 보인다.
		return { Kit.Flash(Color, 1.15 * Size, .20f), Kit.Cut(Color, FMath::Min(.95 * Size, 1.3), -62., .15f), Kit.Puff(Second * .7f, 1.3 * Size, .2f),
			Kit.Dots(TEXT("Spray"), Color, .34 * Size, .34f).Turn(24., 145., 0.), Kit.Dots(TEXT("Burst"), Second, .5 * Size, .36f) };
	case EBlow::Bite:
		// 위턱과 아래턱의 이빨이 맞물린다. 둥근 번쩍임을 겹치면 이빨이 묻혀 불덩이로 보이므로 칼의 섬광도 둥근 빛도 쓰지 않는다.
		return { Kit.Strands(TEXT("Fangs"), Color, .92 * FMath::Min(Size, 1.3), .36f), Kit.Glow(Color, 1.7 * Size, .14f).Late(.05f),
			Kit.Dots(TEXT("Burst"), Second, .5 * Size, .36f).Late(.05f) };
	case EBlow::Blunt:
		// 무겁게 한 번 찍히는 짧은 빛살 뒤로 부서진 조각과 먼지가 터진다. 먼지만 일면 맞았는지 알 수 없다.
		return { Kit.Glow(Color, 3.4 * FMath::Min(Size, 1.2), .15f), Kit.Flash(Color, 1.9 * Size, .26f, TEXT("Smash")), Kit.Dots(TEXT("Burst"), Color, .8 * Size, .34f),
			Kit.Dots(TEXT("Shard"), Dust * 1.3f, .75 * Size, .5f).At(FVector(0., 0., 30.)), Kit.Dots(TEXT("Dust"), Dust, .8 * Size, .55f).At(FVector(0., 0., 25.)) };
	case EBlow::Pierce:
		// 화살이 뚫고 지나간 흰 선과, 앞뒤로 갈라지는 불티.
		return { Kit.Glow(Color, 2.6 * Size, .28f), Kit.Flare(Color, 1.5 * Size, .20f), Kit.Gash(Color, FMath::Min(1.2 * Size, 1.6), 0., .18f).Turn(0., 90., 0.).At(FVector(35. * Size, 0., 0.)),
			Kit.Dots(TEXT("Spray"), Color, .75 * Size, .36f), Kit.Dots(TEXT("Spray"), Second, .4 * Size, .3f).Turn(0., 180., 0.) };
	default:
		// 치명타에서도 섬광은 몸보다 크게 키우지 않는다. 커지는 것은 가지 치는 번개와 불티다.
		return { Kit.Glow(Color, 3. * FMath::Min(Size, 1.2), .30f), Kit.Flash(Color, 1.8 * FMath::Min(Size, 1.3), .26f, TEXT("Swirl")), Kit.Strands(TEXT("Lightning"), Color, .62 * Size, .24f), Kit.Dots(TEXT("Burst"), Second, .6 * Size, .42f) };
	}
}

/** 기사의 칼에 맞은 자리. 흰 선과 불티가 칼이 지나간 길을 그대로 따르고, 더운 연기가 몸만 하게 터졌다 걷힌다. */
TArray<FVfx> SwordBlow(const FVfxKit& Kit, double Size)
{
	using namespace VfxColor;
	return { Kit.Flash(Gold, 1.5 * Size, .17f), Kit.Arc(Gold * 1.15f, 1.30 * FMath::Min(Size, 1.25), .30f), Kit.Stroke(Star, 1.15 * Size, .14f), Kit.Streak(Amber, 3.6 * Size, .34, .28f),
		Kit.Dots(TEXT("Spray"), Gold, .62 * Size, .34f).Swing(), Kit.Dots(TEXT("Burst"), Crimson, .5 * Size, .36f) };
}

/** 몬스터의 무기와 몸에 맞는 방식. 적지 않은 종은 들이받거나 뭉툭한 무기로 친다. */
const TPair<int32, EBlow> MonsterBlows[] = {
	{ 4, EBlow::Cut }, { 8, EBlow::Cut }, { 14, EBlow::Cut }, { 16, EBlow::Cut }, { 20, EBlow::Cut }, { 27, EBlow::Cut }, { 31, EBlow::Cut },
	{ 5, EBlow::Bite }, { 24, EBlow::Bite }, { 25, EBlow::Bite }, { 30, EBlow::Bite }, { 32, EBlow::Bite },
	{ 6, EBlow::Pierce }, { 22, EBlow::Magic }, { 23, EBlow::Magic }, { 26, EBlow::Blunt },
	{ 10, EBlow::Blunt }, { 19, EBlow::Blunt }, { 29, EBlow::Blunt }, { 0, EBlow::Blunt } };

/** 몬스터가 때린 자리의 번쩍임. 마법과 얼음을 쓰는 종은 제 빛깔이고, 나머지는 쇠와 이빨이 부딪는 불빛이다. 튀는 불티는 모두 붉게 둔다(맞는 쪽이 나라는 신호). */
FLinearColor BlowTint(int32 Key)
{
	using namespace VfxColor;
	switch (Key)
	{
	case 22: return FLinearColor(6.f, 1.5f, 4.1f);
	case 10: return FLinearColor(1.4f, 5.3f, 5.f);
	case 19: return FLinearColor(3.f, 5.2f, 5.8f);
	case 23: return Leaf;
	case 25: case 26: return Ice;
	case 31: case 32: return Moon;
	default: return Fire;
	}
}

/** 몬스터가 쓰러지는 소리의 갈래. 키 0(짐승)이 나머지를 받는다. */
const TPair<int32, const TCHAR*> MonsterDeaths[] = {
	{ 0, TEXT("S_DieBeast") }, { 1, TEXT("S_DieSoft") }, { 2, TEXT("S_DieSoft") },
	{ 4, TEXT("S_DieMan") }, { 6, TEXT("S_DieMan") }, { 7, TEXT("S_DieMan") }, { 9, TEXT("S_DieMan") }, { 14, TEXT("S_DieMan") }, { 16, TEXT("S_DieMan") },
	{ 21, TEXT("S_DieMan") }, { 27, TEXT("S_DieMan") }, { 8, TEXT("S_DieBone") }, { 20, TEXT("S_DieBone") },
	{ 10, TEXT("S_DieStone") }, { 17, TEXT("S_DieStone") }, { 29, TEXT("S_DieStone") }, { 31, TEXT("S_DieStone") },
	{ 18, TEXT("S_DieShell") }, { 19, TEXT("S_DieShell") }, { 28, TEXT("S_DieShell") },
	{ 12, TEXT("S_DieSpirit") }, { 22, TEXT("S_DieSpirit") }, { 23, TEXT("S_DieSpirit") } };

/**
 * 무기, 맞는 방식, 스킬마다의 소리를 줄에 넣는다. mmo/art/sounds에 그 이름의 파일이 없는 줄은 앞에서 받은 공용 소리로 남는다
 * (스킬 101과 304의 타격음은 만들지 못해 공용 타격음을 쓴다).
 */
void AssignSounds(UMmoCues& Cues, TFunctionRef<USoundWave*(const FString&)> Load)
{
	// 여러 줄이 같은 소리를 쓴다. 압축이 끝나지 않은 소리를 다시 가져오면 엔진이 멈추므로 이름마다 한 번만 가져온다.
	TMap<FString, USoundWave*> Loaded;
	const auto Set = [&](EMmoCue Cue, int32 Kind, int32 Key, const FString& Name)
	{
		if (FMmoCueRow* Row = RowOf(Cues, Cue, Kind, Key))
		{
			USoundWave** Known = Loaded.Find(Name);
			if (USoundWave* Sound = Known ? *Known : Loaded.Add(Name, Load(Name)))
			{
				Row->Sound = Sound;
			}
		}
	};
	const int32 Player = UMmoEntityVisuals::PlayerKind(), Monster = UMmoEntityVisuals::MonsterKind();
	Set(EMmoCue::Hit, Player, UMmoEntityVisuals::KnightKey(), TEXT("S_HitSword"));
	Set(EMmoCue::Hit, Player, UMmoEntityVisuals::MageKey(), TEXT("S_HitStaff"));
	Set(EMmoCue::Hit, Player, UMmoEntityVisuals::ArcherKey(), TEXT("S_HitArrow"));
	Set(EMmoCue::Projectile, Player, UMmoEntityVisuals::MageKey(), TEXT("S_ReleaseStaff"));
	Set(EMmoCue::Projectile, Player, UMmoEntityVisuals::ArcherKey(), TEXT("S_ReleaseBow"));
	for (const int32 Key : { UMmoEntityVisuals::KnightKey(), UMmoEntityVisuals::MageKey(), UMmoEntityVisuals::ArcherKey() })
	{
		Set(EMmoCue::Critical, Player, Key, TEXT("S_Critical"));
	}
	const TCHAR* const Blows[] = { TEXT("S_BlowCut"), TEXT("S_BlowBite"), TEXT("S_BlowBlunt"), TEXT("S_BlowPierce"), TEXT("S_BlowMagic") };
	for (const auto& [Key, Kind] : MonsterBlows)
	{
		Set(EMmoCue::Hit, Monster, Key, Blows[static_cast<int32>(Kind)]);
		Set(EMmoCue::Critical, Monster, Key, Blows[static_cast<int32>(Kind)]);
	}
	for (const int32 First : { 101, 201, 301 })
	{
		for (int32 Id = First; Id < First + 6; ++Id)
		{
			Set(EMmoCue::SkillCast, 0, Id, FString::Printf(TEXT("S_Cast%d"), Id));
			Set(EMmoCue::SkillHit, 0, Id, FString::Printf(TEXT("S_Hit%d"), Id));
			Set(EMmoCue::SkillCharge, 0, Id, FString::Printf(TEXT("S_Charge%d"), Id));
		}
	}
	Set(EMmoCue::SkillHit, 0, 901, TEXT("S_BossSlam"));
	for (const auto& [Key, Name] : MonsterDeaths)
	{
		Set(EMmoCue::Death, Monster, Key, Name);
	}
	Set(EMmoCue::Death, Player, 0, TEXT("S_DiePlayer"));
	Set(EMmoCue::Arrive, 0, 0, TEXT("S_Arrive"));
	Set(EMmoCue::Recall, 0, 0, TEXT("S_Recall"));
	const TCHAR* const Works[] = { TEXT("S_WorkAnvil"), TEXT("S_WorkWood"), TEXT("S_WorkOre"), TEXT("S_WorkHerb") };
	for (int32 Kind = 0; Kind < UE_ARRAY_COUNT(Works); ++Kind)
	{
		Set(EMmoCue::Work, 0, Kind, Works[Kind]);
	}
	Set(EMmoCue::Drink, 0, 1, TEXT("S_Drink"));
	Set(EMmoCue::Drink, 0, 2, TEXT("S_Drink"));
	Set(EMmoCue::UiEquip, 0, 0, TEXT("S_UiEquip"));
	Set(EMmoCue::UiCoin, 0, 0, TEXT("S_UiPickUp"));
	Set(EMmoCue::UiQuest, 0, 0, TEXT("S_UiQuest"));
	Set(EMmoCue::UiCraft, 0, 0, TEXT("S_UiCraft"));
}

/** 몬스터의 평타와 보스 901의 내려찍기. 붉은색은 맞는 쪽이 나라는 신호로 남긴다. */
void ComposeMonsters(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Monster = UMmoEntityVisuals::MonsterKind();
	// 앞 단계에서 만든 튀는 파편과 갈라진 자국은 새 겹 뒤에 그대로 붙인다.
	const auto Rebuild = [&Cues](EMmoCue Cue, int32 Kind, int32 Key, const TCHAR* Kept, TFunctionRef<void()> Compose)
	{
		const FMmoCueRow* Old = RowOf(Cues, Cue, Kind, Key);
		TArray<FMmoFxLayer> Layers = Old ? Old->Layers : TArray<FMmoFxLayer>();
		Layers.RemoveAll([Kept](const FMmoFxLayer& Layer) { return Layer.Mesh.ToSoftObjectPath().GetAssetName() != Kept; });
		Compose();
		RowOf(Cues, Cue, Kind, Key)->Layers.Append(Layers);
	};
	const TArray<FMmoFxLayer> Chips = Cues.Find(EMmoCue::Hit, Monster, 0)->Layers.FilterByPredicate([](const FMmoFxLayer& Layer) { return Layer.Mesh.ToSoftObjectPath().GetAssetName() == TEXT("SM_HitSplinters"); });
	for (const auto& [Key, Kind] : MonsterBlows)
	{
		const FLinearColor Light = BlowTint(Key);
		// 고블린의 짧은 화살이 플레이어의 스킬보다 크게 터지지 않게 한다.
		SetVfx(Cues, EMmoCue::Hit, Monster, Key, Blow(Kit, Kind, Light, Crimson, Kind == EBlow::Pierce ? .62 : 1.), Light, 5.f, 3.f, .18f);
		if (Kind != EBlow::Magic)
		{
			RowOf(Cues, EMmoCue::Hit, Monster, Key)->Layers.Append(Chips);
		}
	}
	// 몸의 재료가 드러나는 튐. 바위 거인은 주먹의 수정이 깨지고, 집게왕은 바닷물이, 용철 골렘은 쇳물이 앞으로 튄다.
	const TTuple<int32, FVfx> Matters[] = {
		MakeTuple(10, Kit.Dots(TEXT("Shard"), FLinearColor(.9f, 2.9f, 2.7f), 1.1, .6f).At(FVector(0., 0., 20.))),
		MakeTuple(19, Kit.Strands(TEXT("Fountain"), FLinearColor(3.4f, 5.4f, 5.8f) * 1.4f, .5, .75f)),
		MakeTuple(29, Kit.Strands(TEXT("Fountain"), Blaze * 1.6f, .5, .8f)) };
	for (const auto& [Key, Matter] : Matters)
	{
		RowOf(Cues, EMmoCue::Hit, Monster, Key)->Layers.Add(Matter.Layer);
	}

	// 레벨 업: 금빛 줄기가 발밑에서 치솟아 머리 위에서 터지고 버들가지처럼 쏟아진다.
	// 불의 금빛(Gold)은 식으면 붉어져 불똥으로 보인다. 축하하는 빛이라 더 노란 금을 쓴다.
	const FLinearColor Crest(6.6f, 4.5f, 1.5f);
	SetVfx(Cues, EMmoCue::LevelUp, 0, 0, {
		Kit.Strands(TEXT("Willow"), Crest, 1.25, 2.1f),
		Kit.Pillar(Crest, 2.0, 7.5, .7f).Fade(.02f, .4f),
		Kit.Glow(Crest, 8., .45f).Impact(false).At(FVector(0., 0., 40.)).Late(.05f),
		Kit.Flare(Crest, 5.4, .34f).At(FVector(0., 0., 250.)).Late(.22f),
		Kit.Ground(TEXT("Shock"), Crest, 7.2, 8., .5f),
		Kit.Flood(Crest, 7.5, 1.6f).Late(.2f),
		Kit.Dots(TEXT("Glitter"), Crest, 1.4, 2.2f).Late(.3f) }, Gold, 24.f, 10.f, 1.4f);
	// 부활: 하늘에서 빛이 내려오고, 접혀 있던 흰 날개가 등 뒤에서 펼쳐지며 깃털이 날린다.
	SetVfx(Cues, EMmoCue::Revive, 0, 0, {
		Kit.Backdrop(Kit.Strands(TEXT("Grace"), Dawn, 1.2, 1.9f)).Fade(0.f, .4f),
		Kit.Form(TEXT("Wings"), Star, 1.35, 1.7f).Late(.25f),
		Kit.Glow(Star, 7., .45f).Impact(false).At(FVector(0., 0., 60.)).Late(.2f),
		Kit.Halo(Star, 3.4, .4f).Late(.2f),
		Kit.Flood(Star, 6.2, 1.5f).Late(.2f),
		Kit.Dots(TEXT("Feather"), Star, 1.1, 2.f).Late(.4f) }, Star, 18.f, 8.f, 1.5f);

	// 순간이동의 도착: 허공이 세로로 찢어져 벌어졌다가 다물며 내려놓는다. 자주 쓰므로 짧다.
	SetVfx(Cues, EMmoCue::Arrive, 0, 0, {
		Kit.Glow(Deep, 6.5, .4f).Impact(false),
		Kit.Dots(TEXT("Tear"), Sky, 1.25, .6f),
		Kit.Flood(Sky, 4.6, .5f),
		Kit.Ground(TEXT("Shock"), Sky, 5., 5.6, .4f).Late(.06f),
		Kit.Dots(TEXT("Burst"), Sky, 1.1, .5f).At(FVector(0., 0., -20.)).Late(.05f) }, Sky, 18.f, 8.f, .5f);
	// 귀환 주문서를 읽는 3초: 등 뒤에서 같은 틈이 천천히 벌어지고 발밑의 빛이 그리로 끌려 든다.
	SetVfx(Cues, EMmoCue::Recall, 0, 0, {
		Kit.Dots(TEXT("Portal"), Sky, 1.25, .05f).Fade(.1f, .15f).Hold(),
		Kit.Ground(TEXT("Draw"), Sky, 4., 4., .05f).Fade(.3f, .25f).Hold(),
		Kit.Dots(TEXT("Rise"), Sky, 1., .05f).Fade(.3f, .25f).Hold() }, Sky, 7.f, 6.f, 3.f);

	SetVfx(Cues, EMmoCue::Emerge, 0, 0, {
		Kit.Glow(Arcane, 1.5, .2f).At(FVector(0., 0., -60.)),
		Kit.Ground(TEXT("Shock"), Arcane, 3.6, 3.9, .55f),
		Kit.Strands(TEXT("Plume"), Arcane * .9f, 1.25, 1.1f),
		Kit.Dots(TEXT("Dust"), Dust * .35f, 1.3, .8f) });

	// 줍기: 발밑에서 오른 금빛 알갱이가 가슴으로 모여 짧게 반짝인다. 사냥 내내 되풀이되므로 작고 짧다.
	SetVfx(Cues, EMmoCue::PickUp, 0, 0, { Kit.Dots(TEXT("Gather"), Crest, .42, .5f).At(FVector(0., 0., -14.)), Kit.Dots(TEXT("Rise"), Crest, .5, .6f), Kit.Glow(Crest, 1.5, .2f).Impact(false).At(FVector(0., 0., 4.)).Late(.3f) });
	SetVfx(Cues, EMmoCue::MoveMark, 0, 0, { Kit.Strands(TEXT("Beacon"), Crest, 1., .55f) });
	SetVfx(Cues, EMmoCue::Buffed, 0, 3, { Kit.Strands(TEXT("Vigor"), Blaze, 1., .05f).Fade(.4f, .5f).Hold() });
	SetVfx(Cues, EMmoCue::Snared, 0, 0, { Kit.Ground(TEXT("Mire"), FLinearColor(1.7f, 2.f, 6.f), 3.5, 3.5, .05f).Fade(.2f, .35f).Hold().At({ 0., 0., 2. }) });
	SetVfx(Cues, EMmoCue::Buffed, 0, 4, { Kit.Layer(TEXT("Panes"), TEXT("Ward"), Azure * 1.2f, .05f, FVector(1.), FVector(1.)).Late(.92f).Fade(.4f, .4f).Hold() });

	// 손놀림 한 번: 나무는 나뭇조각, 광맥과 모루는 불티, 풀은 잎이 튄다. 나무는 치는 흔들림에 머리 위에서도 잎이 떨어진다.
	const FLinearColor Foliage(.24f, .46f, .10f);
	SetVfx(Cues, EMmoCue::Work, 0, 1, { Kit.Dots(TEXT("Chip"), FLinearColor(.95f, .62f, .30f), 1., .7f), Kit.Dots(TEXT("Dust"), Dust * .6f, .45, .6f).At(FVector(0., 0., 40.)),
		Kit.Dots(TEXT("Sprig"), Foliage, 1.35, 1.4f).At(FVector(0., 0., 130.)) });
	SetVfx(Cues, EMmoCue::Work, 0, 3, { Kit.Glow(Leaf, 1.2, .16f).At(FVector(0., 0., -50.)), Kit.Dots(TEXT("Sprig"), Foliage * 1.7f, 1.25, 1.1f).At(FVector(0., 0., -40.)), Kit.Dots(TEXT("Dust"), Dust * .6f, .5, .7f) });
	for (const int32 Kind : { 0, 2 })
	{
		SetVfx(Cues, EMmoCue::Work, 0, Kind, { Kit.Glow(Crest, 1.7, .14f), Kit.Dots(TEXT("Burst"), Crest * 1.5f, .9, .5f), Kit.Dots(TEXT("Shard"), Dust, .7, .6f) }, Gold, 8.f, 3.5f, .22f);
	}

	// 물약: 마신 약의 물결이 몸을 감고 올라 가슴에 스민다.
	const auto Sip = [&](const FLinearColor& Color) { return TArray<FVfx>{ Kit.Strands(TEXT("Elixir"), Color * 2.2f, 1., .85f), Kit.Dots(TEXT("Rise"), Color, .55, .9f).Late(.12f),
		Kit.Glow(Color, 2.4, .3f).Impact(false).At(FVector(0., 0., 12.)).Late(.42f) }; };
	// 핏빛(Crimson)은 가는 줄에서 주황으로 식어 불로 보인다. 체력은 더 붉은 약빛을 쓴다.
	const FLinearColor Ruby(6.f, .75f, .62f);
	SetVfx(Cues, EMmoCue::Drink, 0, 1, Sip(Ruby), Ruby, 6.f, 3.5f, .6f, .1f);
	SetVfx(Cues, EMmoCue::Drink, 0, 2, Sip(Azure), Azure, 6.f, 3.5f, .6f, .1f);

	// 쓰러짐: 소리의 갈래가 곧 몸의 갈래다. 몸이 땅에 닿을 때(0.4초) 먼지가 일고, 살은 웅덩이가 번지고, 돌과 뼈는 부서지고, 넋은 빛으로 흩어진다.
	for (const auto& [Key, Name] : MonsterDeaths)
	{
		constexpr float Land = .4f;
		const FString Body(Name + 5);
		const auto Pool = [&](const FLinearColor& Color, double Size, float Delay) { return Kit.Ground(TEXT("Pool"), Color, Size, Size * 1.04, 5.f).Fade(.05f, 1.6f).Late(Delay); };
		const FVfx Thud = Kit.Dots(TEXT("Dust"), Dust * .7f, .62, .8f).At(FVector(0., 0., -36.)).Late(Land);
		const FLinearColor Slime(.018f, .13f, .035f), Ichor(.015f, .06f, .065f);
		SetVfx(Cues, EMmoCue::Death, Monster, Key,
			Body == TEXT("Beast") || Body == TEXT("Man") ? TArray<FVfx>{ Pool(FLinearColor(.26f, .011f, .012f), 3.2, Land), Thud }
			: Body == TEXT("Soft") ? TArray<FVfx>{ Pool(Slime * 1.5f, 2.6, .12f), Kit.Dots(TEXT("Spray"), FLinearColor(.9f, 3.8f, 1.3f), .55, .45f).Turn(90., 0., 0.).At(FVector(0., 0., -45.)) }
			: Body == TEXT("Shell") ? TArray<FVfx>{ Pool(Ichor * 1.6f, 2.8, .15f), Kit.Dots(TEXT("Spray"), FLinearColor(.8f, 3.4f, 3.1f), .6, .45f).Turn(90., 0., 0.).At(FVector(0., 0., -40.)), Kit.Dots(TEXT("Shard"), Dust * 1.3f, 1., .85f), Thud }
			: Body == TEXT("Spirit") ? TArray<FVfx>{ Kit.Glow(Spirit, 2.2, .3f), Kit.Dots(TEXT("Burst"), Spirit, .8, .5f), Kit.Strands(TEXT("Wisp"), Spirit, .9, 1.4f), Kit.Dots(TEXT("Rise"), Spirit, 1.1, 1.8f).Late(.1f) }
			// 뼈를 움직이던 넋이 풀려 오른다.
			: Body == TEXT("Bone") ? TArray<FVfx>{ Kit.Dots(TEXT("Shard"), Dust * 1.9f, 1.1, .9f), Kit.Dots(TEXT("Shard"), Dust, .8, .7f).Turn(0., 70., 0.).Late(Land), Kit.Dots(TEXT("Dust"), Dust * .7f, .7, .9f).Late(Land),
				Kit.Glow(Spirit, 1.6, .25f), Kit.Strands(TEXT("Wisp"), Spirit, .6, 1.4f).Late(.2f), Kit.Dots(TEXT("Rise"), Spirit, .7, 1.6f).Late(.25f) }
			: TArray<FVfx>{ Kit.Dots(TEXT("Shard"), Dust * .8f, 1.1, .9f), Kit.Dots(TEXT("Shard"), Dust, .8, .7f).Turn(0., 70., 0.).Late(Land), Kit.Dots(TEXT("Billow"), Dust * .8f, .9, 1.2f).Late(Land) });
	}
	// 보스가 쓰러짐: 몸에 박힌 수정의 빛이 갈라 터지고, 무너지는 돌이 땅을 치며 흙먼지가 크게 인다. 싸움의 끝이라 다른 몬스터보다 크고 길다.
	SetVfx(Cues, EMmoCue::Death, Monster, 10, {
		Kit.Flare(Spirit, 5.2, .3f).At(FVector(0., 0., 40.)),
		Kit.Strands(TEXT("Lightning"), Spirit, 1.7, .45f).At(FVector(0., 0., 30.)),
		Kit.Dots(TEXT("Burst"), Spirit, 2.2, .8f).At(FVector(0., 0., 40.)),
		Kit.Dots(TEXT("Shard"), Dust, 2., 1.1f).Late(.08f),
		Kit.Ground(TEXT("Shock"), Spirit, 7., 7.8, .6f).Late(.4f),
		Kit.Dots(TEXT("Shard"), Dust * .9f, 1.7, .9f).Turn(0., 70., 0.).Late(.4f),
		Kit.Dots(TEXT("Billow"), Dust * .5f, 2.6, 2.f).Late(.4f),
		Kit.Strands(TEXT("Wisp"), Spirit, 1.7, 1.8f).Late(.5f),
		Kit.Dots(TEXT("Rise"), Spirit, 2.1, 2.4f).Late(.6f) }, Spirit, 22.f, 10.f, 1.2f);
	// 내 캐릭터가 쓰러짐: 몸이 땅에 닿으며 먼지가 일고, 창백한 빛이 몸을 떠나 오른다. 웅덩이는 얇게 누운 옷자락 위에 덧칠되므로 두지 않는다.
	SetVfx(Cues, EMmoCue::Death, UMmoEntityVisuals::PlayerKind(), 0, {
		Kit.Dots(TEXT("Dust"), Dust * .7f, .7, .8f).At(FVector(0., 0., -28.)).Late(.7f),
		Kit.Dots(TEXT("Rise"), Moon, .9, 2.2f).Late(.8f),
		Kit.Strands(TEXT("Wisp"), Moon, .75, 2.f).Late(.8f),
		Kit.Halo(Moon, 1.6, 1.1f).At(FVector(0., 0., -60.)).Late(.8f) });
	// 그림 없이 소리만 나는 때.
	for (const EMmoCue Cue : { EMmoCue::UiEquip, EMmoCue::UiCoin, EMmoCue::UiQuest, EMmoCue::UiCraft })
	{
		SetVfx(Cues, Cue, 0, 0, {});
	}

	// 골렘의 수정과 같은 빛이 땅에서 솟고 돌과 흙먼지가 튄다. 판정 반경은 5 m다. 땅의 금은 다음 경고 원 안에 남아 보이므로 두지 않는다.
	Rebuild(EMmoCue::SkillHit, 0, 901, TEXT("SM_SeismicScar"), [&] { SetVfx(Cues, EMmoCue::SkillHit, 0, 901, {
		Kit.Flare(Spirit, 5.5, .34f).At(FVector(0., 0., -40.)),
		Kit.Ground(TEXT("Shock"), Spirit, 9.4, 10., .7f),
		Kit.Ground(TEXT("Shock"), Dust * 2.f, 6.4, 7., .55f).Late(.06f),
		Kit.Strands(TEXT("Lightning"), Spirit, 1.9, .5f).At(FVector(0., 0., -60.)),
		Kit.Dots(TEXT("Shard"), Dust, 2.1, 1.1f),
		Kit.Dots(TEXT("Burst"), Spirit, 2.2, .8f).At(FVector(0., 0., -50.)),
		Kit.Dots(TEXT("Billow"), Dust, 3.1, 1.9f),
		Kit.Dots(TEXT("Dust"), Dust * .7f, 1.7, 1.4f) }, Spirit, 24.f, 10.f, .7f, 0.f, 22.f); });
}

/** 치명타: 무기가 때리는 모양을 반 배 더 키우고 불티와 위로 솟는 흰 조각을 더한다. 평타의 연출을 대신하므로 소리도 평타의 것을 쓴다. 몬스터의 치명타는 맞는 내 캐릭터를 가리지 않게 작다. */
void ComposeCriticals(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	const auto Set = [&](int32 Kind, int32 Key, TArray<FVfx> Layers, const FLinearColor& Color)
	{
		// 흰 조각이 위로 솟고 땅이 한순간 환해진다. 부푸는 막이나 땅의 충격파는 둥근 고리로 보여 쓰지 않는다. 내 캐릭터가 맞을 때는 작게 둔다.
		Layers.Append({ Kit.Dots(TEXT("Burst"), Color, 1., .5f), Kit.Dots(TEXT("Fount"), Color, Kind == Player ? .9 : .8, .55f).Impact(true),
			Kit.Glow(Color, Kind == UMmoEntityVisuals::MonsterKind() ? 3. : 3.6, .3f) });
		SetVfx(Cues, EMmoCue::Critical, Kind, Key, Layers, Color, 13.f, 6.f, .2f);
		RowOf(Cues, EMmoCue::Critical, Kind, Key)->Sound = Cues.Find(EMmoCue::Hit, Kind, Key)->Sound;
	};
	Set(Player, UMmoEntityVisuals::KnightKey(), SwordBlow(Kit, 1.55), Gold);
	Set(Player, UMmoEntityVisuals::ArcherKey(), Blow(Kit, EBlow::Pierce, Jade, Leaf, 1.45), Jade);
	Set(Player, UMmoEntityVisuals::MageKey(), Blow(Kit, EBlow::Magic, Arcane, Moon, 1.5), Arcane);
	Set(UMmoEntityVisuals::SummonKind(), 0, Blow(Kit, EBlow::Magic, Spirit, Spirit, 1.5), Spirit);
	Set(0, 0, Blow(Kit, EBlow::Blunt, Fire, Crimson, 1.3), Fire);
	for (const auto& [Key, Kind] : MonsterBlows)
	{
		Set(UMmoEntityVisuals::MonsterKind(), Key, Blow(Kit, Kind, BlowTint(Key), Crimson, 1.3), BlowTint(Key));
	}
}

void ComposeKnight(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Player = UMmoEntityVisuals::PlayerKind();

	SetVfx(Cues, EMmoCue::Hit, Player, UMmoEntityVisuals::KnightKey(), SwordBlow(Kit, 1.), Gold, 15.f, 4.5f, .15f);

	const auto Shape = [&](const TCHAR* Mesh, const TCHAR* Surface, const FLinearColor& Color, double Size, float Duration) { return Kit.Layer(Mesh, Surface, Color, Duration, FVector(Size), FVector(Size)); };

	// 101 베기: 칼이 지나간 길에 빛 한 줄이 곧게 그어진다. 자리와 기울기는 실제 칼끝이 지나간 자리(UMmoSwordWake)에서 받는다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 101, {});
	SetVfx(Cues, EMmoCue::SkillHit, 0, 101, {
		Kit.Strands(TEXT("Edge"), FLinearColor(9.9f, 5.07f, 1.43f), 1.2, .5f).Impact(true).Swing().Fade(0.f, .1f) }, Amber, 5.5f, 4.f, .22f, 0.f, 3.f);

	// 102 강타: 커다란 빛의 검이 손에 든 검에 겹쳐 함께 내려찍힌다. 찍힌 땅이 갈라지고 흙이 솟는다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 102, {
		// 빛의 손잡이 한가운데(칼끝에서 268 cm)가 실제 손에 온다. 칼이 땅에 닿을 때 손잡이부터 타서 칼이 멈추면 다 사라진다.
		Kit.Layer(TEXT("Greatsword"), TEXT("Greatsword"), Gold, .36f, FVector(1.), FVector(1.)).Turn(0., 0., -90.).At(FVector(0., 268., 0.)).Fade(.05f, .1f).Late(.13f).Held(),
		// 대검의 날을 따라 길게 선 빛.
		Kit.Glow(Amber, 2.6, .28f).Stretch(1.9).Impact(false).At(FVector(0., 170., 0.)).Late(.13f).Held() });
	SetVfx(Cues, EMmoCue::SkillHit, 0, 102, {
		// 하얗게 터진 빛이 물러나며 붉은 빛이 갈라진 땅에서 한 번 더 부푼다.
		Kit.Glow(Amber, 13., .34f),
		Kit.Flood(Crimson, 6.4, 1.1f).Late(.06f),
		Kit.Flash(Gold * 1.7f, 3.7, .24f, TEXT("Smash")).Impact(true),
		// 찍힌 칼끝에서 땅을 따라 앞으로 빛이 갈라져 나간다.
		Kit.Streak(Gold, 6.4, .11, .30f).Late(.03f),
		Kit.Ground(TEXT("Shock"), Gold, 4.4, 5.2, .4f),
		Kit.Dots(TEXT("Burst"), Gold * 1.4f, 1.4, .55f),
		Kit.Ground(TEXT("Rupture"), Crimson, 4.2, 4.2, 1.8f).Swing().Fade(0.f, .6f),
		// 갈라진 땅의 덩이가 솟았다 떨어진다.
		Kit.Dots(TEXT("Shard"), Dust * 1.5f, 1.15, .9f),
		Kit.Dots(TEXT("Shard"), Dust * 1.2f, .8, .8f).Turn(0., 70., 0.),
		Kit.Dots(TEXT("Dust"), FLinearColor(1.1f, .62f, .3f), 1., .8f) }, Amber, 26.f, 5.5f, .6f, 0.f, 15.f);
	// 103 수호: 유리 방패 여섯 장이 몸을 둘러싸고 맞물렸다가 몸으로 스민다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 103, {
		Shape(TEXT("Panes"), TEXT("Plates"), Azure * 1.2f, 1.12, 1.2f).Late(.2f).Fade(0.f, .1f) }, Azure, 6.2f, 4.8f, .7f, .2f, 3.f);

	// 104 회오리: 날 선 칼바람이 앞서 쓸고 바람 올이 뒤따르며 기사와 함께 오른쪽으로 한 바퀴를 돈다. 바깥 날이 판정 반지름 4 m다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 104, {
		// 돌기 시작한 칼에서 바닥으로 빛이 쏟아진다.
		Kit.Flood(Amber, 7.5, .8f).Late(.12f) });
	SetVfx(Cues, EMmoCue::SkillHit, 0, 104, {
		// 칼바람은 날이 닿는 곳에서 돌고, 판정 반지름 4 m까지는 옅은 흙바람과 땅의 물결만 간다.
		Kit.Flood(Crimson, 10.5, 1.f).Late(.05f),
		Kit.Strands(TEXT("Reap"), FLinearColor(9.6f, 1.3f, .8f), 1.3, .62f).Mirror(),
		Kit.Strands(TEXT("Gyre"), Gold * 1.7f, .82, .95f).Turn(0., 77., 0.).Late(.08f).Mirror(),
		// 날이 지나간 자리마다 흰 불꽃이 튀어 나간다.
		Kit.Dots(TEXT("Shear"), Gold * 1.7f, 1.3, .9f).Mirror(),
		Kit.Dots(TEXT("Ember"), Gold * 1.4f, 1.5, 1.2f).Late(.12f),
		Kit.Dots(TEXT("Dust"), FLinearColor(1.1f, .62f, .3f), 1.5, .8f) }, Amber, 18.f, 7.f, .7f, 0.f, 9.f);

	// 105 절단: 다리 높이를 왼쪽에서 오른쪽으로 낮게 훑는다. 피는 맞았을 때만 칼이 지나간 쪽으로 튀어 땅을 적신다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 105, {
		Kit.Dots(TEXT("Dust"), Dust * .8f, 1., .7f).At(FVector(80., 0., 0.)).Late(.155f) });
	SetVfx(Cues, EMmoCue::SkillHit, 0, 105, {
		Kit.Streak(Blood, 8.5, .17, .26f),
		Kit.Streak(FLinearColor(3.f, .2f, .6f), 5., .24, .28f).Late(.06f),
		// 다리를 베었으므로 섬광도 무릎 높이에서 터진다. 가슴에서 터지면 이름표 위로 솟아 무엇을 베었는지 읽히지 않는다.
		Kit.Flash(Blood * 1.3f, 1.9, .20f).At(FVector(0., 0., -52.)),
		// 기사를 가운데 두고 다리 높이에 눕힌 초승달이 왼쪽에서 오른쪽으로 대상의 다리를 가른다. 칼의 면에 세우면 화면에 C자로 서서 대상을 비켜 간다.
		Kit.Slash(Blood * 1.7f, 4.6, 6., .46f).Mirror().At(FVector(-190., 0., -46.)),
		Kit.Slash(Star, 4.1, 6., .20f).Mirror().At(FVector(-180., 0., -44.)) }, Blood, 17.f, 4.5f, .45f, 0.f, 5.f);
	// 맞은 자리에서 칼이 지나간 쪽으로 핏방울과 핏줄기가 부채처럼 솟구친다. 무릎으로 내리면 몸에 가려지고, 낮고 짧게 튀면 힘이 죽는다.
	// 양은 크기나 속도가 아니라 가닥 수로 줄인다(Spurt, Crown, Gore의 id).
	SetVfx(Cues, EMmoCue::SkillWound, 0, 105, {
		Kit.Dots(TEXT("Spurt"), Blood * 1.5f, 1.35, .5f).Impact(true).Swing(),
		Kit.Strands(TEXT("Crown"), Blood * 2.2f, 1.35, .8f).Impact(true).Swing(),
		Kit.Dots(TEXT("Gore"), Blood, 1.75, .8f).Impact(true).At(FVector(0., 0., -20.)).Swing(),
		// 핏빛 안개가 벤 자리에 배어 1초쯤 남는다.
		Kit.Dots(TEXT("Miasma"), Blood * .55f, .7, .7f).Late(.04f),
		Kit.Ground(TEXT("Splatter"), Blood, 6.6, 6.8, 2.4f).At(FVector(25., 0., -94.)).Fade(0.f, .7f).Late(.05f).Swing() });

	// 106 분노: 웅크리는 동안 불씨를 빨아들였다가 두 팔을 벌리는 0.28초에 터뜨린다. 포효하는 동안 땅이 세 번 쓸린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 106, {
		Kit.Dots(TEXT("Gather"), Crimson, 1.4, .28f).At(FVector(0., 0., -10.)),
		Kit.Ground(TEXT("Draw"), Crimson, 5.4, 4.6, .31f).Fade(.08f, .08f),
		// 포효하는 사자의 머리가 등 뒤에서 타오르고, 들판이 붉게 물든다.
		// 번쩍이는 빛은 사자의 뒤에서 갈기로 뻗는다. 흰 심이 얼굴에 겹치면 생김새가 타서 보이지 않는다.
		Kit.Backdrop(Kit.Strands(TEXT("Roar"), Fire * 1.45f, 1.4, .62f)).Late(.27f),
		Kit.Form(TEXT("Lion"), Fire * 1.03f, 1.4, 1.25f).Late(.27f),
		Kit.Flood(Crimson * .8f, 11., 1.6f).Late(.28f),
		Kit.Ground(TEXT("Shock"), Crimson, 8.2, 9.4, .55f).Late(.28f),
		Kit.Dots(TEXT("Flame"), Fire, 1.5, 1.3f).Late(.27f),
		Kit.Dots(TEXT("Ember"), Fire, 1.8, 1.8f).Late(.32f) }, Crimson, 28.f, 10.f, 1.4f, .27f, 12.f);
}

void ComposeArcher(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	// 활은 가슴에서 앞으로 60 cm쯤이고 활줄을 놓는 때는 0.3초다.
	const FVector Bow(70., 0., 35.);
	// 진한 초록 빛은 풀밭을 형광색으로, 센 흰빛은 허옇게 만든다. 스킬의 색을 띤 약한 빛으로만 비추면 땅이 어두워 스킬이 또렷하다.
	const FLinearColor Dusk(1.5f, 3.6f, 2.6f), Night(3.f, 2.5f, 4.6f);
	// 살이 활을 떠나는 순간: 가는 선 하나. 길면 붙어 선 대상을 맞기도 전에 뚫고 나가 보인다. 하늘로 쏘는 304만 길다.
	const auto Shot = [&](const FLinearColor& Color, double Size, float Duration, float Delay, double Reach = .4) { return Kit.Layer(TEXT("Strands"), TEXT("Shot"), Color, Duration, FVector(Size * Reach, Size, Size), FVector(Size * Reach, Size, Size)).At(Bow).Late(Delay); };

	// 살이 활을 떠나는 순간: 흰 심과 앞으로 뻗는 선 하나.
	const auto Loose = [&](const FLinearColor& Color, double Size, float Delay)
	{
		return TArray<FVfx>{ Kit.Lance(Color, 4.4 * Size, .075, .24f).At(Bow + FVector(60. * Size, 0., 0.)).Late(Delay), Kit.Flare(Color, 1.45 * Size, .16f).At(Bow).Late(Delay),
			// 가까이서 쏴도 대상을 지나쳐 뻗지 않는 길이로 둔다. 그 앞은 화살이 스스로 그린다.
			Kit.Gash(Color, .8 * Size, 0., .18f).Turn(0., 90., 0.).At(Bow + FVector(60. * Size, 0., 0.)).Late(Delay),
			Kit.Dots(TEXT("Spray"), Color, .8 * Size, .35f).At(Bow).Late(Delay) };
	};
	const auto Join = [](TArray<FVfx> A, const TArray<FVfx>& B) { A.Append(B); return A; };

	SetVfx(Cues, EMmoCue::Hit, Player, UMmoEntityVisuals::ArcherKey(), Blow(Kit, EBlow::Pierce, Jade, Leaf, 1.), Dusk, 3.6f, 4.5f, .15f);
	SetVfx(Cues, EMmoCue::Projectile, Player, UMmoEntityVisuals::ArcherKey(), {
		// 살은 마법의 탄보다 가늘고 길다.
		Kit.Layer(TEXT("Strands"), TEXT("Comet"), Jade, 1.f, FVector(1.5, .7, .7), FVector(1.5, .7, .7)) });

	// 시위를 당기는 동안 살촉으로 감겨 드는 바람. 제 색이 따로 있는 화살은 그 색으로 모인다.
	for (const TTuple<int32, int32, FLinearColor>& Tip : { MakeTuple(Player, UMmoEntityVisuals::ArcherKey(), Jade), MakeTuple(0, 302, Leaf), MakeTuple(0, 306, Moon) })
	{
		const FLinearColor& Hue = Tip.Get<2>();
		SetVfx(Cues, EMmoCue::SpellFocus, Tip.Get<0>(), Tip.Get<1>(), {
			Kit.Dots(TEXT("Gather"), Hue, .42, .05f).Fade(.08f, .1f).Hold(),
			Kit.Layer(TEXT("Flares"), TEXT("Orb"), Hue, .05f, FVector(.12), FVector(.52)).Fade(.08f, .1f).Hold() });
	}

	// 301 바람살: 바람이 활로 감겨 들었다가 살과 함께 터져 나간다.
	SetVfx(Cues, EMmoCue::SpellFocus, 0, 301, {
		Kit.Dots(TEXT("Gather"), Jade, .42, .05f).Fade(.08f, .1f).Hold(),
		Kit.Swell(Jade, .55),
		Kit.Layer(TEXT("Flares"), TEXT("Orb"), Jade, .05f, FVector(.12), FVector(.52)).Fade(.08f, .1f).Hold() });
	SetVfx(Cues, EMmoCue::SkillCast, 0, 301, {
		Kit.Dots(TEXT("Gather"), Jade, .8, .3f).At(Bow),
		Kit.Strands(TEXT("Vortex"), Jade, .7, .32f),
		Kit.Strands(TEXT("Gale"), Jade, .62, .42f).At(Bow).Late(.3f),
		// 살이 활을 떠나는 순간의 흰 심과 앞으로 뻗는 선 하나. 가까이서 쏴도 대상을 지나쳐 뻗지 않는 길이로 둔다.
		Kit.Lance(Jade, 4.4, .075, .24f).At(Bow + FVector(60., 0., 0.)).Late(.3f),
		Kit.Flare(Jade, 1.45, .16f).At(Bow).Late(.3f),
		Kit.Gash(Jade, .8, 0., .18f).Turn(0., 90., 0.).At(Bow + FVector(60., 0., 0.)).Late(.3f),
		Kit.Dots(TEXT("Spray"), Jade, .8, .35f).At(Bow).Late(.3f) }, Dusk, 3.5f, 6.f, .45f, .3f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 301, {
		// 바람의 고깔이 몸을 뚫고 등 뒤로 벌어진다. 결은 제 자리에서 4 m 뒤까지 끌리므로 앞으로 내야 가까이서 쏴도 궁수에게 닿지 않는다.
		Kit.Strands(TEXT("Gale"), Jade * 1.6f, .95, .62f).At(FVector(230., 0., 0.)).Impact(true),
		Kit.Strands(TEXT("Gale"), Jade * 1.3f, .62, .5f).Turn(0., 0., 120.).At(FVector(170., 0., 0.)).Late(.08f).Impact(true),
		Kit.Glow(Jade, 6., .30f),
		Kit.Gash(Jade * 1.3f, 2.2, 0., .20f).Turn(0., 90., 0.).At(FVector(90., 0., 0.)),
		// 바람의 칼날 셋이 바람결과 같은 쪽으로 60도씩 돌며 몸을 가르고 차례로 빠져나간다.
		Kit.Slash(Jade * 1.6f, 2.3, 24., .22f).At(FVector(-90., 0., 0.), FVector(-20., 0., 0.)),
		Kit.Slash(Jade * 1.6f, 2.7, 84., .24f).At(FVector(-40., 0., 0.), FVector(90., 0., 0.)).Late(.05f),
		Kit.Slash(Jade * 1.5f, 3.1, 144., .26f).At(FVector(30., 0., 0.), FVector(210., 0., 0.)).Late(.10f),
		// 바람이 빠져나간 등 뒤까지 푸른 빛이 끌려간다.
		Kit.Lance(Jade, 8.5, .2, .3f).At(FVector(60., 0., 0.), FVector(260., 0., 0.)).Late(.04f),
		Kit.Flare(Jade, 3.4, .22f),
		Kit.Dots(TEXT("Burst"), Jade, 1.1, .42f),
		// 맞은 자리에서 잎이 팍 터져 흩날리며 떨어진다.
		Kit.Dots(TEXT("Leaf"), Leaf * .35f, 1.3, 1.7f).Fade(0.f, .1f) }, Dusk, 4.f, 6.f, .6f, 0.f, 2.f);

	// 302 덩굴 올가미: 꿇은 무릎 아래로 숲의 빛이 모이고, 맞은 자리에서 덩굴이 땅을 뚫고 감긴다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 302, Join({
		// 땅의 빛이 세면 활의 빛과 겹쳐 초록 안개 두 덩이로 보인다. 땅은 어렴풋이, 활에 모이는 획을 앞세운다.
		Kit.Ground(TEXT("Draw"), Leaf * .4f, 3., 2.6, .32f).Fade(.06f, .1f),
		Kit.Dots(TEXT("Gather"), Leaf, 1., .3f).At(Bow),
		// 덩굴을 세우면 꿇어앉은 궁수가 통째로 가려진다. 뿌리만 발밑으로 뻗는다.
		Kit.Ground(TEXT("Root"), Leaf, 1.8, 2.3, .75f).Fade(.04f, .3f) }, Loose(Leaf, .9, .3f)), Dusk, 3.f, 6.f, .25f, .29f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 302, {
		// 뿌리를 6 m로 뻗으면 맞은 몬스터가 덤불에 묻힌다. 몸을 감는 덩굴은 실제로 묶인 동안에만 나오므로 여기가 아니라 상태(Rooted)에 둔다.
		Kit.Ground(TEXT("Root"), Leaf, 3.9, 4., 1.8f).Fade(0.f, .2f),
		// 숲의 빛이 덩굴 사이로 비단처럼 접히며 한 번 피어올랐다 걷힌다. 오래 두면 덩굴을 가려 초록 불로 보인다.
		Kit.Strands(TEXT("Wisp"), Leaf * 1.05f, .85, .5f),
		Kit.Glow(Leaf * 1.2f, 4.8, .28f),
		Kit.Flare(Leaf * 1.25f, 3., .22f),
		Kit.Flood(Leaf * .7f, 6., .9f),
		Kit.Dots(TEXT("Shard"), Dust * .7f, 1., .8f),
		Kit.Dots(TEXT("Foliage"), Leaf * .35f, 1.1, 1.1f).Late(.12f),
		Kit.Dots(TEXT("Dust"), Dust * .6f, 1.2, .9f) }, Dusk, 3.6f, 6.f, .8f, 0.f, 4.f);

	SetVfx(Cues, EMmoCue::Rooted, 0, 0, { Kit.Strands(TEXT("Vine"), Leaf, 1.15, .05f).Fade(.02f, .4f).Hold() });

	// 303 매의 눈: 등 뒤 하늘에서 매의 눈이 번쩍 떠지며 동공을 조이고, 홍채가 타오르다 감긴다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 303, {
		Kit.Layer(TEXT("Cards"), TEXT("Eye"), FLinearColor(6.9f, 4.5f, .86f), 1.15f, FVector(1.), FVector(1.)).Late(.16f) }, Amber, 10.f, 7.f, .4f, .23f);

	// 304 화살비: 가는 한 줄이 하늘로 사라지고, 한 박자 뒤에 가는 빛줄기가 되어 쏟아진다. 판정은 반지름 4 m다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 304, { Shot(Dawn * 1.2f, 1.25, .36f, .25f, 1.).Turn(76., 0., 0.).At(FVector(25., 0., 70.)) }, Star, 4.6f, 4.8f, .2f, .25f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 304, {
		// 이 줄은 첫 화살이 박히기 0.3초 앞에 시작한다(MmoStrikes::Lead). 세 번에 나눠 쏟아져 박힌 채 남는다.
		Kit.Dots(TEXT("Rain"), Dawn * 1.15f, 1., 1.8f).Fade(0.f, .1f).Late(.15f),
		Kit.Dots(TEXT("Splash"), Dawn * 1.9f, 1., 1.8f).Fade(0.f, .1f).Late(.15f),
		Kit.Dots(TEXT("Stuck"), Dawn, 1., 1.8f).Fade(0.f, .05f).Late(.15f),
		Kit.Dots(TEXT("Dust"), Dust * .7f, 1.6, 1.f).Late(.35f) }, Dawn, 5.4f, 7.2f, 1.1f, .3f, 5.f);

	// 305 고요의 화살: 달빛 화살이 박혀 부르르 떨다가 멎고, 둘레의 빛을 삼켜 한 번 빛난 뒤 가루로 스러진다.
	const FLinearColor Quiet(.5f, .4f, 1.f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 305, { Shot(Moon * 1.15f, 1.1, .4f, .29f) }, Quiet, 3.f, 4.f, .2f, .29f, 1.f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 305, {
		Kit.Strands(TEXT("Lodged"), Moon * 1.45f, 1., 1.7f).Impact(true).Fade(0.f, .05f),
		Kit.Strands(TEXT("Swallow"), Moon * 1.2f, 1., .62f).Impact(true).Late(.04f).Fade(0.f, .03f),
		Kit.Glow(Moon * 1.3f, 2.2, .18f),
		Kit.Dots(TEXT("Motes"), Moon * 1.1f, 1., .9f).Impact(true).Late(1.05f) }, Quiet, 7.f, 5.f, .35f, 0.f, 2.f);

	// 306 별빛 관통: 별빛이 살촉에 모였다가 한 줄기로 꿰뚫는다. 이 줄은 가슴이 아니라 화살촉에 놓인다(발은 원점에서 −121 cm).
	SetVfx(Cues, EMmoCue::SkillCast, 0, 306, {
		Kit.Dots(TEXT("Gather"), Star, 1.5, .3f),
		Kit.Dots(TEXT("Gather"), Sky, 1., .3f).Turn(0., 60., 0.),
		// 쏘는 자리와 살의 길은 보랏빛, 맞는 자리는 불빛이다. 두 색이 갈려야 어디에 맞았는지 읽힌다.
		Kit.Lance(Moon * .6f, 7., .15, .34f).At(FVector(260., 0., 0.), FVector(420., 0., 0.)).Late(.30f),
		Kit.Flare(Star, 2.8, .22f).Late(.29f),
		Kit.Form(TEXT("Arrow"), Moon, 1.35, .62f).Late(.29f),
		Kit.Strands(TEXT("Beam"), Sky, 1.1, .42f).Late(.29f),
		// 빛줄기가 꺼진 자리에 보랏빛 연기 굴이 0.8초 남는다.
		Kit.Strands(TEXT("Tunnel"), FLinearColor(2.6f, 2.1f, 6.2f), 1., .85f).Late(.31f),
		Kit.Dots(TEXT("Stardust"), Star, 1.1, 1.5f).At(FVector(330., 0., 0.)).Late(.31f) }, Night, 3.5f, 7.f, .5f, .28f, 5.f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 306, {
		// 살 셋이 0.1초 간격으로 몸을 꿰뚫고, 지나간 길에 별가루가 걸린다.
		Kit.Form(TEXT("Arrow"), Star, 1.25, .62f),
		// 살 하나마다 빛이 커지고, 마지막 살에서 나는 쪽으로 길게 찢긴다. 불길 모양으로 터뜨리면 꿰뚫는 화살로 보이지 않는다.
		Kit.Glow(Moon, 3.6, .16f),
		Kit.Glow(Moon, 4.2, .16f).Late(.10f),
		Kit.Lance(Star * .75f, 11., .09, .30f).At(FVector(60., 0., 0.), FVector(260., 0., 0.)).Late(.20f),
		Kit.Flare(Star, 2.8, .20f),
		Kit.Flare(Sky, 2.3, .18f).Late(.10f),
		Kit.Flare(Star, 3.8, .24f).Late(.20f),
		Kit.Dots(TEXT("Stardust"), Star, 1.2, 1.7f).Impact(true),
		Kit.Dots(TEXT("Stardust"), Sky, 1., 1.5f).Turn(0., 0., 120.).Late(.10f).Impact(true),
		Kit.Dots(TEXT("Spray"), Sky, 1.6, .5f).Late(.10f) }, Night, 4.5f, 8.f, .9f, 0.f, 9.f);
}

void ComposeMage(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Player = UMmoEntityVisuals::PlayerKind();

	SetVfx(Cues, EMmoCue::Hit, Player, UMmoEntityVisuals::MageKey(), Blow(Kit, EBlow::Magic, Arcane, Moon, 1.), Arcane, 15.f, 4.5f, .16f);
	SetVfx(Cues, EMmoCue::Projectile, Player, UMmoEntityVisuals::MageKey(), {
		Kit.Layer(TEXT("Strands"), TEXT("Comet"), Arcane, 1.f, FVector(1.15), FVector(1.15)) });
	// 지팡이의 수정에 모이는 빛. 주문마다 색이 다르다.
	const auto Focus = [&](int32 Kind, int32 Key, const FLinearColor& Color, double Size)
	{
		SetVfx(Cues, EMmoCue::SpellFocus, Kind, Key, {
			Kit.Layer(TEXT("Flares"), TEXT("Orb"), Color, .05f, FVector(.2), FVector(Size)).Fade(.08f, .1f).Hold() });
	};
	Focus(Player, UMmoEntityVisuals::MageKey(), Arcane, .8);
	// 운석은 그 전 판의 시전을 쓴다. 모이는 불씨와 부푸는 빛, 가는 줄기가 함께 있다.
	SetVfx(Cues, EMmoCue::SpellFocus, 0, 202, {
		Kit.Dots(TEXT("Gather"), Fire, .475, .05f).Fade(.08f, .1f).Hold(),
		Kit.Swell(Fire, 1.3125),
		Kit.Layer(TEXT("Flares"), TEXT("Orb"), Fire, .05f, FVector(.2), FVector(1.25)).Fade(.08f, .1f).Hold(),
		Kit.Strands(TEXT("Lightning"), Fire, .3, .05f).Fade(.2f, .1f).Hold() });
	Focus(0, 203, Life, .8);
	// 정령 소환의 주문은 그 전 판을 쓴다. 지팡이에 모이는 빛도 함께다.
	SetVfx(Cues, EMmoCue::SpellFocus, 0, 206, {
		Kit.Dots(TEXT("Gather"), Spirit, .456, .05f).Fade(.08f, .1f).Hold(),
		Kit.Swell(Spirit, 1.26),
		Kit.Layer(TEXT("Flares"), TEXT("Orb"), Spirit, .05f, FVector(.2), FVector(1.2)).Fade(.08f, .1f).Hold(),
		Kit.Strands(TEXT("Lightning"), Spirit, .288, .05f).Fade(.2f, .1f).Hold() });
	// 꽃비의 망령과 수렁의 예언자도 같은 결의 탄을 쏜다. 누가 쏘았는지는 색으로 갈린다.
	for (int32 Caster : { 22, 23 })
	{
		const int32 Monster = UMmoEntityVisuals::MonsterKind();
		Focus(Monster, Caster, BlowTint(Caster), .7);
		SetVfx(Cues, EMmoCue::Projectile, Monster, Caster, {
			Kit.Layer(TEXT("Strands"), TEXT("Comet"), BlowTint(Caster), 1.f, FVector(1.), FVector(1.)) });
	}

	// 201 마력탄: 작은 탄 셋이 서로 감기며 날고, 몸을 꿰뚫은 바늘이 쪼개져 조각이 등 뒤로 터진다. 발목에 남은 어두운 안개가 느려진 것을 알린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 201, {
		Kit.Glow(Arcane * .9f, .88, .12f).At(FVector(165., 0., 15.)).Impact(false).Late(.29f) }, Arcane, 5.f, 4.f, .2f, .29f, 1.f);
	// 평타의 탄과 다른 제 탄이다. 놓는 소리는 시전자의 줄이 낸다.
	SetVfx(Cues, EMmoCue::Projectile, 0, 201, { Kit.Layer(TEXT("Strands"), TEXT("Triad"), Arcane, 1.f, FVector(1.), FVector(1.)) });
	RowOf(Cues, EMmoCue::Projectile, 0, 201)->Sound.Reset();
	SetVfx(Cues, EMmoCue::SkillHit, 0, 201, {
		Kit.Strands(TEXT("Shatter"), Arcane * 1.3f, 1.1, .62f).Impact(true).Fade(0.f, .05f),
		Kit.Dots(TEXT("Miasma"), FLinearColor(1.5f, .5f, 3.f), .72, .95f).At(FVector(0., 0., -58.)).Late(.12f) }, Arcane, 6.f, 4.5f, .25f, 0.f, 4.f);

	// 202 운석: 땅의 열이 발밑으로 끌려 들고, 끌어내린 운석이 떨어져 땅을 가른다. 판정은 반지름 4 m다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 202, {
		Kit.Ground(TEXT("Draw"), Fire, 5.4, 4.6, .6f).Fade(.06f, .1f).Hold(),
		Kit.Dots(TEXT("Rise"), Fire, 1.1, .6f).Hold(),
		Kit.Dots(TEXT("Kindle"), Fire, .8, .6f).Fade(.12f, .15f).Hold() }, Fire, 11.f, 6.f, .8f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 202, {
		Kit.Ground(TEXT("Shock"), Fire, 4.6, 5.2, .42f), Kit.Flare(Fire, 2., .22f).At(FVector(40., 0., 90.)) }, Fire, 10.f, 5.f, .2f);
	SetVfx(Cues, EMmoCue::SkillApproach, 0, 202, {
		Kit.Layer(TEXT("Rock"), TEXT("Rock"), FLinearColor(5.2f, .8f, .05f), .5f, FVector(1.5), FVector(2.4)).At(FVector(-270., 0., 760.), FVector(0., 0., -50.)).Spin(260.f).Fade(.05f, .01f),
		// 떨어지는 바위가 스스로 해처럼 빛난다.
		Kit.Glow(Fire * 1.5f, 8., .5f).Impact(false).At(FVector(-270., 0., 760.), FVector(0., 0., -50.)).Fade(.05f, .01f),
		Kit.Dots(TEXT("Tail"), Fire, 1.9, .5f).At(FVector(-270., 0., 760.), FVector(0., 0., -50.)).Fade(.05f, .01f),
		// 떨어질 자리가 달아오른다.
		Kit.Ground(TEXT("Draw"), Fire, 8.4, 7.4, .5f).Fade(.12f, .02f) });
	SetVfx(Cues, EMmoCue::SkillHit, 0, 202, {
		Kit.Glow(Fire * 1.2f, 24., .36f).Impact(false).At(FVector(0., 0., 40.)),
		Kit.Blast(Fire, 1.5, 7., .46f).At(FVector(0., 0., -60.)),
		Kit.Flare(Fire, 6., .28f).At(FVector(0., 0., -20.)),
		Kit.Flood(Fire, 10.8, 1.6f),
		Kit.Ground(TEXT("Shock"), Star, 9.6, 10.6, .5f),
		// 구덩이만 가장자리가 흙으로 스미는 새 자국을 쓴다(사용자, 2026-12-31). 나머지는 그 전 판이다.
		Kit.Ground(TEXT("Crater"), Fire, 8., 8., 2.4f).Fade(0.f, .6f),
		Kit.Dots(TEXT("Shard"), Dust * 1.1f, 2.2, 1.1f),
		// 터지는 순간의 힘은 사방으로 곧게 튀는 불티가 만든다.
		Kit.Dots(TEXT("Burst"), Blaze, 1.7, .55f),
		Kit.Dots(TEXT("Flame"), Fire, 2., 1.5f),
		Kit.Dots(TEXT("Ember"), Fire, 2.3, 2.f).Late(.1f),
		// 먼지는 맞은 몸의 뒤에서 인다. 앞에 두면 검은 연기가 대상을 가린다.
		Kit.Backdrop(Kit.Dots(TEXT("Dust"), FLinearColor(.22f, .13f, .10f), 2., 1.f)).At(FVector(0., 0., -50.)).Fade(0.f, .5f) }, Fire, 40.f, 13.f, 1.6f, 0.f, 26.f);

	// 203 치유: 비단 같은 빛 자락이 머리 위에서 몸을 감아 내려와 가슴으로 스미고, 가슴이 한 번 박동한다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 203, { Kit.Dots(TEXT("Rise"), Life, .6, .4f).Hold() }, Life, 2.9f, 3.2f, .6f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 203, {});
	SetVfx(Cues, EMmoCue::SkillHit, 0, 203, {
		Kit.Layer(TEXT("Panes"), TEXT("Silk"), FLinearColor(4.7f, 8.7f, 6.25f), 1.1f, FVector(1.12), FVector(1.12)).Fade(0.f, .1f),
		Kit.Layer(TEXT("Cards"), TEXT("Heart"), Life * 1.2f, .5f, FVector(1.), FVector(1.)).Late(.46f).Fade(0.f, .15f),
		Kit.Dots(TEXT("Rise"), FLinearColor(4.6f, 6.f, 3.6f), .7, 1.1f).Late(.5f) }, Life, 7.f, 4.8f, .9f, .25f);

	// 204 냉기: 서리가 지팡이에서 5 m까지 번지고, 그 물결을 따라 얼음이 차례로 솟았다가 0.75초에 부서진다.
	const FLinearColor Snow(1.9f, 2.1f, 2.3f), Mist(.75f, .95f, 1.15f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 204, { Kit.Dots(TEXT("Rime"), Mist * .7f, .8, .5f).At(FVector(20., 0., -40.)) }, Ice, 1.6f, 3.2f, .5f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 204, {
		Kit.Layer(TEXT("Crystals"), TEXT("Ice"), Snow * 1.35f, 1.3f, FVector(10.), FVector(10.)).At(FVector(0., 0., -100.)).Fade(0.f, 0.f),
		Kit.Ground(TEXT("Frost"), Snow * 1.2f, 10.6, 10.8, 1.9f).Fade(0.f, .7f),
		Kit.Dots(TEXT("Rime"), Mist * .6f, 1.6, 1.2f).At(FVector(0., 0., -56.)).Late(.12f),
		Kit.Dots(TEXT("Crumb"), Ice, 1., 1.5f).Late(.75f),
		Kit.Dots(TEXT("Glitter"), Ice * 1.6f, 1.1, 1.6f).Late(.75f) }, Ice, 9.2f, 8.8f, 1.2f, 0.f, 9.f);

	// 205 화염구: 지팡이 끝에서 불덩이가 자라 그대로 던져지고, 대상에게서 터져 등 뒤로 쏟아진다. 자라는 공과 나는 공의 색이 같아야 한 덩어리로 보인다.
	const FLinearColor Flame = Fire * 1.25f;
	SetVfx(Cues, EMmoCue::SpellFocus, 0, 205, {
		Kit.Layer(TEXT("Cards"), TEXT("Fireseed"), Flame, .05f, FVector(.15), FVector(1.6)).Fade(.08f, .06f).Hold() });
	SetVfx(Cues, EMmoCue::Projectile, 0, 205, { Kit.Layer(TEXT("Strands"), TEXT("Fireball"), Flame, 1.f, FVector(1.75), FVector(1.75)) });
	// 놓는 소리는 스킬의 소리가 낸다.
	RowOf(Cues, EMmoCue::Projectile, 0, 205)->Sound.Reset();
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 205, { Kit.Dots(TEXT("Rise"), Fire, .8, .8f).Hold() }, Fire, 5.7f, 4.8f, 1.f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 205, {});
	SetVfx(Cues, EMmoCue::SkillHit, 0, 205, {
		Kit.Blast(Fire, 1.2, 5., .28f).At(FVector(10., 0., -40.), FVector(40., 0., -80.)).Fade(0.f, .24f),
		Kit.Strands(TEXT("Fireburst"), Flame, 1.05, .68f).Impact(true).Fade(0.f, .05f),
		Kit.Strands(TEXT("Pyre"), Flame * .8f, 1.05, 1.f).Late(.08f),
		Kit.Ground(TEXT("Scorch"), Fire, 4.6, 5., 2.f).Fade(.02f, .5f),
		Kit.Dots(TEXT("Ember"), Fire, 1.25, 1.6f).Late(.06f) }, Fire, 8.5f, 6.6f, .45f, 0.f, 15.f);

	// 206 정령 소환: 물빛이 무릎 앞으로 휘감겨 든다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 206, {
		Kit.Ground(TEXT("Eddy"), Spirit, 5.8, 5.8, 1.f).Fade(0.f, .12f).Hold(),
		Kit.Dots(TEXT("Rise"), Spirit, .9, 1.f).Hold(),
		Kit.Strands(TEXT("Vortex"), Spirit, .95, 1.f).Fade(.2f, .15f).Hold() }, SpiritGlow, 8.f, 6.f, 1.2f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 206, {});
	// 지팡이의 빛이 정령이 설 땅으로 쏟아지고(+X가 주인에게서 정령 쪽), 거기 선 빛 한 줄이 찢겨 벌어진 틈에서 정령이 나온 뒤 틈이 닫힌다. 정령의 자리에서 튼다(ArriveSummon).
	SetVfx(Cues, EMmoCue::SkillHit, 0, 206, {
		Kit.Strands(TEXT("Inrush"), Spirit * 1.3f, 1., .26f).Fade(0.f, .03f),
		Kit.Layer(TEXT("Panes"), TEXT("Rift"), Spirit * 1.5f, 1.f, FVector(1.), FVector(1.)).Late(.15f).Fade(0.f, .02f),
		Kit.Strands(TEXT("Cleft"), Spirit * 1.4f, 1., .36f).Late(.22f).Fade(0.f, .05f) }, SpiritGlow, 13.f, 6.f, .5f, .2f, 6.f);
}

bool RefinePlayerVfx(UMmoCues& Cues)
{
	// 자리 표시 파티클을 모두 비운다. 자기 줄이 없는 스킬(보스의 내려찍기)에 남으면 흰 실선이 다른 이펙트와 어긋난다.
	for (FMmoCueRow& Row : Cues.Rows)
	{
		Row.Effect.Reset();
	}
	FVfxKit Kit;
	UTexture2D* Noise = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Effects/Textures/noise.noise"));
	if (!Kit.Build())
	{
		return false;
	}
	UTexture2D* Streaks = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Effects/Textures/streaks.streaks"));
	// 화살비: 세 번에 나눠 사선으로 꽂히는 빛 110줄, 같은 번호의 자리에서 튀는 물결, 그 자리에 박혀 남는 화살. 세 재질이 같은 난수로 자리와 때를 맞춘다.
	// T는 층(1.8초)의 시각이고 L은 줄마다 떨어지기 시작하는 때다. 0.15초를 떨어진다.
	// 빛줄기, 튀는 자리, 박힌 화살이 같은 식으로 자리를 정한다. 셋의 크기가 다르면 바깥으로 갈수록 어긋난다.
	const FString Volley = TEXT("float T = t*1.8, L = floor(r.z*3.)*.28+frac(r.z*3.)*.10, a = r.x*6.2832, d = 400.*sqrt(r.y);\n");
	Kit.Surfaces.Add(TEXT("Rain"), MakeSwarm(TEXT("M_VfxRain"), false, *(Volley +
		TEXT("float y = saturate((T-L)/.15); p = float3(cos(a)*d,sin(a)*d,-94.)+float3(-150.,0.,560.)*max(1.-y+e*1.05,0.);")),
		*(Volley + TEXT("float y = (T-L)/.15; w = (3.8+3.2*r.w)*step(0.,y)*lerp(1.,.30,smoothstep(1.,1.25,y))*(1.-smoothstep(1.6,2.5,y)); h = w;")),
		// 심이 한 픽셀보다 가늘면 사선에서 구슬을 꿴 점선으로 끊긴다. 화면의 한 픽셀 아래로는 가늘어지지 않게 하고, 굵어진 만큼 밝기를 낮춰 같은 빛을 낸다.
		// 눈밭에서 더 태우면 줄기마다 번진 빛이 이어져 화면이 흰 덩어리가 된다. 더 태우는 대신 번지는 금빛을 짙게 한다.
		TEXT("float day_ = saturate((clamp(1./max(ResolvedView.PreExposure,.05),1.,2.6)-1.)*.9), soft = 1.-v*v, fade = 1.2*pow(1.-s,1.3)*smoothstep(0.,.14,s), px = max(fwidth(v),1e-4), fine = .34/(px*px), a_ = min(126.,fine), b_ = min(168.,fine);\n"
			"return Power*fade*(Tint*soft*.18+pow(Tint/max(Tint.r,max(Tint.g,Tint.b)),1.7+1.*day_)*exp2(-a_*v*v)*sqrt(a_/126.)*32.+exp2(-b_*v*v)*sqrt(b_/168.)*(6.-3.*day_));")));
	Kit.Surfaces.Add(TEXT("Splash"), MakeSwarm(TEXT("M_VfxSplash"), false, *(Volley + TEXT("p = float3(cos(a)*d,sin(a)*d,-88.);")),
		*(Volley + TEXT("float y = saturate((T-L-.15)*5.); w = (15.+34.*sqrt(y))*step(.001,y)*step(y,.999); h = w*.60;")), *(Volley + TEXT(
		"float y = saturate((T-L-.15)*5.); float2 q = float2(s*2.-1.,v); float D = length(q);\n"
		// 둥근 점은 블룸에 번져 솜뭉치로 보인다. 길이가 고르지 않은 날카로운 살이 바깥으로 튀며 안에서부터 비워진다.
		"float n = texl(float2(.23+r.w,atan2(q.y,q.x)*.159155+.5),0.).r, reach = (.10+2.1*n*n)*(.45+.55*y);\n"
		"float spike = smoothstep(reach,reach*.45,D)*smoothstep(y*.75-.12,y*.75+.06,D), tip = exp2(-600.*D*D)*(1.-y);\n"
		"return Power*(1.-y*y)*(Tint*spike*1.2+pow(Tint/max(Tint.r,max(Tint.g,Tint.b)),2.4)*(spike*spike*14.+tip*42.))*(1.-smoothstep(.8,1.,D));")), BLEND_Additive, Streaks));
	Kit.Surfaces.Add(TEXT("Stuck"), MakeSwarm(TEXT("M_VfxStuck"), false, *(Volley +
		TEXT("float y = max(T-L-.15,0.); p = float3(cos(a)*d,sin(a)*d,-96.)+(float3(-.26,(r.w-.5)*.24,.96)*74.+float3(0.,sin(y*85.),0.)*9.*exp2(-14.*y))*e;")),
		*(Volley + TEXT("w = (id < 62. ? 1. : 0.)*5.*step(L+.15,T); h = 0.;")), *(Volley + TEXT(
		"float y = max(T-L-.15,0.), x = abs(v), gone = smoothstep(1.28+.22*r.w,1.50+.22*r.w,T+.25*s), shaft = 1.-smoothstep(.13,.22,x);\n"
		"float vane = smoothstep(.62,.68,s)*(1.-smoothstep(.96,1.,s))*(1.-smoothstep(.75,.95,x+1.6*saturate(.74-s)))*(.7+.3*sin(s*170.+x*8.));\n"
		"float body = saturate(shaft+vane)*(1.-gone), hot = exp2(-7.*y)*(1.-s), burn = gone*(1.-gone)*4.;\n"
		"return Power*float4(lerp(float3(.13,.085,.05),Tint*.16*(.18+.82*exp2(-3.*y)),vane)*(v > 0. ? 1. : .55)*body+Tint*saturate(shaft+vane)*(hot*1.5+burn*.30),body*.96);")), BLEND_AlphaComposite));
	Kit.Surfaces.Add(TEXT("Rock"), MakeStreakMaterial(TEXT("M_VfxRock"), TEXT(
		"float3 N = normalize(Parameters.TangentToWorld[2]);\n"
		"float2 a = UV*.55;\n"
		"float n = Texture2DSample(Noise,NoiseSampler,a).r, m = Texture2DSample(Noise,NoiseSampler,a*2.6+.31).g, k = Texture2DSample(Noise,NoiseSampler,a*6.3).b;\n"
		// 식은 껍질은 까맣게 그을리고, 갈라진 줄기와 땅을 향한 앞면에서만 녹은 속이 비친다.
		// 금의 굵기는 화면의 몇 픽셀로 고정한다. 노이즈 값으로 자르면 완만한 곳에서 굵은 지렁이가 된다.
		"float q0 = n-.22+.12*(m-.22), q1 = m-.22, w0 = abs(q0)/max(fwidth(q0),1e-5), w1 = abs(q1)/max(fwidth(q1),1e-5);\n"
		"float vein = saturate(exp2(-.20*w0*w0)+.7*exp2(-.45*w1*w1)*smoothstep(.16,.34,k))*smoothstep(.10,.30,Texture2DSample(Noise,NoiseSampler,a*.8+.6).b);\n"
		"float lit = saturate(dot(N,float3(-.36,-.52,.77))), front = saturate(.42-.75*N.z);\n"
		// 껍질이 땅과 같은 흙빛이면 금만 떠서 속이 빈 그물 공으로 보인다. 숯처럼 까맣게 두고, 금 둘레는 붉게 달아 식어 간다.
		"float3 stone = float3(.034,.024,.021)*(.10+1.7*lit*lit)*(.25+2.6*k);\n"
		"float halo = exp2(-abs(q0)*34.)*(.35+1.3*m)+.35*exp2(-abs(q1)*46.);\n"
		// 떨어지는 앞과 가장자리는 희게 달아 불덩이로 보인다. 까만 바위만 떨어지면 돌멩이다.
		"float rim = pow(saturate(1.-dot(N,Parameters.CameraVector)),1.8); float3 pure = pow(Tint/max(Tint.r,max(Tint.g,Tint.b)),1.7); pure.b = max(pure.b,pure.g*.5);\n"
		"return stone+Power*(pure*(rim*.8+rim*rim*rim*20.+front*front*26.+pow(vein,4.)*34.)+Tint*(halo*(.10+.55*front)+vein*vein*(.08+.62*front)+.05*front*front*m)+float3(1.,.42,.10)*pow(vein,6.)*(.2+1.6*front));"), 0.f, BLEND_Opaque, Noise));
	for (const TCHAR* Extra : { TEXT("Rain"), TEXT("Splash"), TEXT("Stuck"), TEXT("Rock") })
	{
		if (!Kit.Surfaces[Extra])
		{
			return false;
		}
	}
	if (!AddSkillSurfaces(Kit, Streaks))
	{
		return false;
	}
	Kit.Shapes.Add(TEXT("Rock"), MakeMeteorRock(*Kit.Surfaces[TEXT("Rock")]));
	if (!Kit.Shapes[TEXT("Rock")])
	{
		return false;
	}
	ComposeMonsters(Cues, Kit);
	ComposeKnight(Cues, Kit);
	ComposeArcher(Cues, Kit);
	ComposeMage(Cues, Kit);
	ComposeCriticals(Cues, Kit);
	return true;
}
