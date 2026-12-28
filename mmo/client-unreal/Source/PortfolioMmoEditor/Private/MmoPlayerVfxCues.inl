// 스킬마다의 조합. 시각은 동작에 맞춘다: 기사는 0.28초에 베고, 궁수는 0.5초에 놓고, 마법사는 0.56초에 내지르거나 시전이 끝날 때 터뜨린다.
// SkillCast는 동작의 시작(시전이 있으면 시전의 끝)에 시전자에게서, SkillHit는 맞는 순간 대상에서 난다. X는 시전자가 대상을 보는 쪽이다.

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
		Row->Light = FMmoFxLight{ Color / Color.GetMax(), Intensity * 1.2f, Radius, Delay, Duration };
	}
	Row->Shake = Shake;
}

// 톤 커브를 지나도 원색으로 남게 셋 중 가장 약한 성분은 0에 가깝게 둔다.
namespace VfxColor
{
	const FLinearColor Gold(5.8f, 1.35f, 0.f);
	const FLinearColor Crimson(6.4f, .14f, .02f);
	const FLinearColor Blood(6.2f, .03f, .12f);
	const FLinearColor Azure(0.f, 1.f, 7.f);
	const FLinearColor Dust(.62f, .5f, .36f);
	const FLinearColor Jade(.05f, 3.9f, 1.75f);
	const FLinearColor Leaf(.3f, 3.4f, .45f);
	const FLinearColor Sky(0.f, 2.f, 6.4f);
	const FLinearColor Star(5.6f, 1.7f, .12f);
	const FLinearColor Moon(.95f, .05f, 7.f);
	const FLinearColor Arcane(2.4f, 0.f, 7.f);
	const FLinearColor Fire(6.4f, .85f, 0.f);
	const FLinearColor Ice(0.f, 1.9f, 6.6f);
	const FLinearColor Life(.1f, 4.1f, 1.05f);
	const FLinearColor Spirit(0.f, 2.9f, 4.1f);
	// 청록 빛은 풀밭에서만 초록 얼룩으로 반사된다. 땅은 옅은 달빛으로 비춘다.
	const FLinearColor SpiritGlow(1.5f, 2.6f, 4.1f);
}

/** 때리는 방식. 맞은 자리의 모양을 정한다. */
enum class EBlow { Cut, Bite, Blunt, Pierce, Magic };

/** 평타와 치명타가 맞은 자리의 겹. Size 1이 평타이고 첫 겹이 섬광이다. */
TArray<FVfx> Blow(const FVfxKit& Kit, EBlow Kind, const FLinearColor& Color, const FLinearColor& Second, double Size)
{
	using namespace VfxColor;
	// 고리는 화살이 옆으로 날아도 선으로 눕지 않게 앞으로 기울인다.
	const auto Ring = [&](double Width, double Ahead, float Delay)
	{
		return Kit.Layer(TEXT("Plane"), TEXT("Shock"), Color, .3f, FVector(Width, Width, 1.), FVector(Width * 1.2, Width * 1.2, 1.)).Turn(58., 0., 0.).At(FVector(Ahead, 0., 0.)).Late(Delay);
	};
	// 초승달은 원점에서 앞으로 부푼다. 중심을 때리는 쪽으로 반지름만큼 물려야 날이 맞은 겉면을 지나고 등 뒤로 감기지 않는다.
	const auto Mark = [&](const FLinearColor& Tone, double Width, double Roll, float Duration, double From, double To)
	{
		return Kit.Slash(Tone, Width * Size, Roll, Duration).At(FVector(-44. * Width * Size, 0., From * Size), FVector(-44. * Width * Size, 0., To * Size));
	};
	switch (Kind)
	{
	case EBlow::Cut:
		// 무기는 모두 어깨 위에서 가파르게 내려온다.
		return { Kit.Flash(Color, 1.1 * Size, .15f), Mark(Color, 2., -62., .24f, 0., 0.), Mark(Second, 1.7, -62., .26f, -5., -5.).Late(.02f),
			Kit.Dots(TEXT("Spray"), Color, .5 * Size, .34f) };
	case EBlow::Bite:
		// 위턱과 아래턱이 맞물린다. 이빨이 닿은 두 줄만 남기고 칼의 섬광은 쓰지 않는다.
		return { Kit.Flare(Color, .8 * Size, .13f), Mark(Color, 1.1, 0., .22f, 30., 5.), Mark(Color, 1., 0., .22f, -30., -5.),
			Mark(Second, .8, 0., .24f, 22., 3.).Late(.02f), Mark(Second, .75, 0., .24f, -22., -3.).Late(.02f),
			Kit.Dots(TEXT("Spray"), Second, .42 * Size, .34f) };
	case EBlow::Blunt:
		return { Kit.Flash(Color, 1.6 * Size, .28f, TEXT("Smash")), Kit.Dots(TEXT("Burst"), Color, .5 * Size, .36f),
			Kit.Dots(TEXT("Shard"), Dust, .5 * Size, .5f).At(FVector(0., 0., 30.)), Kit.Dots(TEXT("Dust"), Dust * .7f, .6 * Size, .6f).At(FVector(0., 0., 25.)) };
	case EBlow::Pierce:
		return { Ring(1.3 * Size, 0., 0.f), Ring(.8 * Size, 35. * Size, .05f), Kit.Dots(TEXT("Spray"), Color, .75 * Size, .36f),
			Kit.Dots(TEXT("Spray"), Second, .4 * Size, .3f).Turn(0., 180., 0.) };
	default:
		return { Kit.Flash(Color, 1.6 * Size, .3f, TEXT("Swirl")), Kit.Strands(TEXT("Lightning"), Color, .5 * Size, .3f), Kit.Dots(TEXT("Burst"), Second, .6 * Size, .45f) };
	}
}

/** 몬스터의 무기와 몸에 맞는 방식. 적지 않은 종은 들이받거나 뭉툭한 무기로 친다. */
const TPair<int32, EBlow> MonsterBlows[] = {
	{ 4, EBlow::Cut }, { 8, EBlow::Cut }, { 14, EBlow::Cut }, { 16, EBlow::Cut }, { 20, EBlow::Cut }, { 27, EBlow::Cut }, { 31, EBlow::Cut },
	{ 5, EBlow::Bite }, { 24, EBlow::Bite }, { 25, EBlow::Bite }, { 30, EBlow::Bite }, { 32, EBlow::Bite },
	{ 6, EBlow::Pierce }, { 22, EBlow::Magic }, { 23, EBlow::Magic }, { 0, EBlow::Blunt } };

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

	// 레벨 업: 발밑의 해 문장에서 빛기둥이 솟고 금빛이 몸을 감아 오른다. 부활: 하얀 빛이 내려와 날개를 편다.
	const TCHAR* Sun = TEXT("Seal_knight");
	SetVfx(Cues, EMmoCue::LevelUp, 0, 0, {
		Kit.Flare(Gold, 4.2, .4f),
		Kit.Pillar(Gold, 2.2, 6.5, 1.5f).Fade(.05f, .9f),
		Kit.Ground(Sun, Gold, 3.4, 5.4, 2.1f).Fade(.06f, .8f),
		Kit.Ground(TEXT("Shock"), Gold, 7., 7.6, .7f),
		Kit.Strands(TEXT("Helix"), Gold, 1.25, 1.7f).Fade(.1f, .5f),
		Kit.Dots(TEXT("Burst"), Gold, 1.5, .8f).At(FVector(0., 0., -40.)),
		Kit.Dots(TEXT("Rise"), Gold, 1.5, 2.1f),
		Kit.Dots(TEXT("Ember"), Gold, 1.4, 2.4f) }, Gold, 18.f, 9.f, 1.6f);
	SetVfx(Cues, EMmoCue::Revive, 0, 0, {
		Kit.Flare(Star, 3.6, .5f),
		Kit.Pillar(Star, 1.7, 7., 1.7f).Fade(.05f, 1.f),
		Kit.Strands(TEXT("Wing"), Star, 1., 1.8f).Fade(.1f, .6f).Late(.2f),
		Kit.Ground(Sun, Star, 3.2, 4.4, 2.f).Fade(.1f, .8f),
		Kit.Dots(TEXT("Rise"), Star, 1.3, 2.f),
		Kit.Dots(TEXT("Leaf"), FLinearColor(3.2f, 2.7f, 1.7f), 1., 2.f).Late(.2f) }, Star, 14.f, 8.f, 1.7f);

	// 골렘의 수정과 같은 빛이 갈라진 땅에서 솟고 돌과 흙먼지가 튄다. 판정 반경은 5 m다.
	Rebuild(EMmoCue::SkillHit, 0, 901, TEXT("SM_SeismicScar"), [&] { SetVfx(Cues, EMmoCue::SkillHit, 0, 901, {
		Kit.Flare(Spirit, 5.5, .34f).At(FVector(0., 0., -40.)),
		Kit.Pillar(Spirit, 2.6, 4.5, .6f),
		Kit.Ground(TEXT("Cracks"), Spirit, 9.6, 9.6, 2.2f).Fade(.01f, 1.1f),
		Kit.Ground(TEXT("Shock"), Spirit, 9.4, 10., .7f),
		Kit.Ground(TEXT("Shock"), Dust * 2.f, 6.4, 7., .55f).Late(.06f),
		Kit.Strands(TEXT("Lightning"), Spirit, 1.9, .5f).At(FVector(0., 0., -60.)),
		Kit.Dots(TEXT("Shard"), Dust, 2.1, 1.1f),
		Kit.Dots(TEXT("Burst"), Spirit, 2.2, .8f).At(FVector(0., 0., -50.)),
		Kit.Dots(TEXT("Dust"), Dust, 3., 1.8f),
		Kit.Dots(TEXT("Dust"), Dust * .7f, 1.7, 1.4f) }, Spirit, 24.f, 10.f, .7f, 0.f, 22.f); });
}

/** 치명타: 무기가 때리는 모양을 두 배로 키우고 불티와 충격파를 더한다. 평타의 연출을 대신하므로 소리도 평타의 것을 쓴다. 몬스터의 치명타는 맞는 내 캐릭터를 가리지 않게 작다. */
void ComposeCriticals(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	const auto Set = [&](int32 Kind, int32 Key, TArray<FVfx> Layers, const FLinearColor& Color)
	{
		Layers.Append({ Kit.Dots(TEXT("Burst"), Color, 1.4, .55f), Kit.Ground(TEXT("Shock"), Color, 5., 5.6, .45f) });
		SetVfx(Cues, EMmoCue::Critical, Kind, Key, Layers, Color, 20.f, 6.5f, .3f);
		RowOf(Cues, EMmoCue::Critical, Kind, Key)->Sound = Cues.Find(EMmoCue::Hit, Kind, Key)->Sound;
	};
	// 별 하나를 키우면 흰 마름모가 대상을 덮는다. 칼의 길을 따라 깊게 갈라진 자국과 그 끝으로 쏟아지는 불티로 무게를 준다.
	Set(Player, UMmoEntityVisuals::KnightKey(), Blow(Kit, EBlow::Cut, Gold, Star, 1.9), Gold);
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
	const TCHAR* Seal = TEXT("Seal_knight");
	const FVector Feet(0., 0., -94.);

	SetVfx(Cues, EMmoCue::Hit, Player, UMmoEntityVisuals::KnightKey(), {
		// 별빛은 맞은 점만 밝히고, 칼이 지나간 자국이 맞은 겉면에 남는다.
		Kit.Flash(Gold, 1.3, .15f),
		Kit.Slash(Star, 1.8, -62., .20f).At(FVector(-79., 0., 0.)),
		Kit.Slash(Gold, 2.1, -62., .26f).At(FVector(-92., 0., -4.)).Late(.02f),
		Kit.Dots(TEXT("Burst"), Gold, .75, .42f),
		Kit.Ground(TEXT("Shock"), Gold * .5f, 2.6, 3., .38f) }, Gold, 12.f, 4.5f, .2f);

	// 101 베기: 오른쪽 어깨 위에서 왼쪽 아래로 54도로 내려긋는 칼의 길에 초승달을 맞추고, 그 자리에서 두 번째 날을 앞으로 날린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 101, {
		Kit.Dots(TEXT("Gather"), Gold, .8, .24f).At(FVector(10., 45., 60.)),
		Kit.Slash(Gold, 5.4, -54., .40f).At(FVector(20., 0., 10.)).Late(.19f),
		Kit.Slash(Crimson, 4.5, -58., .36f).At(FVector(30., 0., 14.)).Late(.23f),
		Kit.Slash(Gold * .8f, 4.2, -50., .44f).At(FVector(60., 0., 0.), FVector(400., 0., 0.)).Late(.27f),
		Kit.Dots(TEXT("Spray"), Gold, .8, .5f).At(FVector(60., 0., 0.)).Late(.27f) }, Gold, 9.f, 6.f, .45f, .19f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 101, {
		Kit.Flare(Gold, 3., .26f),
		Kit.Dots(TEXT("Burst"), Gold, 1.25, .6f),
		Kit.Dots(TEXT("Spray"), Crimson, .9, .5f),
		Kit.Ground(TEXT("Shock"), Gold * .7f, 5., 5.6, .5f) }, Gold, 12.f, 5.f, .35f, 0.f, 4.f);

	// 102 강타: 머리 위로 모은 빛을 곧게 내리찍는다. 벼락이 꽂히고 땅이 갈라진다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 102, {
		Kit.Dots(TEXT("Gather"), Gold, 1., .26f).At(FVector(0., 10., 120.)),
		Kit.Slash(Gold, 5., -88., .36f).At(FVector(60., 0., 20.)).Late(.2f),
		Kit.Slash(Crimson, 4.2, -92., .32f).At(FVector(70., 0., 15.)).Late(.23f) }, Gold, 8.f, 5.f, .4f, .18f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 102, {
		Kit.Strands(TEXT("Thunder"), Gold, 1.1, .46f),
		Kit.Pillar(Gold, 1.7, 5.5, .55f),
		Kit.Flare(Gold, 4.2, .3f),
		Kit.Ground(TEXT("Cracks"), Gold, 6.4, 6.4, 1.7f).Fade(.01f, .8f),
		Kit.Ground(TEXT("Shock"), Gold, 8., 8.6, .6f),
		Kit.Dots(TEXT("Shard"), Gold * .5f, 1.1, .85f),
		Kit.Dots(TEXT("Burst"), Gold, 1.6, .7f),
		Kit.Dots(TEXT("Ember"), Gold, 1.3, 1.8f).Late(.1f),
		Kit.Dots(TEXT("Dust"), Dust, 1.6, 1.3f) }, Gold, 22.f, 8.f, .6f, 0.f, 15.f);

	// 103 수호: 검을 얼굴 앞에 세우는 순간(0.3초) 문장이 켜지고 벌집 결계가 아래에서 위로 닫힌다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 103, {
		Kit.Ground(Seal, Azure, 5.6, 6., 1.9f).Fade(.05f, .5f).Late(.12f),
		Kit.Layer(TEXT("Sphere"), TEXT("Dome"), Azure, 1.65f, FVector(3.3), FVector(3.6)).At(FVector(0., 0., -40.)).Fade(.02f, .5f).Late(.3f),
		Kit.Ground(TEXT("Shock"), Azure, 8., 8.6, .7f).Late(.3f),
		Kit.Pillar(Azure * .8f, 3.7, 2.6, 1.1f).Late(.3f),
		Kit.Halo(Azure, 3.2, .3f).At(FVector(25., 0., 0.)).Late(.3f),
		Kit.Dots(TEXT("Rise"), Gold, 1.15, 1.6f).Late(.3f),
		Kit.Strands(TEXT("Helix"), Azure, 1.2, 1.2f).Late(.3f) }, Azure, 15.f, 8.f, 1.6f, .28f, 6.f);

	// 104 회오리: 높이가 다른 세 날과 바람 띠가 기사와 함께 오른쪽으로 한 바퀴를 돈다. 바깥 날이 판정 반지름 4 m다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 104, {
		Kit.Strands(TEXT("Vortex"), Gold, 1.9, .85f).Late(.12f).Mirror(),
		Kit.Slash(Gold, 5.2, 7., .5f).Turn(0., 60., 7.).Spin(-620.f).Late(.18f).Mirror(),
		Kit.Dots(TEXT("Dust"), Dust, 1.9, .95f).Late(.2f) });
	SetVfx(Cues, EMmoCue::SkillHit, 0, 104, {
		Kit.Slash(Gold, 8., 0., .55f).At(FVector(0., 0., -30.)).Spin(-560.f).Mirror(),
		Kit.Slash(Crimson, 7.4, 0., .52f).Turn(0., 180., -5.).At(FVector(0., 0., -10.)).Spin(-560.f).Late(.03f).Mirror(),
		Kit.Slash(Gold, 6., 0., .46f).Turn(0., 90., 8.).At(FVector(0., 0., 26.)).Spin(-640.f).Late(.08f).Mirror(),
		Kit.Ground(TEXT("Shock"), Gold, 8.4, 9., .62f),
		Kit.Ground(TEXT("Scorch"), Crimson * .6f, 7.4, 8., 1.2f).Fade(.05f, .7f),
		Kit.Dots(TEXT("Burst"), Gold, 1.9, .7f).At(FVector(0., 0., -40.)),
		Kit.Dots(TEXT("Ember"), Gold, 1.7, 1.5f).Late(.1f),
		Kit.Strands(TEXT("Helix"), Gold, 1.7, .8f) }, Gold, 16.f, 9.f, .6f, 0.f, 9.f);

	// 105 절단: 다리 높이를 왼쪽에서 오른쪽으로 낮게 훑는 붉은 날. 땅에 벤 자국이 남는다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 105, {
		Kit.Slash(Blood, 6., 0., .42f).At(FVector(20., 0., -58.)).Late(.19f).Mirror(),
		Kit.Slash(Crimson, 4.8, -5., .36f).At(FVector(40., 0., -46.)).Late(.23f).Mirror(),
		Kit.Dots(TEXT("Spray"), Blood, .8, .5f).At(FVector(70., 0., -60.)).Late(.25f),
		Kit.Dots(TEXT("Dust"), Dust * .8f, 1.1, .7f).At(FVector(80., 0., 0.)).Late(.22f) }, Blood, 9.f, 6.f, .4f, .19f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 105, {
		Kit.Flare(Blood, 2.8, .26f).At(FVector(0., 0., -20.)),
		Kit.Ground(TEXT("Cracks"), Blood, 4.6, 4.6, 1.3f).Fade(.01f, .7f),
		Kit.Ground(TEXT("Shock"), Blood, 5.4, 5.8, .5f),
		Kit.Dots(TEXT("Burst"), Blood, 1.2, .6f).At(FVector(0., 0., -20.)),
		Kit.Strands(TEXT("Lightning"), Blood * .8f, .8, .4f).At(FVector(0., 0., -20.)) }, Blood, 11.f, 5.f, .4f, 0.f, 5.f);

	// 106 분노: 웅크리는 동안 불씨를 빨아들였다가 두 팔을 벌리는 0.4초에 터뜨린다. 포효하는 동안 세 번 울린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 106, {
		Kit.Dots(TEXT("Gather"), Crimson, 1.4, .4f).At(FVector(0., 0., -10.)),
		Kit.Ground(Seal, Crimson, 5.6, 6.2, 1.9f).Fade(.06f, .5f).Late(.05f),
		Kit.Halo(Crimson, 4.6, .32f).Late(.4f),
		Kit.Ground(TEXT("Cracks"), Crimson, 7.4, 7.4, 1.6f).Fade(.01f, .7f).Late(.4f),
		Kit.Ground(TEXT("Shock"), Gold, 9., 9.6, .6f).Late(.4f),
		Kit.Ground(TEXT("Shock"), Crimson, 8., 8.4, .6f).Late(.62f),
		Kit.Ground(TEXT("Shock"), Crimson, 7., 7.4, .6f).Late(.84f),
		Kit.Pillar(Crimson, 3., 5.5, .95f).Late(.4f),
		Kit.Dots(TEXT("Flame"), Fire, 1.35, 1.25f).Late(.38f),
		Kit.Dots(TEXT("Dust"), Dust * .55f, 1.8, 1.2f).Late(.4f),
		Kit.Dots(TEXT("Ember"), Fire, 1.6, 1.9f).Late(.45f),
		Kit.Strands(TEXT("Lightning"), Crimson, 1.45, .8f).Late(.4f) }, Crimson, 22.f, 9.f, 1.4f, .38f, 12.f);
}

void ComposeArcher(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	const TCHAR* Seal = TEXT("Seal_archer");
	// 활은 가슴에서 앞으로 60 cm쯤이고 활줄을 놓는 때는 0.5초다.
	const FVector Bow(70., 0., 35.);

	TArray<FVfx> Pierce = Blow(Kit, EBlow::Pierce, Jade, Leaf, 1.);
	Pierce.Add(Kit.Dots(TEXT("Leaf"), Leaf * .4f, .55, .6f));
	SetVfx(Cues, EMmoCue::Hit, Player, UMmoEntityVisuals::ArcherKey(), Pierce, Jade, 11.f, 4.5f, .2f);
	SetVfx(Cues, EMmoCue::Projectile, Player, UMmoEntityVisuals::ArcherKey(), {
		Kit.Layer(TEXT("Strands"), TEXT("Comet"), Jade, 1.f, FVector(1.), FVector(1.)) });

	// 301 바람살: 바람이 활로 감겨 들었다가 고리를 뚫고 터진다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 301, {
		Kit.Strands(TEXT("Vortex"), Jade, .85, .75f),
		Kit.Dots(TEXT("Gather"), Jade, .8, .5f).At(Bow),
		Kit.Layer(TEXT("Plane"), TEXT("Shock"), Jade, .42f, FVector(2.2, 2.2, 1.), FVector(3., 3., 1.)).Turn(90., 0., 0.).At(FVector(95., 0., 35.)).Late(.5f),
		Kit.Layer(TEXT("Plane"), TEXT("Shock"), Sky, .4f, FVector(1.4, 1.4, 1.), FVector(2., 2., 1.)).Turn(90., 0., 0.).At(FVector(190., 0., 30.)).Late(.55f),
		Kit.Strands(TEXT("Beam"), Jade, .6, .5f).At(Bow).Late(.5f),
		Kit.Dots(TEXT("Leaf"), Leaf * .4f, .9, 1.f).Late(.45f) }, Jade, 9.f, 6.f, .4f, .5f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 301, {
		Kit.Flare(Jade, 2.7, .26f),
		Kit.Dots(TEXT("Burst"), Jade, 1.2, .55f),
		Kit.Strands(TEXT("Vortex"), Jade, .75, .65f),
		Kit.Ground(TEXT("Shock"), Jade, 4.6, 5., .5f),
		Kit.Dots(TEXT("Leaf"), Leaf * .4f, .9, .9f) }, Jade, 10.f, 5.f, .4f, 0.f, 2.f);

	// 302 덩굴 올가미: 꿇은 무릎 아래 잎의 진이 켜지고, 맞은 자리에서 덩굴이 땅을 뚫고 감긴다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 302, {
		Kit.Ground(Seal, Leaf, 3.6, 4., 1.1f).Fade(.05f, .4f),
		Kit.Dots(TEXT("Gather"), Leaf, .9, .5f).At(FVector(70., 0., -30.)),
		Kit.Strands(TEXT("Vine"), Leaf, .75, .95f).Fade(.03f, .3f),
		Kit.Strands(TEXT("Beam"), Leaf, .55, .45f).At(FVector(70., 0., -35.)).Late(.5f),
		Kit.Dots(TEXT("Leaf"), Leaf * .4f, .9, 1.f).Late(.42f) }, Leaf, 7.f, 6.f, .9f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 302, {
		Kit.Strands(TEXT("Vine"), Leaf, 1.15, 1.7f).Fade(.02f, .45f),
		Kit.Ground(Seal, Leaf, 4.4, 4.8, 1.7f).Fade(.04f, .5f),
		Kit.Flare(Leaf, 2.4, .24f),
		Kit.Dots(TEXT("Leaf"), Leaf * .4f, 1.3, 1.3f),
		Kit.Dots(TEXT("Shard"), Dust * .6f, .7, .7f) }, Leaf, 11.f, 5.f, 1.2f, 0.f, 4.f);

	// 303 매의 눈: 눈썹에 댄 손에서 빛이 번지고, 두 팔을 펼치는 0.3초부터 등에서 빛의 날개가 열린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 303, {
		Kit.Flare(Star, 1.5, .3f).At(FVector(25., 0., 68.)).Late(.12f),
		Kit.Ground(Seal, Jade, 5., 5.6, 1.9f).Fade(.05f, .5f),
		Kit.Strands(TEXT("Wing"), Jade, 1.12, 1.55f).Fade(.02f, .4f).Late(.26f),
		Kit.Pillar(Star * .6f, 2.4, 4.2, .95f).Late(.3f),
		Kit.Ground(TEXT("Shock"), Star, 6.8, 7.4, .65f).Late(.32f),
		Kit.Dots(TEXT("Leaf"), FLinearColor(1.5f, 1.7f, 1.45f), 1.4, 1.6f).Late(.36f),
		Kit.Dots(TEXT("Rise"), Star, 1.2, 1.5f).Late(.25f) }, Star, 14.f, 8.f, 1.5f, .26f);

	// 304 화살비: 하늘에 진이 열리고 그 안에서 빛의 비가 쏟아진다. 판정은 반지름 4 m다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 304, {
		Kit.Ground(Seal, Jade, 3.8, 4.4, 1.f).Fade(.04f, .4f),
		Kit.Dots(TEXT("Gather"), Star, .9, .37f).At(FVector(20., 0., 80.)),
		Kit.Strands(TEXT("Beam"), Star, .9, .5f).Turn(74., 0., 0.).At(FVector(25., 0., 80.)).Late(.36f),
		Kit.Flare(Star, 2.4, .24f).At(FVector(30., 0., 90.)).Late(.36f),
		Kit.Dots(TEXT("Leaf"), Leaf * .4f, .9, .9f).Late(.36f) }, Star, 10.f, 6.f, .45f, .35f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 304, {
		Kit.Layer(TEXT("Plane"), Seal, Star, 1.45f, FVector(5., 5., 1.), FVector(7., 7., 1.)).At(FVector(0., 0., 470.)).Fade(.05f, .4f),
		Kit.Ground(Seal, Jade, 8., 8., 1.7f).Fade(.04f, .5f),
		Kit.Dots(TEXT("Rain"), Star, 1., 1.15f).Fade(.01f, .1f),
		Kit.Dots(TEXT("Splash"), Jade, 1., 1.15f).Fade(.01f, .1f),
		Kit.Ground(TEXT("Shock"), Jade, 8.6, 9., .7f),
		Kit.Ground(TEXT("Scorch"), Jade * .5f, 7.8, 8., 1.7f).Fade(.1f, .8f),
		Kit.Dots(TEXT("Leaf"), Leaf * .4f, 1.9, 1.5f) }, Jade, 15.f, 9.f, 1.1f, 0.f, 6.f);

	// 305 고요의 화살: 흔들림 없는 보랏빛 달. 맞은 자리의 소리와 빛이 한 점으로 빨려 들었다가 얇은 고리로 풀린다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 305, {
		Kit.Ground(Seal, Moon, 4., 4.4, 1.3f).Fade(.15f, .5f),
		Kit.Dots(TEXT("Gather"), Moon, 1., .5f).At(Bow),
		Kit.Layer(TEXT("Plane"), Seal, Moon, .8f, FVector(1.8, 1.8, 1.), FVector(2.2, 2.2, 1.)).Turn(90., 0., 0.).At(FVector(100., 0., 35.)).Fade(.08f, .35f).Late(.12f),
		Kit.Strands(TEXT("Beam"), Moon, 1., .42f).At(Bow).Late(.48f) }, Moon, 8.f, 6.f, .6f, .3f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 305, {
		Kit.Dots(TEXT("Gather"), Moon, 1.5, .5f),
		Kit.Flare(Moon, 3.4, .4f),
		Kit.Layer(TEXT("Sphere"), TEXT("Dome"), Moon, 1.1f, FVector(2.8), FVector(2.2)).Fade(.04f, .4f).At(FVector(0., 0., -20.)),
		Kit.Ground(Seal, Moon, 5.4, 4.6, 1.6f).Fade(.03f, .6f),
		Kit.Ground(TEXT("Shock"), Moon, 6.4, 6.8, .8f).Late(.12f),
		Kit.Dots(TEXT("Rise"), Moon, .95, 1.3f).Late(.1f) }, Moon, 13.f, 6.f, .8f, 0.f, 3.f);

	// 306 별빛 관통: 활 앞에 세 겹의 진이 늘어서고 별이 모인다. 이 줄은 가슴이 아니라 화살촉에 놓인다(발은 원점에서 −121 cm).
	SetVfx(Cues, EMmoCue::SkillCast, 0, 306, {
		Kit.Dots(TEXT("Gather"), Star, 1.5, .52f),
		Kit.Layer(TEXT("Plane"), Seal, Star, 1.05f, FVector(1.5, 1.5, 1.), FVector(1.9, 1.9, 1.)).Turn(90., 0., 0.).Fade(.05f, .3f),
		Kit.Layer(TEXT("Plane"), Seal, Sky, .92f, FVector(2.3, 2.3, 1.), FVector(2.8, 2.8, 1.)).Turn(90., 0., 0.).At(FVector(100., 0., 0.)).Fade(.05f, .3f).Late(.13f),
		Kit.Layer(TEXT("Plane"), Seal, Star, .8f, FVector(3., 3., 1.), FVector(3.7, 3.7, 1.)).Turn(90., 0., 0.).At(FVector(210., 0., 0.)).Fade(.05f, .3f).Late(.25f),
		Kit.Flare(Star, 3.4, .3f).Late(.48f),
		Kit.Strands(TEXT("Beam"), Star, 1.25, .55f).Late(.49f),
		Kit.Strands(TEXT("Beam"), Sky, 1., .5f).Turn(0., 0., 50.).Late(.52f),
		Kit.Dots(TEXT("Spray"), Star, 1.3, .6f).Late(.49f) }, Star, 18.f, 8.f, .6f, .46f, 5.f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 306, {
		Kit.Flare(Star, 4.8, .36f),
		Kit.Blast(Sky, .6, 3.2, .4f),
		Kit.Dots(TEXT("Burst"), Star, 1.7, .75f),
		Kit.Dots(TEXT("Spray"), Sky, 1.3, .6f),
		Kit.Strands(TEXT("Lightning"), Star, 1.2, .45f),
		Kit.Ground(Seal, Star, 5.6, 6.2, 1.2f).Fade(.02f, .5f),
		Kit.Ground(TEXT("Shock"), Star, 7.6, 8.2, .6f),
		Kit.Dots(TEXT("Rise"), Star, 1.2, 1.2f) }, Star, 22.f, 8.f, .6f, 0.f, 9.f);
}

void ComposeMage(UMmoCues& Cues, const FVfxKit& Kit)
{
	using namespace VfxColor;
	const int32 Player = UMmoEntityVisuals::PlayerKind();
	const TCHAR* Seal = TEXT("Seal_mage");

	SetVfx(Cues, EMmoCue::Hit, Player, UMmoEntityVisuals::MageKey(), Blow(Kit, EBlow::Magic, Arcane, Moon, 1.), Arcane, 12.f, 4.5f, .2f);
	SetVfx(Cues, EMmoCue::Projectile, Player, UMmoEntityVisuals::MageKey(), {
		Kit.Layer(TEXT("Strands"), TEXT("Comet"), Arcane, 1.f, FVector(1.15), FVector(1.15)) });
	// 지팡이의 수정에 모이는 빛. 주문마다 색이 다르다.
	const auto Focus = [&](int32 Kind, int32 Key, const FLinearColor& Color, double Size)
	{
		SetVfx(Cues, EMmoCue::SpellFocus, Kind, Key, {
			Kit.Dots(TEXT("Gather"), Color, .38 * Size, .05f).Fade(.08f, .1f).Hold(),
			Kit.Layer(TEXT("Flares"), TEXT("Flare"), Color, .05f, FVector(.2), FVector(.85 * Size)).Fade(.08f, .1f).Hold(),
			Kit.Strands(TEXT("Lightning"), Color, .24 * Size, .05f).Fade(.2f, .1f).Hold() });
	};
	Focus(Player, UMmoEntityVisuals::MageKey(), Arcane, .8);
	Focus(0, 202, Fire, 1.25);
	Focus(0, 203, Life, 1.);
	Focus(0, 205, Fire, 1.6);
	Focus(0, 206, Spirit, 1.2);

	// 201 마력탄: 지팡이를 창처럼 내지르는 0.56초, 앞에 선 두 겹의 진을 뚫고 나간다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 201, {
		Kit.Ground(Seal, Arcane, 3.6, 4., 1.2f).Fade(.06f, .4f),
		Kit.Layer(TEXT("Plane"), Seal, Arcane, .75f, FVector(1.8, 1.8, 1.), FVector(2.6, 2.6, 1.)).Turn(90., 0., 0.).At(FVector(135., 0., 15.)).Fade(.05f, .3f).Late(.24f),
		Kit.Layer(TEXT("Plane"), Seal, Azure, .6f, FVector(1.1, 1.1, 1.), FVector(1.6, 1.6, 1.)).Turn(90., 0., 0.).At(FVector(215., 0., 15.)).Fade(.05f, .3f).Late(.38f),
		Kit.Flare(Arcane, 2.8, .26f).At(FVector(140., 0., 15.)).Late(.55f),
		Kit.Strands(TEXT("Beam"), Arcane, .7, .45f).At(FVector(120., 0., 15.)).Late(.55f),
		Kit.Dots(TEXT("Spray"), Arcane, 1., .5f).At(FVector(130., 0., 15.)).Late(.55f) }, Arcane, 12.f, 6.f, .5f, .5f, 2.f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 201, {
		Kit.Flare(Arcane, 3.4, .28f),
		Kit.Blast(Arcane, .5, 2.6, .36f),
		Kit.Strands(TEXT("Lightning"), Arcane, 1.15, .55f),
		Kit.Dots(TEXT("Burst"), Arcane, 1.35, .65f),
		Kit.Ground(TEXT("Shock"), Arcane, 5.6, 6., .55f),
		Kit.Ground(Seal, Arcane, 3.8, 4.4, .9f).Fade(.02f, .4f) }, Arcane, 14.f, 6.f, .45f, 0.f, 5.f);

	// 202 운석: 발밑과 하늘에 불의 진이 열리고, 끌어내린 운석이 떨어져 땅을 가른다. 판정은 반지름 4 m다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 202, {
		Kit.Ground(Seal, Fire, 4., 5.4, 1.5f).Fade(.1f, .2f).Hold(),
		Kit.Dots(TEXT("Rise"), Fire, 1.1, 1.5f).Hold(),
		Kit.Dots(TEXT("Flame"), Fire, .8, 1.5f).Fade(.3f, .2f).Hold(),
		Kit.Strands(TEXT("Helix"), Fire, 1.1, 1.5f).Hold() }, Fire, 9.f, 6.f, 1.8f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 202, {
		Kit.Ground(TEXT("Shock"), Fire, 5., 5.4, .5f), Kit.Flare(Fire, 2.4, .25f).At(FVector(40., 0., 90.)) }, Fire, 8.f, 5.f, .35f);
	SetVfx(Cues, EMmoCue::SkillApproach, 0, 202, {
		Kit.Layer(TEXT("Rock"), TEXT("Rock"), FLinearColor(5.2f, .8f, .05f), .5f, FVector(1.5), FVector(2.4)).At(FVector(-270., 0., 760.), FVector(0., 0., -50.)).Spin(260.f).Fade(.05f, .01f),
		Kit.Dots(TEXT("Tail"), Fire, 1.9, .5f).At(FVector(-270., 0., 760.), FVector(0., 0., -50.)).Fade(.05f, .01f),
		Kit.Layer(TEXT("Plane"), Seal, Fire, 1.25f, FVector(5., 5., 1.), FVector(7.4, 7.4, 1.)).At(FVector(-150., 0., 520.)).Fade(.1f, .15f),
		Kit.Ground(Seal, Fire * .7f, 8., 8., 1.2f).Fade(.25f, .05f) });
	SetVfx(Cues, EMmoCue::SkillHit, 0, 202, {
		Kit.Blast(Fire, 1.5, 7., .75f).At(FVector(0., 0., -60.)),
		Kit.Flare(Fire * .8f, 6., .3f).At(FVector(0., 0., -20.)),
		Kit.Pillar(Fire, 4.2, 7., .8f),
		Kit.Ground(TEXT("Cracks"), Fire, 8.4, 8.4, 2.4f).Fade(.01f, 1.f),
		Kit.Ground(TEXT("Scorch"), Fire, 7.6, 8.2, 2.4f).Fade(.05f, 1.f),
		Kit.Ground(TEXT("Shock"), Fire, 9.6, 10.4, .7f),
		Kit.Dots(TEXT("Shard"), Fire * .7f, 1.8, 1.1f),
		Kit.Dots(TEXT("Burst"), Fire, 2.3, .95f).At(FVector(0., 0., -50.)),
		Kit.Dots(TEXT("Flame"), Fire, 2.1, 1.7f),
		Kit.Dots(TEXT("Ember"), Fire, 2.3, 2.3f).Late(.1f),
		Kit.Dots(TEXT("Dust"), FLinearColor(.16f, .12f, .11f), 2.4, 2.1f) }, Fire, 32.f, 12.f, 1.1f, 0.f, 26.f);

	// 203 치유: 가슴에 모은 손에서 빛이 돋고, 대상에게 잎과 나선이 감겨 오르는 빛기둥이 선다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 203, {
		Kit.Ground(Seal, Life, 3.4, 4.4, 1.f).Fade(.1f, .2f).Hold(),
		Kit.Dots(TEXT("Rise"), Life, .95, 1.f).Hold() }, Life, 7.f, 5.f, 1.3f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 203, { Kit.Flare(Life, 2.2, .3f).At(FVector(50., 0., 20.)) }, Life, 6.f, 4.f, .35f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 203, {
		Kit.Pillar(Life, 2.4, 5.6, 1.35f),
		Kit.Ground(Seal, Life, 4.6, 5.2, 1.9f).Fade(.04f, .6f),
		Kit.Strands(TEXT("Helix"), Life, 1.05, 1.4f),
		Kit.Strands(TEXT("Helix"), Star, .8, 1.3f).Turn(0., 90., 0.).Late(.12f),
		Kit.Dots(TEXT("Rise"), Star, 1.1, 1.8f),
		Kit.Dots(TEXT("Leaf"), Leaf * .45f, 1., 1.6f),
		Kit.Ground(TEXT("Shock"), Life, 6., 6.6, .7f),
		Kit.Halo(Life, 3., .35f) }, Life, 8.f, 7.f, 1.6f);

	// 204 냉기: 땅을 찍는 0.56초에 얼음 가시가 반지름 5 m로 한 번에 솟고, 0.75초를 멈췄다가 한꺼번에 깨진다.
	SetVfx(Cues, EMmoCue::SkillCast, 0, 204, {
		Kit.Ground(Seal, Ice, 3.4, 4.6, .8f).Fade(.06f, .25f),
		Kit.Dots(TEXT("Gather"), Ice, 1.2, .56f).At(FVector(25., 20., 70.)),
		Kit.Strands(TEXT("Vortex"), Ice, 1., .7f) }, Ice, 7.f, 6.f, .7f);
	const FLinearColor Mist(.75f, .95f, 1.15f), Snow(1.9f, 2.1f, 2.3f);
	constexpr float Break = .75f;
	SetVfx(Cues, EMmoCue::SkillHit, 0, 204, {
		Kit.Layer(TEXT("Crystals"), TEXT("Ice"), Snow, 1.3f, FVector(10.), FVector(10.)).At(FVector(0., 0., -100.)).Fade(0.f, 0.f),
		Kit.Ground(TEXT("Frost"), Snow, 10.6, 10.8, 1.9f).Fade(0.f, .8f),
		Kit.Ground(TEXT("Shock"), Ice, 11., 11.8, .45f),
		Kit.Dots(TEXT("Dust"), Mist, 2.3, .7f),
		Kit.Halo(Ice, 4.4, .2f).At(FVector(20., 0., -50.)),
		Kit.Ground(TEXT("Shock"), Snow, 11., 12.6, .4f).Late(Break),
		Kit.Dots(TEXT("Dust"), Mist * 1.3f, 3.2, 1.1f).Late(Break) }, Ice, 20.f, 11.f, .9f, 0.f, 12.f);

	// 205 화염구: 시전 2초 동안 불이 몰려들고, 던진 불덩이가 대상에게서 부풀어 터진다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 205, {
		Kit.Ground(Seal, Fire, 3.8, 5.6, 2.f).Fade(.1f, .2f).Hold(),
		Kit.Dots(TEXT("Gather"), Fire, 1.7, 2.f).At(FVector(0., 0., 20.)).Hold(),
		Kit.Dots(TEXT("Flame"), Fire, .9, 2.f).Fade(.3f, .2f).Hold(),
		Kit.Strands(TEXT("Vortex"), Fire, .9, 2.f).Fade(.4f, .2f).Hold() }, Fire, 11.f, 7.f, 2.4f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 205, {
		Kit.Flare(Fire, 3.4, .28f).At(FVector(90., 0., 30.)),
		Kit.Layer(TEXT("Plane"), Seal, Fire, .5f, FVector(1.8, 1.8, 1.), FVector(3., 3., 1.)).Turn(90., 0., 0.).At(FVector(120., 0., 25.)).Fade(.02f, .3f),
		Kit.Strands(TEXT("Beam"), Fire, 1., .4f).At(FVector(90., 0., 25.)),
		Kit.Dots(TEXT("Spray"), Fire, 1.4, .55f).At(FVector(90., 0., 25.)) }, Fire, 12.f, 6.f, .4f, 0.f, 3.f);
	SetVfx(Cues, EMmoCue::SkillHit, 0, 205, {
		Kit.Blast(Fire, .8, 5.4, .8f),
		Kit.Flare(Fire * .8f, 5., .3f),
		Kit.Dots(TEXT("Flame"), Fire, 1.8, 1.4f),
		Kit.Dots(TEXT("Burst"), Fire, 2.1, .9f),
		Kit.Ground(TEXT("Cracks"), Fire, 6., 6., 1.9f).Fade(.01f, .8f),
		Kit.Ground(TEXT("Scorch"), Fire, 5.6, 6., 2.f).Fade(.05f, .8f),
		Kit.Ground(TEXT("Shock"), Fire, 8.2, 8.8, .6f),
		Kit.Dots(TEXT("Ember"), Fire, 1.9, 2.3f).Late(.15f),
		Kit.Dots(TEXT("Dust"), FLinearColor(.18f, .13f, .12f), 1.9, 1.9f) }, Fire, 28.f, 10.f, .9f, 0.f, 17.f);

	// 206 정령 소환: 무릎 앞의 진이 두 겹으로 돌다가, 일어서며 팔을 벌릴 때 빛기둥이 하늘로 열린다.
	SetVfx(Cues, EMmoCue::SkillCharge, 0, 206, {
		Kit.Ground(Seal, Spirit, 4.4, 6.4, 2.f).Fade(.1f, .2f).Hold(),
		Kit.Ground(Seal, Moon * .7f, 2.4, 3.2, 2.f).At(FVector(0., 0., -86.)).Spin(-70.f).Fade(.3f, .2f).Hold(),
		Kit.Dots(TEXT("Rise"), Spirit, 1.4, 2.f).Hold(),
		Kit.Strands(TEXT("Vortex"), Spirit, 1.05, 2.f).Fade(.4f, .2f).Hold() }, SpiritGlow, 6.f, 6.f, 2.4f);
	SetVfx(Cues, EMmoCue::SkillCast, 0, 206, {
		Kit.Pillar(Spirit, 3.2, 8., 1.5f),
		Kit.Ground(Seal, Spirit, 6.4, 7.4, 1.8f).Fade(.02f, .6f),
		Kit.Layer(TEXT("Plane"), Seal, Spirit, 1.4f, FVector(1.5, 1.5, 1.), FVector(5., 5., 1.)).At(FVector(0., 0., 300.)).Fade(.05f, .5f),
		Kit.Strands(TEXT("Helix"), Spirit, 1.5, 1.4f),
		Kit.Strands(TEXT("Helix"), Moon, 1.15, 1.3f).Turn(0., 120., 0.).Late(.1f),
		Kit.Ground(TEXT("Shock"), Spirit, 9., 9.8, .75f),
		Kit.Halo(Spirit, 3.6, .30f).At(FVector(0., 0., 40.)),
		Kit.Dots(TEXT("Rise"), Spirit, 1.7, 1.8f),
		Kit.Dots(TEXT("Burst"), Spirit, 1.6, .8f) }, SpiritGlow, 13.f, 8.f, 1.5f, 0.f, 8.f);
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
	// 화살비: 사선으로 꽂히는 빛 110줄과 같은 번호의 자리에서 튀는 물결. 두 재질이 같은 난수로 자리와 때를 맞춘다.
	const TCHAR* Fall = TEXT("float a = r.x*6.2832, d = 385.*sqrt(r.y), y = saturate((t-r.z*.72)*6.5);\n"
		"p = float3(cos(a)*d,sin(a)*d,-94.)+float3(-150.,0.,560.)*max(1.-y+e*.34,0.);");
	Kit.Surfaces.Add(TEXT("Rain"), MakeSwarm(TEXT("M_VfxRain"), false, Fall,
		TEXT("float y = (t-r.z*.72)*6.5; w = (3.4+3.*r.w)*step(0.,y)*(1.-smoothstep(1.15,1.7,y)); h = w;"),
		TEXT("float thread = exp2(-14.*v*v), soft = 1.-v*v, fade = pow(1.-s,1.3)*smoothstep(0.,.04,s);\n"
			"return Power*fade*(Tint*(soft*.5+thread*.9)+thread*2.6);")));
	Kit.Surfaces.Add(TEXT("Splash"), MakeSwarm(TEXT("M_VfxSplash"), false, TEXT(
		"float a = r.x*6.2832, d = 385.*sqrt(r.y); p = float3(cos(a)*d,sin(a)*d,-88.);"),
		TEXT("float y = saturate((t-r.z*.72-.154)*5.); w = (16.+44.*sqrt(y))*step(.001,y)*step(y,.999); h = w*.60;"), TEXT(
		"float y = saturate((t-r.z*.72-.154)*5.); float2 q = float2(s*2.-1.,v); float d = length(q);\n"
		"float ring = exp2(-150.*pow(d-.78,2.)), star = pow(saturate(1.-d),4.)*(1.-y);\n"
		"return Power*(1.-y)*(Tint*(ring*.38+star*1.2)+star*star*2.2)*(1.-smoothstep(.85,1.,d));")));
	Kit.Surfaces.Add(TEXT("Rock"), MakeStreakMaterial(TEXT("M_VfxRock"), TEXT(
		"float3 N = normalize(Parameters.TangentToWorld[2]);\n"
		"float2 a = UV*.55;\n"
		"float n = Texture2DSample(Noise,NoiseSampler,a).r, m = Texture2DSample(Noise,NoiseSampler,a*2.6+.31).g, k = Texture2DSample(Noise,NoiseSampler,a*6.3).b;\n"
		// 식은 껍질은 까맣게 그을리고, 갈라진 줄기와 땅을 향한 앞면에서만 녹은 속이 비친다.
		"float vein = exp2(-2600.*pow(n-.22+.12*(m-.22),2.))+.55*exp2(-1500.*pow(m-.22,2.))*smoothstep(.16,.34,k);\n"
		"float lit = saturate(dot(N,float3(-.36,-.52,.77))), front = saturate(.42-.75*N.z);\n"
		"float3 stone = float3(.050,.034,.030)*(.18+1.3*lit)*(.35+2.4*k);\n"
		"return stone+Power*(Tint*(vein*(.25+1.1*front)+.10*front*front*m)+float3(1.,.66,.26)*pow(vein,4.)*(.5+3.*front));"), 0.f, false, BLEND_Opaque, Noise));
	for (const TCHAR* Extra : { TEXT("Rain"), TEXT("Splash"), TEXT("Rock") })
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
