// 스킬마다의 조합. 시각은 동작에 맞춘다: 기사는 0.28초에 베고, 궁수는 0.5초에 놓고, 마법사는 0.56초에 내지르거나 시전이 끝날 때 터뜨린다.
// SkillCast는 동작의 시작(시전이 있으면 시전의 끝)에 시전자에게서, SkillHit는 맞는 순간 대상에서 난다. X는 시전자가 대상을 보는 쪽이다.
// 겹은 네 갈래다: 스킬의 이름이 되는 형체 하나(Form, Slash, Whirl), 땅과 풀을 물들이는 빛(Flood), 어두운 속을 가진 자락(Ink), 1.5초쯤 남는 자국(Residue).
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
		// 스킬의 빛은 한낮의 풀밭도 물들일 만큼 세다. 평타의 빛은 자주 번쩍이므로 낮게 둔다.
		const bool bSkill = Cue == EMmoCue::SkillHit || Cue == EMmoCue::SkillCast;
		Row->Light = FMmoFxLight{ Color / Color.GetMax(), Intensity * (bSkill ? 2.4f : 1.2f), Radius * (bSkill ? 1.25f : 1.f), Delay, Duration };
	}
	Row->Shake = Shake;
}

// 가장 센 성분이 세기(6이 기준)이고 나머지가 색이다. 약한 빛은 재질이 더 짙게 누르고 센 빛은 희게 태우므로(HeatRamp) 원색으로 적지 않는다.
namespace VfxColor
{
	const FLinearColor Gold(6.f, 3.1f, 1.05f);
	const FLinearColor Crimson(6.f, 1.25f, .32f);
	const FLinearColor Blood(6.f, .62f, .55f);
	const FLinearColor Azure(1.35f, 3.3f, 6.f);
	const FLinearColor Dust(.62f, .5f, .36f);
	const FLinearColor Jade(1.75f, 6.f, 4.5f);
	const FLinearColor Leaf(2.6f, 5.6f, 1.3f);
	const FLinearColor Sky(1.7f, 4.f, 6.f);
	const FLinearColor Star(6.f, 4.5f, 2.3f);
	const FLinearColor Moon(3.1f, 2.1f, 6.f);
	const FLinearColor Arcane(3.5f, 1.5f, 6.f);
	const FLinearColor Fire(6.f, 1.75f, .27f);
	const FLinearColor Ice(2.7f, 4.7f, 6.f);
	const FLinearColor Life(3.f, 6.f, 2.1f);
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
	// 초승달은 원점에서 앞으로 부푼다. 중심을 때리는 쪽으로 반지름만큼 물려야 날이 맞은 겉면을 지나고 등 뒤로 감기지 않는다.
	const auto Mark = [&](const FLinearColor& Tone, double Width, double Roll, float Duration, double From, double To)
	{
		return Kit.Slash(Tone, Width * Size, Roll, Duration).At(FVector(-44. * Width * Size, 0., From * Size), FVector(-44. * Width * Size, 0., To * Size));
	};
	switch (Kind)
	{
	case EBlow::Cut:
		// 무기는 모두 어깨 위에서 가파르게 내려온다. 흰 선이 몸을 가르고 그 끝으로 불티가 쏟아진다.
		return { Kit.Flash(Color, 1.15 * Size, .20f), Kit.Cut(Color, .95 * Size, -62., .17f), Mark(Second, 2., -62., .36f, 0., 0.),
			Kit.Dots(TEXT("Spray"), Color, .5 * Size, .34f), Kit.Dots(TEXT("Burst"), Second, .5 * Size, .36f) };
	case EBlow::Bite:
		// 위턱과 아래턱이 맞물린다. 이빨이 닿은 두 줄만 남기고 칼의 섬광은 쓰지 않는다.
		return { Kit.Flare(Color, .8 * Size, .15f), Mark(Color, 1.1, 0., .22f, 30., 5.), Mark(Color, 1., 0., .22f, -30., -5.),
			Kit.Dots(TEXT("Spray"), Second, .42 * Size, .34f) };
	case EBlow::Blunt:
		return { Kit.Flash(Color, 1.6 * Size, .28f, TEXT("Smash")), Kit.Dots(TEXT("Burst"), Color, .5 * Size, .36f),
			Kit.Dots(TEXT("Shard"), Dust, .5 * Size, .5f).At(FVector(0., 0., 30.)), Kit.Dots(TEXT("Dust"), Dust * .7f, .6 * Size, .6f).At(FVector(0., 0., 25.)) };
	case EBlow::Pierce:
		// 화살이 뚫고 지나간 흰 선과, 앞뒤로 갈라지는 불티.
		return { Kit.Flare(Color, 1.2 * Size, .20f), Kit.Gash(Color, 1.35 * Size, 0., .22f).Turn(0., 90., 0.).At(FVector(35. * Size, 0., 0.)),
			Kit.Dots(TEXT("Spray"), Color, .75 * Size, .36f), Kit.Dots(TEXT("Spray"), Second, .4 * Size, .3f).Turn(0., 180., 0.) };
	default:
		return { Kit.Flash(Color, 1.55 * Size, .30f, TEXT("Swirl")), Kit.Strands(TEXT("Lightning"), Color, .5 * Size, .2f), Kit.Dots(TEXT("Burst"), Second, .6 * Size, .42f) };
	}
}

/** 몬스터의 무기와 몸에 맞는 방식. 적지 않은 종은 들이받거나 뭉툭한 무기로 친다. */
const TPair<int32, EBlow> MonsterBlows[] = {
	{ 4, EBlow::Cut }, { 8, EBlow::Cut }, { 14, EBlow::Cut }, { 16, EBlow::Cut }, { 20, EBlow::Cut }, { 27, EBlow::Cut }, { 31, EBlow::Cut },
	{ 5, EBlow::Bite }, { 24, EBlow::Bite }, { 25, EBlow::Bite }, { 30, EBlow::Bite }, { 32, EBlow::Bite },
	{ 6, EBlow::Pierce }, { 22, EBlow::Magic }, { 23, EBlow::Magic }, { 0, EBlow::Blunt } };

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
		SetVfx(Cues, EMmoCue::Hit, Monster, Key, Blow(Kit, Kind, Fire, Crimson, 1.), Fire, 5.f, 3.f, .18f);
		if (Kind != EBlow::Magic)
		{
			RowOf(Cues, EMmoCue::Hit, Monster, Key)->Layers.Append(Chips);
		}
	}

	// 레벨 업: 금빛 줄기가 발밑에서 치솟아 머리 위에서 터지고 버들가지처럼 쏟아진다.
	SetVfx(Cues, EMmoCue::LevelUp, 0, 0, {
		Kit.Strands(TEXT("Willow"), Gold, 1.25, 2.1f),
		Kit.Pillar(Gold, 2.0, 7.5, .7f).Fade(.02f, .4f),
		Kit.Flare(Gold, 4.6, .34f).At(FVector(0., 0., 250.)).Late(.22f),
		Kit.Ground(TEXT("Shock"), Gold, 7.2, 8., .5f),
		Kit.Flood(Gold, 7.5, 1.6f).Late(.2f),
		Kit.Dots(TEXT("Ember"), Gold, 1.4, 2.2f).Late(.3f) }, Gold, 24.f, 10.f, 1.4f);
	// 부활: 하늘에서 빛이 내려오고, 접혀 있던 흰 날개가 등 뒤에서 펼쳐지며 깃털이 날린다.
	SetVfx(Cues, EMmoCue::Revive, 0, 0, {
		Kit.Strands(TEXT("Grace"), Star, 1.2, 1.9f).Fade(0.f, .4f),
		Kit.Form(TEXT("Wings"), Star, 1.35, 1.7f).Late(.25f),
		Kit.Halo(Star, 3., .4f).Late(.2f),
		Kit.Flood(Star, 6.2, 1.5f).Late(.2f),
		Kit.Dots(TEXT("Feather"), Star, 1.1, 2.f).Late(.4f) }, Star, 18.f, 8.f, 1.5f);

	// 순간이동의 도착: 허공이 세로로 찢어져 벌어졌다가 다물며 내려놓는다. 자주 쓰므로 짧다.
	SetVfx(Cues, EMmoCue::Arrive, 0, 0, {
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
		Kit.Strands(TEXT("Plume"), FLinearColor(.55f, .30f, .9f), 1.15, .85f),
		Kit.Dots(TEXT("Dust"), Dust * .35f, 1.3, .8f) });

	// 손놀림 한 번: 나무는 나뭇조각, 광맥과 모루는 불티, 풀은 잎이 튄다.
	const auto Debris = [&](int32 Kind, const TCHAR* Bits, const FLinearColor& Color, double Size, double LeafHeight)
	{
		SetVfx(Cues, EMmoCue::Work, 0, Kind, { Kit.Dots(Bits, Color, Size, .7f), Kit.Dots(TEXT("Dust"), Dust * .6f, .6, .7f),
			Kit.Dots(TEXT("Leaf"), Leaf * .45f, .8, 1.1f).At(FVector(0., 0., LeafHeight)) });
	};
	// 나무는 치는 흔들림에 머리 위에서도 잎이 떨어진다.
	Debris(1, TEXT("Shard"), FLinearColor(3.4f, 2.f, .85f), 1.25, 150.);
	Debris(3, TEXT("Leaf"), Leaf * .7f, 1.25, 20.);
	for (const int32 Kind : { 0, 2 })
	{
		SetVfx(Cues, EMmoCue::Work, 0, Kind, { Kit.Flare(Star, 1.5, .16f), Kit.Dots(TEXT("Burst"), Fire, .9, .45f), Kit.Dots(TEXT("Shard"), Dust, .7, .6f) }, Fire, 7.f, 3.5f, .2f);
	}

	// 물약: 마신 약의 물결이 몸을 감고 올라 가슴에 스민다.
	SetVfx(Cues, EMmoCue::Drink, 0, 1, { Kit.Strands(TEXT("Elixir"), Crimson, 1., .85f), Kit.Halo(Crimson, 1.3, .3f).At(FVector(0., 0., 12.)).Late(.42f) }, Crimson, 6.f, 3.5f, .6f, .1f);
	SetVfx(Cues, EMmoCue::Drink, 0, 2, { Kit.Strands(TEXT("Elixir"), Azure, 1., .85f), Kit.Halo(Azure, 1.3, .3f).At(FVector(0., 0., 12.)).Late(.42f) }, Azure, 6.f, 3.5f, .6f, .1f);

	// 쓰러짐: 소리의 갈래가 곧 몸의 갈래다. 몸이 땅에 닿을 때(0.4초) 먼지가 일고, 살은 웅덩이가 번지고, 돌과 뼈는 부서지고, 넋은 빛으로 흩어진다.
	for (const auto& [Key, Name] : MonsterDeaths)
	{
		constexpr float Land = .4f;
		const FString Body(Name + 5);
		const auto Pool = [&](const FLinearColor& Color, double Size, float Delay) { return Kit.Ground(TEXT("Pool"), Color, Size, Size * 1.04, 5.f).Fade(.05f, 1.6f).Late(Delay); };
		const FVfx Thud = Kit.Dots(TEXT("Dust"), Dust * .7f, .62, .8f).At(FVector(0., 0., -36.)).Late(Land);
		const FLinearColor Slime(.018f, .13f, .035f), Ichor(.015f, .06f, .065f);
		SetVfx(Cues, EMmoCue::Death, Monster, Key,
			Body == TEXT("Beast") || Body == TEXT("Man") ? TArray<FVfx>{ Pool(Blood * .028f, 3.6, Land), Thud }
			: Body == TEXT("Soft") ? TArray<FVfx>{ Pool(Slime, 2.6, .12f), Kit.Dots(TEXT("Spray"), FLinearColor(.9f, 3.8f, 1.3f), .5, .4f).Turn(90., 0., 0.) }
			: Body == TEXT("Shell") ? TArray<FVfx>{ Pool(Ichor, 2.8, Land), Kit.Dots(TEXT("Shard"), Dust * .5f, .8, .7f), Thud }
			: Body == TEXT("Spirit") ? TArray<FVfx>{ Kit.Flare(Spirit, 1.8, .3f), Kit.Dots(TEXT("Stardust"), Spirit, 1., 1.6f), Kit.Dots(TEXT("Ember"), Spirit, .9, 1.8f).Late(.1f) }
			: TArray<FVfx>{ Kit.Dots(TEXT("Shard"), Dust * (Body == TEXT("Bone") ? 1.9f : .8f), 1.1, .9f), Kit.Dots(TEXT("Shard"), Dust, .8, .7f).Turn(0., 70., 0.).Late(Land), Kit.Dots(TEXT("Dust"), Dust * .8f, .9, 1.1f).Late(Land) });
	}
	// 내 캐릭터가 쓰러짐: 몸이 땅에 닿으며 먼지가 일고, 창백한 빛이 몸을 떠나 오른다. 웅덩이는 얇게 누운 옷자락 위에 덧칠되므로 두지 않는다.
	SetVfx(Cues, EMmoCue::Death, UMmoEntityVisuals::PlayerKind(), 0, {
		Kit.Dots(TEXT("Dust"), Dust * .7f, .7, .8f).At(FVector(0., 0., -28.)).Late(.7f),
		Kit.Dots(TEXT("Rise"), Moon, .9, 2.2f).Late(.8f),
		Kit.Halo(Moon, 1.6, 1.1f).At(FVector(0., 0., -60.)).Late(.8f) });
	// 그림 없이 소리만 나는 때.
	for (const EMmoCue Cue : { EMmoCue::UiEquip, EMmoCue::UiCoin, EMmoCue::UiQuest, EMmoCue::UiCraft })
	{
		SetVfx(Cues, Cue, 0, 0, {});
	}

	// 골렘의 수정과 같은 빛이 갈라진 땅에서 솟고 돌과 흙먼지가 튄다. 판정 반경은 5 m다.
	Rebuild(EMmoCue::SkillHit, 0, 901, TEXT("SM_SeismicScar"), [&] { SetVfx(Cues, EMmoCue::SkillHit, 0, 901, {
		Kit.Flare(Spirit, 5.5, .34f).At(FVector(0., 0., -40.)),
		Kit.Ground(TEXT("Cracks"), Spirit, 9.6, 9.6, 1.6f).Fade(.01f, .8f),
		Kit.Ground(TEXT("Shock"), Spirit, 9.4, 10., .7f),
		Kit.Ground(TEXT("Shock"), Dust * 2.f, 6.4, 7., .55f).Late(.06f),
		Kit.Strands(TEXT("Lightning"), Spirit, 1.9, .5f).At(FVector(0., 0., -60.)),
		Kit.Dots(TEXT("Shard"), Dust, 2.1, 1.1f),
		Kit.Dots(TEXT("Burst"), Spirit, 2.2, .8f).At(FVector(0., 0., -50.)),
		Kit.Dots(TEXT("Billow"), Dust, 3.1, 1.9f),
		Kit.Dots(TEXT("Dust"), Dust * .7f, 1.7, 1.4f) }, Spirit, 24.f, 10.f, .7f, 0.f, 22.f); });
}

/** 치명타: 무기가 때리는 모양을 두 배로 키우고 불티와 충격파를 더한다. 평타의 연출을 대신하므로 소리도 평타의 것을 쓴다. 몬스터의 치명타는 맞는 내 캐릭터를 가리지 않게 작다. */
void ComposeCriticals(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	const auto Set = [&](int32 Kind, int32 Key, TArray<FVfx> Layers, const FLinearColor& Color)
	{
		Layers.Append({ Kit.Dots(TEXT("Burst"), Color, 1.4, .5f), Kit.Ground(TEXT("Shock"), Color, 4.6, 5.2, .42f) });
		// 얇은 막이 몸을 감싸며 부풀어 터진다. 내 캐릭터가 맞을 때는 작게 둔다.
		const double Swell = Kind == Player ? 3. : 2.1;
		Layers.Add(Kit.Layer(TEXT("Sphere"), TEXT("Film"), Color, .40f, FVector(Swell * .45), FVector(Swell)).Fade(0.f, .12f));
		SetVfx(Cues, EMmoCue::Critical, Kind, Key, Layers, Color, 24.f, 6.5f, .22f);
		RowOf(Cues, EMmoCue::Critical, Kind, Key)->Sound = Cues.Find(EMmoCue::Hit, Kind, Key)->Sound;
	};
	// 칼의 길을 따라 깊게 갈라진 흰 선과, 반대로 한 번 더 가르는 선으로 무게를 준다.
	TArray<FVfx> Deep = Blow(Kit, EBlow::Cut, Gold, Star, 2.1);
	Deep.Add(Kit.Cut(Star, 1.5, 38., .18f).Late(.05f));
	Set(Player, UMmoEntityVisuals::KnightKey(), Deep, Gold);
	Set(Player, UMmoEntityVisuals::ArcherKey(), Blow(Kit, EBlow::Pierce, Jade, Leaf, 1.9), Jade);
	Set(Player, UMmoEntityVisuals::MageKey(), Blow(Kit, EBlow::Magic, Arcane, Moon, 1.9), Arcane);
	Set(UMmoEntityVisuals::SummonKind(), 0, Blow(Kit, EBlow::Magic, Spirit, Spirit, 1.9), Spirit);
	Set(0, 0, Blow(Kit, EBlow::Blunt, Fire, Crimson, 1.3), Fire);
	for (const auto& [Key, Kind] : MonsterBlows)
	{
		Set(UMmoEntityVisuals::MonsterKind(), Key, Blow(Kit, Kind, Fire, Crimson, 1.3), Fire);
	}
}

void ComposeKnight(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Player = UMmoEntityVisuals::PlayerKind();

	SetVfx(Cues, EMmoCue::Hit, Player, UMmoEntityVisuals::KnightKey(), {
		// 흰 선이 맞은 겉면을 가르고, 칼이 끈 결이 그 길을 따라 풀린다.
		Kit.Flash(Gold, 1.3, .20f),
		Kit.Cut(Star, 1.35, -62., .20f),
		Kit.Slash(Gold, 2.6, -62., .42f).At(FVector(-112., 0., 0.)),
		Kit.Dots(TEXT("Spray"), Gold, .6, .36f),
		Kit.Dots(TEXT("Burst"), Crimson, .65, .4f) }, Gold, 15.f, 4.5f, .15f);

	// 101 베기: 오른쪽 어깨 위에서 왼쪽 아래로 54도로 내려긋는 칼의 길에 참격을 맞추고, 그 자리에서 두 번째 날을 앞으로 날린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 101, {
		Kit.Slash(Gold, 5.8, -54., .40f).At(FVector(20., 0., 10.)).Late(.135f),
		Kit.Slash(Gold, 4.2, -50., .34f).At(FVector(60., 0., 0.), FVector(420., 0., 0.)).Late(.185f),
		Kit.Dots(TEXT("Spray"), Gold, .9, .42f).At(FVector(60., 0., 0.)).Late(.19f) }, Gold, 11.f, 6.f, .5f, .14f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 101, {
		// 화면을 가르는 흰 선 하나와, 칼이 땅까지 그은 달군 홈.
		Kit.Cut(Star, 3.4, -40., .28f),
		Kit.Cut(Crimson, 2.4, 34., .24f).Late(.07f),
		Kit.Ground(TEXT("Rift"), Fire, 5.6, 5.8, 1.7f).Stretch(.34).Turn(0., 24., 0.).Fade(0.f, .5f),
		Kit.Flare(Gold, 1.7, .18f),
		Kit.Dots(TEXT("Spray"), Crimson, 1.3, .5f).Late(.05f) }, Gold, 20.f, 6.f, .6f, 0.f, 4.f);

	// 102 강타: 머리 위의 검을 곧게 내리찍는다. 빛의 날이 땅에 꽂히고 달군 틈이 갈라진다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 102, {
		Kit.Dots(TEXT("Gather"), Gold, .9, .17f).At(FVector(0., 10., 120.)),
		Kit.Slash(Gold, 5.2, -88., .36f).At(FVector(60., 0., 20.)).Late(.14f) }, Gold, 9.f, 5.f, .4f, .14f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 102, {
		Kit.Layer(TEXT("Greatsword"), TEXT("Greatsword"), Gold, .7f, FVector(1.), FVector(1.)).At(FVector(0., 0., -94.)).Fade(0.f, 0.f),
		Kit.Flash(Gold, 2.6, .22f, TEXT("Smash")).Impact(true),
		Kit.Ground(TEXT("Shock"), Gold, 7.6, 8.4, .45f),
		Kit.Strands(TEXT("Upheave"), Fire, 1.5, .5f).Fade(0.f, .1f),
		Kit.Ground(TEXT("Cracks"), Crimson, 6.6, 6.6, 1.6f).Fade(.01f, .6f),
		// 갈라진 땅의 덩이가 솟았다 떨어진다.
		Kit.Dots(TEXT("Shard"), Dust * 1.5f, 1.7, .9f),
		Kit.Dots(TEXT("Shard"), Dust * 1.2f, 1.1, .8f).Turn(0., 70., 0.),
		Kit.Dots(TEXT("Dust"), Dust, 2.1, 1.2f) }, Gold, 28.f, 9.f, .9f, 0.f, 15.f);

	// 103 수호: 검을 얼굴 앞에 세우는 순간(0.2초) 푸른 막이 아래에서 위로 한 번 번쩍이고 벗겨져 올라간다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 103, {
		Kit.Ground(TEXT("Draw"), Azure, 4.6, 4., .23f).Fade(.08f, .08f),
		// 막이 몸을 두르고 방패가 앞에 선다. 막은 결을 따라 벗겨져 위로 사라진다.
		Kit.Layer(TEXT("Sphere"), TEXT("Aegis"), Azure, 1.2f, FVector(3.1, 3.1, 4.5), FVector(3.3, 3.3, 4.7)).At(FVector(0., 0., -96.)).Fade(0.f, .15f).Late(.2f),
		Kit.Form(TEXT("Shield"), Azure, 1.45, 1.05f).Late(.2f),
		Kit.Halo(Azure, 2.6, .24f).At(FVector(25., 0., 0.)).Late(.2f),
		Kit.Dots(TEXT("Rise"), Star, 1.1, 1.3f).Late(.23f) }, Azure, 20.f, 8.f, 1.f, .19f, 6.f);

	// 104 회오리: 높이가 다른 세 날과 바람 올이 기사와 함께 오른쪽으로 한 바퀴를 돈다. 바깥 날이 판정 반지름 4 m다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 104, {
		Kit.Strands(TEXT("Vortex"), Gold, 1.7, .75f).Late(.085f).Mirror(),
		Kit.Dots(TEXT("Dust"), Dust, 1.9, .9f).Late(.145f) });
	SetVfx(Cues, EMmoCue::SkillHit, 0, 104, {
		// 칼바람이 층층이 벌어지고, 나선의 날이 그 밖을 돈다. 바깥 날이 판정 반지름 4 m다.
		Kit.Strands(TEXT("Gyre"), Gold, 1.15, 1.05f).Mirror(),
		Kit.Strands(TEXT("Gyre"), Dust, 1.4, .95f).Turn(0., 77., 0.).Late(.06f).Mirror(),
		Kit.Layer(TEXT("Whirl"), TEXT("Whirl"), Gold, .62f, FVector(8.4), FVector(8.4)).At(FVector(0., 0., -14.)).Mirror(),
		Kit.Ground(TEXT("Shock"), Gold, 8.4, 9.2, .5f).Late(.05f),
		Kit.Dots(TEXT("Ember"), Crimson, 1.7, 1.2f).Late(.12f),
		Kit.Dots(TEXT("Dust"), Dust, 2.4, 1.f) }, Gold, 24.f, 10.f, 1.f, 0.f, 9.f);

	// 105 절단: 다리 높이를 왼쪽에서 오른쪽으로 낮게 훑는 붉은 날.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 105, {
		Kit.Slash(Blood, 6.4, 0., .42f).At(FVector(20., 0., -56.)).Late(.135f).Mirror(),
		Kit.Dots(TEXT("Dust"), Dust * .8f, 1.1, .7f).At(FVector(80., 0., 0.)).Late(.155f) }, Blood, 9.f, 6.f, .45f, .14f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 105, {
		// 피가 벤 쪽으로 흩뿌려져 땅을 적신다.
		Kit.Cut(Star, 2.1, 7., .22f).At(FVector(0., 0., -20.)).Mirror(),
		Kit.Cut(Blood, 1.7, -9., .24f).At(FVector(0., 0., -34.)).Late(.08f).Mirror(),
		Kit.Ground(TEXT("Splatter"), Blood, 6., 6.2, 2.f).At(FVector(120., 0., -94.)).Fade(0.f, .7f).Late(.05f),
		Kit.Dots(TEXT("Gore"), Blood, 1.35, .75f).At(FVector(0., 0., -20.)),
		// 핏빛 안개가 벤 자리에 배어 1초쯤 남는다.
		Kit.Dots(TEXT("Miasma"), Blood, 1., 1.1f).Late(.04f) }, Blood, 18.f, 6.f, .6f, 0.f, 5.f);

	// 106 분노: 웅크리는 동안 불씨를 빨아들였다가 두 팔을 벌리는 0.28초에 터뜨린다. 포효하는 동안 땅이 세 번 쓸린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 106, {
		Kit.Dots(TEXT("Gather"), Crimson, 1.4, .28f).At(FVector(0., 0., -10.)),
		Kit.Ground(TEXT("Draw"), Crimson, 5.4, 4.6, .31f).Fade(.08f, .08f),
		// 포효하는 사자의 머리가 등 뒤에서 타오르고, 들판이 붉게 물든다.
		Kit.Form(TEXT("Lion"), Fire, 1.6, 1.25f).Late(.27f),
		Kit.Flood(Crimson, 11., 1.6f).Late(.28f),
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
	// 살이 활을 떠나는 순간: 흰 심과 앞으로 뻗는 선 하나.
	const auto Loose = [&](const FLinearColor& Color, double Size, float Delay)
	{
		return TArray<FVfx>{ Kit.Flare(Color, 1.5 * Size, .18f).At(Bow).Late(Delay),
			Kit.Gash(Color, 1.7 * Size, 0., .18f).Turn(0., 90., 0.).At(Bow + FVector(150. * Size, 0., 0.)).Late(Delay),
			Kit.Dots(TEXT("Spray"), Color, .8 * Size, .35f).At(Bow).Late(Delay) };
	};
	const auto Join = [](TArray<FVfx> A, const TArray<FVfx>& B) { A.Append(B); return A; };

	SetVfx(Cues, EMmoCue::Hit, Player, UMmoEntityVisuals::ArcherKey(), Blow(Kit, EBlow::Pierce, Jade, Leaf, 1.), Jade, 14.f, 4.5f, .15f);
	SetVfx(Cues, EMmoCue::Projectile, Player, UMmoEntityVisuals::ArcherKey(), {
		Kit.Layer(TEXT("Strands"), TEXT("Comet"), Jade, 1.f, FVector(1.), FVector(1.)) });

	// 301 바람살: 바람이 활로 감겨 들었다가 살과 함께 터져 나간다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 301, Join({
		Kit.Dots(TEXT("Gather"), Jade, .8, .3f).At(Bow),
		Kit.Strands(TEXT("Vortex"), Jade, .7, .32f),
		Kit.Strands(TEXT("Gale"), Jade, .62, .42f).At(Bow).Late(.3f) }, Loose(Jade, 1., .3f)), Jade, 12.f, 6.f, .45f, .3f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 301, {
		// 바람의 고깔이 몸을 뚫고 등 뒤로 벌어진다.
		Kit.Strands(TEXT("Gale"), Jade * 1.6f, 1.15, .75f).Impact(true),
		Kit.Strands(TEXT("Gale"), Sky * 1.3f, .8, .6f).Turn(0., 0., 120.).Late(.10f).Impact(true),
		Kit.Gash(Jade, 2.4, 0., .22f).Turn(0., 90., 0.).At(FVector(110., 0., 0.)),
		Kit.Flare(Jade, 1.7, .20f),
		Kit.Dots(TEXT("Leaf"), Leaf * .35f, 1.3, 1.1f) }, Jade, 18.f, 6.f, .6f, 0.f, 2.f);

	// 302 덩굴 올가미: 꿇은 무릎 아래로 숲의 빛이 모이고, 맞은 자리에서 덩굴이 땅을 뚫고 감긴다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 302, Join({
		Kit.Ground(TEXT("Draw"), Leaf, 3.6, 3.2, .32f).Fade(.06f, .1f),
		Kit.Dots(TEXT("Gather"), Leaf, .9, .3f).At(FVector(70., 0., -30.)),
		Kit.Strands(TEXT("Vine"), Leaf, .7, .6f).Fade(.03f, .3f) }, Loose(Leaf, .9, .3f)), Leaf, 10.f, 6.f, .25f, .29f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 302, {
		// 뿌리가 땅에 퍼지고 덩굴이 몸을 가둔다.
		Kit.Ground(TEXT("Root"), Leaf, 6.4, 6.6, 1.8f).Fade(0.f, .2f),
		Kit.Strands(TEXT("Vine"), Leaf, 1.15, 1.6f).Fade(.02f, .4f),
		Kit.Strands(TEXT("Vine"), Leaf * .7f, .85, 1.45f).Turn(0., 130., 0.).Late(.12f).Fade(.02f, .4f),
		Kit.Flare(Leaf, 1.5, .20f),
		Kit.Dots(TEXT("Shard"), Dust * .7f, 1., .8f),
		Kit.Dots(TEXT("Leaf"), Leaf * .35f, 1.1, 1.1f).Late(.12f),
		Kit.Dots(TEXT("Dust"), Dust * .6f, 1.2, .9f) }, Leaf, 16.f, 6.f, .8f, 0.f, 4.f);

	// 303 매의 눈: 눈썹에 댄 손에서 빛이 번지고, 두 팔을 펼치는 0.2초부터 등에서 바람의 날개가 열린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 303, {
		Kit.Flare(Star, 1.2, .3f).At(FVector(25., 0., 68.)).Late(.08f),
		// 날개를 편 매가 등 뒤에서 솟고, 그 깃이 천천히 내려앉는다.
		Kit.Form(TEXT("Hawk"), Jade, 1.5, 1.25f).Late(.18f),
		Kit.Dots(TEXT("Feather"), Jade, 1.1, 2.1f).Fade(0.f, .3f).Late(.24f),
		Kit.Dots(TEXT("Dust"), Dust, 1.4, .9f).Late(.2f) }, Jade, 18.f, 8.f, 1.1f, .18f);

	// 304 화살비: 하늘로 쏘아 올린 빛이 흩어져 빗발로 꽂힌다. 판정은 반지름 4 m다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 304, {
		// 0.25초에 놓는다. 빛은 하늘로 사라지고 비는 한 박자 뒤에 온다.
		Kit.Dots(TEXT("Gather"), Star, .9, .25f).At(FVector(20., 0., 80.)),
		Kit.Flare(Star, 2., .2f).At(FVector(30., 0., 90.)).Late(.25f),
		Kit.Gash(Star, 2.4, 0., .22f).Turn(0., 90., 74.).At(FVector(80., 0., 290.)).Late(.25f),
		Kit.Strands(TEXT("Beam"), Star, .9, .4f).Turn(74., 0., 0.).At(FVector(25., 0., 80.)).Late(.25f) }, Star, 13.f, 6.f, .25f, .24f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 304, {
		// 이 줄은 첫 화살이 박히기 0.3초 앞에 시작한다(MmoStrikes::Lead). 땅에 그늘이 먼저 지고, 화살이 세 번에 나눠 쏟아져 박힌 채 남는다.
		Kit.Ground(TEXT("Shade"), Jade, 9.2, 9., 1.1f).Fade(0.f, .1f),
		Kit.Dots(TEXT("Rain"), Star, 1., 1.8f).Fade(0.f, .1f).Late(.15f),
		Kit.Dots(TEXT("Splash"), Jade, 1., 1.8f).Fade(0.f, .1f).Late(.15f),
		Kit.Dots(TEXT("Stuck"), Jade, 1., 1.8f).Fade(0.f, .05f).Late(.15f),
		Kit.Dots(TEXT("Shard"), Dust * .7f, 1.5, .9f).Late(.3f),
		Kit.Dots(TEXT("Shard"), Dust * .7f, 1.4, .8f).Turn(0., 80., 0.).Late(.58f),
		Kit.Dots(TEXT("Dust"), Dust * .8f, 2.6, 1.4f).Late(.32f) }, Jade, 20.f, 10.f, 1.2f, .3f, 6.f);

	// 305 고요의 화살: 흔들림 없는 보랏빛 달. 맞은 자리의 소리와 빛이 한 점으로 빨려 들었다가 얇은 막으로 풀린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 305, Join({
		Kit.Ground(TEXT("Draw"), Moon, 4.2, 3.6, .32f).Fade(.12f, .1f),
		Kit.Dots(TEXT("Gather"), Moon, 1., .3f).At(Bow),
		Kit.Strands(TEXT("Beam"), Moon, .7, .36f).At(Bow).Late(.29f) }, Loose(Moon, 1.1, .3f)), Moon, 12.f, 6.f, .25f, .29f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 305, {
		// 둘레의 빛이 꺼지고 초승달만 남는다. 모두 멎었다가 가는 결 하나로 풀린다.
		Kit.Ground(TEXT("Hush"), Moon, 8., 8., 1.5f).Fade(0.f, .1f),
		Kit.Flare(Moon, 1.8, .20f),
		Kit.Gash(Star, 1.9, 0., .20f).Turn(0., 90., 0.).At(FVector(60., 0., 0.)),
		Kit.Form(TEXT("Moon"), Moon, 1.35, 1.15f).Late(.05f),
		Kit.Dots(TEXT("Gather"), Moon, 1.5, .4f).Late(.04f),
		Kit.Dots(TEXT("Rise"), Moon, .9, 1.f).Late(.55f) }, Moon, 16.f, 6.f, .5f, 0.f, 3.f);

	// 306 별빛 관통: 별빛이 살촉에 모였다가 한 줄기로 꿰뚫는다. 이 줄은 가슴이 아니라 화살촉에 놓인다(발은 원점에서 −121 cm).
	SetVfx(Cues, EMmoCue::SkillCast, 0, 306, {
		Kit.Dots(TEXT("Gather"), Star, 1.5, .3f),
		Kit.Dots(TEXT("Gather"), Sky, 1., .3f).Turn(0., 60., 0.),
		Kit.Flare(Star, 2.4, .22f).Late(.29f),
		Kit.Form(TEXT("Arrow"), Star, 1.35, .62f).Late(.29f),
		Kit.Strands(TEXT("Beam"), Sky, 1.1, .42f).Late(.29f),
		// 빛줄기가 꺼진 자리에 보랏빛 연기 굴이 0.8초 남는다.
		Kit.Strands(TEXT("Tunnel"), FLinearColor(2.6f, 2.1f, 6.2f), 1., .85f).Late(.31f),
		Kit.Dots(TEXT("Stardust"), Star, 1.1, 1.5f).At(FVector(330., 0., 0.)).Late(.31f) }, Sky, 13.f, 7.f, .5f, .28f, 5.f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 306, {
		// 살 셋이 0.1초 간격으로 몸을 꿰뚫고, 지나간 길에 별가루가 걸린다.
		Kit.Form(TEXT("Arrow"), Star, 1.25, .62f),
		Kit.Flare(Star, 2.4, .20f),
		Kit.Flare(Sky, 1.9, .18f).Late(.10f),
		Kit.Flare(Star, 2.1, .20f).Late(.20f),
		Kit.Dots(TEXT("Stardust"), Star, 1.2, 1.7f).Impact(true),
		Kit.Dots(TEXT("Stardust"), Sky, 1., 1.5f).Turn(0., 0., 120.).Late(.10f).Impact(true),
		Kit.Dots(TEXT("Spray"), Sky, 1.6, .5f).Late(.10f) }, Sky, 20.f, 8.f, .9f, 0.f, 9.f);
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
			Kit.Layer(TEXT("Flares"), TEXT("Orb"), Color, .05f, FVector(.2), FVector(.85 * Size)).Fade(.08f, .1f).Hold(),
			Kit.Strands(TEXT("Lightning"), Color, .24 * Size, .05f).Fade(.2f, .1f).Hold() });
	};
	Focus(Player, UMmoEntityVisuals::MageKey(), Arcane, .8);
	Focus(0, 202, Fire, 1.25);
	Focus(0, 203, Life, 1.);
	Focus(0, 205, Fire, 1.6);
	Focus(0, 206, Spirit, 1.2);

	// 201 마력탄: 지팡이로 마력을 끌어 모았다가 창처럼 내지르는 0.3초에 쏘아 낸다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 201, {
		Kit.Dots(TEXT("Gather"), Arcane, 1., .3f).At(FVector(120., 0., 15.)),
		Kit.Flash(Arcane, 1.8, .26f, TEXT("Swirl")).At(FVector(140., 0., 15.)).Late(.29f),
		// 마력이 창의 모양으로 뻗어 나간다.
		Kit.Form(TEXT("Lance"), Arcane, 1.15, .5f).At(FVector(150., 0., 15.)).Late(.29f),
		Kit.Dots(TEXT("Spray"), Arcane, 1., .42f).At(FVector(130., 0., 15.)).Late(.29f) }, Arcane, 16.f, 6.f, .5f, .29f, 2.f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 201, {
		// 창이 꽂힌 자리에 검은 구멍이 열려 빛을 삼키고, 0.3초 뒤에 터진다.
		Kit.Form(TEXT("Lance"), Arcane, 1.1, .36f),
		Kit.Flash(Arcane, 3.1, .62f, TEXT("Void")).Impact(true),
		Kit.Dots(TEXT("Gather"), Arcane, 1.3, .30f),
		Kit.Strands(TEXT("Lightning"), Arcane, 1.15, .32f).Late(.31f),
		Kit.Dots(TEXT("Burst"), Moon, 1.3, .55f).Late(.31f),
		// 터진 땅에 남아 보랏빛으로 식는 그을음.
		Kit.Ground(TEXT("Scorch"), Arcane, 3.8, 4.3, 1.7f).Late(.31f).Fade(.02f, .5f),
		Kit.Dots(TEXT("Miasma"), Arcane, 1.15, 1.1f).Late(.33f) }, Arcane, 22.f, 7.f, .5f, .30f, 5.f);

	// 202 운석: 땅의 열이 발밑으로 끌려 들고, 끌어내린 운석이 떨어져 땅을 가른다. 판정은 반지름 4 m다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 202, {
		Kit.Ground(TEXT("Draw"), Fire, 5.4, 4.6, .6f).Fade(.06f, .1f).Hold(),
		Kit.Dots(TEXT("Rise"), Fire, 1.1, .6f).Hold(),
		Kit.Dots(TEXT("Flame"), Fire, .8, .6f).Fade(.12f, .15f).Hold() }, Fire, 11.f, 6.f, .8f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 202, {
		Kit.Ground(TEXT("Shock"), Fire, 4.6, 5.2, .42f), Kit.Flare(Fire, 2., .22f).At(FVector(40., 0., 90.)) }, Fire, 10.f, 5.f, .2f);
	SetVfx(Cues, EMmoCue::SkillApproach, 0, 202, {
		Kit.Layer(TEXT("Rock"), TEXT("Rock"), FLinearColor(5.2f, .8f, .05f), .5f, FVector(1.5), FVector(2.4)).At(FVector(-270., 0., 760.), FVector(0., 0., -50.)).Spin(260.f).Fade(.05f, .01f),
		Kit.Dots(TEXT("Tail"), Fire, 1.9, .5f).At(FVector(-270., 0., 760.), FVector(0., 0., -50.)).Fade(.05f, .01f),
		// 떨어질 자리가 달아오른다.
		Kit.Ground(TEXT("Draw"), Fire, 8.4, 7.4, .5f).Fade(.12f, .02f) });
	SetVfx(Cues, EMmoCue::SkillHit, 0, 202, {
		Kit.Blast(Fire, 1.5, 7., .7f).At(FVector(0., 0., -60.)),
		Kit.Flare(Fire, 5., .26f).At(FVector(0., 0., -20.)),
		Kit.Flood(Fire, 10.8, 1.6f),
		Kit.Ground(TEXT("Shock"), Star, 9.6, 10.6, .5f),
		// 녹은 땅이 까만 껍질을 쓰며 식는다.
		Kit.Ground(TEXT("Lava"), Fire, 8., 8., 2.3f).Fade(.01f, .6f),
		Kit.Dots(TEXT("Shard"), Dust * 1.1f, 2.2, 1.1f),
		Kit.Dots(TEXT("Flame"), Fire, 2., 1.5f),
		Kit.Dots(TEXT("Ember"), Fire, 2.3, 2.f).Late(.1f),
		Kit.Dots(TEXT("Dust"), FLinearColor(.16f, .12f, .11f), 2.6, 1.9f) }, Fire, 40.f, 13.f, 1.6f, 0.f, 26.f);

	// 203 치유: 가슴에 모은 손에서 빛이 돋고, 대상의 몸을 따뜻한 빛 올이 감아 오른다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 203, {
		Kit.Ground(TEXT("Draw"), Life, 4., 3.4, .4f).Fade(.06f, .1f).Hold(),
		Kit.Dots(TEXT("Rise"), Life, .95, .4f).Hold() }, Life, 8.f, 5.f, .6f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 203, { Kit.Flare(Life, 1.8, .24f).At(FVector(50., 0., 20.)) }, Life, 8.f, 4.f, .25f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 203, {
		// 하늘에서 빛줄기가 내려오고 백합이 등 뒤에서 피어난다.
		Kit.Strands(TEXT("Grace"), Life, 1.15, 1.7f).Fade(0.f, .3f),
		Kit.Form(TEXT("Lily"), Life, 1.35, 1.4f).Late(.12f),
		Kit.Flood(Life, 5.6, 1.4f).Late(.10f),
		Kit.Halo(Life, 2.4, .30f),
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
		Kit.Dots(TEXT("Dust"), Mist, 2.8, .9f),
		Kit.Ground(TEXT("Shock"), Ice, 11., 12.6, .4f).Late(Break),
		Kit.Dots(TEXT("Crumb"), Ice, 1., 1.7f).Late(Break),
		Kit.Dots(TEXT("Burst"), Ice, 2.6, .34f).At(FVector(0., 0., -40.)).Late(Break).Impact(false),
		Kit.Dots(TEXT("Rime"), Mist * 1.15f, 1.7, 1.f).Late(Break) }, Ice, 28.f, 12.f, 1.5f, 0.f, 12.f);

	// 205 화염구: 시전하는 동안 불이 몰려들고, 던진 불덩이가 대상에게서 부풀어 터진다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 205, {
		Kit.Ground(TEXT("Vein"), Fire, 7., 7., .8f).Fade(0.f, .12f).Hold(),
		Kit.Dots(TEXT("Gather"), Fire, 1.7, .8f).At(FVector(0., 0., 20.)).Hold(),
		Kit.Dots(TEXT("Flame"), Fire, .9, .8f).Fade(.15f, .15f).Hold(),
		Kit.Strands(TEXT("Vortex"), Fire, .8, .8f).Fade(.2f, .15f).Hold() }, Fire, 13.f, 7.f, 1.f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 205, {
		// 불덩이는 이때 지팡이를 떠나 0.2초를 날아간다(EMmoCue::Projectile의 205).
		Kit.Flare(Fire, 2.6, .24f).At(FVector(90., 0., 30.)),
		Kit.Dots(TEXT("Spray"), Fire, 1.4, .45f).At(FVector(90., 0., 25.)) }, Fire, 15.f, 6.f, .24f, 0.f, 3.f);
	SetVfx(Cues, EMmoCue::Projectile, 0, 205, {
		Kit.Layer(TEXT("Strands"), TEXT("Comet"), Fire, 1.f, FVector(3.), FVector(3.)) });
	// 놓는 소리는 위의 줄이 낸다.
	RowOf(Cues, EMmoCue::Projectile, 0, 205)->Sound.Reset();
	SetVfx(Cues, EMmoCue::SkillHit, 0, 205, {
		// 불덩이가 터지고, 옆에서 두 번 더 되터진 뒤 땅이 탄다.
		Kit.Blast(Fire, .8, 5., .66f),
		Kit.Blast(Fire, .5, 3.2, .55f).At(FVector(70., -85., 20.)).Late(.13f),
		Kit.Blast(Fire, .4, 2.7, .5f).At(FVector(40., 90., 50.)).Late(.25f),
		Kit.Flare(Fire, 3.8, .26f),
		Kit.Flood(Fire, 9., 1.3f),
		Kit.Ground(TEXT("Scorch"), Fire, 5.4, 6., 2.2f).Fade(.02f, .5f),
		Kit.Dots(TEXT("Flame"), Fire, 1.7, 1.4f),
		Kit.Dots(TEXT("Ember"), Fire, 1.9, 1.9f).Late(.12f),
		Kit.Dots(TEXT("Dust"), FLinearColor(.18f, .13f, .12f), 2., 1.6f) }, Fire, 36.f, 11.f, 1.4f, 0.f, 17.f);

	// 206 정령 소환: 물빛이 무릎 앞으로 휘감겨 들다가, 일어서며 팔을 벌릴 때 하늘로 솟구친다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 206, {
		Kit.Ground(TEXT("Vein"), Spirit, 7.4, 7.4, 1.f).Fade(0.f, .12f).Hold(),
		Kit.Dots(TEXT("Rise"), Spirit, .9, 1.f).Hold(),
		Kit.Strands(TEXT("Vortex"), Spirit, .95, 1.f).Fade(.2f, .15f).Hold() }, SpiritGlow, 8.f, 6.f, 1.2f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 206, {
		// 물이 땅에서 솟구쳐 머리 위에서 꺾여 쏟아진다.
		Kit.Strands(TEXT("Fountain"), Spirit * 1.7f, 1.4, 1.5f).Fade(0.f, .2f),
		Kit.Strands(TEXT("Fountain"), Moon * 1.4f, 1., 1.3f).Turn(0., 50., 0.).Late(.12f).Fade(0.f, .2f),
		Kit.Pillar(Spirit, 2.4, 7., .9f),
		Kit.Halo(Spirit, 3.2, .30f).At(FVector(0., 0., 40.)),
		Kit.Ground(TEXT("Shock"), Spirit, 8.6, 9.8, .6f),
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
		TEXT("float y = saturate((T-L)/.15); p = float3(cos(a)*d,sin(a)*d,-94.)+float3(-150.,0.,560.)*max(1.-y+e*.34,0.);")),
		*(Volley + TEXT("float y = (T-L)/.15; w = (4.6+4.6*r.w)*step(0.,y)*(1.-smoothstep(1.15,1.7,y)); h = w;")),
		TEXT("float thread = exp2(-14.*v*v), soft = 1.-v*v, fade = pow(1.-s,1.3)*smoothstep(0.,.04,s);\n"
			"return Power*fade*(Tint*(soft*.5+thread*.9)+thread*2.6);")));
	Kit.Surfaces.Add(TEXT("Splash"), MakeSwarm(TEXT("M_VfxSplash"), false, *(Volley + TEXT("p = float3(cos(a)*d,sin(a)*d,-88.);")),
		*(Volley + TEXT("float y = saturate((T-L-.15)*5.); w = (26.+62.*sqrt(y))*step(.001,y)*step(y,.999); h = w*.60;")), *(Volley + TEXT(
		"float y = saturate((T-L-.15)*5.); float2 q = float2(s*2.-1.,v); float D = length(q);\n"
		"float3 k = texl(float2(D*.3-y*.25+r.w,atan2(q.y,q.x)*.159155+.5),1.).rgb;\n"
		"float ray = (k.r+k.g*k.g*.6)*smoothstep(.40+.55*y,.05,D)*smoothstep(y*.5-.2,y*.5+.05,D), star = pow(saturate(1.-D),4.)*(1.-y);\n"
		"return Power*(1.-y)*(Tint*(ray*1.5+star*1.4)+star*star*3.4)*(1.-smoothstep(.85,1.,D));")), BLEND_Additive, Streaks));
	Kit.Surfaces.Add(TEXT("Stuck"), MakeSwarm(TEXT("M_VfxStuck"), false, *(Volley +
		TEXT("float y = max(T-L-.15,0.); p = float3(cos(a)*d,sin(a)*d,-96.)+(float3(-.26,(r.w-.5)*.24,.96)*74.+float3(0.,sin(y*85.),0.)*9.*exp2(-14.*y))*e;")),
		*(Volley + TEXT("w = (id < 62. ? 1. : 0.)*5.*step(L+.15,T); h = 0.;")), *(Volley + TEXT(
		"float y = max(T-L-.15,0.), x = abs(v), gone = smoothstep(1.28+.22*r.w,1.50+.22*r.w,T+.25*s), shaft = 1.-smoothstep(.13,.22,x);\n"
		"float vane = smoothstep(.62,.68,s)*(1.-smoothstep(.96,1.,s))*(1.-smoothstep(.75,.95,x+1.6*saturate(.74-s)))*(.7+.3*sin(s*170.+x*8.));\n"
		"float body = saturate(shaft+vane)*(1.-gone), hot = exp2(-7.*y)*(1.-s), burn = gone*(1.-gone)*4.;\n"
		"return Power*float4(lerp(float3(.13,.085,.05),Tint*.16,vane)*(v > 0. ? 1. : .55)*body+Tint*saturate(shaft+vane)*(hot*.55+burn*.30),body*.96);")), BLEND_AlphaComposite));
	Kit.Surfaces.Add(TEXT("Rock"), MakeStreakMaterial(TEXT("M_VfxRock"), TEXT(
		"float3 N = normalize(Parameters.TangentToWorld[2]);\n"
		"float2 a = UV*.55;\n"
		"float n = Texture2DSample(Noise,NoiseSampler,a).r, m = Texture2DSample(Noise,NoiseSampler,a*2.6+.31).g, k = Texture2DSample(Noise,NoiseSampler,a*6.3).b;\n"
		// 식은 껍질은 까맣게 그을리고, 갈라진 줄기와 땅을 향한 앞면에서만 녹은 속이 비친다.
		"float vein = exp2(-2600.*pow(n-.22+.12*(m-.22),2.))+.55*exp2(-1500.*pow(m-.22,2.))*smoothstep(.16,.34,k);\n"
		"float lit = saturate(dot(N,float3(-.36,-.52,.77))), front = saturate(.42-.75*N.z);\n"
		"float3 stone = float3(.060,.046,.042)*(.18+1.3*lit)*(.35+2.4*k);\n"
		"return stone+Power*(Tint*(vein*vein*(.08+.62*front)+.05*front*front*m)+float3(1.,.42,.10)*pow(vein,6.)*(.2+1.6*front));"), 0.f, false, BLEND_Opaque, Noise));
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
