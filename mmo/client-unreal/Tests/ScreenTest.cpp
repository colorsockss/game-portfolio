// Screen/의 엔진 없는 코드(화면 스택, 터치 나눔, 탭과 끌기)를 UE 없이 컴파일해 확인한다. run.mjs가 빌드하고 실행한다.
#include <cstdio>
#include <cstdlib>

#include "Screen/CombatLabels.h"
#include "Screen/MmoScreens.h"
#include "Screen/LootLayout.h"
#include "Screen/OverheadVitals.h"
#include "Screen/ScreenTransition.h"
#include "UiCore/TouchGestures.h"
#include "UiCore/TouchOwners.h"

namespace
{
	int Failures = 0;

	void Expect(bool bCondition, const char* What)
	{
		if (!bCondition)
		{
			std::printf("FAIL: %s\n", What);
			++Failures;
		}
	}

	using UiCore::EInputMode;
	using MmoScreen::EScreen;

	void ImpactClearsOnlyTheProjectedDisc()
	{
		const MmoScreen::FLabelRect Box{ 300., 210., 100., 30. };
		Expect(Box.OpacityNear(300., 160., 20.) == 0.f && Box.OpacityNear(300., 230., 20.) == 0.f, "top and bottom tangency clear the label");
		Expect(Box.OpacityNear(370., 230., 20.) > 0.f && Box.OpacityNear(365., 220., 20.) == 0.f, "distance follows the rounded corner");
		Expect(Box.OpacityNear(300., 152., 20.) == .5f, "soft edge halfway between visible and hidden");
		Expect(Box.OpacityNear(400., 200., 20.) == 1.f && Box.OpacityNear(300., 200., 0.) == 1.f, "remote or missing particle does not fade a label");
	}

	void ClearanceOnlyFadesRedundantVitals()
	{
		MmoScreen::FShotClearance Shot;
		Shot.Start(0., 170., -70., 40., 102.);
		Shot.Start(0., 0., 90., 40., 102.);
		Shot.Start(0., 0., -10., 40., 102.);
		Expect(Shot.Update(.2f, true, 1.f, 1.f) == 1.f, "side, downward and short shots keep the name");
		Shot.Start(.2, 100., -170., 40., 102.);
		Expect(Shot.Update(.4, true, 1.f, 1.f) == 0.f, "overhead shot opens a clear line");
		for (int Pass = 0; Pass < 50; ++Pass)
		{
			Expect(Shot.Update(.91, true, 1.f, 1.f) == 0.f, "extra UI draws do not end the opening");
		}
		Shot.Start(.92, 0., -170., 40., 102.);
		Expect(Shot.Update(.95, true, 1.f, 1.f) == 0.f, "repeated shots stay clear");
		Expect(Shot.Update(2.3, true, 1.f, 1.f) == 1.f, "name returns after release");
		for (int Reason = 0; Reason < 3; ++Reason)
		{
			Shot.Start(3. + Reason, 0., -130., 40., 102.);
			Shot.Update(3.3 + Reason, true, 1.f, 1.f);
			Expect(Shot.Update(3.4 + Reason, Reason != 0, Reason == 1 ? .3f : 1.f, Reason == 2 ? .1f : 1.f) == 1.f,
				"show low vitals or unique status without delay");
		}
	}

	void HealthTrailTracksTheCurrentEntity()
	{
		MmoScreen::FOverheadVitals Bar;
		Bar.Update(.9f, .7f, true, true, .01f);
		Expect(Bar.Trail == .9f && Bar.bSelf && !Bar.bTarget, "no flash on spawn");
		Bar.Update(.4f, .5f, true, false, .02f);
		Bar.Update(.4f, .5f, true, false, .08f);
		Expect(Bar.Health == .4f && Bar.Mana == .5f && Bar.Trail == .9f, "immediate loss and short hold");
		Bar.Update(.4f, .5f, true, false, .20f);
		Expect(Bar.Trail > .6f && Bar.Trail < .7f, "damage trail recedes");
		Bar.Update(.3f, .5f, true, false, .05f);
		Expect(Bar.Trail > .6f, "repeated damage keeps prior trail");
		Bar.Update(.35f, .5f, true, false, .05f);
		Expect(Bar.Trail == .35f, "healing clears trail");
		Bar = {};
		Bar.Update(.2f, -1.f, false, true, .02f);
		Expect(Bar.Trail == .2f && Bar.Mana < 0.f && Bar.bTarget, "reused tag starts clean");
		Bar.Update(.1f, -1.f, false, true, .01f);
		Bar.Update(.1f, -1.f, false, true, 1.f);
		Expect(Bar.Trail == .1f, "target trail expires");
		Bar.Update(.01f, -1.f, false, false, .01f);
		Expect(Bar.Trail == .01f, "bystanders have no trail");
	}

	void LootStaysNearItsPickupPoint()
	{
		using FLayout = MmoScreen::FLootLayout;
		using FSpot = FLayout::FSpot;
		const FSpot Origin{ -340, -70 };
		const auto Squared = [](FSpot A, FSpot B)
		{
			return (A.X - B.X) * (A.X - B.X) + (A.Z - B.Z) * (A.Z - B.Z);
		};
		const int Gap = MmoWorld::Units::FromMeters(.65);
		const int Radius = MmoWorld::Units::FromMeters(.75);
		FLayout Layout;
		std::vector<FSpot> Placed;
		int Traces = 0;
		for (int Index = 0; Index < 7; ++Index)
		{
			const FSpot Next = Layout.Place(Origin, [&](FSpot) { ++Traces; return true; });
			if (!Index)
			{
				Expect(Squared(Next, Origin) == 0 && Traces == 0, "an isolated drop needs no trace or shift");
			}
			Expect(Squared(Next, Origin) <= Radius * Radius, "a drop stays inside its visual radius");
			for (const auto& Previous : Placed)
			{
				Expect(Squared(Next, Previous) >= Gap * Gap, "seven drops can share one pickup point without clipping");
			}
			Placed.push_back(Next);
		}
		FLayout ByWall;
		ByWall.Reserve(Origin);
		const auto Visible = [&](FSpot Spot) { return Spot.X < Origin.X; };
		const FSpot Next = ByWall.Place(Origin, Visible);
		Expect(Visible(Next) && Squared(Next, Origin) >= Gap * Gap, "an incoming drop avoids both old loot and walls");
		const auto Trapped = ByWall.Place(Origin, [](FSpot) { return false; });
		Expect(Squared(Trapped, Origin) == 0, "an enclosed drop stays at its actual location");
	}

	void NumbersSeparateOverTheBoss()
	{
		const MmoScreen::FLabelRect Header{ 640., 92., 606., 92. };
		const MmoScreen::FLabelRect Head{ 640., 59., 76., 38. };
		double PreviousY = 720.;
		for (int Frame = 0; Frame <= 30; ++Frame)
		{
			MmoScreen::FCombatLabels Layout;
			Layout.SetViewport(1280., 720.);
			Layout.ReserveHeader(Header);
			const auto Left = Layout.PlaceNumber(Head, Frame / 30., true, true);
			const auto Right = Layout.PlaceNumber(Head, Frame / 30., false, true);
			Expect(!Header.Overlaps(Left) && !Header.Overlaps(Right) && !Left.Overlaps(Right), "boss numbers clear each other and the banner");
			Expect(Left.X + Left.Width * .5 < Head.X - 64. && Right.X - Right.Width * .5 > Head.X + 64., "both directions leave a clear center");
			Expect(Left.Y < PreviousY && Left.Y == Right.Y, "numbers keep rising below banner");
			PreviousY = Left.Y;
		}
		MmoScreen::FCombatLabels Notices;
		Notices.SetViewport(1280., 720.);
		Notices.ReserveHeader(Header);
		const MmoScreen::FLabelRect Feed{ 1056., 261., 405., 154. };
		Notices.ReservePanel(Feed);
		const auto Target = Notices.Place({ 1031., 191., 114., 35. });
		const auto Hit = Notices.PlaceNumber({ 1097., 211., 63., 26. }, .46, true, true);
		Expect(!Target.Overlaps(Feed) && !Target.Overlaps(Header), "target label avoids a four-line notice feed");
		Expect(!Hit.Overlaps(Feed) && !Hit.Overlaps(Header), "combat numbers avoid both notices and the boss");
		MmoScreen::FCombatLabels Edge;
		Edge.SetViewport(1280., 720.);
		Expect(Edge.PlaceNumber({ 11., 310., 70., 32. }, .25, true, false).X > 40., "left edge sends numbers inward");
		Expect(Edge.PlaceNumber({ 1269., 310., 70., 32. }, .25, false, false).X < 1240., "right edge sends numbers inward");
	}

	void CombatLabelsRespectFixedControls()
	{
		MmoScreen::FCombatLabels Layout;
		Layout.SetViewport(1280., 720.);
		const MmoScreen::FLabelRect Bars{ 208., 70., 385., 58. };
		const MmoScreen::FLabelRect Map{ 115., 282., 190., 190. };
		const MmoScreen::FLabelRect Slots{ 640., 712., 535., 80. };
		Layout.ReservePanel(Bars);
		Layout.ReservePanel(Map);
		Layout.ReservePanel(Slots);
		const auto UnderMap = Layout.Place({ 82., 230., 140., 35. }, false, false, true);
		Expect(UnderMap.Width == 0., "ambient tags hidden behind the minimap");
		const auto Beside = Layout.Place({ 330., 204., 122., 35. }, false, false, true);
		Expect(Beside.X == 330. && Beside.Y == 204., "keep the usable space beside the minimap");
		const auto Corner = Layout.Place({ 70., 42., 126., 35. }, false, false, true);
		Expect(!Corner.Width || !Corner.Overlaps(Bars), "no partial ambient tags across the player bars");
		const auto NextToSlots = Layout.Place({ 910., 690., 100., 35. }, false, false, true);
		Expect(NextToSlots.Width == 0., "ambient tags are hidden rather than pushed off their monster");
		const auto AtEdge = Layout.Place({ 900., 8., 100., 35. }, false, false, true);
		Expect(AtEdge.Width == 0., "ambient tags are not pulled down over the monster's body");
		const auto Outside = Layout.Place({ -4., 344., 108., 37. }, false, false, true);
		Expect(Outside.Width == 0., "offscreen monsters are not pulled into the viewport");
		const auto Right = Layout.Place({ 1278., 10., 120., 37. });
		Expect(Right.X + 60. <= 1280. && Right.Y >= 37., "target stays within the screen");
		const auto Above = Layout.Place({ 604., 694., 86., 32. }, true);
		Expect(!Slots.Overlaps(Above), "damage avoids skill slots");
		const auto Focus = Layout.Place({ 112., 229., 115., 35. });
		Expect(Focus.Width == 115. && !Focus.Overlaps(Map), "the selected target moves clear of the minimap");
	}

	void CombatLabelsAvoidThePlayer()
	{
		MmoScreen::FCombatLabels Combat;
		Combat.SetViewport(1280., 720.);
		const MmoScreen::FLabelRect Name{ 640., 260., 110., 34. };
		const MmoScreen::FLabelRect Enemy{ 645., 340., 148., 32. };
		Expect(!Combat.CoversPlayer(Enemy, false), "no silhouette without a projected player");
		Combat.ReservePlayer(640., 260., 640., 460.);
		Expect(!Combat.CoversPlayer(Name, true), "self name stays above the head");
		Expect(Combat.Place(Name).Y == Name.Y, "player name remains at the projected position");
		Expect(Combat.CoversPlayer(Enemy, false), "a duplicate enemy name across the torso can be hidden");
		const MmoScreen::FLabelRect Edge{ 773., 340., 148., 32. };
		Expect(!Combat.CoversPlayer(Edge, false) && Combat.CoversPlayer(Edge, true), "return margin prevents flicker");
		const auto Status = Combat.Place(Enemy);
		Expect(Status.Width > 0. && !Combat.CoversPlayer(Status, false), "a status label can move beside the torso");
		const auto Hit = Combat.PlaceNumber(Enemy, .2, true, false);
		Expect(!Combat.CoversPlayer(Hit, false), "damage avoids the torso");
		const auto Loot = Combat.Place(Enemy, false, true);
		Expect(!Combat.CoversPlayer(Loot, false), "loot plates clear the hero");
	}

	/** 격자 없이 놓은 표 전부와 견주는 자리 잡기(화면 크기와 피할 자리가 없을 때의 규칙). 격자가 같은 답을 내는지 견주는 기준이다(115). */
	class FBruteLabels
	{
	public:
		MmoScreen::FLabelRect Place(MmoScreen::FLabelRect Anchor, bool bDamage, bool bLoot)
		{
			MmoScreen::FLabelRect Best = Anchor;
			size_t Fewest = (Used.size() + 1) * 2;
			double Shift = 0.;
			for (int Row = 0; Row < (bDamage || bLoot ? 5 : 3); ++Row)
			{
				for (const int Side : { 0, -1, 1, -2, 2 })
				{
					MmoScreen::FLabelRect Box = Anchor;
					if (std::abs(Side) == 2 && Row == 0)
					{
						continue;
					}
					Box.X += Side * (bLoot ? Anchor.Width + 6. : bDamage ? 72. : 58.);
					Box.Y -= Row * (Anchor.Height + 5.);
					if (Box.Y < Box.Height)
					{
						continue;
					}
					size_t Count = 0;
					for (const MmoScreen::FLabelRect& Taken : Used)
					{
						Count += Taken.Overlaps(Box);
					}
					// 전리품은 같은 물건 바로 위의 줄을 옆 칸보다 먼저 쓴다.
					const double Distance = std::abs(Box.X - Anchor.X) + std::abs(Box.Y - Anchor.Y);
					if (Count < Fewest || (bLoot && Count == Fewest && Distance < Shift))
					{
						Best = Box;
						Fewest = Count;
						Shift = Distance;
					}
					if (Count == 0 && (!bLoot || Distance < 1.))
					{
						Used.push_back(Box);
						return Box;
					}
				}
			}
			Used.push_back(Best);
			return Best;
		}

	private:
		std::vector<MmoScreen::FLabelRect> Used;
	};

	void CombatLabelsMatchTheBruteForceLayout()
	{
		// 붐비는 화면(표 300개)을 두 프레임 놓아 본다. 화면 밖과 격자 밖(가장자리 칸에 듦)의 표, 넓은 표도 섞는다.
		MmoScreen::FCombatLabels Grid;
		uint32_t Seed = 12345;
		const auto Next = [&Seed](uint32_t Range) { Seed = Seed * 1664525u + 1013904223u; return static_cast<double>((Seed >> 8) % Range); };
		bool bSame = true;
		for (int Frame = 0; Frame < 2; ++Frame)
		{
			Grid.Clear();
			FBruteLabels Brute;
			for (int Index = 0; Index < 300; ++Index)
			{
				const bool bWide = Index % 37 == 0;
				const bool bFar = Index % 53 == 0;
				const MmoScreen::FLabelRect Anchor{ bFar ? 5000. + Next(400) : Next(700) - 150. + Frame * 300., bFar ? 2500. + Next(200) : Next(500) - 100.,
					bWide ? 420. : 88. + Next(60), 30. + Next(20) };
				const bool bDamage = Index % 5 == 0;
				const bool bLoot = Index % 7 == 0 && !bDamage;
				const MmoScreen::FLabelRect A = Grid.Place(Anchor, bDamage, bLoot);
				const MmoScreen::FLabelRect B = Brute.Place(Anchor, bDamage, bLoot);
				bSame = bSame && A.X == B.X && A.Y == B.Y && A.Width == B.Width && A.Height == B.Height;
			}
		}
		Expect(bSame, "the grid places every label where the brute-force layout does, also after a clear");
	}

	void CombatLabelsKeepTheTargetReadable()
	{
		MmoScreen::FCombatLabels AtTop;
		const MmoScreen::FLabelRect Header{ 600., 76., 430., 76. };
		Expect(!AtTop.HeaderDisplaces({ 600., 48., 140., 32. }, true), "no stale suppression without a header");
		AtTop.ReserveHeader(Header);
		Expect(AtTop.HeaderDisplaces({ 600., 83., 140., 32. }, false), "duplicate name would move onto torso");
		Expect(AtTop.HeaderDisplaces({ 600., -8., 140., 32. }, false), "offscreen duplicate stays offscreen");
		Expect(!AtTop.HeaderDisplaces({ 245., 66., 115., 32. }, false), "side tags have space");
		Expect(!AtTop.HeaderDisplaces({ 600., 117., 140., 32. }, false), "visible tag can approach banner");
		Expect(AtTop.HeaderDisplaces({ 600., 117., 140., 32. }, true), "hidden tag tolerates camera shake");
		Expect(!AtTop.HeaderDisplaces({ 600., 124., 140., 32. }, true), "hidden tag returns when space opens");
		const auto Name = AtTop.Place({ 600., 83., 140., 32. });
		const auto Damage = AtTop.Place({ 600., 29., 54., 30. }, true);
		Expect(!Name.Overlaps(Header) && !Damage.Overlaps(Header) && !Damage.Overlaps(Name), "combat text clears the target HUD");
		Expect(AtTop.Place({ 245., 66., 115., 32. }).Y == 66., "labels outside the target HUD retain their height");

		MmoScreen::FCombatLabels Layout;
		const auto Self = Layout.Place({ 600., 410., 100., 34. });
		const auto Target = Layout.Place({ 587., 409., 110., 32. });
		const auto Nearby = Layout.Place({ 549., 400., 96., 32. });
		const auto Fourth = Layout.Place({ 552., 399., 96., 32. });
		Expect(!Fourth.Overlaps(Self) && !Fourth.Overlaps(Target) && !Fourth.Overlaps(Nearby), "a fourth melee label has a lateral escape");
		const auto Hit = Layout.Place({ 587., 366., 58., 30. }, true);
		Expect(Self.Y == 410. && !Self.Overlaps(Target), "self stays anchored when a target is adjacent");
		Expect(!Nearby.Overlaps(Target) && !Nearby.Overlaps(Self), "a third label uses the next free lane");
		Expect(!Hit.Overlaps(Self) && !Hit.Overlaps(Target) && !Hit.Overlaps(Nearby), "damage avoids the occupied labels");
		Expect(!Layout.Place(Hit, true).Overlaps(Hit), "simultaneous hits use separate positions");

		MmoScreen::FCombatLabels Road;
		Road.SetViewport(1280., 720.);
		const MmoScreen::FLabelRect Purse{ 405., 310., 62., 35. };
		Road.ReserveDrop(Purse);
		const auto Coin = Road.Place({ 400., 300., 105., 30. }, false, true);
		Expect(!Coin.Overlaps(Purse) && Coin.X == 400. && Coin.Y == 265., "loot stacks upward instead of hiding the next purse");
		MmoScreen::FCombatLabels Loot;
		const auto Actor = Loot.Place({ 400., 300., 105., 40. });
		std::vector<MmoScreen::FLabelRect> Drops{ Actor };
		for (int Index = 0; Index < 9; ++Index)
		{
			const auto Label = Loot.Place({ 400., 300., 142., 30. }, false, true);
			for (const auto& Previous : Drops)
			{
				Expect(!Label.Overlaps(Previous), "loot labels clear the player and adjacent stacks");
			}
			Drops.push_back(Label);
		}
		MmoScreen::FCombatLabels Crowd;
		std::vector<MmoScreen::FLabelRect> Placed;
		for (int Index = 0; Index < 6; ++Index)
		{
			Placed.push_back(Crowd.Place({ 600. + (Index % 2) * 21., 410. - (Index / 2) * 36., 100., 33. }));
		}
		for (int Index = 0; Index < 5; ++Index)
		{
			const auto Number = Crowd.Place({ 600., 364., 46., 27. }, true);
			for (const auto& Other : Placed)
			{
				Expect(!Number.Overlaps(Other), "a burst of five hits clears the melee cluster");
			}
			Placed.push_back(Number);
		}
	}

	void LoadingWaitsForTheDestination()
	{
		MmoScreen::FScreenTransition Cover;
		Cover.Begin(EScreen::Login);
		Expect(Cover.Advance(.5, false, false) == 1., "wait for the login widget");
		Expect(Cover.Advance(.5, true, false) == 1., "keep one full ready frame");
		const double Fade = Cover.Advance(.5, true, false);
		Expect(Fade > 0. && Fade < 1., "a slow frame cannot skip the fade");

		Cover.Begin(EScreen::CharacterSelect);
		Expect(Cover.Advance(.6, true, false) == 1., "wait for a character list, even with a cached widget");
		Cover.ReceivedList();
		Expect(Cover.Advance(.1, false, false) == 1., "the list alone cannot reveal a missing widget");
		Expect(Cover.Advance(.1, true, false) == 1. && Cover.Advance(.1, true, false) < 1., "an empty list is ready too");
		Cover.Begin(EScreen::CharacterSelect);
		Cover.Advance(.5, true, true);
		Expect(Cover.Advance(.5, true, true) == 1., "returning to selection needs a fresh list");

		Cover.Begin(EScreen::Hud);
		Expect(Cover.Advance(.5, true, false) == 1., "a HUD without the field is not ready");
		Cover.Advance(.1, true, true);
		Expect(Cover.Advance(.1, true, true) < 1., "reveal the field when ready");
		Expect(Cover.Advance(.1, true, false) == 1., "restore the cover when the camera is lost");
		for (int Frame = 0; Frame < 6; ++Frame)
		{
			Cover.Advance(.05, true, true);
		}
		Expect(!Cover.Active(), "release input after fading");
		Cover.Begin(EScreen::Hud);
		Cover.End();
		Expect(!Cover.Active() && Cover.Advance(.1, false, false) == 0., "rejection immediately exposes the error");
		Cover.Begin(EScreen::Login);
		Cover.Advance(12., false, false);
		Expect(!Cover.Active(), "a missing asset cannot block input forever");
	}

	void LoginThenGame()
	{
		UiCore::FScreenStack Stack(&MmoScreen::RuleOf);
		Expect(Stack.InputMode() == EInputMode::Game && !Stack.BackTarget(), "an empty stack is the game with nothing to close");

		Stack.Open(EScreen::Login);
		Expect(Stack.InputMode() == EInputMode::Ui, "the login screen takes all input");
		Expect(!Stack.BackTarget(), "back does not close the login screen");

		Stack.Close(EScreen::Login);
		Stack.Open(EScreen::Hud);
		Expect(Stack.InputMode() == EInputMode::Game && !Stack.BackTarget(), "the HUD leaves input to the game and is not closed by back");
	}

	void BackClosesTheTopFirst()
	{
		UiCore::FScreenStack Stack(&MmoScreen::RuleOf);
		Stack.Open(EScreen::Hud);
		Stack.Open(EScreen::Settings);
		Expect(Stack.InputMode() == EInputMode::Window, "an open window stops the character");
		Stack.Open(EScreen::Confirm);
		Expect(Stack.BackTarget() == EScreen::Confirm, "back closes the popup first");

		Stack.Close(*Stack.BackTarget());
		Expect(Stack.BackTarget() == EScreen::Settings, "then the window under it");

		Stack.Close(*Stack.BackTarget());
		Expect(!Stack.BackTarget() && Stack.InputMode() == EInputMode::Game, "then nothing, and the game has input again");
		Expect(MmoScreen::BackOf(Stack, true) == MmoScreen::EBack::ReleaseTarget, "with no window open back releases the target");
		Expect(MmoScreen::BackOf(Stack, false) == MmoScreen::EBack::OpenSettings, "with no target either back opens the settings");
		Stack.Open(EScreen::Settings);
		Expect(MmoScreen::BackOf(Stack, true) == MmoScreen::EBack::Close, "an open window is closed before the target is released");
		Stack.Close(EScreen::Settings);
		Stack.Open(EScreen::Death);
		Expect(Stack.InputMode() == EInputMode::Window && MmoScreen::BackOf(Stack, true) == MmoScreen::EBack::ReleaseTarget,
			"the death screen stops the character and back does not close it");
		Stack.Close(EScreen::Death);
	}

	void PopupWinsOverALaterWindow()
	{
		UiCore::FScreenStack Stack(&MmoScreen::RuleOf);
		Stack.Open(EScreen::Confirm);
		Stack.Open(EScreen::Settings);
		Expect(Stack.BackTarget() == EScreen::Confirm, "a popup is above a window opened after it");
	}

	void OpeningAgainMovesToTheTop()
	{
		UiCore::FScreenStack Stack(&MmoScreen::RuleOf);
		Stack.Open(EScreen::Hud);
		Stack.Open(EScreen::Settings);
		Stack.Open(EScreen::Hud);
		Expect(Stack.Opened().size() == 2 && Stack.Opened().back() == EScreen::Hud, "opening an open screen does not duplicate it and moves it last");

		Stack.Close(EScreen::Confirm);
		Expect(Stack.Opened().size() == 2, "closing a closed screen does nothing");
		Expect(Stack.IsOpen(EScreen::Settings) && !Stack.IsOpen(EScreen::Confirm), "IsOpen follows the stack");
	}

	void CharacterSelectionTakesInputAndCreateClosesWithBack()
	{
		UiCore::FScreenStack Stack(&MmoScreen::RuleOf);
		Stack.Open(EScreen::CharacterSelect);
		Expect(Stack.InputMode() == EInputMode::Ui && !Stack.BackTarget(), "character selection takes input and back does not close it");
		Stack.Open(EScreen::CharacterCreate);
		Expect(Stack.BackTarget() == EScreen::CharacterCreate, "back closes character creation");
		Stack.Close(EScreen::CharacterCreate);
		Expect(Stack.InputMode() == EInputMode::Ui, "closing creation keeps the selection screen's input");
	}

	void QuantityIsAPopupClosedByBack()
	{
		UiCore::FScreenStack Stack(&MmoScreen::RuleOf);
		Stack.Open(EScreen::Hud);
		Stack.Open(EScreen::Quantity);
		Expect(Stack.InputMode() == EInputMode::Window && Stack.BackTarget() == EScreen::Quantity, "the quantity popup stops the hands and closes with back");
	}

	// 누른 순간 정해진 주인은 뗄 때까지 바뀌지 않고, 세 손가락이 저마다 다른 주인을 가진다.
	void FingersKeepTheirOwnerUntilReleased()
	{
		using UiCore::ETouchOwner;
		UiCore::FTouchOwners Owners;
		Expect(Owners.Claim(0, ETouchOwner::Joystick), "the joystick takes the first finger");
		Expect(Owners.Claim(1, ETouchOwner::Button), "a button takes the second finger");
		Expect(Owners.Claim(2, ETouchOwner::Camera), "the camera takes the third finger");
		Expect(Owners.OwnerOf(0) == ETouchOwner::Joystick && Owners.OwnerOf(1) == ETouchOwner::Button && Owners.OwnerOf(2) == ETouchOwner::Camera,
			"three fingers have three owners");

		Expect(!Owners.Claim(2, ETouchOwner::Button) && Owners.OwnerOf(2) == ETouchOwner::Camera, "a camera finger sliding over a button stays the camera's");
		Expect(Owners.Claim(0, ETouchOwner::Joystick), "claiming again by the same owner keeps it");

		Owners.Release(2);
		Expect(Owners.OwnerOf(2) == ETouchOwner::None, "lifting a finger frees it");
		Expect(Owners.Claim(2, ETouchOwner::Button) && Owners.OwnerOf(2) == ETouchOwner::Button, "the next press decides the new owner");
		Expect(!Owners.Claim(10, ETouchOwner::Camera) && !Owners.Claim(-1, ETouchOwner::Camera), "fingers outside the range have no owner");
	}

	void LoginWinsOverWindows()
	{
		UiCore::FScreenStack Stack(&MmoScreen::RuleOf);
		Stack.Open(EScreen::Settings);
		Stack.Open(EScreen::Login);
		Expect(Stack.InputMode() == EInputMode::Ui, "the login screen takes input even over a window");
	}
}

namespace
{
	/** 짧게 누르고 거의 움직이지 않으면 탭(누른 자리), 많이 움직였거나 오래 눌렀거나 두 손가락 벌리기에 쓴 손가락은 탭이 아니다. */
	void TapsAndDragsAreTold()
	{
		using UiCore::FTouchGestures;
		FTouchGestures Gestures;
		double X = 0;
		double Y = 0;
		Gestures.Down(0, 100, 200, 1.0);
		Expect(!Gestures.Move(0, 110, 205), "a small move is not a drag");
		Expect(Gestures.Up(0, 1.2, X, Y) && X == 100 && Y == 200, "a short press is a tap at where it went down");

		Gestures.Down(1, 100, 200, 2.0);
		Expect(Gestures.Move(1, 130, 200), "moving past the threshold is a drag");
		Expect(Gestures.Move(1, 101, 200), "a drag stays a drag after coming back");
		Expect(!Gestures.Up(1, 2.1, X, Y), "a drag is not a tap");

		Gestures.Down(2, 0, 0, 3.0);
		Expect(!Gestures.Up(2, 3.0 + FTouchGestures::TapSeconds + 0.01, X, Y), "a long press is not a tap");

		Gestures.Down(3, 0, 0, 4.0);
		Gestures.MarkDrag(3);
		Expect(!Gestures.Up(3, 4.1, X, Y), "a pinching finger is not a tap");
		Expect(!Gestures.Up(4, 4.1, X, Y), "a finger that never went down is not a tap");
	}
}

	/** 한꺼번에 닫는 목록은 표가 낸다: 죽으면 창과 팝업만, 캐릭터 선택으로 가면 월드의 화면 모두(사망 화면과 수량 창까지), 끊기면 로그인 말고 모두. */
	void LeavingClosesByScope()
	{
		using MmoScreen::ELeave;
		UiCore::FScreenStack Stack(&MmoScreen::RuleOf);
		Stack.Open(EScreen::Hud);
		Stack.Open(EScreen::Inventory);
		Stack.Open(EScreen::Quantity);
		Expect(MmoScreen::ClosedBy(Stack, ELeave::Died) == std::vector<EScreen>({ EScreen::Quantity, EScreen::Inventory }), "dying closes windows and popups, last opened first, and keeps the HUD");
		Stack.Close(EScreen::Quantity);
		Stack.Close(EScreen::Inventory);
		Stack.Open(EScreen::Death);
		Stack.Open(EScreen::Settings);
		Stack.Open(EScreen::Confirm);
		Expect(MmoScreen::ClosedBy(Stack, ELeave::LeftWorld) == std::vector<EScreen>({ EScreen::Confirm, EScreen::Settings, EScreen::Death, EScreen::Hud }),
			"leaving the world closes every world screen, the death screen included");
		UiCore::FScreenStack Front(&MmoScreen::RuleOf);
		Front.Open(EScreen::Login);
		Front.Open(EScreen::CharacterSelect);
		Front.Open(EScreen::CharacterCreate);
		Expect(MmoScreen::ClosedBy(Front, ELeave::LeftWorld).empty(), "leaving the world closes no front screen");
		Expect(MmoScreen::ClosedBy(Front, ELeave::Disconnected) == std::vector<EScreen>({ EScreen::CharacterCreate, EScreen::CharacterSelect }), "a disconnect closes everything but the login screen");
		Expect(MmoScreen::ClosedBy(Stack, ELeave::Disconnected).size() == 4, "a disconnect closes every world screen too");
		// 화면이 늘어도 규칙이 빠지지 않는다: 창과 팝업은 모두 죽을 때 닫힌다(HUD 층과 앞 화면, 사망 화면만 남음).
		for (int Index = 0; Index <= static_cast<int>(EScreen::Guide); ++Index)
		{
			const EScreen Screen = static_cast<EScreen>(Index);
			const MmoScreen::FScreen& Row = MmoScreen::ScreenOf(Screen);
			const bool bStays = Row.Scope != MmoScreen::EScope::Window;
			Expect(bStays == (Row.Rule.Mode == EInputMode::Ui || Screen == EScreen::Hud || Screen == EScreen::Death), "only front screens, the HUD and the death screen survive dying");
		}
	}

int main()
{
	ImpactClearsOnlyTheProjectedDisc();
	ClearanceOnlyFadesRedundantVitals();
	HealthTrailTracksTheCurrentEntity();
	LootStaysNearItsPickupPoint();
	NumbersSeparateOverTheBoss();
	CombatLabelsRespectFixedControls();
	CombatLabelsKeepTheTargetReadable();
	CombatLabelsAvoidThePlayer();
	CombatLabelsMatchTheBruteForceLayout();
	LoadingWaitsForTheDestination();
	LoginThenGame();
	BackClosesTheTopFirst();
	PopupWinsOverALaterWindow();
	OpeningAgainMovesToTheTop();
	LoginWinsOverWindows();
	CharacterSelectionTakesInputAndCreateClosesWithBack();
	QuantityIsAPopupClosedByBack();
	FingersKeepTheirOwnerUntilReleased();
	TapsAndDragsAreTold();
	LeavingClosesByScope();
	if (Failures > 0)
	{
		return EXIT_FAILURE;
	}
	std::printf("Screen tests passed\n");
	return EXIT_SUCCESS;
}
