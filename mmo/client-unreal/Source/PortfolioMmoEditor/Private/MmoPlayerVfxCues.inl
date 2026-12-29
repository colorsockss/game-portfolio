// 스킬마다의 조합. 시각은 동작에 맞춘다: 기사는 0.28초에 베고, 궁수는 0.5초에 놓고, 마법사는 0.56초에 내지르거나 시전이 끝날 때 터뜨린다.
// SkillCast는 동작의 시작(시전이 있으면 시전의 끝)에 시전자에게서, SkillHit는 맞는 순간 대상에서 난다. X는 시전자가 대상을 보는 쪽이다.
// 겹은 네 갈래다: 스킬의 이름이 되는 형체 하나(Form, Greatsword, Gyre), 땅과 풀을 물들이는 빛(Flood), 어두운 속을 가진 자락(Ink), 1.5초쯤 남는 자국(Residue).
// 박자는 한 번으로 끝내지 않는다. 흰 심이 터지고 0.1~0.2초 뒤에 한 번 더 울린 다음 자국만 남는다. 도형(마법진, 닫힌 고리)은 쓰지 않는다.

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
	SetVfx(Cues, EMmoCue::Buffed, 0, 4, { Kit.Strands(TEXT("Ward"), Azure, 1., .05f).Fade(.4f, .5f).Hold() });

	// 손놀림 한 번: 나무는 나뭇조각, 광맥과 모루는 불티, 풀은 잎이 튄다. 나무는 치는 흔들림에 머리 위에서도 잎이 떨어진다.
	const FLinearColor Foliage(.24f, .46f, .10f);
	SetVfx(Cues, EMmoCue::Work, 0, 1, { Kit.Dots(TEXT("Chip"), FLinearColor(.95f, .62f, .30f), 1., .7f), Kit.Dots(TEXT("Dust"), Dust * .6f, .45, .6f).At(FVector(0., 0., 40.)),
		Kit.Dots(TEXT("Sprig"), Foliage, 1.35, 1.4f).At(FVector(0., 0., 130.)) });
	SetVfx(Cues, EMmoCue::Work, 0, 3, { Kit.Glow(Leaf, 1.2, .16f).At(FVector(0., 0., -50.)), Kit.Dots(TEXT("Sprig"), Foliage * 1.7f, 1.25, 1.1f).At(FVector(0., 0., -40.)), Kit.Dots(TEXT("Dust"), Dust * .6f, .5, .7f) });
	for (const int32 Kind : { 0, 2 })
	{
		SetVfx(Cues, EMmoCue::Work, 0, Kind, { Kit.Glow(Blaze, 1.7, .14f), Kit.Dots(TEXT("Burst"), Blaze, .9, .5f), Kit.Dots(TEXT("Shard"), Dust, .7, .6f) }, Gold, 8.f, 3.5f, .22f);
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

/** 치명타: 무기가 때리는 모양을 두 배로 키우고 불티와 위로 솟는 흰 조각을 더한다. 평타의 연출을 대신하므로 소리도 평타의 것을 쓴다. 몬스터의 치명타는 맞는 내 캐릭터를 가리지 않게 작다. */
void ComposeCriticals(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	const auto Set = [&](int32 Kind, int32 Key, TArray<FVfx> Layers, const FLinearColor& Color)
	{
		// 흰 조각이 위로 솟고 땅이 한순간 환해진다. 부푸는 막이나 땅의 충격파는 둥근 고리로 보여 쓰지 않는다. 내 캐릭터가 맞을 때는 작게 둔다.
		Layers.Append({ Kit.Dots(TEXT("Burst"), Color, 1.4, .5f), Kit.Dots(TEXT("Fount"), Color, Kind == Player ? 1.2 : .8, .62f).Impact(true),
			Kit.Glow(Color, Kind == UMmoEntityVisuals::MonsterKind() ? 3. : 5.8, .4f) });
		SetVfx(Cues, EMmoCue::Critical, Kind, Key, Layers, Color, 24.f, 6.5f, .22f);
		RowOf(Cues, EMmoCue::Critical, Kind, Key)->Sound = Cues.Find(EMmoCue::Hit, Kind, Key)->Sound;
	};
	Set(Player, UMmoEntityVisuals::KnightKey(), SwordBlow(Kit, 1.55), Gold);
	Set(Player, UMmoEntityVisuals::ArcherKey(), Blow(Kit, EBlow::Pierce, Jade, Leaf, 1.9), Jade);
	Set(Player, UMmoEntityVisuals::MageKey(), Blow(Kit, EBlow::Magic, Arcane, Moon, 1.9), Arcane);
	Set(UMmoEntityVisuals::SummonKind(), 0, Blow(Kit, EBlow::Magic, Spirit, Spirit, 1.9), Spirit);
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

	// 베는 이펙트는 실제 칼끝이 지나간 자리(UMmoSwordWake가 잰 것)에 놓는다. 크기와 기울기를 정해 둔 초승달은 칼과 어긋나 보여 쓰지 않는다.
	// 101 베기: 칼의 길을 따라 몸이 갈라지고, 그 끝이 땅까지 달군 홈을 긋는다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 101, {});
	SetVfx(Cues, EMmoCue::SkillHit, 0, 101, {
		// 심이 흰 금빛 칼날 조각이 칼의 길에 박힌다. 폭이 넓고 부드러운 빛을 깔면 조각 사이가 메워져 하얀 띠로 뭉개진다. 번짐은 가는 심에서만 낸다.
		// 정해 둔 초승달을 겹치면 조각과 엇갈려 X자로 보인다.
		Kit.Strands(TEXT("Slab"), Blaze * 1.35f, 1.08, .46f).Impact(true).Swing(),
		Kit.Streak(Blaze, 8., .09, .22f),
		Kit.Streak(Gold * .9f, 5.4, .22, .42f).Late(.05f),
		Kit.Flash(Blaze, 2., .14f).Impact(true),
		Kit.Stroke(Blaze * 1.4f, 2.6, .2f),
		Kit.Ground(TEXT("Rift"), Fire, 3.4, 3.6, 1.5f).Stretch(.4).Swing().Fade(0.f, .5f),
		Kit.Dots(TEXT("Spray"), Gold, 1.25, .5f).Swing(),
		Kit.Dots(TEXT("Burst"), Gold, 1.1, .45f),
		Kit.Dots(TEXT("Ember"), Fire, 1.5, 1.2f).Late(.14f) }, Amber, 20.f, 5.f, .4f, 0.f, 4.f);

	// 102 강타: 커다란 빛의 검이 손에 든 검에 겹쳐 함께 내려찍힌다. 찍힌 땅이 갈라지고 흙이 솟는다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 102, {
		// 검의 코등이가 실제 손잡이에 오도록 칼끝에서 90 cm를 더 뻗는다.
		Kit.Layer(TEXT("Greatsword"), TEXT("Greatsword"), Gold, .52f, FVector(1.), FVector(1.)).Turn(0., 0., -90.).At(FVector(0., 90., 0.)).Fade(.05f, .16f).Late(.13f).Swing(),
		// 대검의 날을 따라 길게 선 빛.
		Kit.Glow(Amber, 2.6, .34f).Stretch(1.9).Impact(false).Late(.13f).Swing() });
	SetVfx(Cues, EMmoCue::SkillHit, 0, 102, {
		// 하얗게 터진 빛이 물러나며 붉은 빛이 갈라진 땅에서 한 번 더 부푼다.
		Kit.Glow(Amber, 18., .34f),
		Kit.Flood(Crimson, 9., 1.1f).Late(.06f),
		Kit.Flash(Gold, 3.4, .24f, TEXT("Smash")).Impact(true),
		// 찍힌 칼끝에서 땅을 따라 앞으로 빛이 갈라져 나간다.
		Kit.Streak(Gold, 9., .11, .30f).Late(.03f),
		Kit.Ground(TEXT("Shock"), Gold, 6.4, 7.4, .4f),
		Kit.Dots(TEXT("Burst"), Gold, 1.9, .55f),
		Kit.Ground(TEXT("Rupture"), Crimson, 5.6, 5.6, 1.8f).Swing().Fade(0.f, .6f),
		// 갈라진 땅의 덩이가 솟았다 떨어진다.
		Kit.Dots(TEXT("Shard"), Dust * 1.5f, 1.5, .9f),
		Kit.Dots(TEXT("Shard"), Dust * 1.2f, 1., .8f).Turn(0., 70., 0.),
		Kit.Dots(TEXT("Dust"), FLinearColor(1.1f, .62f, .3f), 1.3, .8f) }, Amber, 26.f, 6.5f, .6f, 0.f, 15.f);

	// 103 수호: 검을 얼굴 앞에 세우는 순간(0.2초) 푸른 막이 아래에서 위로 한 번 번쩍이고 벗겨져 올라간다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 103, {
		Kit.Ground(TEXT("Draw"), Azure, 4.6, 4., .23f).Fade(.08f, .08f),
		// 막이 몸을 두르고 방패가 앞에 선다. 막은 결을 따라 벗겨져 위로 사라진다.
		Kit.Layer(TEXT("Sphere"), TEXT("Aegis"), Azure, 1.2f, FVector(3.1, 3.1, 4.5), FVector(3.3, 3.3, 4.7)).At(FVector(0., 0., -96.)).Fade(0.f, .15f).Late(.2f),
		Kit.Form(TEXT("Shield"), Azure, 1.45, 1.05f).Late(.2f),
		// 치켜든 칼에서 빛이 방패의 등뼈를 타고 내리꽂힌다.
		Kit.Gash(Azure, 2.7, 90., .30f).Impact(false).At(FVector(20., 0., 90.)).Late(.19f),
		Kit.Halo(Azure, 3.2, .26f).At(FVector(25., 0., 0.)).Late(.2f),
		Kit.Dots(TEXT("Rise"), Star, 1.1, 1.3f).Late(.23f) }, Azure, 20.f, 8.f, 1.f, .19f, 6.f);

	// 104 회오리: 넓은 칼바람이 앞서 쓸고 바람 올이 뒤따르며 기사와 함께 오른쪽으로 한 바퀴를 돈다. 바깥 날이 판정 반지름 4 m다.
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

	// 105 절단: 다리 높이를 왼쪽에서 오른쪽으로 낮게 훑는다. 피가 칼이 지나간 쪽으로 튀어 땅을 적신다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 105, {
		Kit.Dots(TEXT("Dust"), Dust * .8f, 1., .7f).At(FVector(80., 0., 0.)).Late(.155f) });
	SetVfx(Cues, EMmoCue::SkillHit, 0, 105, {
		Kit.Streak(Blood, 8.5, .17, .26f),
		Kit.Streak(FLinearColor(3.f, .2f, .6f), 5., .24, .28f).Late(.06f),
		// 다리를 베었으므로 섬광과 핏줄기도 무릎 높이에서 터진다. 가슴에서 터지면 이름표 위로 솟아 무엇을 베었는지 읽히지 않는다.
		Kit.Flash(Blood * 1.3f, 1.9, .20f).At(FVector(0., 0., -52.)),
		// 벤 끝으로 달아오른 핏방울이 줄지어 뿌려진다. 초승달이 진 뒤에도 0.4초를 이어 준다.
		// 칼을 따라가게 두면 칼이 멈춘 먼 쪽 허공에서 솟는다. 벤 방향만 빌리고 자리는 벤 다리에 둔다. 칼의 축은 옆으로 벨 때 +Z가 아래다.
		Kit.Dots(TEXT("Spray"), Blood * 1.2f, .85, .5f).At(FVector(0., 0., 48.)).Swing().Impact(true),
		// 기사를 가운데 두고 다리 높이에 눕힌 초승달이 왼쪽에서 오른쪽으로 대상의 다리를 가른다. 칼의 면에 세우면 화면에 C자로 서서 대상을 비켜 간다.
		Kit.Slash(Blood * 1.7f, 4.6, 6., .46f).Mirror().At(FVector(-190., 0., -46.)),
		Kit.Slash(Star, 4.1, 6., .20f).Mirror().At(FVector(-180., 0., -44.)),
		Kit.Ground(TEXT("Splatter"), Blood, 5.8, 6., 2.4f).At(FVector(90., 0., -94.)).Fade(0.f, .7f).Late(.05f).Swing(),
		Kit.Layer(TEXT("Strands"), TEXT("Crown"), Blood * 2.2f, .8f, FVector(1.2, 1.2, .5), FVector(1.2, 1.2, .5)).At(FVector(0., 0., 56.)).Swing().Impact(true),
		Kit.Dots(TEXT("Gore"), Blood, 1.3, .8f).At(FVector(0., 0., 44.)).Swing().Impact(true),
		// 핏빛 안개가 벤 자리에 배어 1초쯤 남는다.
		Kit.Dots(TEXT("Miasma"), Blood * .55f, .7, .7f).Late(.04f) }, Blood, 17.f, 4.5f, .45f, 0.f, 5.f);

	// 106 분노: 웅크리는 동안 불씨를 빨아들였다가 두 팔을 벌리는 0.28초에 터뜨린다. 포효하는 동안 땅이 세 번 쓸린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 106, {
		Kit.Dots(TEXT("Gather"), Crimson, 1.4, .28f).At(FVector(0., 0., -10.)),
		Kit.Ground(TEXT("Draw"), Crimson, 5.4, 4.6, .31f).Fade(.08f, .08f),
		// 포효하는 사자의 머리가 등 뒤에서 타오르고, 들판이 붉게 물든다.
		// 번쩍이는 빛은 사자의 뒤에서 갈기로 뻗는다. 흰 심이 얼굴에 겹치면 생김새가 타서 보이지 않는다.
		Kit.Backdrop(Kit.Strands(TEXT("Roar"), Fire * 1.3f, 1.6, .62f)).Late(.27f),
		Kit.Form(TEXT("Lion"), Fire * .9f, 1.6, 1.25f).Late(.27f),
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
	// 초록 빛은 풀밭을 형광색으로 물들인다. 땅은 옅은 빛으로만 비춘다.
	const FLinearColor Dusk(2.6f, 3.3f, 3.4f);
	// 살이 활을 떠나는 순간: 흰 심과 앞으로 뻗는 선 하나.
	const auto Loose = [&](const FLinearColor& Color, double Size, float Delay)
	{
		return TArray<FVfx>{ Kit.Lance(Color, 4.4 * Size, .075, .24f).At(Bow + FVector(60. * Size, 0., 0.)).Late(Delay), Kit.Flare(Color, 1.45 * Size, .16f).At(Bow).Late(Delay),
			// 가까이서 쏴도 대상을 지나쳐 뻗지 않는 길이로 둔다. 그 앞은 화살이 스스로 그린다.
			Kit.Gash(Color, .8 * Size, 0., .18f).Turn(0., 90., 0.).At(Bow + FVector(60. * Size, 0., 0.)).Late(Delay),
			Kit.Dots(TEXT("Spray"), Color, .8 * Size, .35f).At(Bow).Late(Delay) };
	};
	const auto Join = [](TArray<FVfx> A, const TArray<FVfx>& B) { A.Append(B); return A; };

	SetVfx(Cues, EMmoCue::Hit, Player, UMmoEntityVisuals::ArcherKey(), Blow(Kit, EBlow::Pierce, Jade, Leaf, 1.), Dusk, 7.f, 4.5f, .15f);
	SetVfx(Cues, EMmoCue::Projectile, Player, UMmoEntityVisuals::ArcherKey(), {
		// 살은 마법의 탄보다 가늘고 길다.
		Kit.Layer(TEXT("Strands"), TEXT("Comet"), Jade, 1.f, FVector(1.5, .7, .7), FVector(1.5, .7, .7)) });

	// 시위를 당기는 동안 살촉으로 감겨 드는 바람. 제 색이 따로 있는 화살은 그 색으로 모인다.
	for (const TTuple<int32, int32, FLinearColor>& Tip : { MakeTuple(Player, UMmoEntityVisuals::ArcherKey(), Jade), MakeTuple(0, 302, Leaf), MakeTuple(0, 306, Moon) })
	{
		const FLinearColor& Hue = Tip.Get<2>();
		SetVfx(Cues, EMmoCue::SpellFocus, Tip.Get<0>(), Tip.Get<1>(), {
			Kit.Dots(TEXT("Gather"), Hue, .42, .05f).Fade(.08f, .1f).Hold(),
			Kit.Swell(Hue, .55),
			Kit.Layer(TEXT("Flares"), TEXT("Orb"), Hue, .05f, FVector(.12), FVector(.52)).Fade(.08f, .1f).Hold() });
	}

	// 301 바람살: 바람이 활로 감겨 들었다가 살과 함께 터져 나간다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 301, Join({
		Kit.Dots(TEXT("Gather"), Jade, .8, .3f).At(Bow),
		Kit.Strands(TEXT("Vortex"), Jade, .7, .32f),
		Kit.Strands(TEXT("Gale"), Jade, .62, .42f).At(Bow).Late(.3f) }, Loose(Jade, 1., .3f)), Dusk, 6.f, 6.f, .45f, .3f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 301, {
		// 바람의 고깔이 몸을 뚫고 등 뒤로 벌어진다. 결은 제 자리에서 4 m 뒤까지 끌리므로 앞으로 내야 가까이서 쏴도 궁수에게 닿지 않는다.
		Kit.Strands(TEXT("Gale"), Jade * 1.6f, .95, .62f).At(FVector(230., 0., 0.)).Impact(true),
		Kit.Strands(TEXT("Gale"), Jade * 1.3f, .62, .5f).Turn(0., 0., 120.).At(FVector(170., 0., 0.)).Late(.08f).Impact(true),
		Kit.Glow(Jade, 6., .30f),
		Kit.Gash(Jade * 1.3f, 2.2, 0., .20f).Turn(0., 90., 0.).At(FVector(90., 0., 0.)),
		// 바람의 칼날 셋이 엇갈려 몸을 가르고 차례로 빠져나간다.
		Kit.Slash(Jade * 1.6f, 2.3, 24., .22f).At(FVector(-90., 0., 0.), FVector(-20., 0., 0.)),
		Kit.Slash(Jade * 1.6f, 2.7, -52., .24f).At(FVector(-40., 0., 0.), FVector(90., 0., 0.)).Late(.05f),
		Kit.Slash(Jade * 1.5f, 3.1, 82., .26f).At(FVector(30., 0., 0.), FVector(210., 0., 0.)).Late(.10f),
		// 바람이 빠져나간 등 뒤까지 푸른 빛이 끌려간다.
		Kit.Lance(Jade, 8.5, .2, .3f).At(FVector(60., 0., 0.), FVector(260., 0., 0.)).Late(.04f),
		Kit.Flare(Jade, 3.4, .22f),
		Kit.Dots(TEXT("Burst"), Jade, 1.1, .42f),
		Kit.Dots(TEXT("Leaf"), Leaf * .35f, 1.3, 1.1f) }, Dusk, 9.f, 6.f, .6f, 0.f, 2.f);

	// 302 덩굴 올가미: 꿇은 무릎 아래로 숲의 빛이 모이고, 맞은 자리에서 덩굴이 땅을 뚫고 감긴다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 302, Join({
		// 땅의 빛이 세면 활의 빛과 겹쳐 초록 안개 두 덩이로 보인다. 땅은 어렴풋이, 활에 모이는 획을 앞세운다.
		Kit.Ground(TEXT("Draw"), Leaf * .4f, 3., 2.6, .32f).Fade(.06f, .1f),
		Kit.Dots(TEXT("Gather"), Leaf, 1., .3f).At(Bow),
		// 덩굴을 세우면 꿇어앉은 궁수가 통째로 가려진다. 뿌리만 발밑으로 뻗는다.
		Kit.Ground(TEXT("Root"), Leaf, 2.6, 3.4, .75f).Fade(.04f, .3f) }, Loose(Leaf, .9, .3f)), Dusk, 5.f, 6.f, .25f, .29f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 302, {
		// 뿌리가 땅에 퍼지고 덩굴이 몸을 가둔다.
		Kit.Ground(TEXT("Root"), Leaf, 6.4, 6.6, 1.8f).Fade(0.f, .2f),
		Kit.Strands(TEXT("Vine"), Leaf, 1.15, 1.6f).Fade(.02f, .4f),
		Kit.Strands(TEXT("Vine"), Leaf * .7f, .85, 1.45f).Turn(0., 130., 0.).Late(.12f).Fade(.02f, .4f),
		// 숲의 빛이 덩굴 사이로 비단처럼 접히며 한 번 피어올랐다 걷힌다. 오래 두면 덩굴을 가려 초록 불로 보인다.
		Kit.Strands(TEXT("Wisp"), Leaf * .9f, .85, .5f),
		Kit.Glow(Leaf, 4.8, .28f),
		Kit.Flare(Leaf, 3., .22f),
		Kit.Flood(Leaf * .7f, 6., .9f),
		Kit.Dots(TEXT("Shard"), Dust * .7f, 1., .8f),
		Kit.Dots(TEXT("Leaf"), Leaf * .35f, 1.1, 1.1f).Late(.12f),
		Kit.Dots(TEXT("Dust"), Dust * .6f, 1.2, .9f) }, Dusk, 8.f, 6.f, .8f, 0.f, 4.f);

	// 303 매의 눈: 눈썹에 댄 손에서 빛이 번지고, 두 팔을 펼치는 0.2초부터 등에서 바람의 날개가 열린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 303, {
		// 눈가에서만 번뜩인다. 얼굴을 덮지 않는다.
		Kit.Flare(Jade, .9, .2f).At(FVector(25., 0., 72.)).Late(.06f),
		Kit.Glow(Jade, 1.5, .22f).Impact(false).At(FVector(25., 0., 72.)).Late(.06f),
		// 날개를 편 매가 등 뒤에서 솟고, 그 깃이 천천히 내려앉는다.
		Kit.Form(TEXT("Hawk"), Jade, 1.5, 1.25f).Late(.18f),
		Kit.Dots(TEXT("Feather"), Jade, 1.1, 2.1f).Fade(0.f, .3f).Late(.24f),
		Kit.Dots(TEXT("Dust"), Dust, 1.4, .9f).Late(.2f) }, Dusk, 9.f, 8.f, 1.1f, .18f);

	// 304 화살비: 하늘로 쏘아 올린 빛이 흩어져 빗발로 꽂힌다. 판정은 반지름 4 m다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 304, {
		// 0.25초에 놓는다. 빛은 하늘로 사라지고 비는 한 박자 뒤에 온다.
		Kit.Dots(TEXT("Gather"), Dawn, .9, .25f).At(FVector(20., 0., 80.)),
		Kit.Glow(Dawn, 5.2, .26f).Impact(false).At(FVector(30., 0., 90.)).Late(.25f),
		Kit.Flare(Dawn, 1.7, .2f).At(FVector(30., 0., 90.)).Late(.25f),
		Kit.Gash(Dawn, 2.4, 0., .22f).Turn(0., 90., 74.).At(FVector(80., 0., 290.)).Late(.25f),
		Kit.Strands(TEXT("Beam"), Dawn, .9, .4f).Turn(74., 0., 0.).At(FVector(25., 0., 80.)).Late(.25f) }, Star, 13.f, 6.f, .25f, .24f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 304, {
		// 이 줄은 첫 화살이 박히기 0.3초 앞에 시작한다(MmoStrikes::Lead). 땅에 그늘이 먼저 지고, 화살이 세 번에 나눠 쏟아져 박힌 채 남는다.
		Kit.Ground(TEXT("Shade"), Jade, 9.2, 9., 1.1f).Fade(0.f, .1f),
		Kit.Dots(TEXT("Rain"), Dawn * .85f, 1., 1.8f).Fade(0.f, .1f).Late(.15f),
		// 세 번의 빗발마다 땅의 빛이 한 번씩 뛴다. 가운데에 공을 두지 않고, 화살이 박힌 자리마다 튄다.
		Kit.Flood(Amber * .8f, 9., .5f).Late(.3f),
		Kit.Flood(Star * .8f, 9., .5f).Late(.58f),
		Kit.Flood(Amber, 9.5, .8f).Late(.86f),
		Kit.Dots(TEXT("Splash"), Dawn * 2.f, 1., 1.8f).Fade(0.f, .1f).Late(.15f),
		Kit.Dots(TEXT("Stuck"), Dawn, 1., 1.8f).Fade(0.f, .05f).Late(.15f),
		Kit.Dots(TEXT("Shard"), Dust * .7f, 1.5, .9f).Late(.3f),
		Kit.Dots(TEXT("Shard"), Dust * .7f, 1.4, .8f).Turn(0., 80., 0.).Late(.58f),
		Kit.Dots(TEXT("Dust"), Dust * .8f, 1.8, 1.f).Late(.32f) }, Dusk, 10.f, 10.f, 1.2f, .3f, 6.f);

	// 305 고요의 화살: 흔들림 없는 보랏빛 달. 맞은 자리의 소리와 빛이 한 점으로 빨려 들었다가 얇은 막으로 풀린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 305, Join({
		Kit.Ground(TEXT("Draw"), Moon, 4.2, 3.6, .32f).Fade(.12f, .1f),
		Kit.Dots(TEXT("Gather"), Moon, 1., .3f).At(Bow),
		Kit.Strands(TEXT("Beam"), Moon, .7, .36f).At(Bow).Late(.29f) }, Loose(Moon, 1.1, .3f)), Moon, 12.f, 6.f, .25f, .29f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 305, {
		// 둘레의 빛이 꺼지고 초승달만 남는다. 모두 멎었다가 가는 결 하나로 풀린다.
		Kit.Ground(TEXT("Hush"), Moon, 8., 8., 1.5f).Fade(0.f, .1f),
		Kit.Glow(Moon, 5.6, .28f),
		Kit.Flare(Moon, 3.1, .22f),
		Kit.Gash(Moon * 1.8f, 2.2, 0., .22f).Turn(0., 90., 0.).At(FVector(60., 0., 0.)),
		Kit.Form(TEXT("Moon"), Moon, 1.35, .9f).Late(.05f),
		Kit.Dots(TEXT("Gather"), Moon, 1.5, .4f).Late(.04f),
		Kit.Dots(TEXT("Rise"), Moon, .9, 1.f).Late(.55f) }, Moon, 16.f, 6.f, .5f, 0.f, 3.f);

	// 306 별빛 관통: 별빛이 살촉에 모였다가 한 줄기로 꿰뚫는다. 이 줄은 가슴이 아니라 화살촉에 놓인다(발은 원점에서 −121 cm).
	SetVfx(Cues, EMmoCue::SkillCast, 0, 306, {
		// 상아색 둘을 겹치면 한가운데가 잿빛 솜뭉치로 뭉친다. 보랏빛이 모이고 별빛은 그 사이의 가는 실로만 섞인다.
		Kit.Dots(TEXT("Gather"), Moon, 1.6, .3f),
		Kit.Dots(TEXT("Gather"), Star * .4f, .9, .3f).Turn(0., 60., 0.),
		// 쏘는 자리와 살의 길은 보랏빛, 맞는 자리는 불빛이다. 두 색이 갈려야 어디에 맞았는지 읽힌다.
		Kit.Lance(Moon * .6f, 7., .15, .34f).At(FVector(260., 0., 0.), FVector(420., 0., 0.)).Late(.30f),
		Kit.Flare(Star, 2.8, .22f).Late(.29f),
		Kit.Form(TEXT("Arrow"), Moon, 1.35, .62f).Late(.29f),
		Kit.Strands(TEXT("Beam"), Sky, 1.1, .42f).Late(.29f),
		// 빛줄기가 꺼진 자리에 보랏빛 연기 굴이 0.8초 남는다.
		Kit.Strands(TEXT("Tunnel"), FLinearColor(2.6f, 2.1f, 6.2f), 1., .85f).Late(.31f),
		Kit.Dots(TEXT("Stardust"), Star, 1.1, 1.5f).At(FVector(330., 0., 0.)).Late(.31f) }, Dusk, 6.f, 7.f, .5f, .28f, 5.f);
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
		Kit.Dots(TEXT("Spray"), Sky, 1.6, .5f).Late(.10f) }, Dusk, 10.f, 8.f, .9f, 0.f, 9.f);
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
			Kit.Dots(TEXT("Gather"), Color, .38 * Size, .05f).Fade(.08f, .1f).Hold(),
			// 둘레의 부드러운 빛이 크면 심이 묻혀 보랏빛 솜뭉치가 된다.
			Kit.Swell(Color, 1.05 * Size),
			Kit.Layer(TEXT("Flares"), TEXT("Orb"), Color, .05f, FVector(.2), FVector(1. * Size)).Fade(.08f, .1f).Hold(),
			Kit.Strands(TEXT("Lightning"), Color, .24 * Size, .05f).Fade(.2f, .1f).Hold() });
	};
	Focus(Player, UMmoEntityVisuals::MageKey(), Arcane, .8);
	Focus(0, 202, Fire, 1.25);
	Focus(0, 203, Life, 1.);
	Focus(0, 205, Fire, 1.6);
	Focus(0, 206, Spirit, 1.2);
	// 꽃비의 망령과 수렁의 예언자도 같은 결의 탄을 쏜다. 누가 쏘았는지는 색으로 갈린다.
	for (int32 Caster : { 22, 23 })
	{
		const int32 Monster = UMmoEntityVisuals::MonsterKind();
		Focus(Monster, Caster, BlowTint(Caster), .7);
		SetVfx(Cues, EMmoCue::Projectile, Monster, Caster, {
			Kit.Layer(TEXT("Strands"), TEXT("Comet"), BlowTint(Caster), 1.f, FVector(1.), FVector(1.)) });
	}

	// 201 마력탄: 지팡이로 마력을 끌어 모았다가 창처럼 내지르는 0.3초에 쏘아 낸다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 201, {
		Kit.Dots(TEXT("Gather"), Arcane, 1., .3f).At(FVector(120., 0., 15.)),
		Kit.Lance(Arcane, 7.5, .42, .36f).At(FVector(120., 0., 15.), FVector(260., 0., 15.)).Late(.29f),
		Kit.Flash(Arcane, 2.2, .26f, TEXT("Swirl")).At(FVector(140., 0., 15.)).Late(.29f),
		// 마력이 창의 모양으로 뻗어 나간다.
		Kit.Form(TEXT("Lance"), Arcane, 1.15, .5f).At(FVector(150., 0., 15.)).Late(.29f),
		Kit.Dots(TEXT("Spray"), Arcane, 1., .42f).At(FVector(130., 0., 15.)).Late(.29f) }, Arcane, 16.f, 6.f, .5f, .29f, 2.f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 201, {
		// 창이 꽂힌 자리에 검은 구멍이 열려 빛을 삼키고, 0.3초 뒤에 터진다.
		Kit.Form(TEXT("Lance"), Arcane, .9, .3f).At(FVector(40., 0., 0.)),
		Kit.Flash(Arcane, 2.5, .62f, TEXT("Void")).Impact(true),
		Kit.Dots(TEXT("Gather"), Arcane, 1., .30f),
		// 삼킨 빛을 한꺼번에 토한다.
		Kit.Glow(Arcane, 7., .24f).Late(.31f),
		Kit.Strands(TEXT("Lightning"), Arcane * 1.8f, 1.5, .44f).Late(.31f),
		Kit.Dots(TEXT("Burst"), Moon, 1.1, .5f).Late(.31f),
		// 터진 땅에 남아 보랏빛으로 식는 그을음.
		Kit.Ground(TEXT("Scorch"), Arcane, 3., 3.4, 1.7f).Late(.31f).Fade(.02f, .5f),
		// 번개보다 오래 남으면 풀밭에 칠한 얼룩으로 보인다.
		Kit.Dots(TEXT("Miasma"), Arcane, 1.15, .62f).Late(.33f) }, Arcane, 22.f, 7.f, .5f, .30f, 5.f);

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
		// 녹은 땅이 까만 껍질을 쓰며 식는다.
		Kit.Ground(TEXT("Crater"), Fire, 8.4, 8.4, 2.4f).Fade(0.f, .6f),
		Kit.Dots(TEXT("Shard"), Dust * 1.1f, 2.2, 1.1f),
		// 터지는 순간의 힘은 사방으로 곧게 튀는 불티가 만든다.
		Kit.Dots(TEXT("Burst"), Blaze, 1.7, .55f),
		Kit.Dots(TEXT("Flame"), Fire, 2., 1.5f),
		Kit.Dots(TEXT("Ember"), Fire, 2.3, 2.f).Late(.1f),
		// 먼지는 맞은 몸의 뒤에서 인다. 앞에 두면 검은 연기가 대상을 가린다.
		Kit.Backdrop(Kit.Dots(TEXT("Dust"), FLinearColor(.22f, .13f, .10f), 2., 1.f)).At(FVector(0., 0., -50.)).Fade(0.f, .5f) }, Fire, 40.f, 13.f, 1.6f, 0.f, 26.f);

	// 203 치유: 가슴에 모은 손에서 빛이 돋고, 대상의 몸을 따뜻한 빛 올이 감아 오른다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 203, {
		Kit.Ground(TEXT("Draw"), Life, 4., 3.4, .4f).Fade(.06f, .1f).Hold(),
		Kit.Dots(TEXT("Rise"), Life, .95, .4f).Hold() }, Life, 8.f, 5.f, .6f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 203, { Kit.Flare(Life, 1.8, .24f).At(FVector(50., 0., 20.)) }, Life, 8.f, 4.f, .25f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 203, {
		// 흰 금빛 기둥이 온몸을 감싸고, 식으며 옥빛 기둥이 이어받는다. 백합이 등 뒤에서 피어난다.
		// 빛기둥과 백합은 자리가 같아 앞뒤가 장면마다 뒤바뀐다. 주인공인 백합이 늘 앞에 오게 한다.
		// 약하면 갈색 막대로 가라앉으므로 세게 켜고 짧게 끝낸다.
		Kit.Backdrop(Kit.Strands(TEXT("Grace"), Dawn * 1.6f, 1., .6f)).Fade(0.f, .2f),
		Kit.Backdrop(Kit.Strands(TEXT("Grace"), Life, 1.15, 1.25f)).Turn(0., 40., 0.).Late(.22f).Fade(.1f, .3f),
		Kit.Form(TEXT("Lily"), FLinearColor(2.5f, 6.f, 2.9f), 1.35, 1.3f).Late(.12f),
		Kit.Flood(Life, 5.6, 1.4f).Late(.10f),
		Kit.Glow(Star, 5., .4f).Impact(false),
		Kit.Halo(Life, 2.8, .30f),
		Kit.Dots(TEXT("Rise"), Star, .8, 1.5f).Late(.10f) }, Life, 12.f, 7.f, 1.3f);

	// 204 냉기: 땅을 찍는 0.3초에 얼음 가시가 반지름 5 m로 한 번에 솟고, 0.75초를 멈췄다가 한꺼번에 깨진다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 204, {
		Kit.Ground(TEXT("Draw"), Ice, 5., 4.2, .3f).Fade(.08f, .08f),
		Kit.Dots(TEXT("Gather"), Ice, 1.2, .3f).At(FVector(25., 20., 70.)),
		Kit.Dots(TEXT("Dust"), FLinearColor(.55f, .75f, .95f), 1.2, .45f) }, Ice, 9.f, 6.f, .6f);
	const FLinearColor Mist(.75f, .95f, 1.15f), Snow(1.9f, 2.1f, 2.3f);
	constexpr float Break = .75f;
	SetVfx(Cues, EMmoCue::SkillHit, 0, 204, {
		Kit.Layer(TEXT("Crystals"), TEXT("Ice"), Snow, 1.3f, FVector(10.), FVector(10.)).At(FVector(0., 0., -100.)).Fade(0.f, 0.f),
		Kit.Ground(TEXT("Frost"), Snow, 10.6, 10.8, 1.9f).Fade(0.f, .7f),
		// 솟을 때 희푸르게 번쩍이고, 깨질 때 한 번 더 터진다.
		Kit.Glow(Ice * .4f, 15., .34f).Impact(false),
		Kit.Glow(Ice, 18., .36f).Impact(false).Late(Break),
		Kit.Dots(TEXT("Dust"), Mist, 2.2, .7f),
		// 밑동에 낮게 깔린 서리가 가시를 땅에 붙인다.
		Kit.Dots(TEXT("Rime"), Mist * .6f, 1.7, 1.1f).At(FVector(0., 0., -52.)).Late(.05f),
		Kit.Ground(TEXT("Shock"), Ice, 11., 12.6, .4f).Late(Break),
		Kit.Dots(TEXT("Crumb"), Ice, 1., 1.7f).Late(Break),
		Kit.Dots(TEXT("Burst"), Ice, 2.6, .34f).At(FVector(0., 0., -40.)).Late(Break).Impact(false),
		// 연기는 옅게 걷히고, 반짝이는 얼음 가루가 끝까지 남는다.
		Kit.Dots(TEXT("Rime"), Mist * .8f, 1.5, .7f).Late(Break),
		Kit.Dots(TEXT("Glitter"), Ice * 1.6f, 1.2, 1.7f).Late(Break) }, Ice, 16.f, 12.f, 1.5f, 0.f, 12.f);

	// 205 화염구: 시전하는 동안 불이 몰려들고, 던진 불덩이가 대상에게서 부풀어 터진다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 205, {
		Kit.Ground(TEXT("Vein"), Fire, 5.6, 5.6, .8f).Fade(0.f, .12f).Hold(),
		Kit.Dots(TEXT("Gather"), Fire, 1.7, .8f).At(FVector(0., 0., 20.)).Hold(),
		Kit.Dots(TEXT("Kindle"), Fire, .9, .8f).Fade(.15f, .15f).Hold(),
		Kit.Strands(TEXT("Vortex"), Fire, .8, .8f).Fade(.2f, .15f).Hold() }, Fire, 13.f, 7.f, 1.f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 205, {
		// 불덩이는 이때 지팡이를 떠나 0.2초를 날아간다(EMmoCue::Projectile의 205).
		Kit.Glow(Fire, 4.4, .3f).Impact(false).At(FVector(90., 0., 30.)),
		Kit.Flare(Fire, 3., .24f).At(FVector(90., 0., 30.)),
		Kit.Dots(TEXT("Spray"), Fire, 1.4, .45f).At(FVector(90., 0., 25.)) }, Fire, 15.f, 6.f, .24f, 0.f, 3.f);
	SetVfx(Cues, EMmoCue::Projectile, 0, 205, {
		Kit.Layer(TEXT("Strands"), TEXT("Comet"), Fire, 1.f, FVector(3.), FVector(3.)) });
	// 놓는 소리는 위의 줄이 낸다.
	RowOf(Cues, EMmoCue::Projectile, 0, 205)->Sound.Reset();
	SetVfx(Cues, EMmoCue::SkillHit, 0, 205, {
		// 불덩이가 터지고, 옆에서 한 번 더 되터진 뒤 땅이 탄다.
		Kit.Blast(Fire, .8, 4.4, .66f).At(FVector(0., 0., -40.), FVector(0., 0., -110.)),
		Kit.Blast(Fire * .55f, .5, 2.6, .55f).At(FVector(70., -85., 0.), FVector(70., -85., -60.)).Late(.13f),
		// 둥근 섬광은 닿는 순간뿐이고, 바로 땅에서 솟은 불길이 이어받는다. 갈래 사이로 대상이 보인다.
		Kit.Glow(Fire, 11., .12f),
		Kit.Strands(TEXT("Pyre"), Fire * 1.15f, 1.15, 1.05f).Late(.04f),
		Kit.Flare(Fire, 4.4, .26f),
		Kit.Flood(Fire, 9., 1.3f),
		Kit.Ground(TEXT("Scorch"), Fire, 5.4, 6., 2.2f).Fade(.02f, .5f),
		Kit.Dots(TEXT("Flame"), Fire, 1.7, 1.4f),
		Kit.Dots(TEXT("Ember"), Fire, 1.9, 1.9f).Late(.12f),
		Kit.Dots(TEXT("Dust"), FLinearColor(.34f, .24f, .2f), 1.4, 1.1f) }, Fire, 36.f, 11.f, 1.4f, 0.f, 17.f);

	// 206 정령 소환: 물빛이 무릎 앞으로 휘감겨 들다가, 일어서며 팔을 벌릴 때 하늘로 솟구친다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 206, {
		Kit.Ground(TEXT("Eddy"), Spirit, 5.8, 5.8, 1.f).Fade(0.f, .12f).Hold(),
		Kit.Dots(TEXT("Rise"), Spirit, .9, 1.f).Hold(),
		Kit.Strands(TEXT("Vortex"), Spirit, .95, 1.f).Fade(.2f, .15f).Hold() }, SpiritGlow, 8.f, 6.f, 1.2f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 206, {
		// 물이 땅에서 솟구쳐 머리 위에서 꺾여 쏟아진다.
		Kit.Strands(TEXT("Fountain"), Spirit * 3.f, 1.4, 1.5f).Fade(0.f, .2f),
		Kit.Strands(TEXT("Fountain"), Moon * 2.2f, 1., 1.3f).Turn(0., 50., 0.).Late(.12f).Fade(0.f, .2f),
		Kit.Pillar(Spirit, 2.4, 7., .9f),
		Kit.Halo(Spirit, 3.8, .30f).At(FVector(0., 0., 40.)),
		// 솟는 순간 빛 알갱이가 땅의 길을 따라 사방으로 흘러 나간다.
		Kit.Strands(TEXT("Runnel"), Spirit * 1.8f, 1., 1.3f),
		Kit.Dots(TEXT("Rise"), Spirit, .95, 1.5f) }, SpiritGlow, 18.f, 9.f, 1.3f, 0.f, 8.f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 206, {});
}

bool RefinePlayerVfx(UMmoCues& Cues)
{
	FVfxKit Kit;
	UTexture2D* Noise = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Effects/Textures/noise.noise"));
	if (!Kit.Build())
	{
		return false;
	}
	UTexture2D* Streaks = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Effects/Textures/streaks.streaks"));
	// 화살비: 세 번에 나눠 사선으로 꽂히는 빛 110줄, 같은 번호의 자리에서 튀는 물결, 그 자리에 박혀 남는 화살. 세 재질이 같은 난수로 자리와 때를 맞춘다.
	// T는 층(1.8초)의 시각이고 L은 줄마다 떨어지기 시작하는 때다. 0.15초를 떨어진다.
	const FString Volley = TEXT("float T = t*1.8, L = floor(r.z*3.)*.28+frac(r.z*3.)*.10, a = r.x*6.2832, d = 385.*sqrt(r.y);\n");
	Kit.Surfaces.Add(TEXT("Rain"), MakeSwarm(TEXT("M_VfxRain"), false, *(Volley +
		TEXT("float y = saturate((T-L)/.15); p = float3(cos(a)*d,sin(a)*d,-94.)+float3(-150.,0.,560.)*max(1.-y+e*.44,0.);")),
		*(Volley + TEXT("float y = (T-L)/.15; w = (6.4+7.*r.w)*step(0.,y)*lerp(1.,.30,smoothstep(1.,1.25,y))*(1.-smoothstep(1.6,2.5,y)); h = w;")),
		// 심이 한 픽셀보다 가늘면 사선에서 구슬을 꿴 점선으로 끊긴다. 화면의 한 픽셀 아래로는 가늘어지지 않게 하고, 굵어진 만큼 밝기를 낮춰 같은 빛을 낸다.
		TEXT("float soft = 1.-v*v, fade = pow(1.-s,1.3)*smoothstep(0.,.14,s), px = max(fwidth(v),1e-4), fine = .34/(px*px), a_ = min(126.,fine), b_ = min(168.,fine);\n"
			"return Power*fade*(Tint*soft*.18+pow(Tint/max(Tint.r,max(Tint.g,Tint.b)),1.7)*exp2(-a_*v*v)*sqrt(a_/126.)*32.+exp2(-b_*v*v)*sqrt(b_/168.)*6.);")));
	Kit.Surfaces.Add(TEXT("Splash"), MakeSwarm(TEXT("M_VfxSplash"), false, *(Volley + TEXT("p = float3(cos(a)*d,sin(a)*d,-88.);")),
		*(Volley + TEXT("float y = saturate((T-L-.15)*5.); w = (26.+62.*sqrt(y))*step(.001,y)*step(y,.999); h = w*.60;")), *(Volley + TEXT(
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
