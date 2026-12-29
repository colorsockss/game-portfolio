// 뷰모델과 위젯의 바인딩(Bind)을 엔진 안에서 확인하는 자동 테스트. 엔진 없는 테스트(Tests/run.mjs)가 볼 수 없는 것만 둔다:
// 뷰모델이 값이 달라진 필드만 알리는지, 위젯의 Bind가 실제로 위젯에 값을 넣는지(이름으로 찾는 위젯이 블루프린트에 있는지도 여기서 걸린다).
// 에디터 타깃을 빌드하고 위젯을 생성한 뒤 `UnrealEditor-Cmd … -ExecCmds="Automation RunTests Mmo; Quit"`로 돌린다(mmo/MANUAL.md의 명령 표).
#include "Misc/AutomationTest.h"
#include "Misc/App.h"
#include "Screen/MmoScreens.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "CommonInputSettings.h"
#include "ICommonInputModule.h"
#include "Components/Image.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Components/TileView.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Net/MmoSession.h"
#include "Screen/TradeViews.h"
#include "UI/MmoEnchantWidget.h"
#include "UI/MmoItemDetailWidget.h"
#include "UI/MmoItemSlotWidget.h"
#include "UI/MmoUiPaths.h"
#include "UI/ViewModels/MmoFrontViewModels.h"
#include "UI/ViewModels/MmoInventoryViewModel.h"
#include "UI/ViewModels/MmoItemDetailViewModel.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoPartyViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"

namespace
{
	/** 인벤토리의 그 칸에 아이템을 넣는 InventoryChanged를 모델에 반영한다. */
	void PutItem(UMmoSession& Session, uint32 Index, uint32 ItemId, uint32 Count, uint64 Gold = 0)
	{
		portfolio::mmo::Packet Packet;
		portfolio::mmo::ItemSlot* Slot = Packet.mutable_inventory_changed()->add_slots();
		Slot->set_index(Index);
		Slot->set_item_id(ItemId);
		Slot->set_count(Count);
		Packet.mutable_inventory_changed()->set_gold(Gold);
		Session.Inventory().Apply(Packet);
	}

	/** 그 위젯 블루프린트를 만들어 뷰모델을 묶고(Bind) Slate 위젯까지 만든다. */
	template <typename TWidget, typename TViewModel>
	TWidget* CreateBound(FAutomationTestBase& Test, UGameInstance& Game, const TCHAR* Package, TViewModel& ViewModel, TArray<TSharedRef<SWidget>>& Slate)
	{
		UClass* Class = MmoUiPaths::ClassOf(Package).TryLoadClass<TWidget>();
		if (!Test.TestNotNull(FString::Printf(TEXT("%s exists (run MmoCreateWidgets)"), Package), Class))
		{
			return nullptr;
		}
		// 화면 위젯은 CommonUI의 뒤로 가기 액션을 찾는다. 게임에서는 로컬 플레이어의 입력 서브시스템이 입력 데이터를 불러오지만 테스트에는 플레이어가 없다.
		ICommonInputModule::GetSettings().LoadData();
		TWidget* Widget = CreateWidget<TWidget>(&Game, Class);
		Widget->Bind(ViewModel);
		Slate.Add(Widget->TakeWidget());
		return Widget;
	}

	/** 뷰모델의 모든 필드에 걸어 알린 횟수를 센다. */
	void CountNotifications(UMmoViewModel& ViewModel, int32& Count)
	{
		ViewModel.GetFieldNotificationDescriptor().ForEachField(ViewModel.GetClass(), [&ViewModel, &Count](UE::FieldNotification::FFieldId Field)
		{
			ViewModel.AddFieldValueChangedDelegate(Field, INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda(
				[&Count](UObject*, UE::FieldNotification::FFieldId) { ++Count; }));
			return true;
		});
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoRosterTest, "Mmo.ViewModel.Roster", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoRosterTest::RunTest(const FString& Parameters)
{
	// 직업 표시는 번역한 문자열을 해석하지 않고 목록에서 직접 받는다.
	UMmoCharacterSlotViewModel* Slot = NewObject<UMmoCharacterSlotViewModel>();
	int32 Count = 0;
	CountNotifications(*Slot, Count);
	const FText Name = FText::FromString(TEXT("Test"));
	const FText Detail = FText::FromString(TEXT("Detail"));
	Slot->Set(Name, Detail, true, true, portfolio::mmo::CHARACTER_CLASS_MAGE);
	Count = 0;
	Slot->Set(Name, Detail, true, true, portfolio::mmo::CHARACTER_CLASS_MAGE);
	TestEqual(TEXT("Same slot does not redraw the badge"), Count, 0);
	Slot->Set(Name, Detail, true, true, portfolio::mmo::CHARACTER_CLASS_ARCHER);
	TestEqual(TEXT("Only the class changed"), Count, 1);
	TestEqual(TEXT("Shows archer"), Slot->CharacterClass, int32(portfolio::mmo::CHARACTER_CLASS_ARCHER));
	Slot->Set(Name, Detail, true, false, portfolio::mmo::CHARACTER_CLASS_ARCHER);
	TestEqual(TEXT("Selection change notifies once"), Count, 2);
	Slot->Set(FText::GetEmpty(), FText::GetEmpty(), false, false, 0);
	TestEqual(TEXT("Empty slot clears the crest"), Slot->CharacterClass, 0);
	TestFalse(TEXT("No highlight on an empty slot"), Slot->bSelected);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoInventoryViewModelTest, "Mmo.ViewModel.Inventory", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoInventoryViewModelTest::RunTest(const FString& Parameters)
{
	// 세션(게임 인스턴스의 서브시스템)을 서버 없이 쓴다. 기획 데이터는 저장소의 생성물을 읽는다.
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	Game->InitializeStandalone();
	UWorld* World = Game->GetWorld();
	UMmoSession* Session = Game->GetSubsystem<UMmoSession>();
	const portfolio::mmo::data::ItemsRow* Stackable = nullptr;
	for (const portfolio::mmo::data::ItemsRow& Row : Session->Data().Items.rows())
	{
		if (Row.stackable())
		{
			Stackable = &Row;
			break;
		}
	}
	if (TestNotNull(TEXT("the data tables have a stackable item"), Stackable))
	{
		UMmoInventoryViewModel* Inventory = NewObject<UMmoInventoryViewModel>(Session);
		Inventory->Refresh(*Session);
		TestEqual(TEXT("one slot viewmodel per inventory slot"), Inventory->GetSlots().Num(), static_cast<int32>(Session->Data().Constants.inventory_slots()));

		UMmoItemSlotViewModel* First = Inventory->GetSlots()[0];
		UMmoItemSlotViewModel* Second = Inventory->GetSlots()[1];
		int32 FirstNotified = 0;
		int32 SecondNotified = 0;
		CountNotifications(*First, FirstNotified);
		CountNotifications(*Second, SecondNotified);

		PutItem(*Session, 0, Stackable->id(), 3);
		Inventory->Refresh(*Session);
		TestEqual(TEXT("the filled slot shows the item"), First->ShownItem(), Stackable->id());
		TestTrue(TEXT("the filled slot notifies"), FirstNotified > 0);
		TestEqual(TEXT("an untouched slot does not notify"), SecondNotified, 0);

		// 같은 내용이 다시 오면 인벤토리의 판은 오르지만 보이는 값은 그대로다.
		FirstNotified = 0;
		PutItem(*Session, 0, Stackable->id(), 3);
		Inventory->Refresh(*Session);
		TestEqual(TEXT("the same content does not notify"), FirstNotified, 0);

		PutItem(*Session, 0, Stackable->id(), 4);
		Inventory->Refresh(*Session);
		TestEqual(TEXT("a new count notifies only the count"), FirstNotified, 1);

		// 바인딩: 칸 위젯에 뷰모델을 넣으면 수의 글이 채워지고, 뷰모델이 바뀌면 따라 바뀐다.
		// Slate 위젯은 끝까지 잡아 둔다(놓으면 위젯의 Slate 쪽이 해제된다).
		TArray<TSharedRef<SWidget>> Slate;
		if (UUserWidget* Widget = CreateBound<UMmoItemSlotWidget>(*this, *Game, MmoUiPaths::ItemSlot, *First, Slate))
		{
			const UBorder* Grade = Cast<UBorder>(Widget->GetWidgetFromName(TEXT("GradeBorder")));
			const UTexture2D* Lining = Grade ? Cast<UTexture2D>(Grade->Background.GetResourceObject()) : nullptr;
			if (TestNotNull(TEXT("slot uses a baked lining under the icon"), Lining))
			{
				TestTrue(TEXT("slot lining uses the shared UI asset"), Lining->GetName() == TEXT("T_ItemTile")
					&& Lining->LODGroup == TEXTUREGROUP_UI && Lining->Filter == TF_Trilinear);
#if WITH_EDITORONLY_DATA
				TestTrue(TEXT("slot source bakes the lining with mips"), Lining->Source.GetSizeX() == 128
					&& Lining->Source.GetSizeY() == 128 && Lining->MipGenSettings == TMGS_SimpleAverage);
#endif
				// NullRHI는 플랫폼 데이터를 만들지 않는다. 렌더러가 있을 때는 빌드를 기다린 뒤 실제 밉까지 검사한다.
				if (FApp::CanEverRender())
				{
					const FTexturePlatformData* Built = Lining->GetPlatformData();
					if (TestNotNull(TEXT("slot lining has render data"), Built))
					{
						TestEqual(TEXT("slot lining width"), Built->SizeX, 128);
						TestEqual(TEXT("slot lining height"), Built->SizeY, 128);
						TestEqual(TEXT("slot lining renders all eight levels"), Built->Mips.Num(), 8);
					}
				}
			}
			const UTextBlock* CountText = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("CountText")));
			if (TestNotNull(TEXT("the slot widget has a count text"), CountText))
			{
				TestEqual(TEXT("the binding fills the count"), CountText->GetText().ToString(), FString(TEXT("4")));
				PutItem(*Session, 0, Stackable->id(), 7);
				Inventory->Refresh(*Session);
				TestEqual(TEXT("the binding follows the viewmodel"), CountText->GetText().ToString(), FString(TEXT("7")));
			}
		}

		// 상세 창: 글과 함께 아이템에 맞지 않는 버튼의 감춤(자식 위젯의 Visibility)까지 바인딩이 넣는다.
		UMmoItemDetailViewModel* Detail = NewObject<UMmoItemDetailViewModel>(Session);
		TestTrue(TEXT("the detail shows a filled slot"), Detail->Show(*Session, 0, false));
		if (UUserWidget* Widget = CreateBound<UMmoItemDetailWidget>(*this, *Game, *MmoUiPaths::Screen(MmoScreen::EScreen::ItemDetail), *Detail, Slate))
		{
			const UTextBlock* NameText = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("NameText")));
			const UWidget* EquipButton = Widget->GetWidgetFromName(TEXT("EquipButton"));
			if (TestNotNull(TEXT("the detail widget has a name"), NameText) && TestNotNull(TEXT("the detail widget has an equip button"), EquipButton))
			{
				TestFalse(TEXT("the binding fills the name"), NameText->GetText().IsEmpty());
				TestEqual(TEXT("a stackable item hides the equip button"), EquipButton->GetVisibility(), ESlateVisibility::Collapsed);
			}
		}
	}
	Game->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoPartyViewModelTest, "Mmo.ViewModel.Party", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoPartyViewModelTest::RunTest(const FString& Parameters)
{
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	Game->InitializeStandalone();
	UWorld* World = Game->GetWorld();
	UMmoSession* Session = Game->GetSubsystem<UMmoSession>();

	// HUD의 파티원 칸: 파티원이 든 칸만 알리고, 파티가 그대로면 알리지 않고, 체력이 오면 그 칸의 체력만 알린다.
	UMmoPartyViewModel* Party = NewObject<UMmoPartyViewModel>(Session);
	Party->Refresh(*Session);
	TestEqual(TEXT("one cell per other party member"), Party->GetCells().Num(), static_cast<int32>(portfolio::mmo::CONSTANT_MAX_PARTY_SIZE) - 1);
	int32 FirstNotified = 0;
	int32 SecondNotified = 0;
	CountNotifications(*Party->GetCells()[0], FirstNotified);
	CountNotifications(*Party->GetCells()[1], SecondNotified);

	portfolio::mmo::Packet State;
	State.mutable_party_state()->set_party_id(1);
	State.mutable_party_state()->set_leader_id(5);
	portfolio::mmo::PartyMember* Member = State.mutable_party_state()->add_members();
	Member->set_id(5);
	Member->set_name("hero");
	Session->Party().Apply(State);
	Party->Refresh(*Session);
	TestEqual(TEXT("the member's cell shows and names it"), FirstNotified, 2);
	TestEqual(TEXT("an empty cell does not notify"), SecondNotified, 0);

	FirstNotified = 0;
	Party->Refresh(*Session);
	TestEqual(TEXT("an unchanged party does not notify"), FirstNotified, 0);

	portfolio::mmo::Packet Vitals;
	portfolio::mmo::PartyMemberVital* Vital = Vitals.mutable_party_member_vitals()->add_members();
	Vital->set_id(5);
	Vital->set_hp(40);
	Vital->set_max_hp(100);
	Session->Party().Apply(Vitals);
	Party->Refresh(*Session);
	TestEqual(TEXT("new vitals notify only the health"), FirstNotified, 1);

	Game->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMmoTradeViewModelTest, "Mmo.ViewModel.Trade", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMmoTradeViewModelTest::RunTest(const FString& Parameters)
{
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	Game->InitializeStandalone();
	UWorld* World = Game->GetWorld();
	UMmoSession* Session = Game->GetSubsystem<UMmoSession>();
	TArray<TSharedRef<SWidget>> Slate;

	// 상점: 사기 목록은 Shops의 줄만큼이다. 첫 상품을 고른다(여는 함수는 내 직업을 보려고 로컬 플레이어의 세션을 찾는다). 골드가 없으면 버튼이 꺼진 채이고, 골드가 오면 버튼의 필드를 한 번 알린다.
	// (창 위젯은 열릴 때 로컬 플레이어의 화면 관리자를 찾으므로 플레이어 없는 이 테스트에서는 만들지 않는다.)
	UMmoShopViewModel* Shop = NewObject<UMmoShopViewModel>(Session);
	Shop->Refresh(*Session);
	TestEqual(TEXT("one buy entry per shop row"), Shop->GetBuyEntries().Num(), Session->Data().Shops.rows_size());
	if (TestTrue(TEXT("the data tables have a shop row"), Session->Data().Shops.rows_size() > 0))
	{
		int32 Allowed = 0;
		Shop->AddFieldValueChangedDelegate(UMmoShopViewModel::FFieldNotificationClassDescriptor::bActAllowed,
			INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda([&Allowed](UObject*, UE::FieldNotification::FFieldId) { ++Allowed; }));
		Shop->PickBuy(Session->Data().Shops.rows(0).item_id());
		Shop->Refresh(*Session);
		TestEqual(TEXT("without gold the button stays off"), Allowed, 0);
		PutItem(*Session, 0, 0, 0, Session->Data().Shops.rows(0).price());
		Shop->Refresh(*Session);
		TestEqual(TEXT("with the gold the button turns on"), Allowed, 1);
		Shop->Refresh(*Session);
		TestEqual(TEXT("an unchanged inventory does not notify"), Allowed, 1);
	}

	// 강화: 대상 목록(장비만)을 바인딩이 목록 위젯에 넣고, 대상의 수가 그대로면 목록을 다시 넣지 않는다.
	const portfolio::mmo::data::ItemsRow* Gear = nullptr;
	const portfolio::mmo::data::ItemsRow* Other = nullptr;
	for (const portfolio::mmo::data::ItemsRow& Row : Session->Data().Items.rows())
	{
		(Row.kind() == portfolio::mmo::data::ITEM_KIND_EQUIPMENT ? Gear : Other) = &Row;
	}
	if (TestNotNull(TEXT("the data tables have equipment"), Gear) && TestNotNull(TEXT("the data tables have other items"), Other))
	{
		UMmoEnchantViewModel* Enchant = NewObject<UMmoEnchantViewModel>(Session);
		Enchant->Open(0);
		PutItem(*Session, 0, Other->id(), 1);
		PutItem(*Session, 1, Gear->id(), 1);
		PutItem(*Session, 2, Gear->id(), 1);
		Enchant->Refresh(*Session);
		if (UUserWidget* Widget = CreateBound<UMmoEnchantWidget>(*this, *Game, *MmoUiPaths::Screen(MmoScreen::EScreen::Enchant), *Enchant, Slate))
		{
			const UTileView* Targets = Cast<UTileView>(Widget->GetWidgetFromName(TEXT("Targets")));
			if (TestNotNull(TEXT("the enchant widget has a target list"), Targets))
			{
				TestEqual(TEXT("the binding lists only the equipment"), Targets->GetNumItems(), 2);
				int32 Notified = 0;
				Enchant->AddFieldValueChangedDelegate(UMmoEnchantViewModel::FFieldNotificationClassDescriptor::Targets,
					INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateLambda([&Notified](UObject*, UE::FieldNotification::FFieldId) { ++Notified; }));
				PutItem(*Session, 0, Other->id(), 2);
				Enchant->Refresh(*Session);
				TestEqual(TEXT("the same targets do not reset the list"), Notified, 0);
				PutItem(*Session, 3, Gear->id(), 1);
				Enchant->Refresh(*Session);
				TestEqual(TEXT("a new target resets the list once"), Notified, 1);
				TestEqual(TEXT("the binding follows the targets"), Targets->GetNumItems(), 3);
				const UImage* Picture = Cast<UImage>(Widget->GetWidgetFromName(TEXT("PictureImage")));
				if (TestNotNull(TEXT("the enchant widget has a picture"), Picture))
				{
					TestEqual(TEXT("opening picks the first equipment"), Picture->GetBrush().DrawAs.GetValue(), ESlateBrushDrawType::Image);
					Enchant->Pick(*CastChecked<UMmoItemSlotViewModel>(Enchant->Targets[0]));
					Enchant->Refresh(*Session);
					TestEqual(TEXT("the picked equipment is drawn"), Picture->GetBrush().DrawAs.GetValue(), ESlateBrushDrawType::Image);
					TestNotNull(TEXT("the picture is the item icon"), Picture->GetBrush().GetResourceObject());
					// 강화에 실패해 사라진 자리를 다음 장비로 채우면 그것을 잘못 강화하게 된다.
					PutItem(*Session, 1, 0, 0);
					Enchant->Refresh(*Session);
					TestEqual(TEXT("losing the picked equipment picks nothing else"), Picture->GetBrush().DrawAs.GetValue(), ESlateBrushDrawType::NoDrawType);
				}
			}
		}
	}

	// 제작: 갈래를 바꿔 고른 것이 목록에서 빠지면 새 목록의 것을 고른다. 고른 것이 목록에 있으면 그대로 둔다.
	UMmoCraftViewModel* Craft = NewObject<UMmoCraftViewModel>(Session);
	const auto Picked = [Craft, Session]
	{
		Craft->Refresh(*Session);
		TArray<uint32> Ids;
		for (const TObjectPtr<UObject>& Entry : Craft->Recipes)
		{
			const UMmoItemSlotViewModel* Row = CastChecked<UMmoItemSlotViewModel>(Entry.Get());
			if (Row->PickedVisibility != ESlateVisibility::Collapsed)
			{
				Ids.Add(Row->ItemId);
			}
		}
		return Ids;
	};
	Craft->PickTab(static_cast<int32>(MmoScreen::ERecipeTab::Weapon));
	const TArray<uint32> Weapon = Picked();
	TestEqual(TEXT("a tab picks one of its recipes"), Weapon.Num(), 1);
	Craft->PickTab(static_cast<int32>(MmoScreen::ERecipeTab::All));
	TestTrue(TEXT("a pick that stays in the list is kept"), Picked() == Weapon);
	Craft->PickTab(static_cast<int32>(MmoScreen::ERecipeTab::Consumable));
	const TArray<uint32> Consumable = Picked();
	TestEqual(TEXT("a pick that leaves the list is replaced"), Consumable.Num(), 1);
	TestTrue(TEXT("the new pick is another recipe"), Consumable != Weapon);

	// 여러 개를 만들던 중에 끊겼다가 다시 들어오면 남은 개수를 버린다.
	Craft->Remaining = 3;
	portfolio::mmo::Packet Entered;
	Entered.mutable_enter_world_result()->set_result(portfolio::mmo::ENTER_WORLD_RESULT_CODE_OK);
	Craft->HandlePacket(Entered);
	TestEqual(TEXT("re-entering the world drops the rest of a craft batch"), Craft->Remaining, 0);

	Game->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
