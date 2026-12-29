#include "MmoCreateWidgetsCommandlet.h"
#include "Screen/MmoScreens.h"

#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "MmoStageShadows.h"
#include "MmoItemRecess.h"
#include "UI/MmoStage.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "CommonButtonBase.h"
#include "Components/SizeBoxSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/OverlaySlot.h"
#include "Components/SafeZone.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SafeZoneSlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/TileView.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionScreenPosition.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionViewSize.h"
#include "UI/MmoFrontTrim.h"
#include "UI/MmoGuideWidget.h"
#include "AssetImportTask.h"
#include "AssetToolsModule.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "UObject/SavePackage.h"
#include "UI/MmoButtonWidget.h"
#include "UI/MmoCharacterCreateWidget.h"
#include "UI/MmoChatWidget.h"
#include "UI/MmoCharacterWidget.h"
#include "UI/MmoCharacterSelectWidget.h"
#include "UI/MmoConfirmWidget.h"
#include "UI/MmoDeathWidget.h"
#include "UI/MmoHudWidget.h"
#include "UI/MmoHudTrim.h"
#include "UI/MmoInventoryWidget.h"
#include "UI/MmoEnchantWidget.h"
#include "UI/MmoItemDetailWidget.h"
#include "UI/MmoItemSlotWidget.h"
#include "UI/MmoIcons.h"
#include "UI/MmoJoystickWidget.h"
#include "UI/MmoLoginWidget.h"
#include "UI/MmoNameTagWidget.h"
#include "UI/MmoNoticeWidget.h"
#include "UI/MmoPartyWidget.h"
#include "UI/MmoQuantityWidget.h"
#include "UI/MmoQuickslotBarWidget.h"
#include "UI/MmoShopWidget.h"
#include "UI/MmoCraftWidget.h"
#include "UI/MmoQuestWidget.h"
#include "UI/MmoStorageWidget.h"
#include "UI/MmoMapWidget.h"
#include "UI/MmoMapColors.h"
#include "UI/MmoSkillsWidget.h"
#include "UI/MmoSettingsWidget.h"
#include "UI/MmoText.h"
#include "UI/MmoTextBlock.h"
#include "UI/MmoTouchScale.h"
#include "UI/MmoUiPaths.h"
#include "UiWidgetBlueprintBuilder.h"
#include "UI/ViewModels/MmoFrontViewModels.h"
#include "UI/ViewModels/MmoHudViewModels.h"
#include "UI/ViewModels/MmoMenuViewModels.h"
#include "UI/ViewModels/MmoInventoryViewModel.h"
#include "UI/ViewModels/MmoCharacterViewModels.h"
#include "UI/ViewModels/MmoChatViewModel.h"
#include "UI/ViewModels/MmoItemDetailViewModel.h"
#include "UI/ViewModels/MmoTradeViewModels.h"
#include "UI/ViewModels/MmoItemSlotViewModel.h"
#include "UI/ViewModels/MmoPartyViewModel.h"
#include "UI/ViewModels/MmoQuestViewModel.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"


DEFINE_LOG_CATEGORY_STATIC(LogMmoCreateWidgets, Log, All);

namespace
{
	/** 바의 채움: 얇은 바(이름표)에 칠하는 색과, 두꺼운 바에 쓰는 구운 그림(MmoItemRecess.cpp의 BakeGauges). */
	struct FGauge
	{
		FLinearColor Color;
		const TCHAR* Art;
	};

	/**
	 * 스타일 표. 모든 화면의 색, 글꼴 크기, 버튼과 창 틀의 모양을 여기 한 곳에 두고, 화면을 만드는 함수는 이 값만 쓴다.
	 * 값 하나를 바꾸고 생성기를 다시 돌리면 모든 화면이 바뀐다. 기준 해상도는 1920×1080이고, 화면의 짧은 변으로 배율을 정한다
	 * (DefaultEngine.ini의 UI 배율 곡선). 탭과 목록은 처음 쓰는 항목이 여기에 줄을 더한다.
	 */
	struct FMmoStyle
	{
		FLinearColor Backdrop{ 0.02f, 0.02f, 0.03f, 1.0f };
		FLinearColor Dim{ 0.0f, 0.0f, 0.0f, 0.58f };
		/** 옆에 붙인 창(가방, 캐릭터, 스킬)의 바탕. 월드가 보이게 옅다(101). */
		FLinearColor SideDim{ 0.0f, 0.0f, 0.0f, 0.06f };
		FLinearColor Text{ 0.92f, 0.92f, 0.90f, 1.0f };
		FLinearColor Positive{ 0.45f, 0.9f, 0.55f, 1.0f };
		FLinearColor Negative{ 1.0f, 0.4f, 0.35f, 1.0f };
		FLinearColor Shadow{ 0.0f, 0.0f, 0.0f, 0.8f };
		FLinearColor NoticeBack{ 0.0f, 0.0f, 0.0f, 0.65f };
		/**
		 * 색의 규칙: 판과 버튼은 색 없는 숯색, 선은 옅은 한 줄. 금색은 제목, 고른 것, 그 창의 주 버튼에만 쓴다. 초록은 오름, 붉은색은 모자람과 위험이다.
		 * 창의 판은 UMmoHudTrim이, 버튼의 판은 구운 그림이 그린다.
		 */
		FLinearColor Line{ 0.36f, 0.32f, 0.25f, 1.0f };
		FLinearColor LineDim{ 0.36f, 0.32f, 0.25f, 0.34f };
		FLinearColor ButtonNormal{ 0.011f, 0.0115f, 0.014f, 0.92f };
		FLinearColor ButtonHovered{ 0.034f, 0.034f, 0.038f, 0.95f };
		FLinearColor ButtonDisabled{ 0.02f, 0.02f, 0.02f, 0.8f };
		FLinearColor ButtonText{ 0.90f, 0.87f, 0.80f, 1.0f };
		/** 절 제목과 설명 글의 색(101). */
		FLinearColor Label{ 0.74f, 0.60f, 0.38f, 1.0f };
		FLinearColor TextDim{ 0.46f, 0.45f, 0.43f, 1.0f };
		/** 창의 제목. */
		FLinearColor Heading{ 0.93f, 0.82f, 0.60f, 1.0f };
		/** HUD의 원형 행동 버튼과 미니맵·칸의 바탕. */
		FLinearColor RoundFill{ 0.02f, 0.02f, 0.025f, 0.6f };
		/** 체력·마나 바의 채움과 바탕. */
		FGauge Hp{ { 0.75f, 0.12f, 0.10f, 1.0f }, TEXT("T_GaugeHp") };
		FGauge Mp{ { 0.15f, 0.35f, 0.85f, 1.0f }, TEXT("T_GaugeMp") };
		FGauge Exp{ { 0.76f, 0.58f, 0.29f, 1.0f }, TEXT("T_GaugeExp") };
		FLinearColor BarBack{ 0.0f, 0.0f, 0.0f, 0.6f };
		/** 진행 바(시전 등)의 채움, 상태 이상과 효과의 글자 아이콘, 퀵슬롯의 쿨다운 가림. */
		FGauge Cast{ { 0.95f, 0.75f, 0.2f, 1.0f }, TEXT("T_GaugeCast") };
		FLinearColor Status{ 1.0f, 0.6f, 0.3f, 1.0f };
		/** 고른 버튼(캐릭터 칸, 직업, 켠 자동 사냥)의 배경 곱. 버튼의 색과 곱한 뒤에 0–1로 잘리므로 1보다 커도 된다(어두운 바탕 → 호박색, 선 → 밝은 금). */
		FLinearColor Selected{ 8.0f, 5.5f, 2.5f, 1.0f };
		/** 채팅의 줄 색(주변, 파티, 전체, 귓속말, 시스템. 41)과 채팅창·말풍선의 바탕. */
		FLinearColor ChatNearby{ 0.92f, 0.92f, 0.90f, 1.0f };
		FLinearColor ChatParty{ 0.45f, 0.75f, 1.0f, 1.0f };
		FLinearColor ChatWorld{ 1.0f, 0.75f, 0.45f, 1.0f };
		FLinearColor ChatWhisper{ 1.0f, 0.55f, 0.9f, 1.0f };
		FLinearColor ChatSystem{ 0.95f, 0.85f, 0.3f, 1.0f };
		FLinearColor ChatBack{ .006f, .007f, .009f, .58f };

		int32 TitleSize = 23;
		int32 BodySize = 17;
		int32 SmallSize = 14;
		int32 KeySize = 11;
		int32 ValueSize = 32;

		/** 버튼의 최소 높이. 터치는 손가락으로 누를 크기를 겨냥한 값이고(101에서 리니지 라이크 HUD의 작은 버튼 55–90 px에 맞춰 줄임), 실제 휴대폰에서 재서 정한다(재지 않았습니다). */
		float ButtonHeightTouch = 76.0f;
		float ButtonHeightPointer = 40.0f;
		/** 창 머리줄의 닫기 버튼의 터치 높이. */
		float CloseHeightTouch = 68.0f;
		/** 터치 기기에서 창을 키우는 배율. 6.5인치 화면에서 버튼 약 7 mm, 아이템 칸 6 mm, 본문 글자 2 mm가 된다. */
		float WindowTouchScale = 1.5f;
		/** PC에서 창을 키우는 배수. */
		float WindowPointerScale = 1.15f;
		/** 터치 기기에서 HUD의 묶음을 키우는 배율: 아래의 버튼과 퀵슬롯·대상 칸, 왼쪽의 정보와 채팅. 메뉴 줄은 창과 같다. */
		float HudTouchScale = 1.3f;
		float HudInfoTouchScale = 1.2f;
		/** HUD의 작은 글 버튼(채팅, 파티)의 터치 높이(101). */
		float ButtonHeightCompact = 48.0f;
		/** HUD의 금속판 버튼(파티, 채팅의 채널과 보내기). HUD의 배율이 더 곱해진다. */
		float PlaqueHeightTouch = 64.0f;
		float ButtonRadius = 3.0f;
		FMargin ButtonPadding{ 16.0f, 6.0f };

		/** 창 판의 안쪽 여백. */
		float PanelPadding = 20.0f;
		/** 바의 바탕 안에 채움을 두는 여백. 이보다 낮은 바(이름표)는 광택 채움 없이 둥근 상자다. */
		float BarInset = 2.0f;
		float BarArtMinHeight = 12.0f;
		/** 세로로 쌓은 것 사이와 나란한 버튼 사이. */
		float Gap = 8.0f;
		float Section = 16.0f;
		/** 창의 폭(좁은 창, 넓은 창). 창은 가운데에 이 폭으로 둔다. */
		float WindowNarrow = 360.0f;
		FLinearColor FrontGold{ 1.f, .79f, .43f, 1.f };
		FLinearColor FrontInk{ .006f, .007f, .009f, .87f };
		float WindowWide = 440.0f;
		/** 아이템 칸 한 변(32). */
		float ItemSlot = 64.0f;
		/** 칸 옆에 글이 붙은 줄의 높이(제작법, 재료). */
		float ItemRow = 76.0f;
		/** HUD의 효과 아이콘 한 변(100). */
		float EffectIcon = 40.0f;
		/** HUD의 요소가 화면 모서리(안전 영역 안)에서 떨어지는 거리. */
		float HudMargin = 24.0f;
		float JoystickSize = 200.0f;
		/** HUD의 체력·마나 바 크기. */
		float BarWidth = 380.0f;
		float BarHeight = 22.0f;
		/** 화면 맨 아래 전체 폭의 경험치 바 높이(101). */
		float ExpBarHeight = 5.0f;
		/** HUD 오른쪽 아래의 원형 공격 버튼과 그 둘레의 작은 원형 버튼, 오른쪽 위의 메뉴 아이콘(101). */
		float AttackSize = 150.0f;
		float RoundSize = 78.0f;
		float MenuIcon = 60.0f;
		/** 이름표의 체력 바 크기. */
		float TagBarWidth = 80.0f;
		float TagBarHeight = 6.0f;
		/** 퀵슬롯 한 칸(정사각형)의 변. */
		float SlotWidth = 76.0f;
		/** 채팅창의 폭, 줄 목록의 높이(41). 말풍선의 가장 넓은 폭. 폭은 16:9 화면에서 터치 배율로 키워도 옆의 퀵슬롯에 닿지 않는 값이다. */
		float ChatWidth = 380.0f;
		float ChatLinesHeight = 120.0f;
		float BubbleWidth = 240.0f;
		/** 미니맵·구역 아래에 이어지는 파티원 칸의 폭(42). */
		float PartySlotWidth = 180.0f;
		/** HUD의 보스 체력 바가 위에서 내려오는 거리(대상 정보 아래)와 바의 폭(43). */
		float BossBarWidth = 520.0f;
	};

	const FMmoStyle Style;

	/** mmo/art/<Folder>/<Name>.png를 Destination/<Name>의 UI 텍스처(UI 전용, 메뉴·행동·스킬·아이템에 밉맵 사용, 늘 메모리에)로 가져온다. 실패하면 nullptr. */
	UTexture2D* ImportTexture(const TCHAR* Folder, const TCHAR* Destination, const FString& Name)
	{
		const FString Source = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../art") / Folder / (Name + TEXT(".png")));
		const FString PackageName = FString(Destination) / Name;
		const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
		IFileManager::Get().Delete(*Filename, false, true, true);
		UAssetImportTask* Task = NewObject<UAssetImportTask>();
		Task->Filename = Source;
		Task->DestinationPath = Destination;
		Task->DestinationName = Name;
		Task->bAutomated = true;
		Task->bReplaceExisting = true;
		Task->bSave = false;
		FAssetToolsModule::GetModule().Get().ImportAssetTasks({ Task });
		UTexture2D* Texture = Task->GetObjects().IsEmpty() ? nullptr : Cast<UTexture2D>(Task->GetObjects()[0]);
		if (!Texture)
		{
			UE_LOG(LogMmoCreateWidgets, Error, TEXT("Could not import %s."), *Source);
			return nullptr;
		}
		Texture->CompressionSettings = TC_EditorIcon;
		Texture->LODGroup = TEXTUREGROUP_UI;
		// 작은 금속 테두리와 칼날의 가는 선이 튀지 않도록 메뉴와 퀵슬롯은 축소 단계 사이를 보간한다.
		const bool bIcon = FCString::Strcmp(Folder, TEXT("icons")) == 0;
		const bool bMenu = bIcon && (Name.StartsWith(TEXT("menu_")) || Name.StartsWith(TEXT("action_")) || Name.StartsWith(TEXT("npc_")));
		const bool bSlot = bIcon && (Name.StartsWith(TEXT("skill_")) || Name.StartsWith(TEXT("item_potion_")) || Name.StartsWith(TEXT("effect_")) || Name.StartsWith(TEXT("class_")));
		const bool bItem = bIcon && (Name.StartsWith(TEXT("family_")) || Name.StartsWith(TEXT("item_")));
		// 물약은 퀵슬롯에도 보인다. 나머지 장비와 소모품은 작은 칸에서 금속 윤곽을 조금 더 살린다.
		Texture->MipGenSettings = bMenu ? TMGS_Sharpen5 : bSlot ? TMGS_Sharpen3 : bItem ? TMGS_Sharpen6 : TMGS_NoMipmaps;
		if (bItem)
		{
			Texture->MaxTextureSize = 128;
		}
		if (bMenu || bSlot || bItem)
		{
			Texture->Filter = TF_Trilinear;
		}
		Texture->NeverStream = true;
		Texture->PostEditChange();
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Texture->GetPackage(), Texture, *Filename, Args) ? Texture : nullptr;
	}

	/** mmo/art/icons/<Name>.png를 /Game/UI/Icons/<Name>으로 가져온다(아이콘 표와 메뉴 버튼). */
	UTexture2D* ImportIcon(const FString& Name)
	{
		// HUD 배치만 다시 만들 때는 기존 메뉴와 행동 버튼 그림을 그대로 쓴다.
		if (FParse::Param(FCommandLine::Get(), TEXT("ReuseArt")))
		{
			if (UTexture2D* Icon = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/Icons/%s.%s"), *Name, *Name)))
			{
				return Icon;
			}
		}
		return ImportTexture(TEXT("icons"), TEXT("/Game/UI/Icons"), Name);
	}

	/**
	 * UI 그림(99): 생성한 배경 그림(mmo/art/ui/. 도구와 프롬프트는 mmo/docs/art.md와 mmo/art/ui/source/).
	 * Main이 맨 먼저 가져온다. 창 판, 버튼, 바의 바탕에는 둥근 상자와 선을 쓰고 아이템 칸은 따로 굽는다.
	 */
	struct FMmoArt
	{
		UTexture2D* Login = nullptr;
		UTexture2D* Title = nullptr;
		UTexture2D* Gallery = nullptr;
		UTexture2D* CraftHall = nullptr;
		UTexture2D* EnchantHall = nullptr;

		/** 배경을 카메라 뒤판에 투영한다. 세로 화각을 고정한 카메라에서 발 위치를 기준으로 원화의 비율을 유지한다. */
		bool ImportFront()
		{
			const auto Get = [](const TCHAR* Name) { return ImportTexture(TEXT("ui"), TEXT("/Game/UI/Art"), Name); };
			Login = Get(TEXT("login_knight"));
			Title = Get(TEXT("front_title"));
			Gallery = Get(TEXT("select_gallery"));
			if (!Login || !Title || !Gallery)
			{
				return false;
			}

			return BuildGallery(Gallery);
		}

		static bool BuildGallery(UTexture2D* Hall)
		{
			UTexture2D* Contacts = Hall ? BakeStageShadows() : nullptr;
			if (!Contacts)
			{
				return false;
			}
			const FString Path = TEXT("/Game/UI/Art/M_SelectionGallery");
			const FString Filename = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
			UPackage* Package = CreatePackage(*Path);
			Package->FullyLoad();
			UMaterial* Material = FindObject<UMaterial>(Package, TEXT("M_SelectionGallery"));
			if (!Material)
			{
				Material = NewObject<UMaterial>(Package, TEXT("M_SelectionGallery"), RF_Public | RF_Standalone);
				FAssetRegistryModule::AssetCreated(Material);
			}
			Material->GetExpressionCollection().Empty();
			Material->SetShadingModel(MSM_Unlit);
			Material->TwoSided = true;
			auto* Art = NewObject<UMaterialExpressionTextureObjectParameter>(Material);
			Art->ParameterName = TEXT("Gallery");
			Art->Texture = Hall;
			auto* Feet = NewObject<UMaterialExpressionTextureObjectParameter>(Material);
			Feet->ParameterName = TEXT("StageShadows");
			Feet->Texture = Contacts;
			Feet->SamplerType = SAMPLERTYPE_LinearColor;
			auto* Channel = NewObject<UMaterialExpressionVectorParameter>(Material);
			Channel->ParameterName = TEXT("FootChannel");
			Channel->DefaultValue = FLinearColor::Black;
			auto* Eye = NewObject<UMaterialExpressionVectorParameter>(Material);
			Eye->ParameterName = TEXT("StageEye");
			const FVector Origin = MmoStage::CameraOffset / MmoStage::Width;
			Eye->DefaultValue = FLinearColor(Origin.X, Origin.Y, Origin.Z);
			auto* Paint = NewObject<UMaterialExpressionCustom>(Material);
			Paint->OutputType = CMOT_Float3;
			// 원화의 해 문양 중심은 (0.328, 0.784)다. 발밑은 카메라 광선과 무대 바닥의 교점에서 읽는다.
			Paint->Code = TEXT(
				"float Ratio = Pixels.x / Pixels.y;\n"
				"float2 P = (UV.xy - float2(.5,.795)) * float2(Ratio,1.) + float2(.31-Shift,0.);\n"
				"float Scale = max(1., (Ratio*.5-.31+Shift)/.581);\n"
				"float2 ST = float2(.328,.784) + P / (float2(1.777,1.)*Scale);\n"
				"float2 D = (P - float2(.012,.005)) * float2(5.,26.);\n"
				"float2 Ground = EyePos.xy - Ray.xy * (EyePos.z / max(Ray.z, .001));\n"
				"float3 Maps = Texture2DSample(Feet,FeetSampler,saturate(Ground+.5)).rgb;\n"
				"float Shadow = (1.-.54*exp(-dot(D,D)))*(1.-dot(Maps,Mask.rgb));\n"
				"float3 Hall = Texture2DSample(Gallery,GallerySampler,clamp(ST,.001,.999)).rgb*Shadow*3.7;\n"
				"float Age = max(0., ClockSec - StartSec);\n"
				"float2 Local = P*float2(1.,5.8);\n"
				"float R = length(Local);\n"
				"float Wave = exp(-Age*2.9)*exp(-abs(R-.36*saturate(Age*1.5))*116.);\n"
				"float Ring = exp(-abs(R-.343)*165.)*(.25+.15*sin(ClockSec*1.7+Local.x*21.));\n"
				"float2 Cloud = (P+float2(.009*sin(ClockSec+P.y*18.),ClockSec*.034))*float2(13.,8.);\n"
				"float2 Cell = floor(Cloud);\n"
				"float Seed = frac(sin(dot(Cell,float2(17.5,41.3)))*2121.);\n"
				"float2 Speck = (frac(Cloud)-(.15+.7*float2(Seed,frac(Seed*5.7))))*float2(1.,1.625);\n"
				"float Glow = exp(-dot(Speck,Speck)*1650.)*pow(saturate(.5+.5*sin(6.28*Seed+ClockSec*1.56)),3.);\n"
				"Glow *= saturate(-P.y*12.)*saturate((P.y+.78)*5.)*saturate(2.-abs(P.x)*4.);\n"
				"return Hall+Aura.rgb*(Wave*3.+Ring+Glow*3.1);");
			Paint->Inputs.Empty();
			const auto Input = [&](const TCHAR* Name, UMaterialExpression* Source)
			{
				FCustomInput& In = Paint->Inputs.AddDefaulted_GetRef();
				In.InputName = Name;
				In.Input.Connect(0, Source);
				Material->GetExpressionCollection().AddExpression(Source);
			};
			auto* Tint = NewObject<UMaterialExpressionVectorParameter>(Material);
			Tint->ParameterName = TEXT("AuraColor");
			Tint->DefaultValue = FLinearColor(1.f, .6f, .18f);
			auto* Start = NewObject<UMaterialExpressionScalarParameter>(Material);
			Start->ParameterName = TEXT("EnteredAt");
			auto* Shift = NewObject<UMaterialExpressionScalarParameter>(Material);
			Shift->ParameterName = TEXT("PlinthShift");
			Input(TEXT("Shift"), Shift);
			Input(TEXT("StartSec"), Start);
			Input(TEXT("Aura"), Tint);
			Input(TEXT("ClockSec"), NewObject<UMaterialExpressionTime>(Material));
			Input(TEXT("Gallery"), Art);
			Input(TEXT("Feet"), Feet);
			Input(TEXT("Mask"), Channel);
			Input(TEXT("EyePos"), Eye);
			Input(TEXT("Ray"), NewObject<UMaterialExpressionCameraVectorWS>(Material));
			Input(TEXT("UV"), NewObject<UMaterialExpressionScreenPosition>(Material));
			Input(TEXT("Pixels"), NewObject<UMaterialExpressionViewSize>(Material));
			Material->GetExpressionCollection().AddExpression(Paint);
			Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Paint);
			Material->PostEditChange();
			FSavePackageArgs Args;
			Args.TopLevelFlags = RF_Public | RF_Standalone;
			return UPackage::SavePackage(Package, Material, *Filename, Args);
		}

		static bool ImportLoading()
		{
			return ImportTexture(TEXT("ui"), TEXT("/Game/UI/Art"), TEXT("loading_village")) != nullptr;
		}

		bool Import()
		{
			const auto Get = [](const TCHAR* Name) { return ImportTexture(TEXT("ui"), TEXT("/Game/UI/Art"), Name); };
			CraftHall = Get(TEXT("craft_hall"));
			EnchantHall = Get(TEXT("enchant_hall"));
			return CraftHall && EnchantHall && Get(TEXT("panel_smoke")) && ImportLoading() && ImportFront();
		}
	};

	FMmoArt Art;

	/** 화면의 글꼴(mmo/art/fonts/NotoSansKR-Regular.otf). 에셋이 없을 때만 만든다. */
	UFont* UiFont()
	{
		if (UFont* Existing = LoadObject<UFont>(nullptr, MmoText::FontPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Existing;
		}
		TArray<uint8> Bytes;
		verify(FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectDir() / TEXT("../art/fonts/NotoSansKR-Regular.otf"))));
		const auto Keep = [](UObject* Asset)
		{
			FAssetRegistryModule::AssetCreated(Asset);
			FSavePackageArgs Args;
			Args.TopLevelFlags = RF_Public | RF_Standalone;
			const FString Filename = FPackageName::LongPackageNameToFilename(Asset->GetPackage()->GetName(), FPackageName::GetAssetPackageExtension());
			verify(UPackage::SavePackage(Asset->GetPackage(), Asset, *Filename, Args));
		};
		UFontFace* Face = NewObject<UFontFace>(CreatePackage(TEXT("/Game/UI/Fonts/F_UiFace")), TEXT("F_UiFace"), RF_Public | RF_Standalone);
		Face->LoadingPolicy = EFontLoadingPolicy::Inline;
		// 이 글꼴은 위아래 여백이 글자의 1.45배라 줄과 버튼이 두꺼워진다. 1.22배로 줄인다(단위는 글꼴 단위 64).
		Face->bIsAscendOverridden = Face->bIsDescendOverridden = true;
		Face->AscendOverriddenValue = 15;
		Face->DescendOverriddenValue = -4;
		Face->FontFaceData->SetData(MoveTemp(Bytes));
		Face->CacheSubFaces();
		Keep(Face);
		UFont* Font = NewObject<UFont>(CreatePackage(TEXT("/Game/UI/Fonts/F_Ui")), TEXT("F_Ui"), RF_Public | RF_Standalone);
		Font->FontCacheType = EFontCacheType::Runtime;
		FTypefaceEntry& Entry = Font->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.AddDefaulted_GetRef();
		Entry.Name = TEXT("Regular");
		Entry.Font = FFontData(Face);
		Keep(Font);
		return Font;
	}

	/** 판과 버튼의 브러시(101): 둥근 상자에 1 px 선. */
	FSlateBrush LineBox(const FLinearColor& Fill, const FLinearColor& Outline, float Radius = 3.0f)
	{
		// 선은 1.5 px: 720p 창(UI 배율 약 0.67)에서도 1 px 남짓 보인다.
		return FSlateRoundedBoxBrush(Fill, Radius, Outline, 1.5f);
	}

	/** 구운 금속 판(MmoItemRecess.cpp)의 9분할 브러시. 귀는 16이고 상태는 Tint로 가른다. */
	FSlateBrush Plate(const TCHAR* Name, float Light, float Alpha = 1.f)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/Art/%s.%s"), Name, Name)));
		Brush.SetImageSize(FVector2D(40.));
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.Margin = FMargin(.4f);
		Brush.TintColor = FSlateColor(FLinearColor(Light, Light, Light, Alpha));
		return Brush;
	}

	FButtonStyle PlateLook(const TCHAR* Name, float Light = 1.f)
	{
		FButtonStyle Look;
		Look.SetNormal(Plate(Name, Light));
		Look.SetHovered(Plate(Name, Light * 1.7f));
		Look.SetPressed(Plate(Name, Light * .55f));
		Look.SetDisabled(Plate(TEXT("T_PlateIron"), .38f, .8f));
		return Look;
	}

	/** 원형(높이의 반이 반지름) 버튼의 브러시. */
	FSlateBrush CircleBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Width)
	{
		return FSlateRoundedBoxBrush(Fill, Outline, Width);
	}


	/**
	 * 버튼의 바탕(FButtonStyle) → CommonUI의 버튼 스타일 에셋(UI/Styles/BS_<Name>). 버튼은 이 클래스를 스타일로 받는다(UMmoButtonWidget::SetLook).
	 * 고른 버튼은 전용 양식이 있으면 그것을 쓰고 없으면 같은 바탕에 SelectedTint를 곱한다. 같은 이름은 한 실행에 한 번만 만든다.
	 */
	TSubclassOf<UCommonButtonStyle> ButtonLook(const FString& Name, const FButtonStyle& Look, const FLinearColor& SelectedTint, const FButtonStyle* Active = nullptr)
	{
		static TMap<FString, TSubclassOf<UCommonButtonStyle>> Made;
		if (const TSubclassOf<UCommonButtonStyle>* Found = Made.Find(Name))
		{
			return *Found;
		}
		const FString PackageName = FString::Printf(TEXT("/Game/UI/Styles/BS_%s"), *Name);
		if (FParse::Param(FCommandLine::Get(), TEXT("ReuseStyles")) && !(Active && FParse::Param(FCommandLine::Get(), TEXT("RebuildActions"))))
		{
			if (UClass* Existing = LoadClass<UCommonButtonStyle>(nullptr, *(PackageName + TEXT(".") + FPackageName::GetShortName(PackageName) + TEXT("_C"))))
			{
				Made.Add(Name, Existing);
				return Existing;
			}
		}
		const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
		IFileManager::Get().Delete(*Filename, false, true, true);
		UPackage* Package = CreatePackage(*PackageName);
		const FName AssetName(*FPackageName::GetShortName(PackageName));
		if (UObject* Old = StaticFindObject(nullptr, Package, *AssetName.ToString()))
		{
			Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
		}
		UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(
			UCommonButtonStyle::StaticClass(), Package, AssetName, BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
		// 화면을 만드는 도중에 불린다: 컴파일의 GC가 아직 트리에 붙지 않은 그 화면의 위젯을 지우지 않게 건너뛴다.
		FKismetEditorUtilities::CompileBlueprint(Blueprint, EBlueprintCompileOptions::SkipGarbageCollection);
		const auto Tinted = [&SelectedTint](FSlateBrush Brush)
		{
			Brush.TintColor = FSlateColor(Brush.TintColor.GetSpecifiedColor() * SelectedTint);
			return Brush;
		};
		UCommonButtonStyle* Values = CastChecked<UCommonButtonStyle>(Blueprint->GeneratedClass->GetDefaultObject());
		Values->bSingleMaterial = false;
		Values->NormalBase = Look.Normal;
		Values->NormalHovered = Look.Hovered;
		Values->NormalPressed = Look.Pressed;
		Values->Disabled = Look.Disabled;
		Values->SelectedBase = Active ? Active->Normal : Tinted(Look.Normal);
		Values->SelectedHovered = Active ? Active->Hovered : Tinted(Look.Hovered);
		Values->SelectedPressed = Active ? Active->Pressed : Tinted(Look.Pressed);
		Values->ButtonPadding = FMargin(0.0f);
		Values->CustomPadding = FMargin(0.0f);
		Values->MinWidth = 0;
		Values->MinHeight = 0;
		FAssetRegistryModule::AssetCreated(Blueprint);
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		if (!UPackage::SavePackage(Package, Blueprint, *Filename, Args))
		{
			UE_LOG(LogMmoCreateWidgets, Error, TEXT("Could not save %s."), *Filename);
		}
		UE_LOG(LogMmoCreateWidgets, Display, TEXT("Created %s"), *PackageName);
		return Made.Add(Name, Blueprint->GeneratedClass.Get());
	}

	/** 공용 버튼의 바탕(구운 숯색 판. 고르면 금빛 판). 놓는 버튼마다 넣는다: WBP_Button 클래스의 기본값에 두면 다른 화면의 트리에 놓인 버튼에는 가지 않았다(스타일이 빈 채 저장됨). */
	TSubclassOf<UCommonButtonStyle> CommonButtonLook()
	{
		const FButtonStyle Active = PlateLook(TEXT("T_PlateGold"));
		return ButtonLook(TEXT("Button"), PlateLook(TEXT("T_PlateIron")), Style.Selected, &Active);
	}

	/** 다른 위젯 블루프린트가 담는 부품(공용 버튼, 아이템 칸 등)의 클래스. 이번 실행에서 다시 만들었으면 그것을, 아니면 디스크의 것을 낸다. 있는지는 만드는 차례의 표(Steps의 Needs)가 먼저 본다. */
	template <typename T>
	UClass* Part(const TCHAR* Package)
	{
		return MmoUiPaths::ClassOf(Package).TryLoadClass<T>();
	}

	void Outline(UTextBlock& Block);

	/** 이 게임의 모양(스타일 표)으로 위젯 블루프린트를 만든다. 만들고 컴파일해 저장하는 일은 프레임워크의 빌더가 한다. */
	class FWidgetBlueprintBuilder : public FUiWidgetBlueprintBuilder
	{
	public:
		using FUiWidgetBlueprintBuilder::FUiWidgetBlueprintBuilder;

		template <typename T>
		T* Add(const TCHAR* Name, bool bBound = false)
		{
			return Add<T>(T::StaticClass(), Name, bBound);
		}

		/** 글 입력 칸은 만들 때 이 게임의 모양을 입힌다. */
		template <typename T>
		T* Add(UClass* Class, const TCHAR* Name, bool bBound = false)
		{
			T* Widget = FUiWidgetBlueprintBuilder::Add<T>(Class, Name, bBound);
			if constexpr (std::is_same_v<T, UEditableTextBox>)
			{
				StyleInput(*Widget);
			}
			return Widget;
		}

		/** 글 입력 칸(101): 엔진 기본의 흰 칸 대신 버튼과 같은 어두운 바탕에 옅은 금빛 선, 밝은 글. */
		static void StyleInput(UEditableTextBox& Box)
		{
			FEditableTextBoxStyle Look = Box.GetWidgetStyle();
			Look.SetBackgroundImageNormal(FSlateRoundedBoxBrush(Style.ButtonNormal, Style.ButtonRadius, Style.LineDim, 1.5f));
			Look.SetBackgroundImageHovered(FSlateRoundedBoxBrush(Style.ButtonHovered, Style.ButtonRadius, Style.LineDim, 1.5f));
			Look.SetBackgroundImageFocused(FSlateRoundedBoxBrush(Style.ButtonNormal, Style.ButtonRadius, Style.Line, 1.5f));
			Look.SetBackgroundImageReadOnly(FSlateRoundedBoxBrush(Style.ButtonDisabled, Style.ButtonRadius, Style.LineDim, 1.5f));
			Look.SetForegroundColor(FSlateColor(Style.Text));
			Look.SetFocusedForegroundColor(FSlateColor(Style.Text));
			Look.SetPadding(FMargin(10.0f, 6.0f));
			Look.SetFont(FSlateFontInfo(UiFont(), Style.BodySize, TEXT("Regular")));
			Box.SetWidgetStyle(Look);
		}

		/** 스타일 표의 글자색과 그림자로 글을 만든다. 코드가 채우는 글(상태 줄 등)이다. */
		UTextBlock* Text(const TCHAR* Name, const FText& Value, int32 Size, bool bBound = false, const FLinearColor& Color = Style.Text)
		{
			UTextBlock* Block = Add<UTextBlock>(Name, bBound);
			StyleText(*Block, Value, Size, Color);
			return Block;
		}

		/** 고정된 글: Strings의 키를 가진 글 상자(실행 중에 그 언어의 문장으로 채움. 디자인 화면에서는 키가 보임). */
		UMmoTextBlock* KeyText(const TCHAR* Name, const TCHAR* Key, int32 Size, bool bBound = false, const FLinearColor& Color = Style.Text)
		{
			UMmoTextBlock* Block = Add<UMmoTextBlock>(Name, bBound);
			Block->TextKey = Key;
			StyleText(*Block, FText::FromString(Key), Size, Color);
			return Block;
		}

		void StyleText(UTextBlock& Block, const FText& Value, int32 Size, const FLinearColor& Color)
		{
			Block.SetText(Value);
			Block.SetFont(FSlateFontInfo(UiFont(), Size, TEXT("Regular")));
			Block.SetColorAndOpacity(FSlateColor(Color));
			Block.SetShadowOffset(FVector2D(1.0, 1.0));
			Block.SetShadowColorAndOpacity(Style.Shadow);
		}

		/** 라벨이 Strings의 키인 공용 버튼(실행 중에 그 언어의 문장으로 채움). */
		UMmoButtonWidget* Button(const TCHAR* Name, const TCHAR* LabelKey, bool bTouchOnly = false)
		{
			UMmoButtonWidget* Result = Button(Name, FText::FromString(LabelKey), bTouchOnly);
			Result->LabelKey = LabelKey;
			return Result;
		}

		/** 공용 버튼(WBP_Button)을 놓는다. 이름이 기반 클래스의 BindWidget과 같아야 한다. 라벨은 코드가 채우거나(빈 글) 언어와 상관없는 기호다. */
		UMmoButtonWidget* Button(const TCHAR* Name, const FText& Label, bool bTouchOnly = false)
		{
			UMmoButtonWidget* Result = Add<UMmoButtonWidget>(Part<UMmoButtonWidget>(MmoUiPaths::Button), Name, true);
			Result->Label = Label;
			Result->SetLook(CommonButtonLook());
			Result->bTouchOnly = bTouchOnly;
			Result->MinHeightTouch = Style.ButtonHeightTouch;
			Result->MinHeightPointer = Style.ButtonHeightPointer;
			Result->IconLetterSize = Style.TitleSize;
			return Result;
		}

		/** 아래에 놓은 위젯의 판을 그리는 층(UMmoHudTrim). 입력은 받지 않는다. */
		UMmoHudTrim* Trim(UOverlay& Stack, const TCHAR* Name, EMmoTrim Kind)
		{
			UMmoHudTrim* Result = Add<UMmoHudTrim>(Name);
			Result->Kind = Kind;
			Result->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* Layer = Stack.AddChildToOverlay(Result);
			Layer->SetHorizontalAlignment(HAlign_Fill);
			Layer->SetVerticalAlignment(VAlign_Fill);
			return Result;
		}

		/**
		 * 창과 팝업: 화면 전체를 덮는 바탕(Backdrop 또는 Dim) 위, 안전 영역 안의 가운데에 폭 Width의 판을 둔다. 판 안의 세로 상자를 낸다.
		 * 화면의 비율이 달라도 창은 가운데에 같은 폭으로 있다. 터치 기기에서는 WindowTouchScale배로 키우고, 그래서 화면을 넘치면 들어가는 만큼만 키운다.
		 * bSide면 메뉴 아이콘 줄 아래, 화면의 오른쪽 끝에 붙여 월드가 보이게 한다. 판은 내용의 높이까지만 내려온다.
		 */
		UVerticalBox* Window(float Width, const FLinearColor& Back, bool bSide = false, const TCHAR* Host = nullptr, const TCHAR* HostKey = nullptr)
		{
			UBorder* Root = Add<UBorder>(TEXT("Back"));
			Root->SetBrushColor(Back);
			Root->SetPadding(FMargin(0.0f));
			SetRoot(Root);
			USafeZone* Safe = Add<USafeZone>(TEXT("Safe"));
			if (Host)
			{
				AddHost(*Root, *Safe, Host, HostKey);
			}
			else
			{
				Root->SetContent(Safe);
			}

			UVerticalBox* Column = nullptr;
			UScaleBox* Fit = Framed(TEXT(""), Width, bSide ? EMmoTrim::Side : EMmoTrim::Window, bSide ? HAlign_Right : HAlign_Center, bSide ? VAlign_Top : VAlign_Center, Style.WindowPointerScale, Column);
			USafeZoneSlot* FitSlot = Cast<USafeZoneSlot>(Safe->AddChild(Fit));
			FitSlot->SetHorizontalAlignment(HAlign_Fill);
			FitSlot->SetVerticalAlignment(VAlign_Fill);
			// 메뉴 줄은 터치 기기에서 커지므로 그 아래에서 시작한다.
			FitSlot->SetPadding(bSide ? FMargin(0.0f, Style.MenuIcon * Style.WindowTouchScale + Style.Gap * 3.0f, 0.0f, Style.HudMargin) : FMargin(Style.Gap, Style.Gap, Host ? 430.f : Style.Gap, Style.Gap));
			return Column;
		}

		/** 말을 건 사람의 그림(mmo/art/ui/<Host>.png)을 창 뒤 오른쪽에 화면 높이만큼 세우고 발치에 이름과 건네는 말(<HostKey>.line)을 쓴다. */
		void AddHost(UBorder& Root, UWidget& Front, const TCHAR* Host, const TCHAR* HostKey)
		{
			UOverlay* Stage = Add<UOverlay>(TEXT("Stage"));
			Root.SetContent(Stage);
			UImage* Figure = Add<UImage>(TEXT("HostImage"));
			FSlateBrush Picture;
			Picture.SetResourceObject(ImportTexture(TEXT("ui"), TEXT("/Game/UI/Art"), Host));
			// 막 가져온 그림의 크기는 0으로 읽힌다.
			Picture.SetImageSize(FVector2D(768., 1152.));
			Figure->SetBrush(Picture);
			UScaleBox* Stand = Add<UScaleBox>(TEXT("HostFit"));
			Stand->SetStretch(EStretch::ScaleToFitY);
			Stand->SetVisibility(ESlateVisibility::HitTestInvisible);
			UScaleBoxSlot* FigureSlot = CastChecked<UScaleBoxSlot>(Stand->SetContent(Figure));
			FigureSlot->SetHorizontalAlignment(HAlign_Right);
			FigureSlot->SetVerticalAlignment(VAlign_Bottom);
			UOverlay* Speech = Add<UOverlay>(TEXT("HostSpeech"));
			UMmoHudTrim* Shade = Add<UMmoHudTrim>(TEXT("HostShade"));
			Shade->Kind = EMmoTrim::Banner;
			UOverlaySlot* ShadeSlot = Speech->AddChildToOverlay(Shade);
			ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
			ShadeSlot->SetVerticalAlignment(VAlign_Fill);
			UVerticalBox* Words = Add<UVerticalBox>(TEXT("HostWords"));
			UTextBlock* Name = KeyText(TEXT("HostName"), HostKey, Style.TitleSize, true, Style.FrontGold);
			UTextBlock* Line = KeyText(TEXT("HostLine"), *(FString(HostKey) + TEXT(".line")), Style.BodySize, false, Style.Text);
			Line->SetJustification(ETextJustify::Center);
			Line->SetWrapTextAt(300.f); // 터치 기기에서 커진 상점 창의 오른쪽에 남는 폭
			for (UTextBlock* Text : { Name, Line })
			{
				Outline(*Text);
				Words->AddChildToVerticalBox(Text)->SetHorizontalAlignment(HAlign_Center);
			}
			Speech->AddChildToOverlay(Words)->SetPadding(FMargin(36.f, 14.f, 36.f, 18.f));
			UMmoTouchScale* SpeechScale = Add<UMmoTouchScale>(TEXT("HostSpeechScale"));
			SpeechScale->TouchScale = Style.HudTouchScale;
			SpeechScale->SetContent(Speech);
			SpeechScale->SetVisibility(ESlateVisibility::HitTestInvisible);
			const auto Place = [Stage](UWidget* Child, EHorizontalAlignment Across, EVerticalAlignment Down, const FMargin& Padding)
			{
				UOverlaySlot* Slot = Stage->AddChildToOverlay(Child);
				Slot->SetHorizontalAlignment(Across);
				Slot->SetVerticalAlignment(Down);
				Slot->SetPadding(Padding);
			};
			Place(Stand, HAlign_Fill, VAlign_Fill, FMargin(0.f, Style.Gap * 6.f, 0.f, 0.f));
			Place(SpeechScale, HAlign_Right, VAlign_Bottom, FMargin(0.f, 0.f, Style.HudMargin * 2.f, Style.Gap * 5.f));
			Place(&Front, HAlign_Fill, VAlign_Fill, FMargin(0.f));
		}

		/** 폭 Width의 판과 그 안의 세로 상자(Column). 터치 기기에서는 WindowTouchScale배, PC에서는 PointerScale배로 키우고 놓인 자리를 넘치면 줄인다. */
		UScaleBox* Framed(const FString& Prefix, float Width, EMmoTrim Kind, EHorizontalAlignment Across, EVerticalAlignment Down, float PointerScale, UVerticalBox*& Column, float Height = 0.f)
		{
			UScaleBox* Fit = Add<UScaleBox>(*(Prefix + TEXT("Fit")));
			Fit->SetStretch(EStretch::ScaleToFit);
			Fit->SetStretchDirection(EStretchDirection::DownOnly);
			UMmoTouchScale* Touch = Add<UMmoTouchScale>(*(Prefix + TEXT("Touch")));
			Touch->TouchScale = Style.WindowTouchScale;
			Touch->PointerScale = PointerScale;
			UScaleBoxSlot* TouchSlot = CastChecked<UScaleBoxSlot>(Fit->SetContent(Touch));
			TouchSlot->SetHorizontalAlignment(Across);
			TouchSlot->SetVerticalAlignment(Down);
			USizeBox* Size = Add<USizeBox>(*(Prefix + TEXT("PanelSize")));
			Size->SetWidthOverride(Width);
			if (Height > 0.f)
			{
				Size->SetHeightOverride(Height);
			}
			Touch->SetContent(Size);
			UOverlay* Frame = Add<UOverlay>(*(Prefix + TEXT("Frame")));
			Size->SetContent(Frame);
			Trim(*Frame, *(Prefix + TEXT("PanelTrim")), Kind);
			if (Kind == EMmoTrim::Window || Kind == EMmoTrim::Side)
			{
				// 판에 옅은 연기 결을 얹는다. 글보다 훨씬 약해 읽기를 막지 않는다.
				UImage* Smoke = Add<UImage>(*(Prefix + TEXT("PanelSmoke")));
				FSlateBrush Grain;
				Grain.SetResourceObject(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/panel_smoke.panel_smoke")));
				Grain.TintColor = FSlateColor(FLinearColor(1.f, .94f, .84f, .14f));
				Smoke->SetBrush(Grain);
				Smoke->SetVisibility(ESlateVisibility::HitTestInvisible);
				UOverlaySlot* SmokeSlot = Frame->AddChildToOverlay(Smoke);
				SmokeSlot->SetHorizontalAlignment(HAlign_Fill);
				SmokeSlot->SetVerticalAlignment(VAlign_Fill);
			}
			UBorder* Panel = Add<UBorder>(*(Prefix + TEXT("Panel")));
			Panel->SetBrush(FSlateNoResource());
			Panel->SetPadding(FMargin(Style.PanelPadding, Style.PanelPadding * .7f, Style.PanelPadding, Style.PanelPadding));
			UOverlaySlot* PanelSlot = Frame->AddChildToOverlay(Panel);
			PanelSlot->SetHorizontalAlignment(HAlign_Fill);
			PanelSlot->SetVerticalAlignment(VAlign_Fill);
			Column = Add<UVerticalBox>(*(Prefix + TEXT("Column")));
			Panel->SetContent(Column);
			return Fit;
		}

		/** HUD 같은 층: 안전 영역 안을 채우는 캔버스. 요소는 Corner로 가까운 모서리에 붙인다. 입력은 자식만 받는다. */
		UCanvasPanel* SafeCanvas()
		{
			USafeZone* Safe = Add<USafeZone>(TEXT("Safe"));
			Safe->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			SetRoot(Safe);
			UCanvasPanel* Canvas = Add<UCanvasPanel>(TEXT("Root"));
			Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			Safe->AddChild(Canvas);
			return Canvas;
		}
	};

	enum class ECorner
	{
		TopLeft,
		TopRight,
		BottomLeft,
		BottomRight,
		/** 위 가운데(대상 정보). */
		TopCenter,
		/** 아래 가운데(퀵슬롯과 진행 바). */
		BottomCenter,
	};

	/**
	 * HUD의 요소를 가까운 모서리에 붙인다(앵커와 정렬을 그 모서리로). Offset은 모서리에서 안쪽으로의 거리다(스타일 표의 HudMargin부터).
	 * 화면의 비율이 16:9에서 21:9로 넓어져도 요소는 모서리를 따라간다.
	 */
	UCanvasPanelSlot* Corner(UCanvasPanel& Canvas, UWidget* Widget, ECorner Where, FVector2D Offset = FVector2D(Style.HudMargin, Style.HudMargin))
	{
		const bool bRight = Where == ECorner::TopRight || Where == ECorner::BottomRight;
		const bool bBottom = Where == ECorner::BottomLeft || Where == ECorner::BottomRight || Where == ECorner::BottomCenter;
		const bool bCenter = Where == ECorner::TopCenter || Where == ECorner::BottomCenter;
		const float Horizontal = bCenter ? 0.5f : (bRight ? 1.0f : 0.0f);
		UCanvasPanelSlot* Slot = Canvas.AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(Horizontal, bBottom ? 1.0f : 0.0f));
		Slot->SetAlignment(FVector2D(Horizontal, bBottom ? 1.0 : 0.0));
		Slot->SetPosition(FVector2D(bCenter ? 0.0 : (bRight ? -Offset.X : Offset.X), bBottom ? -Offset.Y : Offset.Y));
		Slot->SetAutoSize(true);
		return Slot;
	}

	void AddWithGap(UVerticalBox& Column, UWidget* Child, float Bottom = Style.Gap)
	{
		Column.AddChildToVerticalBox(Child)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Bottom));
	}

	/** 버튼들을 사이를 두고 나란히 둔다. */
	UHorizontalBox* Row(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, std::initializer_list<UWidget*> Children)
	{
		UHorizontalBox* Result = Builder.Add<UHorizontalBox>(Name);
		int32 Index = 0;
		for (UWidget* Child : Children)
		{
			Result->AddChildToHorizontalBox(Child)->SetPadding(FMargin(Index++ == 0 ? 0.0f : Style.Gap, 0.0f, 0.0f, 0.0f));
		}
		return Result;
	}

	/**
	 * 창의 머리줄(101): 왼쪽에 제목(Title. Strings의 키), bClose면 오른쪽 위에 ✕(CloseButton. 창의 기반 클래스가 묶음), 그 아래 옅은 선.
	 * 리니지 라이크 창처럼 닫기는 아래 버튼이 아니라 머리줄에 있다.
	 */
	void Header(FWidgetBlueprintBuilder& Builder, UVerticalBox& Column, UWidget* TitleWidget, bool bClose, float CloseTouch = 0.f)
	{
		UHorizontalBox* Bar = Builder.Add<UHorizontalBox>(TEXT("HeaderBar"));
		UHorizontalBoxSlot* TitleSlot = Bar->AddChildToHorizontalBox(TitleWidget);
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		if (bClose)
		{
			UMmoButtonWidget* Close = Builder.Button(TEXT("CloseButton"), FText::AsCultureInvariant(TEXT("\u00D7")));
			Close->MinHeightTouch = CloseTouch > 0.f ? CloseTouch : Style.CloseHeightTouch;
			Close->CaptionSize = 30;
			FButtonStyle Bare;
			Bare.SetNormal(FSlateNoResource());
			Bare.SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, .08f), Style.ButtonRadius));
			Bare.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, .4f), Style.ButtonRadius));
			Close->SetLook(ButtonLook(TEXT("Close"), Bare, Style.Selected));
			Bar->AddChildToHorizontalBox(Close)->SetVerticalAlignment(VAlign_Center);
		}
		Column.AddChildToVerticalBox(Bar);
		// 옅은 선 위에 왼쪽의 짧은 금색 토막이 제목을 받친다.
		UOverlay* Rule = Builder.Add<UOverlay>(TEXT("HeaderRule"));
		const auto Stroke = [&](const TCHAR* Name, const FLinearColor& Color, FVector2D Size, EHorizontalAlignment Align)
		{
			UImage* Line = Builder.Add<UImage>(Name);
			FSlateBrush Brush = FSlateRoundedBoxBrush(Color, 0.0f);
			Brush.SetImageSize(Size);
			Line->SetBrush(Brush);
			UOverlaySlot* Slot = Rule->AddChildToOverlay(Line);
			Slot->SetHorizontalAlignment(Align);
			Slot->SetVerticalAlignment(VAlign_Bottom);
		};
		Stroke(TEXT("HeaderLine"), Style.LineDim, FVector2D(1.), HAlign_Fill);
		Stroke(TEXT("HeaderMark"), Style.Heading, FVector2D(56., 2.), HAlign_Left);
		Column.AddChildToVerticalBox(Rule)->SetPadding(FMargin(0.0f, Style.Gap * .5f, 0.0f, Style.Section));
	}

	/** 창의 제목 글(Title). */
	UMmoTextBlock* HeadingText(FWidgetBlueprintBuilder& Builder, const TCHAR* TitleKey)
	{
		UMmoTextBlock* Title = Builder.KeyText(TEXT("Title"), TitleKey, Style.TitleSize, false, Style.Heading);
		FSlateFontInfo Font = Title->GetFont();
		Font.LetterSpacing = 40;
		Title->SetFont(Font);
		return Title;
	}

	void Header(FWidgetBlueprintBuilder& Builder, UVerticalBox& Column, const TCHAR* TitleKey, bool bClose)
	{
		Header(Builder, Column, HeadingText(Builder, TitleKey), bClose);
	}

	/** 창을 두 단으로 나눈다: 왼쪽은 내용의 폭, 오른쪽은 Width의 폭. 두 세로 상자를 답한다. */
	TPair<UVerticalBox*, UVerticalBox*> TwoColumns(FWidgetBlueprintBuilder& Builder, UVerticalBox& Column, float Width)
	{
		UVerticalBox* Left = Builder.Add<UVerticalBox>(TEXT("LeftColumn"));
		UVerticalBox* Right = Builder.Add<UVerticalBox>(TEXT("RightColumn"));
		USizeBox* Size = Builder.Add<USizeBox>(TEXT("RightSize"));
		Size->SetWidthOverride(Width);
		Size->SetContent(Right);
		UHorizontalBox* Both = Builder.Add<UHorizontalBox>(TEXT("Columns"));
		Both->AddChildToHorizontalBox(Left)->SetSize(ESlateSizeRule::Fill);
		Both->AddChildToHorizontalBox(Size)->SetPadding(FMargin(Style.Section, 0.f, 0.f, 0.f));
		Column.AddChildToVerticalBox(Both);
		return { Left, Right };
	}

	USizeBox* Sized(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, float Width, float Height, UWidget* Content)
	{
		USizeBox* Size = Builder.Add<USizeBox>(Name);
		if (Width > 0.f)
		{
			Size->SetWidthOverride(Width);
		}
		if (Height > 0.f)
		{
			Size->SetHeightOverride(Height);
		}
		Size->SetContent(Content);
		return Size;
	}

	/** 창의 아래에 창의 폭을 고르게 나눈 버튼 줄을 둔다. 감춘 버튼의 몫은 나머지가 나눈다. */
	void ButtonsAcross(UVerticalBox& Column, UHorizontalBox* Buttons)
	{
		for (UPanelSlot* Slot : Buttons->GetSlots())
		{
			CastChecked<UHorizontalBoxSlot>(Slot)->SetSize(ESlateSizeRule::Fill);
		}
		Column.AddChildToVerticalBox(Buttons);
	}

	/** 주 버튼(101): 금빛 판. 창에서 그 창의 일(구매, 제작, 확인 등)을 하는 버튼이다. */
	UMmoButtonWidget* Primary(UMmoButtonWidget* Button)
	{
		Button->SetLook(ButtonLook(TEXT("Primary"), PlateLook(TEXT("T_PlateGold")), Style.Selected));
		return Button;
	}

	/** 위험 버튼(101): 검붉은 판. 되돌릴 수 없는 일(버리기, 나가기, 강퇴, 게임 종료)이다. */
	UMmoButtonWidget* Danger(UMmoButtonWidget* Button)
	{
		Button->SetLook(ButtonLook(TEXT("Danger"), PlateLook(TEXT("T_PlateBlood")), Style.Selected));
		return Button;
	}

	/** 공용 버튼(WBP_Button). 다른 화면이 모두 이것을 놓으므로 맨 먼저 만든다. */
	bool CreateButton()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Button, UMmoButtonWidget::StaticClass());
		USizeBox* Size = Builder.Add<USizeBox>(TEXT("Size"), true);
		Builder.SetRoot(Size);
		// 누르기와 바탕은 기반 클래스(UCommonButtonBase)가 이 트리를 감싸는 버튼으로 준다. 바탕은 놓는 쪽이 넣는다(Button()).
		// 아이콘의 그림은 칸을 채우고(SetIcon 전에는 감춤), 글은 가운데, 키 표시는 오른쪽 위 구석.
		UOverlay* Stack = Builder.Add<UOverlay>(TEXT("Stack"));
		USizeBoxSlot* StackSlot = CastChecked<USizeBoxSlot>(Size->SetContent(Stack));
		StackSlot->SetPadding(Style.ButtonPadding);
		StackSlot->SetHorizontalAlignment(HAlign_Fill);
		StackSlot->SetVerticalAlignment(VAlign_Fill);
		// 아이콘은 비율을 지킨 채 칸에 맞춘다(넓적한 퀵슬롯에서 찌그러지지 않게. 100).
		UScaleBox* IconFit = Builder.Add<UScaleBox>(TEXT("IconFit"));
		IconFit->SetStretch(EStretch::ScaleToFit);
		UImage* Icon = Builder.Add<UImage>(TEXT("IconImage"), true);
		Icon->SetVisibility(ESlateVisibility::Collapsed);
		IconFit->SetContent(Icon);
		UOverlaySlot* IconSlot = Stack->AddChildToOverlay(IconFit);
		IconSlot->SetHorizontalAlignment(HAlign_Fill);
		IconSlot->SetVerticalAlignment(VAlign_Fill);
		UTextBlock* Label = Builder.Text(TEXT("LabelText"), FText::GetEmpty(), Style.BodySize, true, Style.ButtonText);
		Label->SetShadowOffset(FVector2D::ZeroVector);
		UOverlaySlot* LabelSlot = Stack->AddChildToOverlay(Label);
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Key = Builder.Text(TEXT("KeyText"), FText::GetEmpty(), Style.KeySize, true, Style.ButtonText);
		Key->SetShadowOffset(FVector2D::ZeroVector);
		UOverlaySlot* KeySlot = Stack->AddChildToOverlay(Key);
		KeySlot->SetHorizontalAlignment(HAlign_Right);
		KeySlot->SetVerticalAlignment(VAlign_Top);
		return Builder.Save();
	}

	void FillFront(UOverlay& Root, UWidget* Child)
	{
		UOverlaySlot* Layer = Root.AddChildToOverlay(Child);
		Layer->SetHorizontalAlignment(HAlign_Fill);
		Layer->SetVerticalAlignment(VAlign_Fill);
	}

	void FrontImage(UImage& Image, UTexture2D* Texture, FVector2D Size)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.SetImageSize(Size);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Image.SetBrush(Brush);
	}

	/** 원화는 화면을 가득 채우고 조작부만 안전 영역 안에 놓는다. */
	/** 첫 화면의 오른쪽 단. 로그인, 캐릭터 선택과 만들기가 같은 자리를 쓴다. */
	UVerticalBox* FrontColumn(FWidgetBlueprintBuilder& Builder, UOverlay& Root, const FVector2D& Size)
	{
		USafeZone* Safe = Builder.Add<USafeZone>(TEXT("FrontSafe"));
		FillFront(Root, Safe);
		UCanvasPanel* Canvas = Builder.Add<UCanvasPanel>(TEXT("FrontCanvas"));
		Safe->AddChild(Canvas);
		UVerticalBox* Column = Builder.Add<UVerticalBox>(TEXT("Column"));
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Column);
		Slot->SetAnchors(FAnchors(.78f, .5f));
		Slot->SetAlignment(FVector2D(.5, .5));
		Slot->SetPosition(FVector2D::ZeroVector);
		Slot->SetSize(Size);
		return Column;
	}

	UVerticalBox* FrontPage(FWidgetBlueprintBuilder& Builder, bool bLogin)
	{
		UOverlay* Root = Builder.Add<UOverlay>(TEXT("FrontPage"));
		Builder.SetRoot(Root);
		UScaleBox* Cover = Builder.Add<UScaleBox>(TEXT("Cover"));
		Cover->SetStretch(EStretch::ScaleToFill);
		Cover->SetClipping(EWidgetClipping::ClipToBounds);
		UImage* Back = Builder.Add<UImage>(bLogin ? TEXT("Knight") : TEXT("EmptyGallery"), !bLogin);
		UTexture2D* Picture = bLogin ? Art.Login : Art.Gallery;
		FrontImage(*Back, Picture, FVector2D(Picture->GetImportedSize()));
		UScaleBoxSlot* PictureSlot = CastChecked<UScaleBoxSlot>(Cover->SetContent(Back));
		// 긴 화면에서는 기사의 투구를 남기고 아래를 자른다. 빈 회랑은 단상을 남긴다.
		PictureSlot->SetVerticalAlignment(bLogin ? VAlign_Top : VAlign_Bottom);
		FillFront(*Root, Cover);
		UMmoFrontTrim* Shade = Builder.Add<UMmoFrontTrim>(TEXT("Shade"));
		Shade->SetVisibility(ESlateVisibility::HitTestInvisible);
		FillFront(*Root, Shade);
		return FrontColumn(Builder, *Root, bLogin ? FVector2D(564., 578.) : FVector2D(522., 722.));
	}

	/** 첫 화면의 이름 칸(아이디, 캐릭터 이름). */
	void FrontField(UEditableTextBox& Box)
	{
		FEditableTextBoxStyle Field = Box.GetWidgetStyle();
		Field.SetBackgroundImageNormal(LineBox(Style.FrontInk, Style.LineDim, 2.f));
		Field.SetBackgroundImageHovered(LineBox(Style.FrontInk, Style.Line, 2.f));
		Field.SetBackgroundImageFocused(LineBox(Style.FrontInk, Style.FrontGold, 2.f));
		FSlateFontInfo Font = Field.TextStyle.Font;
		Font.Size = 24;
		Field.SetFont(Font);
		Field.SetPadding(FMargin(15.f, 17.f));
		Box.SetWidgetStyle(Field);
		Box.SetJustification(ETextJustify::Center);
	}

	void FrontRule(FWidgetBlueprintBuilder& Builder, UVerticalBox& Column, const TCHAR* Name, float Gap)
	{
		UMmoFrontTrim* Divider = Builder.Add<UMmoFrontTrim>(Name);
		Divider->Kind = EMmoFrontTrim::Divider;
		Divider->SetVisibility(ESlateVisibility::HitTestInvisible);
		AddWithGap(Column, Divider, Gap);
	}

	void FrontStatus(FWidgetBlueprintBuilder& Builder, UVerticalBox& Column)
	{
		UTextBlock* Status = Builder.Text(TEXT("StatusText"), FText::GetEmpty(), 19, true, Style.FrontGold);
		Status->SetAutoWrapText(true);
		Status->SetJustification(ETextJustify::Center);
		Column.AddChildToVerticalBox(Status)->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));
	}

	/** 첫 화면의 버튼: 주 버튼은 공용 금빛 판, 목록의 줄은 옅은 판, 나머지(만들기)는 공용 무쇠 판. */
	UMmoButtonWidget* FrontButton(UMmoButtonWidget* Button, bool bPrimary, float Height)
	{
		Button->MinHeightPointer = Height;
		Button->MinHeightTouch = Height;
		Button->CaptionSize = bPrimary ? 27 : 22;
		FButtonStyle Look;
		if (bPrimary)
		{
			return Primary(Button);
		}
		else if (Height < 90.f)
		{
			Button->SetLook(CommonButtonLook());
			return Button;
		}
		else
		{
			Look.SetNormal(LineBox(FLinearColor(.014f, .017f, .024f, .91f), Style.Line, 2.f));
			Look.SetHovered(LineBox(FLinearColor(.049f, .04f, .034f, .98f), Style.FrontGold, 2.f));
			Look.SetPressed(LineBox(Style.FrontInk, Style.FrontGold, 2.f));
			Look.SetDisabled(LineBox(Style.FrontInk, Style.LineDim, 2.f));
		}
		Button->SetLook(ButtonLook(TEXT("Front"), Look, FLinearColor(1.6f, 1.45f, 1.2f, 1.f)));
		return Button;
	}

	bool CreateLogin()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Login), UMmoLoginWidget::StaticClass());
		UVerticalBox* Column = FrontPage(Builder, true);
		UImage* Title = Builder.Add<UImage>(TEXT("Title"));
		FrontImage(*Title, Art.Title, FVector2D(564., 188.));
		AddWithGap(*Column, Title, 78.f);
		UTextBlock* Hint = Builder.KeyText(TEXT("Hint"), TEXT("login.idHint"), 19, false, Style.FrontGold);
		Hint->SetJustification(ETextJustify::Center);
		AddWithGap(*Column, Hint, 15.f);
		UEditableTextBox* Box = Builder.Add<UEditableTextBox>(TEXT("LoginIdBox"), true);
		FrontField(*Box);
		Column->AddChildToVerticalBox(Box)->SetPadding(FMargin(50.f, 0.f, 50.f, 24.f));
		Column->AddChildToVerticalBox(FrontButton(Builder.Button(TEXT("LogInButton"), TEXT("login.logIn")), true, 90.f))
			->SetPadding(FMargin(50.f, 0.f, 50.f, 24.f));
		FrontRule(Builder, *Column, TEXT("LoginRule"), 0.f);
		FrontStatus(Builder, *Column);
		return Builder.Save();
	}

	/** 조이스틱을 만들고 그 클래스를 낸다(HUD가 담는다). 실패하면 nullptr. */
	bool CreateJoystick()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Joystick, UMmoJoystickWidget::StaticClass());
		USizeBox* Root = Builder.Add<USizeBox>(TEXT("Root"));
		Root->SetWidthOverride(Style.JoystickSize);
		Root->SetHeightOverride(Style.JoystickSize);
		Builder.SetRoot(Root);
		UOverlay* Stack = Builder.Add<UOverlay>(TEXT("Stack"));
		Root->SetContent(Stack);

		UImage* Base = Builder.Add<UImage>(TEXT("Base"));
		Base->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_RoundIron.T_RoundIron")));
		Base->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, .55f));
		UOverlaySlot* BaseSlot = Stack->AddChildToOverlay(Base);
		BaseSlot->SetHorizontalAlignment(HAlign_Fill);
		BaseSlot->SetVerticalAlignment(VAlign_Fill);

		// 손잡이의 크기는 크기 상자로 정한다. 이미지의 크기(브러시 크기, 크기 덮어쓰기)는 게임에서 기본 32 px로 나왔다(99 전의 손잡이도 같았음).
		USizeBox* ThumbSize = Builder.Add<USizeBox>(TEXT("ThumbSize"));
		ThumbSize->SetWidthOverride(Style.JoystickSize * 0.42f);
		ThumbSize->SetHeightOverride(Style.JoystickSize * 0.42f);
		UImage* Thumb = Builder.Add<UImage>(TEXT("Thumb"), true);
		Thumb->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_RoundIron.T_RoundIron")));
		Thumb->SetColorAndOpacity(FLinearColor(2.6f, 2.5f, 2.3f));
		ThumbSize->SetContent(Thumb);
		UOverlaySlot* ThumbSlot = Stack->AddChildToOverlay(ThumbSize);
		ThumbSlot->SetHorizontalAlignment(HAlign_Center);
		ThumbSlot->SetVerticalAlignment(VAlign_Center);
		return Builder.Save();
	}

	/** 풀밭이나 밝은 채움 위에서도 읽히게 글자에 먹색 테두리를 두른다. */
	void Outline(UTextBlock& Block)
	{
		FSlateFontInfo Font = Block.GetFont();
		Font.OutlineSettings.OutlineSize = 2;
		Font.OutlineSettings.OutlineColor = FLinearColor(.009f, .004f, .002f, .95f);
		Block.SetFont(Font);
	}

	/** 채움 그림을 바의 높이에 맞춘 붓. 왼쪽 끝(8)과 밝은 앞면(16)은 늘어나지 않는다. */
	FSlateBrush GaugeBrush(const FGauge& Gauge, float Height)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/Art/%s.%s"), Gauge.Art, Gauge.Art)));
		Brush.SetImageSize(FVector2D(64.f, Height));
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.Margin = FMargin(.125f, 0.f, .25f, 0.f);
		return Brush;
	}

	/** 체력·마나 바 하나: 둥근 바탕 위의 채움(<Name>Bar)과 가운데의 "지금 / 최대"(<Name>Text). 값은 뷰모델의 바인딩이 넣는다. Text가 거짓이면 글 없이 바만. */
	USizeBox* Bar(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, const FGauge& Fill, float Width = Style.BarWidth, float Height = Style.BarHeight, bool bText = true, bool bBoss = false)
	{
		USizeBox* Size = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sBarSize"), Name));
		Size->SetWidthOverride(Width);
		Size->SetHeightOverride(Height);
		UOverlay* Stack = Builder.Add<UOverlay>(*FString::Printf(TEXT("%sBarStack"), Name));
		Size->SetContent(Stack);

		// 그림의 바탕(bar_frame) 위 여백 안에 채움(T_Gauge*)을 둔다. 낮은 바(이름표)는 테두리가 보이지 않아 둥근 상자다.
		const bool bArt = Height >= Style.BarArtMinHeight;
		if (bArt)
		{
			UImage* Frame = Builder.Add<UImage>(*FString::Printf(TEXT("%sBarFrame"), Name));
			Frame->SetBrush(LineBox(Style.BarBack, FLinearColor(0.0f, 0.0f, 0.0f, 0.9f), 2.0f));
			UOverlaySlot* FrameSlot = Stack->AddChildToOverlay(Frame);
			FrameSlot->SetHorizontalAlignment(HAlign_Fill);
			FrameSlot->SetVerticalAlignment(VAlign_Fill);
		}
		UProgressBar* Progress = Builder.Add<UProgressBar>(*FString::Printf(TEXT("%sBar"), Name), true);
		FProgressBarStyle BarStyle = Progress->GetWidgetStyle();
		if (bArt)
		{
			BarStyle.BackgroundImage = FSlateNoResource();
			BarStyle.FillImage = GaugeBrush(Fill, Height - Style.BarInset * 2.f);
			// 자르지 않고 줄여서, 채움의 밝은 앞면이 남은 양의 끝을 따라다니게 한다.
			Progress->SetBarFillStyle(EProgressBarFillStyle::Scale);
		}
		else
		{
			BarStyle.BackgroundImage = FSlateRoundedBoxBrush(Style.BarBack, Style.ButtonRadius);
			BarStyle.FillImage = FSlateRoundedBoxBrush(FLinearColor::White, Style.ButtonRadius);
		}
		if (bBoss)
		{
			UProgressBar* Trail = Builder.Add<UProgressBar>(TEXT("BossWound"));
			FProgressBarStyle WoundStyle = BarStyle;
			WoundStyle.FillImage = GaugeBrush(Style.Cast, Height - Style.BarInset * 2.f);
			Trail->SetWidgetStyle(WoundStyle);
			Trail->SetBarFillStyle(EProgressBarFillStyle::Scale);
			Trail->SetFillColorAndOpacity(FLinearColor::White);
			Trail->SetPercent(0.f);
			UOverlaySlot* Back = Stack->AddChildToOverlay(Trail);
			Back->SetHorizontalAlignment(HAlign_Fill);
			Back->SetVerticalAlignment(VAlign_Fill);
			Back->SetPadding(FMargin(Style.BarInset));
		}
		Progress->SetWidgetStyle(BarStyle);
		Progress->SetFillColorAndOpacity(bArt ? FLinearColor::White : Fill.Color);
		Progress->SetPercent(1.0f);
		UOverlaySlot* BarSlot = Stack->AddChildToOverlay(Progress);
		BarSlot->SetHorizontalAlignment(HAlign_Fill);
		BarSlot->SetVerticalAlignment(VAlign_Fill);
		BarSlot->SetPadding(FMargin(bArt ? Style.BarInset : 0.0f));

		if (!bText)
		{
			return Size;
		}
		UTextBlock* Value = Builder.Text(*FString::Printf(TEXT("%sText"), Name), FText::GetEmpty(), Style.SmallSize, true);
		Outline(*Value);
		UOverlaySlot* ValueSlot = Stack->AddChildToOverlay(Value);
		ValueSlot->SetHorizontalAlignment(HAlign_Center);
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		// 글의 줄 높이가 바보다 커서, 위아래로 넘칠 자리를 주지 않으면 숫자가 아래로 밀려 바 밖으로 나간다.
		ValueSlot->SetPadding(FMargin(0.f, -8.5f, 0.f, -9.5f));
		return Size;
	}

	/** HUD의 작은 글 버튼(파티, 채팅): 월드가 비치는 어두운 바탕에 옅은 선. */
	UMmoButtonWidget* HudChip(UMmoButtonWidget* Button)
	{
		FButtonStyle Look;
		Look.SetNormal(LineBox(FLinearColor(.012f, .013f, .016f, .88f), Style.LineDim));
		Look.SetHovered(LineBox(FLinearColor(.04f, .04f, .044f, .92f), Style.Line));
		Look.SetPressed(LineBox(FLinearColor(0.f, 0.f, 0.f, .8f), Style.Line));
		Button->SetLook(ButtonLook(TEXT("HudPlaque"), Look, Style.Selected));
		Button->MinHeightTouch = Style.PlaqueHeightTouch;
		Button->CaptionSize = Style.BodySize - 1;
		return Button;
	}

	/** 퀵슬롯의 칸(HUD의 띠와 자리를 고르는 줄이 같은 모양을 쓴다). */
	void SocketLook(UMmoButtonWidget& Button)
	{
		FButtonStyle Well;
		Well.SetNormal(FSlateRoundedBoxBrush(FLinearColor(.008f, .009f, .011f, .9f), 3.f, Style.Line, 1.5f));
		Well.SetHovered(FSlateRoundedBoxBrush(FLinearColor(.045f, .042f, .038f), 3.f, Style.FrontGold, 2.f));
		Well.SetPressed(FSlateRoundedBoxBrush(FLinearColor(.004f, .004f, .005f), 3.f, Style.FrontGold, 2.5f));
		Well.SetDisabled(Well.Normal);
		Button.SetLook(ButtonLook(TEXT("HudSocket"), Well, Style.Selected));
	}

	/** 둥근 옅은 그늘 위의 그림 버튼(메뉴 줄, 파티, 채팅 보내기). */
	UMmoButtonWidget* GlyphButton(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, const TCHAR* LabelKey, const TCHAR* Icon)
	{
		UMmoButtonWidget* Result = Builder.Button(Name, LabelKey);
		Result->Icon = ImportIcon(Icon);
		Result->MinHeightTouch = Style.MenuIcon;
		Result->MinHeightPointer = Style.MenuIcon;
		FButtonStyle Plain;
		Plain.SetNormal(CircleBrush(FLinearColor(.006f, .007f, .009f, .62f), FLinearColor::Transparent, 0.0f));
		Plain.SetHovered(CircleBrush(FLinearColor(.06f, .055f, .048f, .7f), FLinearColor::Transparent, 0.0f));
		Plain.SetPressed(CircleBrush(FLinearColor(0.0f, 0.0f, 0.0f, .75f), FLinearColor::Transparent, 0.0f));
		Result->SetLook(ButtonLook(TEXT("MenuIcon"), Plain, Style.Selected));
		return Result;
	}

	/** 채팅창의 가장 큰 높이(터치): 줄 목록과 그 여백, 입력 줄. */
	float ChatHeight()
	{
		return Style.ChatLinesHeight + Style.Gap * 2.5f + Style.PlaqueHeightTouch;
	}

	/**
	 * 채팅창(41): 반투명한 바탕 위에 줄 목록(스크롤)과 그 아래 채널 버튼, 받는 사람 칸(귓속말만), 입력 칸, 보내기 버튼. HUD가 담는다.
	 * 줄의 색과 크기는 HUD가 놓을 때 정한다(UMmoChatWidget의 KindColors, LineSize).
	 */
	bool CreateChat()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Chat, UMmoChatWidget::StaticClass());
		USizeBox* Size = Builder.Add<USizeBox>(TEXT("Size"));
		Size->SetWidthOverride(Style.ChatWidth);
		// 귓속말의 받는 사람 칸이 펼쳐지면 줄 목록이 그만큼 줄어, 바로 위의 조이스틱을 덮지 않는다.
		Size->SetMaxDesiredHeight(ChatHeight());
		Builder.SetRoot(Size);
		UVerticalBox* Column = Builder.Add<UVerticalBox>(TEXT("Column"));
		Size->SetContent(Column);
		UBorder* Back = Builder.Add<UBorder>(TEXT("Back"), true);
		Back->SetBrush(FSlateRoundedBoxBrush(Style.ChatBack, 4.0f));
		Back->SetPadding(FMargin(Style.Gap));
		USizeBox* LinesSize = Builder.Add<USizeBox>(TEXT("LinesSize"));
		LinesSize->SetMaxDesiredHeight(Style.ChatLinesHeight);
		LinesSize->SetContent(Builder.Add<UScrollBox>(TEXT("LinesBox"), true));
		Back->SetContent(LinesSize);
		AddWithGap(*Column, Back, Style.Gap * .5f);
		Cast<UVerticalBoxSlot>(Back->Slot)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UHorizontalBox* Input = Builder.Add<UHorizontalBox>(TEXT("Input"));
		UMmoButtonWidget* Channel = Builder.Button(TEXT("ChannelButton"), FText::GetEmpty());
		// 채널, 입력 칸, 보내기는 테두리 없는 한 줄의 띠에 담는다. 칸마다 테두리를 두르면 표처럼 보인다.
		HudChip(Channel);
		FButtonStyle Bare;
		Bare.SetNormal(FSlateNoResource());
		Bare.SetHovered(FSlateColorBrush(FLinearColor(1.f, 1.f, 1.f, .06f)));
		Bare.SetPressed(FSlateColorBrush(FLinearColor(0.f, 0.f, 0.f, .4f)));
		Channel->SetLook(ButtonLook(TEXT("ChatChannel"), Bare, Style.Selected));
		Input->AddChildToHorizontalBox(Channel);
		UImage* Divider = Builder.Add<UImage>(TEXT("ChannelLine"));
		Divider->SetBrush(FSlateColorBrush(Style.LineDim));
		UHorizontalBoxSlot* DividerSlot = Input->AddChildToHorizontalBox(Sized(Builder, TEXT("ChannelLineSize"), 1.f, 22.f, Divider));
		DividerSlot->SetVerticalAlignment(VAlign_Center);
		UEditableTextBox* To = Builder.Add<UEditableTextBox>(TEXT("ToBox"), true);
		To->SetHintText(FText::FromString(TEXT("chat.to")));
		// 긴 이름이 입력줄과 폭을 나눠 쓰지 않도록 귓속말에서만 그 위에 한 줄을 펼친다.
		Column->AddChildToVerticalBox(To)->SetPadding(FMargin(0.f, 0.f, 0.f, Style.Gap * .5f));
		UEditableTextBox* Line = Builder.Add<UEditableTextBox>(TEXT("InputBox"), true);
		Line->SetHintText(FText::FromString(TEXT("chat.hint")));
		FEditableTextBoxStyle Open = Line->GetWidgetStyle();
		for (FSlateBrush* Face : { &Open.BackgroundImageNormal, &Open.BackgroundImageHovered, &Open.BackgroundImageFocused, &Open.BackgroundImageReadOnly })
		{
			*Face = FSlateNoResource();
		}
		Line->SetWidgetStyle(Open);
		UHorizontalBoxSlot* LineSlot = Input->AddChildToHorizontalBox(Line);
		LineSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LineSlot->SetPadding(FMargin(Style.Gap * 0.5f, 0.0f));
		LineSlot->SetVerticalAlignment(VAlign_Center);
		UMmoButtonWidget* Send = GlyphButton(Builder, TEXT("SendButton"), TEXT("chat.send"), TEXT("action_send"));
		Send->SetLook(ButtonLook(TEXT("ChatChannel"), Bare, Style.Selected));
		Send->MinHeightTouch = Style.PlaqueHeightTouch;
		Send->MinHeightPointer = 38.f;
		Input->AddChildToHorizontalBox(Sized(Builder, TEXT("SendSize"), 52.f, 0.f, Send));
		UBorder* Strip = Builder.Add<UBorder>(TEXT("InputStrip"));
		Strip->SetBrush(FSlateRoundedBoxBrush(FLinearColor(.008f, .009f, .011f, .78f), 4.f));
		Strip->SetPadding(FMargin(0.f));
		Strip->SetContent(Input);
		Column->AddChildToVerticalBox(Strip);
		return Builder.Save();
	}

	/** 원형 버튼(101): 이름표 Name, 그림 Icon(없으면 라벨), 지름 Size, 선 색 Outline. Cluster의 Center에 둔다. */
	UMmoButtonWidget* RoundButton(FWidgetBlueprintBuilder& Builder, UCanvasPanel& Cluster, const TCHAR* Name, const TCHAR* LabelKey, const TCHAR* Icon, bool bTouchOnly,
		float Size, FVector2D Center, const FLinearColor& Outline)
	{
		UMmoButtonWidget* Result = Builder.Button(Name, LabelKey, bTouchOnly);
		if (Icon)
		{
			Result->Icon = ImportIcon(Icon);
		}
		Result->MinHeightTouch = Size;
		Result->MinHeightPointer = Size;
		// 구운 유리(MmoItemRecess.cpp의 BakeRounds). 공격은 잉걸빛, 나머지는 무쇠이고, 켜면 자동 사냥은 청록, 강제 공격은 불꽃으로 바뀐다.
		const bool bAttack = Outline != Style.Line;
		const auto Glass = [](const TCHAR* Art, float Light, float Alpha = 1.f)
		{
			FSlateBrush Brush;
			Brush.SetResourceObject(LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/Art/%s.%s"), Art, Art)));
			Brush.TintColor = FSlateColor(FLinearColor(Light, Light, Light, Alpha));
			return Brush;
		};
		const auto Look = [&Glass](const TCHAR* Art)
		{
			FButtonStyle Result;
			Result.SetNormal(Glass(Art, 1.f));
			Result.SetHovered(Glass(Art, 1.5f));
			Result.SetPressed(Glass(Art, .6f));
			Result.SetDisabled(Glass(TEXT("T_RoundIron"), .5f, .6f));
			return Result;
		};
		const FButtonStyle Round = Look(bAttack ? TEXT("T_RoundEmber") : TEXT("T_RoundIron"));
		const FButtonStyle Active = Look(bAttack ? TEXT("T_RoundFlame") : TEXT("T_RoundJade"));
		Result->SetLook(ButtonLook(bAttack ? TEXT("RoundAttack") : TEXT("Round"), Round, Style.Selected, &Active));
		USizeBox* Box = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sSize"), Name));
		Box->SetWidthOverride(Size);
		Box->SetHeightOverride(Size);
		Box->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Box->SetContent(Result);
		UCanvasPanelSlot* Slot = Cluster.AddChildToCanvas(Box);
		Slot->SetPosition(Center - FVector2D(Size * 0.5, Size * 0.5));
		Slot->SetSize(FVector2D(Size, Size));
		return Result;
	}

	/**
	 * HUD(101: 리니지 라이크 배치). 전투 시야는 열어 두고 가장자리 버튼과 체력 바에 금속 장식을 붙인다.
	 *   왼쪽 위: 체력·마나 바, 걸린 효과, 미니맵, 구역, 그 아래 파티. 오른쪽 위: 메뉴 아이콘 줄과 그 아래 퀘스트 추적.
	 *   위 가운데: 대상과 보스. 아래 가운데: 시전 바와 정사각형 퀵슬롯 8칸. 맨 아래: 전체 폭의 얇은 경험치 바(왼쪽 아래에 %).
	 *   오른쪽 아래: 큰 원형 공격 버튼과 그 둘레(왼쪽 위로 원호)의 자동 사냥·대상·상호작용·강제 공격. 왼쪽 아래: 맨 아래 채팅과 그 위 조이스틱(터치).
	 * PC에서는 터치 버튼과 조이스틱이 감춰지고 채팅이 퀵슬롯과 겹치지 않는 높이에 놓인다(UMmoHudWidget).
	 */
	bool CreateHud()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Hud), UMmoHudWidget::StaticClass());
		UCanvasPanel* Root = Builder.SafeCanvas();
		const float Bottom = Style.ExpBarHeight;
		// 터치 기기에서 손가락과 휴대폰 화면에 맞게 키울 묶음을 감싼다.
		const auto Touch = [&Builder](const TCHAR* Name, UWidget* Content, float Scale)
		{
			UMmoTouchScale* Box = Builder.Add<UMmoTouchScale>(Name);
			Box->TouchScale = Scale;
			Box->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			Box->SetContent(Content);
			return Box;
		};

		// 맨 아래 전체 폭의 경험치 바와 왼쪽 아래의 %.
		UProgressBar* Exp = Builder.Add<UProgressBar>(TEXT("ExpBar"), true);
		FProgressBarStyle ExpStyle = Exp->GetWidgetStyle();
		ExpStyle.BackgroundImage = FSlateRoundedBoxBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), 0.0f);
		ExpStyle.FillImage = GaugeBrush(Style.Exp, Bottom);
		Exp->SetWidgetStyle(ExpStyle);
		Exp->SetBarFillStyle(EProgressBarFillStyle::Scale);
		Exp->SetFillColorAndOpacity(FLinearColor::White);
		Exp->SetPercent(0.5f);
		Exp->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* ExpSlot = Root->AddChildToCanvas(Exp);
		ExpSlot->SetAnchors(FAnchors(0.0f, 1.0f, 1.0f, 1.0f));
		ExpSlot->SetAlignment(FVector2D(0.0, 1.0));
		ExpSlot->SetOffsets(FMargin(0.0f, 0.0f, 0.0f, Bottom));
		UTextBlock* ExpText = Builder.Text(TEXT("ExpText"), FText::GetEmpty(), Style.SmallSize, true);
		ExpText->SetVisibility(ESlateVisibility::HitTestInvisible);
		Corner(*Root, ExpText, ECorner::BottomLeft, FVector2D(Style.HudMargin, Bottom + 2.0f));
		// 맞은편 오른쪽 아래의 프레임. 시연 표시(30)를 켜면 캐릭터 수와 지연이 왼쪽으로 붙는다.
		UTextBlock* Stats = Builder.Text(TEXT("StatsText"), FText::GetEmpty(), Style.SmallSize, true, Style.TextDim);
		Stats->SetVisibility(ESlateVisibility::HitTestInvisible);
		Corner(*Root, Stats, ECorner::BottomRight, FVector2D(Style.HudMargin, Bottom + 2.0f));

		// 채팅창(41)은 왼쪽 맨 아래, 경험치 글 바로 위다(PC에서는 UMmoHudWidget이 퀵슬롯과 겹치지 않는 높이로 옮김).
		const float ChatBottom = Bottom + Style.SmallSize * 2.f;
		UMmoChatWidget* Chat = Builder.Add<UMmoChatWidget>(Part<UMmoChatWidget>(MmoUiPaths::Chat), TEXT("ChatBox"), true);
		Chat->ChatPointerInset = Bottom + Style.SlotWidth + Style.Gap * 4.f;
		Chat->KindColors = { Style.ChatNearby, Style.ChatParty, Style.ChatWorld, Style.ChatWhisper, Style.ChatSystem };
		Chat->LineSize = Style.SmallSize;
		Corner(*Root, Touch(TEXT("ChatScale"), Chat, Style.HudTouchScale), ECorner::BottomLeft, FVector2D(Style.HudMargin, ChatBottom));
		// 조이스틱은 채팅창 위(터치 기기에서만 보임. UMmoHudWidget). 채팅의 줄 수가 바뀌어도 움직이지 않게 가장 큰 높이를 비워 둔다.
		Corner(*Root, Builder.Add<UUserWidget>(Part<UUserWidget>(MmoUiPaths::Joystick), TEXT("Joystick"), true), ECorner::BottomLeft,
			FVector2D(Style.HudMargin * 2.5, ChatBottom + ChatHeight() * Style.HudTouchScale + Style.Gap * 2.f));

		// 왼쪽 위: 체력·마나 바, 걸린 효과의 아이콘과 남은 초(100), 그림이 없는 효과·전투 상태·소환수·선공 표시의 글 줄, 미니맵(76), 구역.
		UVerticalBox* Zone = Builder.Add<UVerticalBox>(TEXT("Zone"));
		Zone->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Corner(*Root, Touch(TEXT("ZoneScale"), Zone, Style.HudInfoTouchScale), ECorner::TopLeft, FVector2D(Style.HudMargin, Style.Gap * 2.0f));
		// 직업의 초상을 두 바의 왼쪽에 두고 레벨은 그 아래 모서리에 겹쳐 쓴다. 상자 대신 화면 안쪽으로 녹는 그늘이 바를 땅에서 떼어 놓는다.
		UOverlay* Face = Builder.Add<UOverlay>(TEXT("Face"));
		UBorder* FaceFrame = Builder.Add<UBorder>(TEXT("FaceFrame"));
		FaceFrame->SetBrush(LineBox(Style.RoundFill, Style.Line, 2.f));
		FaceFrame->SetPadding(FMargin(2.f));
		FaceFrame->SetContent(Builder.Add<UImage>(TEXT("PortraitImage"), true));
		FillFront(*Face, FaceFrame);
		UBorder* LevelPlate = Builder.Add<UBorder>(TEXT("LevelPlate"));
		LevelPlate->SetBrush(LineBox(FLinearColor(.010f, .012f, .017f, .94f), Style.Line, 2.f));
		LevelPlate->SetPadding(FMargin(5.f, -2.f, 5.f, -1.f));
		LevelPlate->SetContent(Builder.Text(TEXT("LevelText"), FText::GetEmpty(), 19, false, Style.FrontGold));
		UOverlaySlot* LevelSlot = Face->AddChildToOverlay(LevelPlate);
		LevelSlot->SetHorizontalAlignment(HAlign_Right);
		LevelSlot->SetVerticalAlignment(VAlign_Bottom);
		LevelSlot->SetPadding(FMargin(0.f, 0.f, -4.f, -4.f));
		USizeBox* LevelSize = Sized(Builder, TEXT("LevelSize"), 74.f, 74.f, Face);
		UVerticalBox* Bars = Builder.Add<UVerticalBox>(TEXT("VitalsBars"));
		Bars->AddChildToVerticalBox(Bar(Builder, TEXT("Hp"), Style.Hp, Style.BarWidth - 72.f));
		Bars->AddChildToVerticalBox(Bar(Builder, TEXT("Mp"), Style.Mp, Style.BarWidth - 72.f, Style.BarHeight - 4.f))->SetPadding(FMargin(0, 4, 0, 0));
		UHorizontalBox* VitalsLine = Builder.Add<UHorizontalBox>(TEXT("VitalsLine"));
		VitalsLine->AddChildToHorizontalBox(LevelSize)->SetVerticalAlignment(VAlign_Fill);
		VitalsLine->AddChildToHorizontalBox(Bars)->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		CastChecked<UHorizontalBoxSlot>(Bars->Slot)->SetVerticalAlignment(VAlign_Center);
		UOverlay* Vitals = Builder.Add<UOverlay>(TEXT("Vitals"));
		Vitals->SetVisibility(ESlateVisibility::HitTestInvisible);
		Builder.Trim(*Vitals, TEXT("VitalsTrim"), EMmoTrim::Soft);
		FillFront(*Vitals, VitalsLine);
		Zone->AddChildToVerticalBox(Vitals)->SetPadding(FMargin(0, 0, 0, Style.Gap));
		Cast<UVerticalBoxSlot>(Vitals->Slot)->SetHorizontalAlignment(HAlign_Left);
		UHorizontalBox* EffectIcons = Builder.Add<UHorizontalBox>(TEXT("EffectIcons"));
		for (int32 Index = 0; Index < UMmoEffectsViewModel::CellCount; ++Index)
		{
			USizeBox* Cell = Builder.Add<USizeBox>(*FString::Printf(TEXT("Effect%d"), Index));
			Cell->SetWidthOverride(Style.EffectIcon);
			Cell->SetHeightOverride(Style.EffectIcon);
			Cell->SetVisibility(ESlateVisibility::Collapsed);
			UOverlay* Stack = Builder.Add<UOverlay>(*FString::Printf(TEXT("Effect%dStack"), Index));
			Cell->SetContent(Stack);
			// 밝은 땅 위에서도 그림이 읽히게 어두운 판에 끼운다.
			UBorder* Plate = Builder.Add<UBorder>(*FString::Printf(TEXT("Effect%dPlate"), Index));
			Plate->SetBrush(LineBox(FLinearColor(.010f, .012f, .017f, .80f), Style.Line, 2.f));
			Plate->SetPadding(FMargin(3.f));
			Plate->SetContent(Builder.Add<UImage>(*FString::Printf(TEXT("Effect%dIcon"), Index)));
			FillFront(*Stack, Plate);
			UOverlaySlot* TimeSlot = Stack->AddChildToOverlay(Builder.Text(*FString::Printf(TEXT("Effect%dTime"), Index), FText::GetEmpty(), Style.KeySize + 1));
			TimeSlot->SetHorizontalAlignment(HAlign_Right);
			TimeSlot->SetVerticalAlignment(VAlign_Bottom);
			EffectIcons->AddChildToHorizontalBox(Cell)->SetPadding(FMargin(Index == 0 ? 0.0f : 4.0f, 0.0f, 0.0f, 0.0f));
		}
		EffectIcons->SetVisibility(ESlateVisibility::HitTestInvisible);
		UTextBlock* EffectLine = Builder.Text(TEXT("EffectsText"), FText::GetEmpty(), Style.SmallSize, true, Style.Status);
		Outline(*EffectLine);
		// 효과와 전투 상태는 높이가 정해진 한 줄이다. 전투가 시작되고 끝날 때마다 아래의 미니맵이 오르내리지 않는다.
		UHorizontalBox* EffectRow = Builder.Add<UHorizontalBox>(TEXT("EffectRow"));
		EffectRow->SetVisibility(ESlateVisibility::HitTestInvisible);
		EffectRow->AddChildToHorizontalBox(EffectIcons);
		EffectRow->AddChildToHorizontalBox(EffectLine)->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
		CastChecked<UHorizontalBoxSlot>(EffectLine->Slot)->SetVerticalAlignment(VAlign_Center);
		Zone->AddChildToVerticalBox(Sized(Builder, TEXT("EffectRowSize"), 0.f, Style.EffectIcon, EffectRow));
		// 내 소환수(95): 이름과 체력, 남은 시간의 줄과 체력 바. 소환수가 있을 때만 보인다.
		UVerticalBox* Summon = Builder.Add<UVerticalBox>(TEXT("SummonPanel"));
		Summon->SetVisibility(ESlateVisibility::Collapsed);
		UTextBlock* SummonText = Builder.Text(TEXT("SummonText"), FText::GetEmpty(), Style.SmallSize);
		Outline(*SummonText);
		Summon->AddChildToVerticalBox(SummonText);
		Summon->AddChildToVerticalBox(Bar(Builder, TEXT("SummonHp"), Style.Hp, UMmoHudWidget::MinimapSize + 4.f, 14.f, false))->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
		// 미니맵(76): 옅은 선의 틀 안에 투명한 버튼(누르면 지도), 바탕 그림, 점의 캔버스, 가운데의 내 화살표.
		UBorder* MinimapFrame = Builder.Add<UBorder>(TEXT("MinimapFrame"));
		MinimapFrame->SetBrush(LineBox(Style.RoundFill, Style.Line, 2.0f));
		MinimapFrame->SetPadding(FMargin(2.0f));
		UButton* Minimap = Builder.Add<UButton>(TEXT("MinimapButton"), true);
		FButtonStyle Clear;
		Clear.SetNormal(FSlateNoResource());
		Clear.SetHovered(FSlateNoResource());
		Clear.SetPressed(FSlateNoResource());
		Clear.SetNormalPadding(FMargin(0.0f));
		Clear.SetPressedPadding(FMargin(0.0f));
		Minimap->SetStyle(Clear);
		MinimapFrame->SetContent(Minimap);
		USizeBox* MinimapSize = Builder.Add<USizeBox>(TEXT("MinimapSize"));
		MinimapSize->SetWidthOverride(UMmoHudWidget::MinimapSize);
		MinimapSize->SetHeightOverride(UMmoHudWidget::MinimapSize);
		Minimap->SetContent(MinimapSize);
		UOverlay* MinimapStack = Builder.Add<UOverlay>(TEXT("MinimapStack"));
		MinimapSize->SetContent(MinimapStack);
		UOverlaySlot* MinimapImageSlot = MinimapStack->AddChildToOverlay(Builder.Add<UImage>(TEXT("MinimapImage"), true));
		MinimapImageSlot->SetHorizontalAlignment(HAlign_Fill);
		MinimapImageSlot->SetVerticalAlignment(VAlign_Fill);
		UCanvasPanel* MinimapDots = Builder.Add<UCanvasPanel>(TEXT("MinimapDots"), true);
		MinimapDots->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* DotsSlot = MinimapStack->AddChildToOverlay(MinimapDots);
		DotsSlot->SetHorizontalAlignment(HAlign_Fill);
		DotsSlot->SetVerticalAlignment(VAlign_Fill);
		UMmoHudTrim* Arrow = Builder.Add<UMmoHudTrim>(TEXT("MinimapArrow"), true);
		Arrow->Kind = EMmoTrim::Bearing;
		Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
		Arrow->SetRenderTransformPivot(FVector2D(0.5, 0.5));
		UOverlaySlot* ArrowSlot = MinimapStack->AddChildToOverlay(Arrow);
		ArrowSlot->SetHorizontalAlignment(HAlign_Center);
		ArrowSlot->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* Surroundings = Builder.Add<UVerticalBox>(TEXT("Surroundings"));
		Surroundings->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		UHorizontalBox* Company = Builder.Add<UHorizontalBox>(TEXT("Company"));
		Company->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Company->AddChildToHorizontalBox(Surroundings);
		Zone->AddChildToVerticalBox(Company)->SetPadding(FMargin(0.0f, Style.Gap, 0.0f, 0.0f));
		Surroundings->AddChildToVerticalBox(MinimapFrame)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
		Cast<UVerticalBoxSlot>(MinimapFrame->Slot)->SetHorizontalAlignment(HAlign_Left);
		// 이름이 땅의 무늬에 묻히지 않게 안쪽으로 녹는 그늘을 깐다.
		UVerticalBox* Place = Builder.Add<UVerticalBox>(TEXT("ZoneLabel"));
		Place->AddChildToVerticalBox(Builder.Text(TEXT("ZoneText"), FText::GetEmpty(), Style.SmallSize + 1, true));
		UMmoTextBlock* SafeZoneText = Builder.KeyText(TEXT("SafeZoneText"), TEXT("hud.safeZone"), Style.SmallSize, true, Style.Positive);
		SafeZoneText->SetVisibility(ESlateVisibility::Collapsed);
		Place->AddChildToVerticalBox(SafeZoneText);
		UOverlay* PlaceBack = Builder.Add<UOverlay>(TEXT("ZoneBack"));
		Builder.Trim(*PlaceBack, TEXT("ZoneTrim"), EMmoTrim::Soft);
		FillFront(*PlaceBack, Place);
		PlaceBack->SetVisibility(ESlateVisibility::HitTestInvisible);
		USizeBox* PlaceSize = Builder.Add<USizeBox>(TEXT("ZoneSize"));
		PlaceSize->SetMinDesiredWidth(UMmoHudWidget::MinimapSize + 4.f);
		PlaceSize->SetContent(PlaceBack);
		Surroundings->AddChildToVerticalBox(PlaceSize);
		Cast<UVerticalBoxSlot>(PlaceSize->Slot)->SetHorizontalAlignment(HAlign_Left);
		// 소환수는 구역 이름 아래에 붙어 나와도 위의 것을 밀지 않는다.
		Surroundings->AddChildToVerticalBox(Summon)->SetPadding(FMargin(2.f, 6.f, 0.f, 0.f));
		Cast<UVerticalBoxSlot>(Summon->Slot)->SetHorizontalAlignment(HAlign_Left);

		// 위 가운데에 내 대상의 정보(이름과 레벨, 얇은 체력 바)와 그 아래 보스 체력 바. 한 상자에 쌓아, 대상 칸이 없으면(접힘) 보스 바가 그 자리를
		// 써서 알림과 피해 숫자가 보스 바를 덮지 않는다. 보이는지는 UMmoTargetViewModel이 정한다.
		UVerticalBox* TopCenter = Builder.Add<UVerticalBox>(TEXT("TopCenterColumn"));
		TopCenter->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		// 안전 영역 폭의 가운데 부분만 쓴다. 5:4에서도 양쪽 HUD와 보스 장식 사이에 여백이 남는다.
		const float Guard = Style.HudMargin + FMath::Max(Style.BarWidth, 5.f * Style.MenuIcon + 4.f * Style.Gap) + Style.Gap * 6.f;
		UMmoTouchScale* TopCenterScale = Touch(TEXT("TopCenter"), TopCenter, Style.HudTouchScale);
		UScaleBoxSlot* TopCenterSlot = CastChecked<UScaleBoxSlot>(TopCenter->Slot);
		TopCenterSlot->SetHorizontalAlignment(HAlign_Fill);
		TopCenterSlot->SetVerticalAlignment(VAlign_Top);
		UCanvasPanelSlot* Middle = Root->AddChildToCanvas(TopCenterScale);
		Middle->SetAnchors(FAnchors(0.f, 0.f, 1.f, 0.f));
		Middle->SetOffsets(FMargin(Guard, Style.Gap * 2.f, Guard, 0.f));
		Middle->SetAutoSize(true);
		// 가진 골드. 대상이나 보스의 바가 뜨면 자리를 내준다(PurseVisibility).
		UBorder* PurseBack = Builder.Add<UBorder>(TEXT("PurseBack"), true);
		PurseBack->SetVisibility(ESlateVisibility::HitTestInvisible);
		PurseBack->SetBrush(FSlateRoundedBoxBrush(FLinearColor(.006f, .007f, .009f, .62f), 16.f));
		PurseBack->SetPadding(FMargin(10.f, 2.f, 8.f, 3.f));
		UHorizontalBox* Purse = Builder.Add<UHorizontalBox>(TEXT("Purse"));
		PurseBack->SetContent(Purse);
		UImage* Coin = Builder.Add<UImage>(TEXT("PurseCoin"));
		Coin->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Icons/item_gold.item_gold")));
		Coin->SetDesiredSizeOverride(FVector2D(26.));
		Purse->AddChildToHorizontalBox(Coin)->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Gold = Builder.Text(TEXT("GoldText"), FText::GetEmpty(), Style.SmallSize + 2, true, Style.Label);
		Outline(*Gold);
		Purse->AddChildToHorizontalBox(Gold)->SetPadding(FMargin(6.f, 0.f, 6.f, 0.f));
		CastChecked<UHorizontalBoxSlot>(Gold->Slot)->SetVerticalAlignment(VAlign_Center);
		TopCenter->AddChildToVerticalBox(PurseBack)->SetHorizontalAlignment(HAlign_Center);
		CastChecked<UVerticalBoxSlot>(PurseBack->Slot)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		UVerticalBox* Target = Builder.Add<UVerticalBox>(TEXT("TargetPanel"));
		Target->SetVisibility(ESlateVisibility::Collapsed);
		TopCenter->AddChildToVerticalBox(Target)->SetHorizontalAlignment(HAlign_Center);
		const auto AddTargetBar = [&](UVerticalBox& Panel, EMmoTrim Kind)
		{
			const bool bBoss = Kind == EMmoTrim::Boss;
			UTextBlock* Title = Builder.Text(bBoss ? TEXT("BossNameText") : TEXT("TargetNameText"),
				FText::GetEmpty(), Style.BodySize, true, bBoss ? FLinearColor(1.f, .7f, .32f) : FLinearColor(1.f, .93f, .77f));
			Outline(*Title);
			if (bBoss)
			{
				UOverlay* Legend = Builder.Add<UOverlay>(TEXT("BossLegend"));
				Builder.Trim(*Legend, TEXT("BossTitleTrim"), EMmoTrim::Band);
				UOverlaySlot* Label = Legend->AddChildToOverlay(Title);
				Label->SetHorizontalAlignment(HAlign_Center);
				Label->SetVerticalAlignment(VAlign_Center);
				Panel.AddChildToVerticalBox(Legend)->SetHorizontalAlignment(HAlign_Fill);
			}
			else
			{
				Panel.AddChildToVerticalBox(Title)->SetHorizontalAlignment(HAlign_Center);
			}
			USizeBox* Hp = Bar(Builder, bBoss ? TEXT("BossHp") : TEXT("TargetHp"), Style.Hp,
				bBoss ? Style.BossBarWidth : Style.BarWidth, bBoss ? 26.f : 24.f, true, bBoss);
			Builder.Trim(*CastChecked<UOverlay>(Hp->GetContent()), bBoss ? TEXT("BossTrim") : TEXT("TargetTrim"), Kind);
			Panel.AddChildToVerticalBox(Hp)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		};
		AddTargetBar(*Target, EMmoTrim::Bar);
		// 대상이 다른 플레이어면 귓속말 버튼(41)과 파티 초대 버튼(42).
		UMmoButtonWidget* Whisper = Builder.Button(TEXT("WhisperButton"), TEXT("target.whisper"));
		Whisper->SetVisibility(ESlateVisibility::Collapsed);
		UMmoButtonWidget* PartyInvite = Builder.Button(TEXT("PartyInviteButton"), TEXT("party.invite"));
		PartyInvite->SetVisibility(ESlateVisibility::Collapsed);
		Target->AddChildToVerticalBox(Row(Builder, TEXT("TargetButtons"), { Whisper, PartyInvite }))->SetPadding(FMargin(0.0f, Style.Gap, 0.0f, 0.0f));
		Cast<UVerticalBoxSlot>(Target->GetChildAt(2)->Slot)->SetHorizontalAlignment(HAlign_Center);
		// 보스 체력 바(시야 안에 보스가 있을 때만. 43).
		UVerticalBox* Boss = Builder.Add<UVerticalBox>(TEXT("BossPanel"));
		Boss->SetVisibility(ESlateVisibility::Collapsed);
		UScaleBox* BossFit = Builder.Add<UScaleBox>(TEXT("BossFit"));
		BossFit->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		// 폭만 맞추는 방식은 슬롯 밖의 날개와 보석을 자르므로 양축의 비율을 함께 유지한다.
		BossFit->SetStretch(EStretch::ScaleToFit);
		BossFit->SetStretchDirection(EStretchDirection::DownOnly);
		UScaleBoxSlot* BossSlot = CastChecked<UScaleBoxSlot>(BossFit->SetContent(Boss));
		BossSlot->SetHorizontalAlignment(HAlign_Center);
		BossSlot->SetVerticalAlignment(VAlign_Top);
		TopCenter->AddChildToVerticalBox(BossFit)->SetPadding(FMargin(0.f, Style.Gap, 0.f, 0.f));
		AddTargetBar(*Boss, EMmoTrim::Boss);

		// 미니맵 오른쪽에 파티 버튼과 파티원 칸(42. 미니맵 아래에 쌓으면 다섯 명일 때 터치 기기의 채팅창을 덮는다. 칸마다 이름 버튼과 작은 체력 바. 파티원이 없는 칸은 UMmoPartyViewModel이 감춤).
		UVerticalBox* Party = Builder.Add<UVerticalBox>(TEXT("Party"));
		Party->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Company->AddChildToHorizontalBox(Party)->SetPadding(FMargin(Style.Gap + 4.f, 0.f, 0.f, 0.f));
		USizeBox* Seal = Sized(Builder, TEXT("PartySeal"), Style.MenuIcon, 0.f, GlyphButton(Builder, TEXT("PartyButton"), TEXT("party.button"), TEXT("menu_party")));
		AddWithGap(*Party, Seal);
		Cast<UVerticalBoxSlot>(Party->GetChildAt(0)->Slot)->SetHorizontalAlignment(HAlign_Left);
		for (int32 Index = 0; Index < UMmoHudWidget::PartySlotCount(); ++Index)
		{
			UHorizontalBox* Member = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("PartyMember%dBox"), Index));
			Member->SetVisibility(ESlateVisibility::Collapsed);
			USizeBox* MemberSize = Builder.Add<USizeBox>(*FString::Printf(TEXT("PartyMember%dSize"), Index));
			MemberSize->SetWidthOverride(Style.PartySlotWidth);
			UMmoButtonWidget* MemberButton = Builder.Button(*FString::Printf(TEXT("PartyMember%d"), Index), FText::GetEmpty());
			MemberButton->MinHeightTouch = Style.ButtonHeightCompact;
			MemberSize->SetContent(MemberButton);
			UBorder* Frame = Builder.Add<UBorder>(*FString::Printf(TEXT("PartyMember%dFrame"), Index));
			Frame->SetBrush(LineBox(Style.RoundFill, Style.Line, 2.f));
			Frame->SetPadding(FMargin(2.f));
			Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
			Frame->SetContent(Builder.Add<UImage>(*FString::Printf(TEXT("PartyMember%dFace"), Index)));
			const float FaceSize = Style.ButtonHeightCompact + Style.TagBarHeight + 2.f;
			Member->AddChildToHorizontalBox(Sized(Builder, *FString::Printf(TEXT("PartyMember%dFaceSize"), Index), FaceSize, FaceSize, Frame));
			UVerticalBox* Lines = Builder.Add<UVerticalBox>(*FString::Printf(TEXT("PartyMember%dLines"), Index));
			Member->AddChildToHorizontalBox(Lines)->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
			Lines->AddChildToVerticalBox(MemberSize);
			Lines->AddChildToVerticalBox(Bar(Builder, *FString::Printf(TEXT("PartyMember%dHp"), Index), Style.Hp, Style.PartySlotWidth, Style.TagBarHeight, false))
				->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
			AddWithGap(*Party, Member);
		}

		// 아래 가운데에 내 진행 바(시전. 진행 중일 때만 보임)와 정사각형 퀵슬롯 8칸(칸마다 버튼 위에 쿨다운 가림). 칸은 UMmoHudWidget이 이름(Slot<n>)으로 찾는다.
		UVerticalBox* Actions = Builder.Add<UVerticalBox>(TEXT("Actions"));
		Corner(*Root, Touch(TEXT("ActionsScale"), Actions, Style.HudTouchScale), ECorner::BottomCenter, FVector2D(0.0, Bottom + Style.Gap * 2.0f));
		UVerticalBox* CastPanel = Builder.Add<UVerticalBox>(TEXT("CastPanel"), true);
		CastPanel->SetVisibility(ESlateVisibility::Collapsed);
		USizeBox* CastBar = Bar(Builder, TEXT("Cast"), Style.Cast, Style.BarWidth, 26.f);
		Builder.Trim(*CastChecked<UOverlay>(CastBar->GetContent()), TEXT("CastTrim"), EMmoTrim::Bar);
		CastPanel->AddChildToVerticalBox(CastBar);
		Actions->AddChildToVerticalBox(CastPanel)->SetHorizontalAlignment(HAlign_Center);
		UHorizontalBox* Slots = Builder.Add<UHorizontalBox>(TEXT("Slots"));
		UOverlay* Belt = Builder.Add<UOverlay>(TEXT("Belt"));
		Belt->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Builder.Trim(*Belt, TEXT("BeltTrim"), EMmoTrim::Belt);
		FillFront(*Belt, Slots);
		Actions->AddChildToVerticalBox(Belt)->SetPadding(FMargin(0.f, Style.Gap * 2.f, 0.f, 0.f));
		for (int32 Index = 0; Index < UMmoHudWidget::QuickslotCount(); ++Index)
		{
			USizeBox* Size = Builder.Add<USizeBox>(*FString::Printf(TEXT("Slot%dSize"), Index));
			Size->SetWidthOverride(Style.SlotWidth);
			Size->SetHeightOverride(Style.SlotWidth);
			UOverlay* Stack = Builder.Add<UOverlay>(*FString::Printf(TEXT("Slot%dStack"), Index));
			Size->SetContent(Stack);
			UMmoButtonWidget* SlotButton = Builder.Button(*FString::Printf(TEXT("Slot%d"), Index), FText::GetEmpty());
			SocketLook(*SlotButton);
			SlotButton->MinHeightTouch = Style.SlotWidth;
			SlotButton->MinHeightPointer = Style.SlotWidth;
			UOverlaySlot* ButtonSlot = Stack->AddChildToOverlay(SlotButton);
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);
			// 마나가 모자란 스킬은 푸르게 덮는다.
			UImage* Short = Builder.Add<UImage>(*FString::Printf(TEXT("Slot%dShort"), Index));
			Short->SetBrush(FSlateRoundedBoxBrush(FLinearColor(.02f, .07f, .32f, .72f), 3.f));
			Short->SetVisibility(ESlateVisibility::Collapsed);
			FillFront(*Stack, Short);
			UMmoHudTrim* Shade = Builder.Add<UMmoHudTrim>(*FString::Printf(TEXT("Slot%dCooldown"), Index));
			Shade->Kind = EMmoTrim::Dial;
			Shade->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* ShadeSlot = Stack->AddChildToOverlay(Shade);
			ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
			ShadeSlot->SetVerticalAlignment(VAlign_Fill);
			// 쿨다운의 남은 초.
			UTextBlock* Seconds = Builder.Text(*FString::Printf(TEXT("Slot%dSeconds"), Index), FText::GetEmpty(), Style.TitleSize + 2);
			Outline(*Seconds);
			Seconds->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* SecondsSlot = Stack->AddChildToOverlay(Seconds);
			SecondsSlot->SetHorizontalAlignment(HAlign_Center);
			SecondsSlot->SetVerticalAlignment(VAlign_Center);
			Slots->AddChildToHorizontalBox(Size)->SetPadding(FMargin(Index == 0 ? 0.0f : 6.0f, 0.0f, 0.0f, 0.0f));
		}

		// 오른쪽 아래: 큰 원형 공격 버튼(터치)과 그 왼쪽 위로 원호를 그리는 자동 사냥(PC와 터치. Z, 40), 대상 고르기, 상호작용(줍기·채집·말하기의
		// 글), 강제 공격(44). PC에서는 Ctrl(누르는 동안), E, Tab, F가 같은 일을 하고 자동 사냥만 보인다.
		USizeBox* ClusterSize = Builder.Add<USizeBox>(TEXT("ActionClusterSize"));
		ClusterSize->SetWidthOverride(480.0f);
		ClusterSize->SetHeightOverride(340.0f);
		ClusterSize->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		UCanvasPanel* Cluster = Builder.Add<UCanvasPanel>(TEXT("ActionCluster"));
		Cluster->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		ClusterSize->SetContent(Cluster);
		const FVector2D AttackCenter(480.0 - Style.AttackSize * 0.5, 340.0 - Style.AttackSize * 0.5);
		const auto Around = [&AttackCenter](double Degrees)
		{
			const double Radius = 155.0;
			const double Radians = FMath::DegreesToRadians(Degrees);
			return AttackCenter + FVector2D(FMath::Cos(Radians), -FMath::Sin(Radians)) * Radius;
		};
		const FLinearColor Red(0.85f, 0.35f, 0.25f, 1.0f);
		RoundButton(Builder, *Cluster, TEXT("AttackButton"), TEXT("hud.attack"), TEXT("action_attack"), true, Style.AttackSize, AttackCenter, Red);
		RoundButton(Builder, *Cluster, TEXT("AutoButton"), TEXT("hud.auto"), TEXT("action_auto"), false, Style.RoundSize, Around(195.0), Style.Line);
		RoundButton(Builder, *Cluster, TEXT("TargetButton"), TEXT("hud.target"), TEXT("action_target"), true, Style.RoundSize, Around(150.0), Style.Line);
		RoundButton(Builder, *Cluster, TEXT("InteractButton"), TEXT("interact.none"), TEXT("action_interact"), true, Style.RoundSize, Around(115.0), Style.Line);
		RoundButton(Builder, *Cluster, TEXT("ForceButton"), TEXT("hud.forceAttack"), TEXT("action_force"), true, Style.RoundSize, Around(85.0), Red);
		Corner(*Root, Touch(TEXT("ActionClusterScale"), ClusterSize, Style.HudTouchScale), ECorner::BottomRight, FVector2D(Style.HudMargin, ChatBottom)); // 프레임 글 바로 위

		// 오른쪽 위에 메뉴 아이콘 줄(PC와 터치 기기 모두. 키 표시와 누를 수 있는지는 UMmoHudWidget이 정함), 그 아래 퀘스트 추적.
		UVerticalBox* TopRight = Builder.Add<UVerticalBox>(TEXT("TopRightColumn"));
		TopRight->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Corner(*Root, Touch(TEXT("TopRight"), TopRight, Style.WindowTouchScale), ECorner::TopRight, FVector2D(Style.HudMargin, Style.Gap * 2.0f));
		const auto MenuButton = [&](const TCHAR* Name, const TCHAR* LabelKey, const TCHAR* Icon) { return GlyphButton(Builder, Name, LabelKey, Icon); };
		// 가방 그림 위에 찬 비율. 창을 열지 않아도 정리할 때를 안다.
		UOverlay* Bag = Builder.Add<UOverlay>(TEXT("BagStack"));
		Bag->AddChildToOverlay(MenuButton(TEXT("BagButton"), TEXT("menu.bag"), TEXT("menu_bag")));
		UBorder* FillChip = Builder.Add<UBorder>(TEXT("BagFillChip"));
		FillChip->SetBrush(LineBox(FLinearColor(.006f, .007f, .009f, .92f), Style.LineDim, 7.f));
		FillChip->SetPadding(FMargin(5.f, 0.f, 5.f, 1.f));
		FillChip->SetVisibility(ESlateVisibility::HitTestInvisible);
		FillChip->SetContent(Builder.Text(TEXT("BagFillText"), FText::GetEmpty(), 12, true));
		UOverlaySlot* FillSlot = Bag->AddChildToOverlay(FillChip);
		FillSlot->SetHorizontalAlignment(HAlign_Right);
		FillSlot->SetVerticalAlignment(VAlign_Top);
		FillSlot->SetPadding(FMargin(0.f, -9.f, -9.f, 0.f)); // 그림과 키 글자를 가리지 않는 모서리
		TopRight->AddChildToVerticalBox(Row(Builder, TEXT("MenuButtons"), {
			Bag,
			MenuButton(TEXT("CharacterButton"), TEXT("menu.character"), TEXT("menu_character")),
			MenuButton(TEXT("SkillsButton"), TEXT("menu.skills"), TEXT("menu_skills")),
			MenuButton(TEXT("QuestButton"), TEXT("menu.quest"), TEXT("menu_quest")),
			MenuButton(TEXT("SettingsButton"), TEXT("menu.settings"), TEXT("menu_settings")),
		}))->SetHorizontalAlignment(HAlign_Right);
		// 받은 퀘스트의 진행(50): 이름, 할 일, 얇은 진행 줄. 누르면 목표로 걸어간다. 받은 것이 없으면 UMmoQuestViewModel이 감춘다.
		UTextBlock* QuestText = Builder.Text(TEXT("QuestText"), FText::GetEmpty(), Style.SmallSize + 2, true, Style.ChatSystem);
		QuestText->SetJustification(ETextJustify::Right);
		UButton* QuestLine = Builder.Add<UButton>(TEXT("QuestLineButton"), true);
		FButtonStyle Trail = Clear;
		Trail.SetNormal(FSlateNoResource());
		Trail.SetHovered(LineBox(FLinearColor(.03f, .03f, .034f, .7f), Style.LineDim));
		Trail.SetPressed(LineBox(FLinearColor(0.f, 0.f, 0.f, .5f), Style.LineDim));
		Trail.SetNormalPadding(FMargin(10.f, 8.f));
		Trail.SetPressedPadding(FMargin(10.f, 8.f));
		QuestLine->SetStyle(Trail);
		QuestLine->SetVisibility(ESlateVisibility::Collapsed);
		Outline(*QuestText);
		UOverlay* QuestBack = Builder.Add<UOverlay>(TEXT("QuestBack"));
		Builder.Trim(*QuestBack, TEXT("QuestTrim"), EMmoTrim::SoftRight);
		UVerticalBox* QuestWords = Builder.Add<UVerticalBox>(TEXT("QuestWords"));
		UHorizontalBox* QuestTitle = Builder.Add<UHorizontalBox>(TEXT("QuestTitle"));
		UTextBlock* QuestName = Builder.Text(TEXT("QuestNameText"), FText::GetEmpty(), Style.BodySize, true, Style.FrontGold);
		Outline(*QuestName);
		QuestTitle->AddChildToHorizontalBox(QuestName)->SetVerticalAlignment(VAlign_Center);
		UImage* QuestMark = Builder.Add<UImage>(TEXT("QuestMark"));
		QuestMark->SetBrushFromTexture(ImportIcon(TEXT("menu_quest")));
		QuestMark->SetDesiredSizeOverride(FVector2D(28.));
		QuestMark->SetColorAndOpacity(Style.FrontGold);
		QuestTitle->AddChildToHorizontalBox(QuestMark)->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
		QuestWords->AddChildToVerticalBox(QuestTitle)->SetHorizontalAlignment(HAlign_Right);
		QuestWords->AddChildToVerticalBox(QuestText)->SetHorizontalAlignment(HAlign_Right);
		UProgressBar* QuestBar = Builder.Add<UProgressBar>(TEXT("QuestBar"), true);
		FProgressBarStyle Thread;
		Thread.SetBackgroundImage(FSlateColorBrush(FLinearColor(.02f, .02f, .024f, .8f)));
		Thread.SetFillImage(FSlateColorBrush(Style.FrontGold));
		QuestBar->SetWidgetStyle(Thread);
		QuestBar->SetFillColorAndOpacity(FLinearColor::White);
		QuestWords->AddChildToVerticalBox(Sized(Builder, TEXT("QuestBarSize"), 260.f, 4.f, QuestBar))->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		CastChecked<UVerticalBoxSlot>(QuestBar->GetParent()->Slot)->SetHorizontalAlignment(HAlign_Right);
		CastChecked<UOverlaySlot>(QuestBack->AddChildToOverlay(QuestWords))->SetPadding(FMargin(60.f, 6.f, 10.f, 8.f));
		CastChecked<UOverlaySlot>(QuestWords->Slot)->SetHorizontalAlignment(HAlign_Right);
		QuestLine->SetContent(QuestBack);
		TopRight->AddChildToVerticalBox(QuestLine)->SetHorizontalAlignment(HAlign_Right);
		// 옆 창이 여기서 시작한다. 그 위로 글이 반쯤 나오지 않게 내려 둔다.
		CastChecked<UVerticalBoxSlot>(QuestLine->Slot)->SetPadding(FMargin(0.f, 28.f, 0.f, 0.f));

		return Builder.Save();
	}

	bool CreateNameTag()
	{
		// 이름과 그 아래 작은 체력 바(플레이어와 몬스터만 보임. UMmoNameTagWidget).
		FWidgetBlueprintBuilder Builder(MmoUiPaths::NameTag, UMmoNameTagWidget::StaticClass());
		UVerticalBox* Column = Builder.Add<UVerticalBox>(TEXT("Column"));
		Column->SetVisibility(ESlateVisibility::HitTestInvisible);
		Builder.SetRoot(Column);
		// 맨 위에 주변 채팅의 말풍선(41. 채팅이 올 때만 보임).
		UBorder* Bubble = Builder.Add<UBorder>(TEXT("Bubble"), true);
		Bubble->SetBrush(FSlateRoundedBoxBrush(Style.NoticeBack, Style.ButtonRadius));
		Bubble->SetPadding(FMargin(10.0f, 6.0f));
		Bubble->SetVisibility(ESlateVisibility::Collapsed);
		// 자동 줄바꿈은 크기를 스스로 정하는 캔버스 칸에서 폭을 받지 못해 낱말마다 줄을 바꾸므로, 정한 폭에서 줄을 바꾼다.
		UTextBlock* BubbleText = Builder.Text(TEXT("BubbleText"), FText::GetEmpty(), Style.SmallSize, true);
		BubbleText->SetWrapTextAt(Style.BubbleWidth);
		Bubble->SetContent(BubbleText);
		Column->AddChildToVerticalBox(Bubble)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Style.Gap * 0.5f));
		Cast<UVerticalBoxSlot>(Bubble->Slot)->SetHorizontalAlignment(HAlign_Center);
		// 기절과 감속의 아이콘. 어떤 바닥 위에서도 보이게 어두운 원판에 얹는다.
		UHorizontalBox* Status = Builder.Add<UHorizontalBox>(TEXT("Status"));
		for (const TCHAR* Kind : { TEXT("Stun"), TEXT("Slow") })
		{
			UBorder* Plate = Builder.Add<UBorder>(*FString::Printf(TEXT("%sPlate"), Kind));
			FSlateBrush Disc;
			Disc.SetResourceObject(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_RoundIron.T_RoundIron")));
			Plate->SetBrush(Disc);
			Plate->SetPadding(FMargin(3.f));
			Plate->SetVisibility(ESlateVisibility::Collapsed);
			UImage* Picture = Builder.Add<UImage>(*FString::Printf(TEXT("%sImage"), Kind), true);
			Picture->SetDesiredSizeOverride(FVector2D(38., 38.));
			Plate->SetContent(Picture);
			Status->AddChildToHorizontalBox(Plate)->SetPadding(FMargin(1.f, 0.f));
		}
		Column->AddChildToVerticalBox(Status)->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Name = Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.SmallSize, true);
		// 눈과 밝은 석재 위에서도 작은 글씨 획이 남도록 한다. 테두리 안에 들어가는 그림자는 따로 그리지 않는다.
		FSlateFontInfo Font = Name->GetFont();
		Font.OutlineSettings.OutlineSize = 2;
		Font.OutlineSettings.OutlineColor = FLinearColor(.009f, .005f, .006f, .98f);
		Name->SetFont(Font);
		Name->SetShadowOffset(FVector2D::ZeroVector);
		// NPC의 역할과 퀘스트 표시(그림은 UMmoNameTagLayer가 정한다).
		UOverlay* Mark = Builder.Add<UOverlay>(TEXT("Mark"), true);
		Mark->SetVisibility(ESlateVisibility::Collapsed);
		UImage* MarkBack = Builder.Add<UImage>(TEXT("MarkBack"));
		MarkBack->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_RoundIron.T_RoundIron")));
		FillFront(*Mark, Sized(Builder, TEXT("MarkBackSize"), 50.f, 50.f, MarkBack));
		UImage* MarkImage = Builder.Add<UImage>(TEXT("MarkImage"), true);
		UOverlaySlot* MarkSlot = Mark->AddChildToOverlay(Sized(Builder, TEXT("MarkSize"), 34.f, 34.f, MarkImage));
		MarkSlot->SetHorizontalAlignment(HAlign_Center);
		MarkSlot->SetVerticalAlignment(VAlign_Center);
		Column->AddChildToVerticalBox(Mark)->SetHorizontalAlignment(HAlign_Center);
		Cast<UVerticalBoxSlot>(Mark->Slot)->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
		Column->AddChildToVerticalBox(Name)->SetHorizontalAlignment(HAlign_Center);
		// 진행 바는 진행 중일 때만 보인다(UMmoNameTagWidget이 첫 프레임에 감춤).
		USizeBox* Progress = Bar(Builder, TEXT("Progress"), Style.Cast, Style.TagBarWidth, Style.TagBarHeight, false);
		Progress->bIsVariable = true;
		Column->AddChildToVerticalBox(Progress)->SetHorizontalAlignment(HAlign_Center);
		// 이름표 아래 가운데를 기준으로 한 번에 그리므로 이 여백은 항상 마지막에 놓는다.
		USpacer* Space = Builder.Add<USpacer>(TEXT("VitalsSpace"), true);
		Column->AddChildToVerticalBox(Space)->SetHorizontalAlignment(HAlign_Center);
		return Builder.Save();
	}

	/** 사망 화면: 어두운 바탕 아래쪽의 띠에 제목, 잃은 것, 부활 버튼. */
	bool CreateDeath()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Death), UMmoDeathWidget::StaticClass());
		UBorder* Root = Builder.Add<UBorder>(TEXT("Back"));
		Root->SetBrushColor(Style.Dim);
		Root->SetPadding(FMargin(0.f));
		Builder.SetRoot(Root);
		// 화면 가운데의 쓰러진 캐릭터를 가리지 않게 그 아래, 퀵슬롯 위에 띠를 놓는다.
		UOverlay* Band = Builder.Add<UOverlay>(TEXT("Band"));
		UBorderSlot* Place = CastChecked<UBorderSlot>(Root->SetContent(Band));
		Place->SetHorizontalAlignment(HAlign_Fill);
		Place->SetVerticalAlignment(VAlign_Bottom);
		Place->SetPadding(FMargin(0.f, 0.f, 0.f, 150.f));
		Builder.Trim(*Band, TEXT("BandTrim"), EMmoTrim::Band);
		UMmoTouchScale* Touch = Builder.Add<UMmoTouchScale>(TEXT("Touch"));
		Touch->TouchScale = Style.WindowTouchScale;
		Touch->PointerScale = Style.WindowPointerScale;
		UOverlaySlot* TouchSlot = Band->AddChildToOverlay(Touch);
		TouchSlot->SetHorizontalAlignment(HAlign_Center);
		TouchSlot->SetVerticalAlignment(VAlign_Center);
		TouchSlot->SetPadding(FMargin(0.f, Style.Section));
		UVerticalBox* Column = Builder.Add<UVerticalBox>(TEXT("Column"));
		Touch->SetContent(Sized(Builder, TEXT("ColumnSize"), 760.f, 0.f, Column));
		UMmoTextBlock* Title = Builder.KeyText(TEXT("TitleText"), TEXT("death.title"), 38, false, Style.Hp.Color);
		Title->SetJustification(ETextJustify::Center);
		AddWithGap(*Column, Title);
		// 잃은 경험치와 떨어뜨린 것(45), 부활하는 곳이 적힌 버튼. 글은 뷰모델이 채운다.
		UTextBlock* Penalty = Builder.Text(TEXT("PenaltyText"), FText::GetEmpty(), Style.BodySize, true);
		Penalty->SetJustification(ETextJustify::Center);
		Penalty->SetAutoWrapText(true);
		AddWithGap(*Column, Penalty, Style.Section);
		Column->AddChildToVerticalBox(Sized(Builder, TEXT("ReviveSize"), 340.f, 0.f, Primary(Builder.Button(TEXT("ReviveButton"), FText::GetEmpty()))))
			->SetHorizontalAlignment(HAlign_Center);
		return Builder.Save();
	}

	/** 설정 창: 왼쪽에 기기에 남기는 설정(77)과 시연 표시(30)의 줄(이름과 값을 바꾸는 것), 오른쪽에 일을 하는 버튼. */
	bool CreateSettings()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Settings), UMmoSettingsWidget::StaticClass());
		constexpr float LabelWidth = 166.f;
		constexpr float ControlWidth = 300.f;
		constexpr float ActionWidth = 240.f;
		UVerticalBox* Column = Builder.Window(LabelWidth + ControlWidth + Style.Section + ActionWidth + Style.PanelPadding * 2.f, Style.Dim);
		Header(Builder, *Column, TEXT("settings.title"), true);
		const auto Columns = TwoColumns(Builder, *Column, ActionWidth);
		UVerticalBox* const Left = Columns.Key;
		UVerticalBox* const Right = Columns.Value;
		const auto Line = [&Builder, Left, LabelWidth](const TCHAR* Name, const TCHAR* Key, UWidget* Control)
		{
			UHorizontalBox* Row = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("%sLine"), Name));
			USizeBox* Label = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sLabelSize"), Name));
			Label->SetWidthOverride(LabelWidth);
			Label->SetContent(Builder.KeyText(*FString::Printf(TEXT("%sLabel"), Name), Key, Style.BodySize, false, Style.Label));
			Row->AddChildToHorizontalBox(Label)->SetVerticalAlignment(VAlign_Center);
			UHorizontalBoxSlot* Slot = Row->AddChildToHorizontalBox(Control);
			Slot->SetSize(ESlateSizeRule::Fill);
			Slot->SetVerticalAlignment(VAlign_Center);
			AddWithGap(*Left, Row);
		};
		const auto Value = [&Builder](const TCHAR* Name, ETextJustify::Type Justify)
		{
			UTextBlock* Text = Builder.Text(*FString::Printf(TEXT("%sText"), Name), FText::GetEmpty(), Style.BodySize);
			Text->SetJustification(Justify);
			return Text;
		};
		const auto Volume = [&](const TCHAR* Name, const TCHAR* Key)
		{
			USlider* Slider = Builder.Add<USlider>(*FString::Printf(TEXT("%sSlider"), Name), true);
			FSliderStyle Look = Slider->GetWidgetStyle();
			const auto Knob = [](const FLinearColor& Fill)
			{
				FSlateRoundedBoxBrush Round(Fill, 13.f, FLinearColor(.02f, .02f, .02f), 2.f);
				Round.SetImageSize(FVector2D(26.));
				return Round;
			};
			const FSlateRoundedBoxBrush Groove(FLinearColor(.03f, .03f, .034f), 4.f, Style.LineDim, 1.5f);
			// 홈은 뒤에 깐 막대가 그린다. 슬라이더의 홈은 한 가지 색이라 얼마나 찼는지 보이지 않는다.
			Look.SetNormalBarImage(FSlateNoResource()).SetHoveredBarImage(FSlateNoResource()).SetDisabledBarImage(FSlateNoResource());
			UProgressBar* Filled = Builder.Add<UProgressBar>(*FString::Printf(TEXT("%sFill"), Name), true);
			FProgressBarStyle FilledLook = Filled->GetWidgetStyle();
			FilledLook.BackgroundImage = Groove;
			FilledLook.FillImage = FSlateRoundedBoxBrush(FLinearColor(.42f, .27f, .10f), 4.f);
			Filled->SetWidgetStyle(FilledLook);
			Filled->SetFillColorAndOpacity(FLinearColor::White);
			Filled->SetVisibility(ESlateVisibility::HitTestInvisible);
			Look.SetNormalThumbImage(Knob(Style.Label)).SetHoveredThumbImage(Knob(Style.FrontGold)).SetDisabledThumbImage(Knob(Style.LineDim));
			Look.SetBarThickness(10.f);
			Slider->SetWidgetStyle(Look);
			Slider->SetSliderBarColor(FLinearColor::White);
			Slider->SetSliderHandleColor(FLinearColor::White);
			Slider->SetStepSize(.05f);
			USizeBox* Reach = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sReach"), Name));
			Reach->SetHeightOverride(52.f);
			UOverlay* Stack = Builder.Add<UOverlay>(*FString::Printf(TEXT("%sStack"), Name));
			USizeBox* Thin = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sFillSize"), Name));
			Thin->SetHeightOverride(10.f);
			Thin->SetContent(Filled);
			UOverlaySlot* Under = Stack->AddChildToOverlay(Thin);
			Under->SetHorizontalAlignment(HAlign_Fill);
			Under->SetVerticalAlignment(VAlign_Center);
			UOverlaySlot* Over = Stack->AddChildToOverlay(Slider);
			Over->SetHorizontalAlignment(HAlign_Fill);
			Over->SetVerticalAlignment(VAlign_Fill);
			Reach->SetContent(Stack);
			USizeBox* Room = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sTextSize"), Name));
			Room->SetWidthOverride(72.f);
			Room->SetContent(Value(Name, ETextJustify::Right));
			UHorizontalBox* Control = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("%sControl"), Name));
			Control->AddChildToHorizontalBox(Reach)->SetSize(ESlateSizeRule::Fill);
			Control->AddChildToHorizontalBox(Room)->SetVerticalAlignment(VAlign_Center);
			Line(Name, Key, Control);
		};
		const auto Steps = [&](const TCHAR* Name, const TCHAR* Key)
		{
			UHorizontalBox* Control = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("%sControl"), Name));
			Control->AddChildToHorizontalBox(Builder.Button(*FString::Printf(TEXT("%sBackButton"), Name), FText::AsCultureInvariant(TEXT("\u25C0"))));
			UHorizontalBoxSlot* Middle = Control->AddChildToHorizontalBox(Value(Name, ETextJustify::Center));
			Middle->SetSize(ESlateSizeRule::Fill);
			Middle->SetVerticalAlignment(VAlign_Center);
			Control->AddChildToHorizontalBox(Builder.Button(*FString::Printf(TEXT("%sNextButton"), Name), FText::AsCultureInvariant(TEXT("\u25B6"))));
			Line(Name, Key, Control);
		};
		Volume(TEXT("EffectVolume"), TEXT("settings.effectVolume"));
		Volume(TEXT("MusicVolume"), TEXT("settings.musicVolume"));
		Steps(TEXT("Quality"), TEXT("settings.quality"));
		Steps(TEXT("Resolution"), TEXT("settings.resolution"));
		Steps(TEXT("Frame"), TEXT("settings.frameLimit"));
		Steps(TEXT("Language"), TEXT("settings.language"));
		// 켜고 끄는 칸은 작게 오른쪽에 둔다. 줄을 꽉 채운 금빛 단추는 창에서 가장 중요한 단추로 보인다.
		const auto Switch = [&](const TCHAR* Name, const TCHAR* Key)
		{
			UHorizontalBox* Control = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("%sControl"), Name));
			Control->AddChildToHorizontalBox(Builder.Add<USpacer>(*FString::Printf(TEXT("%sSpace"), Name)))->SetSize(ESlateSizeRule::Fill);
			USizeBox* Small = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sSize"), Name));
			Small->SetWidthOverride(128.f);
			Small->SetContent(Builder.Button(*FString::Printf(TEXT("%sButton"), Name), FText::GetEmpty()));
			Control->AddChildToHorizontalBox(Small);
			Line(Name, Key, Control);
		};
		Switch(TEXT("Shake"), TEXT("settings.shake"));
		Switch(TEXT("Stats"), TEXT("settings.stats"));
		AddWithGap(*Right, Builder.Button(TEXT("GuideButton"), TEXT("settings.guide")));
		AddWithGap(*Right, Builder.Button(TEXT("CharacterSelectButton"), TEXT("settings.characterSelect")));
		AddWithGap(*Right, Builder.Button(TEXT("LogOutButton"), TEXT("settings.logOut")));
		AddWithGap(*Right, Danger(Builder.Button(TEXT("QuitButton"), TEXT("settings.quit"))));
		return Builder.Save();
	}

	/** 아이템 칸(32)의 그림: 등급의 색으로 물든 칸에 아이콘(뷰모델이 그림 또는 글자를 채움), 겹친 수, 강화, 표시. 모두 칸 뷰모델에 묶인다. */
	UBorder* ItemTile(FWidgetBlueprintBuilder& Builder)
	{
		// 명암 그림에 등급의 색(뷰모델의 Grade)을 곱한다.
		UBorder* Grade = Builder.Add<UBorder>(TEXT("GradeBorder"));
		Grade->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_ItemTile.T_ItemTile")));
		Grade->SetPadding(FMargin(2.f));
		UOverlay* Stack = Builder.Add<UOverlay>(TEXT("Stack"));
		Grade->SetContent(Stack);
		const auto Mark = [&](UWidget* Widget, EHorizontalAlignment Horizontal, EVerticalAlignment Vertical)
		{
			UOverlaySlot* Place = Stack->AddChildToOverlay(Widget);
			Place->SetHorizontalAlignment(Horizontal);
			Place->SetVerticalAlignment(Vertical);
		};
		UImage* Icon = Builder.Add<UImage>(TEXT("IconImage"));
		Icon->SetVisibility(ESlateVisibility::Collapsed);
		Mark(Icon, HAlign_Fill, VAlign_Fill);
		Mark(Builder.Text(TEXT("LetterText"), FText::GetEmpty(), Style.TitleSize), HAlign_Center, VAlign_Center);
		UImage* Badge = Builder.Add<UImage>(TEXT("BadgeImage"));
		Badge->SetDesiredSizeOverride(FVector2D(Style.ItemSlot * 0.44f));
		Badge->SetVisibility(ESlateVisibility::Collapsed);
		Mark(Badge, HAlign_Left, VAlign_Bottom);
		// 표시 글은 물건 위에 떠 있으면 읽히지 않는다. 귀에 붙은 어두운 조각에 담는다.
		UBorder* Chip = Builder.Add<UBorder>(TEXT("TagChip"));
		Chip->SetBrush(LineBox(FLinearColor(.006f, .007f, .009f, .90f), FLinearColor(0.f, 0.f, 0.f, 0.f), 2.f));
		Chip->SetPadding(FMargin(4.f, 0.f, 4.f, 1.f));
		Chip->SetVisibility(ESlateVisibility::Collapsed);
		Chip->SetContent(Builder.Text(TEXT("TagText"), FText::GetEmpty(), Style.KeySize, true, Style.Positive));
		Mark(Chip, HAlign_Left, VAlign_Top);
		Mark(Builder.Text(TEXT("EnchantText"), FText::GetEmpty(), Style.SmallSize + 1, false, Style.FrontGold), HAlign_Right, VAlign_Bottom);
		Mark(Builder.Text(TEXT("CountText"), FText::GetEmpty(), Style.SmallSize), HAlign_Right, VAlign_Bottom);
		return Grade;
	}

	/** 고른 것의 금빛 테두리(PickedRim)를 맨 위에 겹친다. */
	void PickedRim(FWidgetBlueprintBuilder& Builder, UOverlay& Over)
	{
		UBorder* Rim = Builder.Add<UBorder>(TEXT("PickedRim"));
		Rim->SetBrush(LineBox(FLinearColor(1.f, .72f, .3f, .12f), Style.FrontGold, 2.5f));
		Rim->SetVisibility(ESlateVisibility::Collapsed);
		FillFront(Over, Rim);
	}

	bool CreateItemSlot()
	{
		if (!BakeItemTile())
		{
			return false;
		}
		FWidgetBlueprintBuilder Builder(MmoUiPaths::ItemSlot, UMmoItemSlotWidget::StaticClass());
		UOverlay* Over = Builder.Add<UOverlay>(TEXT("Over"));
		Builder.SetRoot(Sized(Builder, TEXT("Size"), Style.ItemSlot, Style.ItemSlot, Over));
		FillFront(*Over, ItemTile(Builder));
		PickedRim(Builder, *Over);
		return Builder.Save();
	}

	/** 목록 밖에 하나만 놓는 칸(WBP_ItemSlot)을 한 변 Side로 키워 놓는다. 맞추는 상자의 이름은 <Name>Fit이다. */
	USizeBox* BigTile(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, float Side)
	{
		UScaleBox* Grow = Builder.Add<UScaleBox>(*FString::Printf(TEXT("%sGrow"), Name));
		Grow->SetStretch(EStretch::ScaleToFit);
		Grow->SetContent(Builder.Add<UUserWidget>(Part<UMmoItemSlotWidget>(MmoUiPaths::ItemSlot), Name));
		return Sized(Builder, *FString::Printf(TEXT("%sFit"), Name), Side, Side, Grow);
	}

	/** 알림은 메뉴와 퀘스트 아래에 네 줄까지 쌓는다. 줄은 UMmoNoticeWidget이 보이고 감춘다. */
	bool CreateNotice()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Notice, UMmoNoticeWidget::StaticClass());
		USafeZone* Safe = Builder.Add<USafeZone>(TEXT("Safe"));
		Safe->SetVisibility(ESlateVisibility::HitTestInvisible);
		Builder.SetRoot(Safe);
		UVerticalBox* Lines = Builder.Add<UVerticalBox>(TEXT("LinesColumn"));
		UMmoTouchScale* LinesScale = Builder.Add<UMmoTouchScale>(TEXT("Lines"));
		LinesScale->TouchScale = Style.HudTouchScale;
		LinesScale->SetContent(Lines);
		UOverlay* Layers = Builder.Add<UOverlay>(TEXT("Layers"));
		USafeZoneSlot* LayersSlot = Cast<USafeZoneSlot>(Safe->AddChild(Layers));
		LayersSlot->SetHorizontalAlignment(HAlign_Fill);
		LayersSlot->SetVerticalAlignment(VAlign_Fill);
		{
			// 레벨 업, 보스의 출현, 지역의 이름: 대상과 보스의 막대 아래, 내 캐릭터 위의 빈 하늘.
			UMmoTouchScale* BannerScale = Builder.Add<UMmoTouchScale>(TEXT("BannerScale"));
			BannerScale->TouchScale = Style.HudTouchScale;
			UOverlay* Banner = Builder.Add<UOverlay>(TEXT("Banner"), true);
			// 대상과 보스의 바가 모두 보일 때의 아래 끝. 그것들과 같은 배율로 내려가야 터치 기기에서도 덮지 않는다.
			UVerticalBox* BannerDrop = Builder.Add<UVerticalBox>(TEXT("BannerDrop"));
			BannerDrop->AddChildToVerticalBox(Banner)->SetPadding(FMargin(0.f, 176.f, 0.f, 0.f));
			BannerScale->SetContent(BannerDrop);
			UMmoHudTrim* Trim = Builder.Add<UMmoHudTrim>(TEXT("BannerTrim"));
			Trim->Kind = EMmoTrim::Banner;
			UOverlaySlot* Plate = Banner->AddChildToOverlay(Trim);
			Plate->SetHorizontalAlignment(HAlign_Fill);
			Plate->SetVerticalAlignment(VAlign_Fill);
			UVerticalBox* Words = Builder.Add<UVerticalBox>(TEXT("BannerWords"));
			Banner->AddChildToOverlay(Words)->SetPadding(FMargin(150.f, 10.f, 150.f, 14.f));
			const auto Word = [&](const TCHAR* Name, int32 Size, int32 Spacing, const FLinearColor& Ink)
			{
				UTextBlock* Text = Builder.Text(Name, FText::GetEmpty(), Size, true, Ink);
				FSlateFontInfo Font = Text->GetFont();
				Font.LetterSpacing = Spacing;
				Font.OutlineSettings.OutlineSize = 1;
				Font.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, .8f);
				Text->SetFont(Font);
				Text->SetJustification(ETextJustify::Center);
				Words->AddChildToVerticalBox(Text)->SetHorizontalAlignment(HAlign_Center);
			};
			Word(TEXT("BannerTitle"), 40, 140, Style.Text);
			Word(TEXT("BannerDetail"), Style.BodySize, 40, FLinearColor(.86f, .84f, .78f));
			UOverlaySlot* BannerSlot = Layers->AddChildToOverlay(BannerScale);
			BannerSlot->SetHorizontalAlignment(HAlign_Center);
			BannerSlot->SetVerticalAlignment(VAlign_Top);
		}
		UOverlaySlot* LinesSlot = Layers->AddChildToOverlay(LinesScale);
		LinesSlot->SetHorizontalAlignment(HAlign_Right);
		LinesSlot->SetVerticalAlignment(VAlign_Top);
		LinesSlot->SetPadding(FMargin(0.f, 4.f * Style.Gap, Style.HudMargin, 0.f));
		for (int32 Index = 0; Index < UMmoNoticeWidget::MaxLines; ++Index)
		{
			UOverlay* Line = Builder.Add<UOverlay>(*FString::Printf(TEXT("Line%d"), Index), true);
			UMmoHudTrim* Trim = Builder.Add<UMmoHudTrim>(*FString::Printf(TEXT("Trim%d"), Index));
			Trim->Kind = EMmoTrim::Notice;
			Trim->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* Plate = Line->AddChildToOverlay(Trim);
			Plate->SetHorizontalAlignment(HAlign_Fill);
			Plate->SetVerticalAlignment(VAlign_Fill);
			UTextBlock* Label = Builder.Text(*FString::Printf(TEXT("Line%dText"), Index), FText::GetEmpty(), Style.BodySize, true);
			Label->SetMinDesiredWidth(125.f);
			Label->SetWrapTextAt(378.f);
			Label->SetJustification(ETextJustify::Right);
			// 얻은 아이템과 골드의 그림은 글 뒤(화면 끝 쪽)에 세로로 맞춘다.
			UHorizontalBox* Pair = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("Line%dPair"), Index));
			Pair->AddChildToHorizontalBox(Label)->SetVerticalAlignment(VAlign_Center);
			USizeBox* Tile = BigTile(Builder, *FString::Printf(TEXT("Line%dTile"), Index), 38.f);
			UHorizontalBoxSlot* TileSlot = Pair->AddChildToHorizontalBox(Tile);
			TileSlot->SetVerticalAlignment(VAlign_Center);
			TileSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
			UOverlaySlot* Body = Line->AddChildToOverlay(Pair);
			Body->SetPadding(FMargin(47.f, 6.f, 26.f, 6.f));
			Body->SetHorizontalAlignment(HAlign_Right);
			UVerticalBoxSlot* LineSlot = Lines->AddChildToVerticalBox(Line);
			LineSlot->SetHorizontalAlignment(HAlign_Right);
			LineSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Style.Gap * 0.5f));
		}
		return Builder.Save();
	}

	/** 칸 옆에 이름과 그 아래의 글이 붙은 줄(제작법, 재료, 상점의 물건). 칸과 같은 뷰모델과 기반 클래스를 쓴다. */
	bool CreateItemRow()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::ItemRow, UMmoItemSlotWidget::StaticClass());
		UBorder* Gap = Builder.Add<UBorder>(TEXT("RowGap"));
		Gap->SetBrush(FSlateNoResource());
		Gap->SetPadding(FMargin(0.f, 0.f, 4.f, 6.f));
		Builder.SetRoot(Sized(Builder, TEXT("Size"), 0.f, Style.ItemRow, Gap));
		UOverlay* Over = Builder.Add<UOverlay>(TEXT("Over"));
		Gap->SetContent(Over);
		UBorder* Back = Builder.Add<UBorder>(TEXT("RowBack"));
		Back->SetBrush(LineBox(FLinearColor(.008f, .0085f, .01f, .72f), FLinearColor(1.f, 1.f, 1.f, .05f), 2.f));
		Back->SetPadding(FMargin(6.f));
		FillFront(*Over, Back);
		UHorizontalBox* Line = Builder.Add<UHorizontalBox>(TEXT("RowLine"));
		Back->SetContent(Line);
		Line->AddChildToHorizontalBox(Sized(Builder, TEXT("TileSize"), Style.ItemRow - 20.f, Style.ItemRow - 20.f, ItemTile(Builder)))->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* Words = Builder.Add<UVerticalBox>(TEXT("RowWords"));
		UTextBlock* Name = Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.BodySize);
		UTextBlock* Note = Builder.Text(TEXT("NoteText"), FText::GetEmpty(), Style.SmallSize);
		Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		Note->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		Words->AddChildToVerticalBox(Name);
		Words->AddChildToVerticalBox(Note)->SetPadding(FMargin(0.f, 1.f, 0.f, 0.f));
		UHorizontalBoxSlot* WordsSlot = Line->AddChildToHorizontalBox(Words);
		WordsSlot->SetSize(ESlateSizeRule::Fill);
		WordsSlot->SetVerticalAlignment(VAlign_Center);
		WordsSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		PickedRim(Builder, *Over);
		return Builder.Save();
	}

	/** 아이템 칸을 까는 목록 위젯. 어느 창이든 같은 스크롤 손잡이를 쓴다. */
	UTileView* ItemTiles(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, UClass* EntryClass)
	{
		UTileView* Tiles = Builder.Add<UTileView>(Name, true);
		FScrollBarStyle& Bar = *FindFProperty<FStructProperty>(UListView::StaticClass(), TEXT("ScrollBarStyle"))->ContainerPtrToValuePtr<FScrollBarStyle>(Tiles);
		Bar.SetThickness(5.f)
			.SetNormalThumbImage(FSlateRoundedBoxBrush(FLinearColor(.20f, .19f, .17f), 3.f))
			.SetHoveredThumbImage(FSlateRoundedBoxBrush(Style.Label, 3.f))
			.SetDraggedThumbImage(FSlateRoundedBoxBrush(Style.Label, 3.f));
		Tiles->SetEntryWidth(Style.ItemSlot);
		Tiles->SetEntryHeight(Style.ItemSlot);
		FindFProperty<FClassProperty>(UListViewBase::StaticClass(), TEXT("EntryWidgetClass"))->SetObjectPropertyValue_InContainer(Tiles, EntryClass);
		return Tiles;
	}

	/** 글을 얹는, 창보다 한 단 어두운 자리. */
	UBorder* Slab(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, const FMargin& Padding)
	{
		UBorder* Sheet = Builder.Add<UBorder>(Name);
		Sheet->SetBrush(LineBox(FLinearColor(0.f, 0.f, 0.f, .32f), FLinearColor(1.f, 1.f, 1.f, .045f), 2.f));
		Sheet->SetPadding(Padding);
		return Sheet;
	}

	/** 판을 세로 상자에 놓고 그 안의 세로 상자를 답한다. bPicture면 왼쪽에 고른 아이템의 큰 그림(PictureImage)을 두고, bFill이면 남는 높이를 채운다. */
	UVerticalBox* SlabLines(FWidgetBlueprintBuilder& Builder, UVerticalBox& Column, const TCHAR* Name, bool bPicture = false, bool bFill = false)
	{
		UBorder* Sheet = Slab(Builder, Name, bPicture ? FMargin(12.f) : FMargin(16.f, 12.f, 16.f, 6.f));
		UVerticalBox* Lines = Builder.Add<UVerticalBox>(*FString::Printf(TEXT("%sLines"), Name));
		if (bPicture)
		{
			UHorizontalBox* Line = Builder.Add<UHorizontalBox>(TEXT("PictureLine"));
			Sheet->SetContent(Line);
			USizeBox* Size = Builder.Add<USizeBox>(TEXT("PictureSize"));
			Size->SetWidthOverride(Style.ItemSlot * 1.6f);
			Size->SetHeightOverride(Style.ItemSlot * 1.6f);
			Line->AddChildToHorizontalBox(Size)->SetVerticalAlignment(VAlign_Top);
			UBorder* Well = Builder.Add<UBorder>(TEXT("PictureWell"));
			Well->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_ItemTile.T_ItemTile")));
			Well->SetBrushColor(FLinearColor(.17f, .17f, .18f));
			Well->SetPadding(FMargin(6.f));
			Size->SetContent(Well);
			UImage* Picture = Builder.Add<UImage>(TEXT("PictureImage"));
			Picture->SetVisibility(ESlateVisibility::HitTestInvisible);
			Well->SetContent(Picture);
			UHorizontalBoxSlot* Side = Line->AddChildToHorizontalBox(Lines);
			Side->SetPadding(FMargin(14.f, 2.f, 0.f, 0.f));
			Side->SetSize(ESlateSizeRule::Fill);
		}
		else
		{
			Sheet->SetContent(Lines);
		}
		AddWithGap(Column, Sheet, Style.Section);
		CastChecked<UVerticalBoxSlot>(Sheet->Slot)->SetSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic);
		return Lines;
	}

	/** 버튼들을 Columns 열의 고른 칸에 차례로 둔다(이름은 Prefix와 번호, 라벨은 코드가 채움). */
	UUniformGridPanel* ButtonGrid(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, const TCHAR* Prefix, int32 Count, int32 Columns)
	{
		UUniformGridPanel* Grid = Builder.Add<UUniformGridPanel>(Name);
		Grid->SetSlotPadding(FMargin(Style.Gap * 0.5f));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			UUniformGridSlot* Slot = Grid->AddChildToUniformGrid(Builder.Button(*FString::Printf(TEXT("%s%d"), Prefix, Index), FText::GetEmpty()), Index / Columns, Index % Columns);
			Slot->SetHorizontalAlignment(HAlign_Fill);
			Slot->SetVerticalAlignment(VAlign_Fill);
		}
		return Grid;
	}

	/** 퀵슬롯의 자리를 고르는 줄(36): HUD의 띠와 같은 네모 칸 8개를 한 줄로. 스킬 창과 아이템 상세 창이 넣어 쓴다. */
	bool CreateQuickslotBar()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::QuickslotBar, UMmoQuickslotBarWidget::StaticClass());
		UUniformGridPanel* Grid = ButtonGrid(Builder, TEXT("Grid"), TEXT("Slot"), UMmoHudWidget::QuickslotCount(), UMmoHudWidget::QuickslotCount());
		Grid->SetSlotPadding(FMargin(2.f));
		for (UWidget* Child : Grid->GetAllChildren())
		{
			UMmoButtonWidget* Cell = CastChecked<UMmoButtonWidget>(Child);
			SocketLook(*Cell);
			Cell->MinHeightPointer = Cell->MinHeightTouch = 56.f;
		}
		Builder.SetRoot(Grid);
		return Builder.Save();
	}

	/** 스킬 창(36): 제목, 직업의 스킬 버튼(2열. 3열은 긴 이름이 칸을 넘침), 고른 스킬의 설명, 안내 글, 퀵슬롯의 줄, 비우기·닫기. */
	bool CreateSkills()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Skills), UMmoSkillsWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowWide, Style.SideDim, true);
		Header(Builder, *Column, TEXT("skills.title"), true);
		UUniformGridPanel* Skills = ButtonGrid(Builder, TEXT("SkillGrid"), TEXT("Skill"), UMmoSkillsViewModel::CellCount, 2);
		for (UWidget* Skill : Skills->GetAllChildren())
		{
			// 이름 왼쪽에 스킬 그림이 들어가는 높이.
			CastChecked<UMmoButtonWidget>(Skill)->MinHeightPointer = Style.ButtonHeightTouch;
		}
		AddWithGap(*Column, Skills, Style.Section);
		// 고른 스킬: 큰 그림, 이름, 마나와 쿨다운, 그 아래 설명.
		UVerticalBox* Lines = SlabLines(Builder, *Column, TEXT("SkillSheet"));
		UHorizontalBox* Head = Builder.Add<UHorizontalBox>(TEXT("SkillHead"));
		UBorder* Rim = Builder.Add<UBorder>(TEXT("PictureRim"));
		Rim->SetBrush(LineBox(FLinearColor(0.f, 0.f, 0.f, .6f), Style.Line));
		Rim->SetPadding(FMargin(3.f));
		Rim->SetContent(Builder.Add<UImage>(TEXT("PictureImage")));
		Head->AddChildToHorizontalBox(Sized(Builder, TEXT("PictureSize"), 92.f, 92.f, Rim));
		UVerticalBox* Words = Builder.Add<UVerticalBox>(TEXT("SkillWords"));
		Words->AddChildToVerticalBox(Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.TitleSize, true, Style.Heading));
		Words->AddChildToVerticalBox(Builder.Text(TEXT("CostText"), FText::GetEmpty(), Style.SmallSize + 1, false, FLinearColor(.42f, .68f, 1.f)))->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		UHorizontalBoxSlot* WordsSlot = Head->AddChildToHorizontalBox(Words);
		WordsSlot->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));
		WordsSlot->SetVerticalAlignment(VAlign_Center);
		AddWithGap(*Lines, Head, 10.f);
		UTextBlock* Detail = Builder.Text(TEXT("DetailText"), FText::GetEmpty(), Style.BodySize, true);
		Detail->SetAutoWrapText(true);
		AddWithGap(*Lines, Detail);
		UTextBlock* Hint = Builder.Text(TEXT("HintText"), FText::GetEmpty(), Style.SmallSize + 2, true, Style.TextDim);
		UHorizontalBox* Pick = Row(Builder, TEXT("PickRow"), { Hint, Builder.Button(TEXT("ClearButton"), TEXT("skills.clear")) });
		CastChecked<UHorizontalBoxSlot>(Hint->Slot)->SetSize(ESlateSizeRule::Fill);
		CastChecked<UHorizontalBoxSlot>(Hint->Slot)->SetVerticalAlignment(VAlign_Center);
		AddWithGap(*Column, Pick);
		Column->AddChildToVerticalBox(Builder.Add<UMmoQuickslotBarWidget>(Part<UMmoQuickslotBarWidget>(MmoUiPaths::QuickslotBar), TEXT("SlotBar"), true));
		return Builder.Save();
	}

	/** 가진 골드: 금화 그림과 금액(GoldText). */
	UBorder* GoldPlate(FWidgetBlueprintBuilder& Builder, bool bBound)
	{
		UBorder* Purse = Slab(Builder, TEXT("GoldPlate"), FMargin(12.f, 6.f));
		UHorizontalBox* Line = Builder.Add<UHorizontalBox>(TEXT("GoldLine"));
		Purse->SetContent(Line);
		UImage* Coin = Builder.Add<UImage>(TEXT("GoldCoin"));
		Coin->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Icons/item_gold.item_gold")));
		Coin->SetDesiredSizeOverride(FVector2D(30.));
		Line->AddChildToHorizontalBox(Coin)->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* Amount = Line->AddChildToHorizontalBox(Builder.Text(TEXT("GoldText"), FText::GetEmpty(), Style.BodySize, bBound, Style.Label));
		Amount->SetPadding(FMargin(Style.Gap, 0.f, 0.f, 0.f));
		Amount->SetVerticalAlignment(VAlign_Center);
		return Purse;
	}

	/** 결과의 띠(ResultBand): 원진에 올린 것을 가리지 않게 그 아래 이름의 자리(위에서 Top)에 두고, 양 끝만 옆 판 위로 녹인다. 뷰모델이 나타내고 지운다. */
	void ResultBand(FWidgetBlueprintBuilder& Builder, UOverlay& Root, float Top)
	{
		UOverlay* Band = Builder.Add<UOverlay>(TEXT("ResultBand"));
		Band->SetVisibility(ESlateVisibility::HitTestInvisible);
		Band->SetRenderOpacity(0.f);
		UOverlaySlot* Place = Root.AddChildToOverlay(Band);
		Place->SetHorizontalAlignment(HAlign_Fill);
		Place->SetVerticalAlignment(VAlign_Top);
		Place->SetPadding(FMargin(-90.f, Top, -90.f, 0.f));
		Builder.Trim(*Band, TEXT("BandTrim"), EMmoTrim::Band);
		UHorizontalBox* Line = Builder.Add<UHorizontalBox>(TEXT("BandLine"));
		UOverlaySlot* LineSlot = Band->AddChildToOverlay(Line);
		LineSlot->SetHorizontalAlignment(HAlign_Center);
		LineSlot->SetVerticalAlignment(VAlign_Center);
		LineSlot->SetPadding(FMargin(0.f, 26.f));
		UTextBlock* Text = Builder.Text(TEXT("BandText"), FText::GetEmpty(), 32);
		Outline(*Text);
		Line->AddChildToHorizontalBox(Text)->SetVerticalAlignment(VAlign_Center);
	}

	/** 원진(Name과 Trim) 위에 고른 것의 그림(PictureImage)을 올린다. */
	USizeBox* Altar(FWidgetBlueprintBuilder& Builder, float Side)
	{
		UOverlay* Stack = Builder.Add<UOverlay>(TEXT("AltarStack"));
		Builder.Trim(*Stack, TEXT("AltarTrim"), EMmoTrim::Circle);
		UImage* Picture = Builder.Add<UImage>(TEXT("PictureImage"));
		Picture->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* Place = Stack->AddChildToOverlay(Sized(Builder, TEXT("PictureSize"), Side * .46f, Side * .46f, Picture));
		Place->SetHorizontalAlignment(HAlign_Center);
		Place->SetVerticalAlignment(VAlign_Center);
		Builder.Trim(*Stack, TEXT("AltarBurst"), EMmoTrim::Burst);
		return Sized(Builder, TEXT("Altar"), Side, Side, Stack);
	}

	/** 수를 정하는 줄: − 값(ValueName) + 와 뒤에 붙는 버튼. */
	UHorizontalBox* Stepper(FWidgetBlueprintBuilder& Builder, const TCHAR* ValueName, UMmoButtonWidget* After = nullptr)
	{
		UHorizontalBox* Line = Builder.Add<UHorizontalBox>(TEXT("StepperLine"));
		const auto Knob = [&](const TCHAR* Name, const TCHAR* Sign)
		{
			UMmoButtonWidget* Button = Builder.Button(Name, FText::AsCultureInvariant(Sign));
			Button->CaptionSize = Style.TitleSize;
			Line->AddChildToHorizontalBox(Sized(Builder, *FString::Printf(TEXT("%sSize"), Name), 64.f, 0.f, Button));
		};
		Knob(TEXT("LessButton"), TEXT("\u2212"));
		UTextBlock* Value = Builder.Text(ValueName, FText::GetEmpty(), Style.TitleSize, false, Style.Heading);
		Value->SetJustification(ETextJustify::Center);
		UHorizontalBoxSlot* Middle = Line->AddChildToHorizontalBox(Value);
		Middle->SetSize(ESlateSizeRule::Fill);
		Middle->SetVerticalAlignment(VAlign_Center);
		Knob(TEXT("MoreButton"), TEXT("+"));
		if (After)
		{
			Line->AddChildToHorizontalBox(After)->SetPadding(FMargin(Style.Gap, 0.f, 0.f, 0.f));
		}
		return Line;
	}

	/** 화면을 다 덮는 배경 그림 위의 페이지(제작, 강화). 원화가 어두워 Light배 밝혀 쓴다. 글의 바탕은 판이 맡는다. */
	UOverlay* HallPage(FWidgetBlueprintBuilder& Builder, UTexture2D* Picture, const TCHAR* Name, float Light)
	{
		UOverlay* Root = Builder.Add<UOverlay>(TEXT("Root"));
		Builder.SetRoot(Root);
		UScaleBox* Cover = Builder.Add<UScaleBox>(TEXT("Cover"));
		Cover->SetStretch(EStretch::ScaleToFill);
		Cover->SetClipping(EWidgetClipping::ClipToBounds);
		UImage* Hall = Builder.Add<UImage>(TEXT("Hall"));
		Picture = Picture ? Picture : LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/Art/%s.%s"), Name, Name));
		FrontImage(*Hall, Picture, FVector2D(Picture->GetImportedSize()));
		Hall->SetColorAndOpacity(FLinearColor(Light, Light, Light));
		Cover->SetContent(Hall);
		FillFront(*Root, Cover);
		return Root;
	}

	/** 페이지의 좌우에 서는 판: 폭 Width의 어두운 자리와 그 안의 세로 상자. */
	UVerticalBox* PageSide(FWidgetBlueprintBuilder& Builder, UHorizontalBox& Body, const TCHAR* Name, float Width)
	{
		UBorder* Sheet = Slab(Builder, Name, FMargin(12.f));
		Sheet->SetBrush(LineBox(FLinearColor(.006f, .0065f, .008f, .80f), Style.LineDim, 2.f));
		UVerticalBox* Lines = Builder.Add<UVerticalBox>(*FString::Printf(TEXT("%sLines"), Name));
		Sheet->SetContent(Lines);
		Body.AddChildToHorizontalBox(Sized(Builder, *FString::Printf(TEXT("%sSize"), Name), Width, 0.f, Sheet));
		return Lines;
	}

	/** 안전 영역 안에 놓을 것들과 결과의 띠를 겹치는 상자. */
	UOverlay* PageStack(FWidgetBlueprintBuilder& Builder, UOverlay& Root)
	{
		USafeZone* Safe = Builder.Add<USafeZone>(TEXT("Safe"));
		Safe->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		FillFront(Root, Safe);
		UOverlay* Stack = Builder.Add<UOverlay>(TEXT("PageStack"));
		Stack->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		USafeZoneSlot* StackSlot = CastChecked<USafeZoneSlot>(Safe->AddChild(Stack));
		StackSlot->SetHorizontalAlignment(HAlign_Fill);
		StackSlot->SetVerticalAlignment(VAlign_Fill);
		return Stack;
	}

	/**
	 * 강화 화면(35): 제단 그림 위의 페이지. 왼쪽 판에 장비 목록, 가운데에 떠 있는 장비와 이름, "+5 › +6", 단계의 막대,
	 * 오른쪽 판에 능력치의 전후, 확률과 위험, 주문서, 목표 단계, 강화하기. 제작과 같은 틀이라 손이 익는다.
	 */
	bool CreateEnchant()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Enchant), UMmoEnchantWidget::StaticClass());
		UOverlay* Page = PageStack(Builder, *HallPage(Builder, Art.EnchantHall, TEXT("enchant_hall"), 6.f));
		UVerticalBox* Column = nullptr;
		FillFront(*Page, Builder.Framed(TEXT("Page"), 1240.f, EMmoTrim::None, HAlign_Center, VAlign_Center, 1.3f, Column));
		Header(Builder, *Column, TEXT("enchant.title"), true);
		UHorizontalBox* Body = Builder.Add<UHorizontalBox>(TEXT("Body"));
		Column->AddChildToVerticalBox(Sized(Builder, TEXT("BodySize"), 0.f, 548.f, Body));

		constexpr float SideWidth = 360.f;
		UVerticalBox* Left = PageSide(Builder, *Body, TEXT("GearSheet"), SideWidth);
		AddWithGap(*Left, Builder.KeyText(TEXT("GearTitle"), TEXT("enchant.gear"), Style.BodySize, false, Style.Label));
		Left->AddChildToVerticalBox(ItemTiles(Builder, TEXT("Targets"), Part<UMmoItemSlotWidget>(MmoUiPaths::ItemSlot)))->SetSize(ESlateSizeRule::Fill);

		UOverlay* MiddleStack = Builder.Add<UOverlay>(TEXT("MiddleStack"));
		UHorizontalBoxSlot* MiddleSlot = Body->AddChildToHorizontalBox(MiddleStack);
		MiddleSlot->SetSize(ESlateSizeRule::Fill);
		MiddleSlot->SetPadding(FMargin(Style.Section, 0.f));
		UVerticalBox* Middle = Builder.Add<UVerticalBox>(TEXT("Middle"));
		FillFront(*MiddleStack, Middle);
		Middle->AddChildToVerticalBox(Altar(Builder, 320.f))->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Name = Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.TitleSize + 3, false, Style.Heading);
		Outline(*Name);
		Middle->AddChildToVerticalBox(Name)->SetHorizontalAlignment(HAlign_Center);
		UVerticalBox* StepBox = Builder.Add<UVerticalBox>(TEXT("StepBox"));
		Middle->AddChildToVerticalBox(StepBox)->SetPadding(FMargin(24.f, 4.f, 24.f, 0.f));
		UTextBlock* Step = Builder.Text(TEXT("StepText"), FText::GetEmpty(), 46, false, Style.FrontGold);
		Outline(*Step);
		StepBox->AddChildToVerticalBox(Step)->SetHorizontalAlignment(HAlign_Center);
		UHorizontalBox* Steps = Builder.Add<UHorizontalBox>(TEXT("StepsLine"));
		for (int32 Index = 0; Index < 9; ++Index)
		{
			UImage* Segment = Builder.Add<UImage>(*FString::Printf(TEXT("Step%d"), Index));
			FSlateBrush Block = FSlateRoundedBoxBrush(FLinearColor::White, 1.f);
			Block.SetImageSize(FVector2D(9.));
			Segment->SetBrush(Block);
			UHorizontalBoxSlot* Slot = Steps->AddChildToHorizontalBox(Segment);
			Slot->SetSize(ESlateSizeRule::Fill);
			Slot->SetPadding(FMargin(3.f, 0.f));
		}
		StepBox->AddChildToVerticalBox(Steps)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));

		UVerticalBox* Right = PageSide(Builder, *Body, TEXT("WorkSheet"), SideWidth);
		UVerticalBox* Choice = Builder.Add<UVerticalBox>(TEXT("ChoiceBox"));
		Right->AddChildToVerticalBox(Choice)->SetSize(ESlateSizeRule::Fill);
		UBorder* Sheet = Slab(Builder, TEXT("StatSheet"), FMargin(16.f, 12.f));
		UHorizontalBox* Columns = Builder.Add<UHorizontalBox>(TEXT("StatColumns"));
		Sheet->SetContent(Columns);
		Columns->AddChildToHorizontalBox(Builder.Text(TEXT("StatNamesText"), FText::GetEmpty(), Style.BodySize, false, Style.TextDim))->SetSize(ESlateSizeRule::Fill);
		Columns->AddChildToHorizontalBox(Builder.Text(TEXT("StatsNowText"), FText::GetEmpty(), Style.BodySize));
		Columns->AddChildToHorizontalBox(Builder.Text(TEXT("StatsNextText"), FText::GetEmpty(), Style.BodySize, false, Style.Positive))->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
		AddWithGap(*Choice, Sheet, Style.Section);
		UTextBlock* Chance = Builder.Text(TEXT("ChanceText"), FText::GetEmpty(), Style.BodySize + 3, false, Style.FrontGold);
		Chance->SetAutoWrapText(true);
		AddWithGap(*Choice, Chance, 4.f);
		UTextBlock* Risk = Builder.Text(TEXT("RiskText"), FText::GetEmpty(), Style.SmallSize + 1, false, Style.Negative);
		Risk->SetAutoWrapText(true);
		AddWithGap(*Choice, Risk);
		Choice->AddChildToVerticalBox(Builder.Add<USpacer>(TEXT("ChoiceGap")))->SetSize(ESlateSizeRule::Fill);
		UHorizontalBox* GoalLine = Builder.Add<UHorizontalBox>(TEXT("GoalLine"));
		UHorizontalBoxSlot* GoalName = GoalLine->AddChildToHorizontalBox(Builder.KeyText(TEXT("GoalLabel"), TEXT("enchant.goal"), Style.BodySize, false, Style.Label));
		GoalName->SetVerticalAlignment(VAlign_Center);
		GoalName->SetPadding(FMargin(0.f, 0.f, Style.Section, 0.f));
		GoalLine->AddChildToHorizontalBox(Stepper(Builder, TEXT("GoalText")))->SetSize(ESlateSizeRule::Fill);
		AddWithGap(*Choice, GoalLine, Style.Section);
		// 쓸 주문서와 남은 수는 누를 버튼 바로 위에 둔다.
		UHorizontalBox* Scroll = Builder.Add<UHorizontalBox>(TEXT("ScrollBox"));
		UBorder* ScrollWell = Builder.Add<UBorder>(TEXT("ScrollWell"));
		ScrollWell->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_ItemTile.T_ItemTile")));
		ScrollWell->SetBrushColor(UMmoItemSlotViewModel::GradeFill(1));
		ScrollWell->SetPadding(FMargin(3.f));
		ScrollWell->SetContent(Builder.Add<UImage>(TEXT("ScrollImage")));
		Scroll->AddChildToHorizontalBox(Sized(Builder, TEXT("ScrollSize"), 52.f, 52.f, ScrollWell));
		UHorizontalBoxSlot* ScrollCount = Scroll->AddChildToHorizontalBox(Builder.Text(TEXT("ScrollText"), FText::GetEmpty(), Style.TitleSize));
		ScrollCount->SetVerticalAlignment(VAlign_Center);
		ScrollCount->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
		AddWithGap(*Right, Scroll);
		Right->AddChildToVerticalBox(Primary(Builder.Button(TEXT("GoButton"), FText::GetEmpty())));
		ResultBand(Builder, *MiddleStack, 296.f);
		return Builder.Save();
	}

	/** 거래와 소지품 창: 한 줄에 여섯 칸. Beside는 여섯 칸 옆에 더 두는 폭이다. */
	UVerticalBox* TradeWindow(FWidgetBlueprintBuilder& Builder, bool bSide, float Beside = 0.f)
	{
		return Builder.Window(Style.ItemSlot * 6 + Style.PanelPadding * 2 + 18.f + Beside, bSide ? Style.SideDim : Style.Dim, bSide);
	}

	/** 상점 창(37): 제목, 왼쪽에 사기 목록(한 줄 6칸)과 팔 내 인벤토리(보이는 줄만), 오른쪽에 고른 것의 이름·설명·값, 골드, 사기·팔기. */
	bool CreateShop()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Shop), UMmoShopWidget::StaticClass());
		constexpr float Beside = 320.f;
		// 물건은 이름과 값이 함께 보이는 줄로 두 열, 팔 것은 가방과 같은 칸으로 한 줄에 일곱이다.
		constexpr int32 Across = 7;
		UVerticalBox* Column = Builder.Window(Style.ItemSlot * Across + 18.f + Style.PanelPadding * 2 + Beside + Style.Section, Style.Dim, false, TEXT("host_shop"), TEXT("npc.merchant"));
		Header(Builder, *Column, TEXT("shop.title"), true);
		const auto Columns = TwoColumns(Builder, *Column, Beside);
		UVerticalBox* const Left = Columns.Key;
		UVerticalBox* const Right = Columns.Value;
		const auto Grid = [&Builder, Left](const TCHAR* Name, const TCHAR* TitleName, const TCHAR* TitleKey, int32 Rows, float Bottom)
		{
			AddWithGap(*Left, Builder.KeyText(TitleName, TitleKey, Style.SmallSize + 2, false, Style.Label));
			UTileView* Tiles = ItemTiles(Builder, Name, Part<UMmoItemSlotWidget>(MmoUiPaths::ItemSlot));
			USizeBox* Size = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sSize"), Name));
			Size->SetHeightOverride(Style.ItemSlot * Rows);
			Size->SetContent(Tiles);
			AddWithGap(*Left, Size, Bottom);
		};
		Grid(TEXT("BuyGrid"), TEXT("BuyTitle"), TEXT("shop.buy"), 5, Style.Section);
		UTileView* Goods = CastChecked<UTileView>(CastChecked<USizeBox>(Left->GetChildAt(1))->GetContent());
		Goods->SetEntryWidth((Style.ItemSlot * Across + 8.f) * .5f);
		Goods->SetEntryHeight(Style.ItemRow);
		FindFProperty<FClassProperty>(UListViewBase::StaticClass(), TEXT("EntryWidgetClass"))->SetObjectPropertyValue_InContainer(Goods, Part<UMmoItemSlotWidget>(MmoUiPaths::ItemRow));
		CastChecked<USizeBox>(Goods->GetParent())->SetHeightOverride(Style.ItemRow * 4.f);
		Grid(TEXT("SellGrid"), TEXT("SellTitle"), TEXT("shop.sell"), 4, 0.f);
		UVerticalBox* Lines = SlabLines(Builder, *Right, TEXT("InfoSheet"), false, true);
		// 고른 물건은 제작·강화와 같은 원진 가운데에 놓는다.
		UOverlay* Stand = Builder.Add<UOverlay>(TEXT("Stand"));
		Builder.Trim(*Stand, TEXT("StandTrim"), EMmoTrim::Circle);
		UOverlaySlot* TileSlot = Stand->AddChildToOverlay(Sized(Builder, TEXT("PictureSize"), 116.f, 116.f, Builder.Add<UImage>(TEXT("PictureImage"))));
		TileSlot->SetHorizontalAlignment(HAlign_Center);
		TileSlot->SetVerticalAlignment(VAlign_Center);
		Lines->AddChildToVerticalBox(Sized(Builder, TEXT("StandSize"), 250.f, 250.f, Stand))->SetHorizontalAlignment(HAlign_Center);
		CastChecked<UVerticalBoxSlot>(Lines->GetChildAt(0)->Slot)->SetPadding(FMargin(0.f, 10.f, 0.f, 16.f));
		for (UTextBlock* Text : { Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.TitleSize, true), Builder.Text(TEXT("InfoText"), FText::GetEmpty(), Style.BodySize, true) })
		{
			Text->SetAutoWrapText(true);
			Text->SetJustification(ETextJustify::Center);
			AddWithGap(*Lines, Text);
		}
		AddWithGap(*Right, GoldPlate(Builder, true));
		Right->AddChildToVerticalBox(Primary(Builder.Button(TEXT("ActButton"), FText::GetEmpty())));
		return Builder.Save();
	}

	/** 퀘스트 창(50): 제목, 이름, 설명, 조건과 진행, 보상, 지금 할 수 있는 일의 버튼 하나(목표나 NPC에게 가기, 받기, 끝내기). */
	bool CreateQuest()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Quest), UMmoQuestWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.ItemSlot * 7, Style.Dim, false, TEXT("host_quest"), TEXT("npc.questGiver"));
		Header(Builder, *Column, TEXT("quest.title"), true);
		AddWithGap(*Column, Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.TitleSize, true, Style.Heading));
		UTextBlock* Description = Builder.Text(TEXT("DescriptionText"), FText::GetEmpty(), Style.BodySize, true);
		Description->SetAutoWrapText(true);
		AddWithGap(*Column, Description, Style.Section);
		UVerticalBox* Lines = SlabLines(Builder, *Column, TEXT("GoalSheet"));
		AddWithGap(*Lines, Builder.Text(TEXT("ConditionText"), FText::GetEmpty(), Style.BodySize, true, Style.Label), 4.f);
		AddWithGap(*Lines, Bar(Builder, TEXT("Condition"), Style.Cast, Style.ItemSlot * 7 - Style.PanelPadding * 2 - 32.f, 14.f, false), Style.Section);
		UTextBlock* Reward = Builder.Text(TEXT("RewardText"), FText::GetEmpty(), Style.BodySize, true);
		Reward->SetAutoWrapText(true);
		AddWithGap(*Lines, Reward);
		AddWithGap(*Lines, Row(Builder, TEXT("RewardTiles"), { BigTile(Builder, TEXT("GoldTile"), 72.f), BigTile(Builder, TEXT("ItemTile"), 72.f) }));
		ButtonsAcross(*Column, Row(Builder, TEXT("Buttons"), {
			Primary(Builder.Button(TEXT("GoalButton"), FText::GetEmpty())), Primary(Builder.Button(TEXT("AcceptButton"), TEXT("quest.accept"))),
			Primary(Builder.Button(TEXT("CompleteButton"), TEXT("quest.complete"))) }));
		return Builder.Save();
	}

	/** 고르면 아래에 금빛 선이 켜지는 글 탭. */
	UMmoButtonWidget* TabButton(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, const TCHAR* Key)
	{
		FButtonStyle Off;
		Off.SetNormal(FSlateNoResource());
		Off.SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, .06f), 2.f));
		Off.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, .4f), 2.f));
		FButtonStyle On = Off;
		FSlateBrush Lit;
		Lit.SetResourceObject(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_TabOn.T_TabOn")));
		Lit.DrawAs = ESlateBrushDrawType::Image;
		On.SetNormal(Lit);
		On.SetHovered(Lit);
		On.SetPressed(Lit);
		UMmoButtonWidget* Button = Builder.Button(Name, Key);
		Button->SetLook(ButtonLook(TEXT("Tab"), Off, FLinearColor::White, &On));
		Button->MinHeightTouch = Style.PlaqueHeightTouch;
		return Button;
	}

	/**
	 * 제작 화면(48): 대장간 그림 위에 갈래와 조건, 왼쪽에 제작법 목록, 가운데에 원진과 만들 것(이름, 능력치, 등급의 확률, 진행),
	 * 오른쪽에 재료와 얻는 곳, 드는 골드와 시간, 수량, 만들기.
	 */
	bool CreateCraft()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Craft), UMmoCraftWidget::StaticClass());
		UOverlay* Root = HallPage(Builder, Art.CraftHall, TEXT("craft_hall"), 11.f);
		UOverlay* Page = PageStack(Builder, *Root);
		UVerticalBox* Column = nullptr;
		UScaleBox* Fit = Builder.Framed(TEXT("Page"), 1240.f, EMmoTrim::None, HAlign_Center, VAlign_Center, 1.3f, Column);
		FillFront(*Page, Fit);

		// 머리줄: 제목, 내 골드, 닫기.
		UHorizontalBox* TitleLine = Builder.Add<UHorizontalBox>(TEXT("TitleLine"));
		UHorizontalBoxSlot* TitleSlot = TitleLine->AddChildToHorizontalBox(HeadingText(Builder, TEXT("craft.title")));
		TitleSlot->SetSize(ESlateSizeRule::Fill);
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		TitleLine->AddChildToHorizontalBox(GoldPlate(Builder, false))->SetVerticalAlignment(VAlign_Center);
		Header(Builder, *Column, TitleLine, true);

		UHorizontalBox* Tabs = Builder.Add<UHorizontalBox>(TEXT("Tabs"));
		const TCHAR* const TabKeys[] = { TEXT("craft.tab.all"), TEXT("equipSlot.1"), TEXT("craft.tab.armor"), TEXT("equipSlot.6"), TEXT("craft.tab.consumable") };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(TabKeys); ++Index)
		{
			const FString Name = FString::Printf(TEXT("Tab%d"), Index);
			Tabs->AddChildToHorizontalBox(Sized(Builder, *(Name + TEXT("Size")), 136.f, 0.f, TabButton(Builder, *Name, TabKeys[Index])));
		}
		Tabs->AddChildToHorizontalBox(Builder.Add<USpacer>(TEXT("TabsGap")))->SetSize(ESlateSizeRule::Fill);
		for (const auto& [Name, Key] : { TPair<const TCHAR*, const TCHAR*>(TEXT("ReadyButton"), TEXT("craft.ready")), { TEXT("MineButton"), TEXT("craft.mine") } })
		{
			UMmoButtonWidget* Toggle = Builder.Button(Name, Key);
			Toggle->MinHeightTouch = Style.PlaqueHeightTouch;
			UHorizontalBoxSlot* Slot = Tabs->AddChildToHorizontalBox(Toggle);
			Slot->SetPadding(FMargin(Style.Gap, 0.f, 0.f, 0.f));
			Slot->SetVerticalAlignment(VAlign_Center);
		}
		AddWithGap(*Column, Tabs, 12.f);

		UHorizontalBox* Body = Builder.Add<UHorizontalBox>(TEXT("Body"));
		Column->AddChildToVerticalBox(Sized(Builder, TEXT("BodySize"), 0.f, 484.f, Body));
		UVerticalBox* Left = PageSide(Builder, *Body, TEXT("RecipeSheet"), 350.f);
		UTextBlock* Empty = Builder.Text(TEXT("EmptyText"), FText::GetEmpty(), Style.BodySize, false, Style.TextDim);
		UOverlay* ListStack = Builder.Add<UOverlay>(TEXT("ListStack"));
		Left->AddChildToVerticalBox(ListStack)->SetSize(ESlateSizeRule::Fill);
		ListStack->AddChildToOverlay(Empty);
		UTileView* Recipes = ItemTiles(Builder, TEXT("RecipeList"), Part<UMmoItemSlotWidget>(MmoUiPaths::ItemRow));
		Recipes->SetEntryWidth(320.f);
		Recipes->SetEntryHeight(Style.ItemRow);
		FillFront(*ListStack, Recipes);

		UOverlay* MiddleStack = Builder.Add<UOverlay>(TEXT("MiddleStack"));
		UHorizontalBoxSlot* MiddleSlot = Body->AddChildToHorizontalBox(MiddleStack);
		MiddleSlot->SetSize(ESlateSizeRule::Fill);
		MiddleSlot->SetPadding(FMargin(Style.Section, 0.f));
		UVerticalBox* Middle = Builder.Add<UVerticalBox>(TEXT("Middle"));
		FillFront(*MiddleStack, Middle);
		const auto Center = [&](UWidget* Widget, float Bottom)
		{
			UVerticalBoxSlot* Slot = Middle->AddChildToVerticalBox(Widget);
			Slot->SetHorizontalAlignment(HAlign_Center);
			Slot->SetPadding(FMargin(0.f, 0.f, 0.f, Bottom));
		};
		Center(Altar(Builder, 230.f), 6.f);
		Center(Builder.Text(TEXT("ResultText"), FText::GetEmpty(), Style.TitleSize + 3, false, Style.Heading), 2.f);
		Center(Builder.Text(TEXT("DetailText"), FText::GetEmpty(), Style.SmallSize, false, Style.TextDim), Style.Gap);
		UTextBlock* Stats = Builder.Text(TEXT("StatsText"), FText::GetEmpty(), Style.BodySize);
		Stats->SetJustification(ETextJustify::Center);
		Stats->SetAutoWrapText(true);
		// 가운데 맞춤은 글이 하므로 자리는 폭을 다 쓴다(좁게 재어 일찍 접히지 않게).
		Middle->AddChildToVerticalBox(Stats)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		UHorizontalBox* Grades = Builder.Add<UHorizontalBox>(TEXT("GradesLine"));
		for (int32 Index = 0; Index < 4; ++Index)
		{
			UTextBlock* Grade = Builder.Text(*FString::Printf(TEXT("Grade%d"), Index), FText::GetEmpty(), Style.SmallSize + 1, false, UMmoItemSlotViewModel::GradeColor(Index + 1));
			Grades->AddChildToHorizontalBox(Grade)->SetPadding(FMargin(9.f, 0.f));
		}
		// 영어는 등급 이름이 길어 넘치면 줄인다.
		UScaleBox* GradesFit = Builder.Add<UScaleBox>(TEXT("GradesFit"));
		GradesFit->SetStretch(EStretch::ScaleToFit);
		GradesFit->SetStretchDirection(EStretchDirection::DownOnly);
		GradesFit->SetContent(Grades);
		Middle->AddChildToVerticalBox(GradesFit)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		Middle->AddChildToVerticalBox(Builder.Add<USpacer>(TEXT("MiddleGap")))->SetSize(ESlateSizeRule::Fill);
		USizeBox* Work = Bar(Builder, TEXT("Work"), Style.Cast, 420.f, 16.f, false);
		Work->SetVisibility(ESlateVisibility::Hidden);
		Center(Work, 4.f);

		UVerticalBox* Right = PageSide(Builder, *Body, TEXT("CostSheet"), 370.f);
		AddWithGap(*Right, Builder.KeyText(TEXT("MaterialsLabel"), TEXT("craft.materials"), Style.BodySize, false, Style.Label), 6.f);
		UTileView* Materials = ItemTiles(Builder, TEXT("MaterialList"), Part<UMmoItemSlotWidget>(MmoUiPaths::ItemRow));
		Materials->SetEntryWidth(344.f);
		Materials->SetEntryHeight(Style.ItemRow);
		Materials->SetSelectionMode(ESelectionMode::None);
		Right->AddChildToVerticalBox(Materials)->SetSize(ESlateSizeRule::Fill);
		UTextBlock* Notice = Builder.Text(TEXT("NoticeText"), FText::GetEmpty(), Style.SmallSize + 1, false, Style.Negative);
		Right->AddChildToVerticalBox(Notice)->SetPadding(FMargin(2.f, 0.f, 0.f, 4.f));
		UHorizontalBox* Price = Builder.Add<UHorizontalBox>(TEXT("PriceLine"));
		UImage* Coin = Builder.Add<UImage>(TEXT("CostCoin"));
		Coin->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Icons/item_gold.item_gold")));
		Coin->SetDesiredSizeOverride(FVector2D(26.));
		Price->AddChildToHorizontalBox(Coin);
		UHorizontalBoxSlot* CostSlot = Price->AddChildToHorizontalBox(Builder.Text(TEXT("CostText"), FText::GetEmpty(), Style.BodySize));
		CostSlot->SetSize(ESlateSizeRule::Fill);
		CostSlot->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
		CostSlot->SetVerticalAlignment(VAlign_Center);
		Price->AddChildToHorizontalBox(Builder.Text(TEXT("TimeText"), FText::GetEmpty(), Style.BodySize, false, Style.TextDim))->SetVerticalAlignment(VAlign_Center);
		AddWithGap(*Right, Price);
		UMmoButtonWidget* Max = Builder.Button(TEXT("MaxButton"), TEXT("common.max"));
		Max->MinHeightTouch = Style.PlaqueHeightTouch;
		AddWithGap(*Right, Stepper(Builder, TEXT("CountText"), Max));
		Right->AddChildToVerticalBox(Primary(Builder.Button(TEXT("ActButton"), FText::GetEmpty())));
		ResultBand(Builder, *MiddleStack, 236.f);
		return Builder.Save();
	}

	/** 전체 지도(76): 제목, 왼쪽에 지도 그림(점과 구역 이름의 캔버스, 내 화살표를 겹침), 오른쪽에 범례와 안내, 닫기. */
	bool CreateMap()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Map), UMmoMapWidget::StaticClass());
		constexpr float LegendWidth = 190.f;
		UVerticalBox* Column = Builder.Window(UMmoMapWidget::MapSize + Style.Section + LegendWidth + Style.PanelPadding * 2, Style.Dim);
		// 지도는 높이가 화면에 차서 터치 배율이 듣지 않으므로 닫기 버튼만 따로 키운다.
		Header(Builder, *Column, Builder.KeyText(TEXT("Title"), TEXT("menu.map"), Style.TitleSize, false, Style.Heading), true, Style.CloseHeightTouch * Style.WindowTouchScale);
		const auto Columns = TwoColumns(Builder, *Column, LegendWidth);
		UVerticalBox* const Left = Columns.Key;
		UVerticalBox* const Right = Columns.Value;
		USizeBox* Size = Builder.Add<USizeBox>(TEXT("MapSize"));
		Size->SetWidthOverride(UMmoMapWidget::MapSize);
		Size->SetHeightOverride(UMmoMapWidget::MapSize);
		UOverlay* Stack = Builder.Add<UOverlay>(TEXT("MapStack"));
		Size->SetContent(Stack);
		UOverlaySlot* ImageSlot = Stack->AddChildToOverlay(Builder.Add<UImage>(TEXT("MapImage"), true));
		ImageSlot->SetHorizontalAlignment(HAlign_Fill);
		ImageSlot->SetVerticalAlignment(VAlign_Fill);
		UImage* Veil = Builder.Add<UImage>(TEXT("MapVeil"));
		FSlateBrush Shade;
		Shade.SetResourceObject(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_MapVeil.T_MapVeil")));
		Veil->SetBrush(Shade);
		Veil->SetVisibility(ESlateVisibility::HitTestInvisible);
		FillFront(*Stack, Veil);
		UCanvasPanel* Dots = Builder.Add<UCanvasPanel>(TEXT("MapDots"), true);
		Dots->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* DotsSlot = Stack->AddChildToOverlay(Dots);
		DotsSlot->SetHorizontalAlignment(HAlign_Fill);
		DotsSlot->SetVerticalAlignment(VAlign_Fill);
		const auto Bearing = [&Builder](const TCHAR* Name, bool bBound)
		{
			UMmoHudTrim* Arrow = Builder.Add<UMmoHudTrim>(Name, bBound);
			Arrow->Kind = EMmoTrim::Bearing;
			Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
			Arrow->SetRenderTransformPivot(FVector2D(0.5, 0.5));
			return Arrow;
		};
		UCanvasPanelSlot* ArrowSlot = Dots->AddChildToCanvas(Bearing(TEXT("SelfArrow"), true));
		ArrowSlot->SetAutoSize(true);
		ArrowSlot->SetAlignment(FVector2D(0.5, 0.5));
		Left->AddChildToVerticalBox(Size);

		// 범례: 점의 색과 뜻. 나는 화살표다.
		const auto Mark = [&Builder, Right](const TCHAR* Name, const TCHAR* Key, UWidget* Sign)
		{
			USizeBox* Box = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sSign"), Name));
			Box->SetWidthOverride(26.f);
			Box->SetContent(Sign);
			USizeBoxSlot* Center = CastChecked<USizeBoxSlot>(Sign->Slot);
			Center->SetHorizontalAlignment(HAlign_Center);
			Center->SetVerticalAlignment(VAlign_Center);
			UHorizontalBox* Line = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("%sLine"), Name));
			Line->AddChildToHorizontalBox(Box)->SetVerticalAlignment(VAlign_Center);
			UHorizontalBoxSlot* Caption = Line->AddChildToHorizontalBox(Builder.KeyText(*FString::Printf(TEXT("%sLegend"), Name), Key, Style.BodySize));
			Caption->SetPadding(FMargin(Style.Gap, 0.f, 0.f, 0.f));
			Caption->SetVerticalAlignment(VAlign_Center);
			AddWithGap(*Right, Line, Style.Gap + 2.f);
		};
		// 퀘스트 목표만 지도에서처럼 마름모다(MmoMapDrawing).
		const auto Dot = [&Builder](const TCHAR* Name, const FLinearColor& Color, bool bDiamond = false)
		{
			UImage* Sign = Builder.Add<UImage>(*FString::Printf(TEXT("%sDot"), Name));
			FSlateRoundedBoxBrush Round(Color, bDiamond ? 1.f : 7.f, FLinearColor(0.015f, 0.009f, 0.006f), 2.f);
			Round.SetImageSize(FVector2D(bDiamond ? 13. : 14.));
			Sign->SetBrush(Round);
			Sign->SetRenderTransformAngle(bDiamond ? 45.f : 0.f);
			return Sign;
		};
		Mark(TEXT("Me"), TEXT("map.me"), Bearing(TEXT("MeArrow"), false));
		Mark(TEXT("Goal"), TEXT("map.goal"), Dot(TEXT("Goal"), MmoMapDrawing::GoalColor, true));
		Mark(TEXT("Npc"), TEXT("map.npc"), Dot(TEXT("Npc"), MmoMapDrawing::NpcColor));
		Mark(TEXT("Guard"), TEXT("npc.guard"), Dot(TEXT("Guard"), MmoMapDrawing::GuardColor));
		Mark(TEXT("Member"), TEXT("party.title"), Dot(TEXT("Member"), MmoMapDrawing::MemberColor));
		Mark(TEXT("Boss"), TEXT("map.boss"), Dot(TEXT("Boss"), MmoMapDrawing::BossColor));
		UTextBlock* Hint = Builder.KeyText(TEXT("HintText"), TEXT("map.hint"), Style.SmallSize + 1, false, Style.TextDim);
		Hint->SetAutoWrapText(true);
		Right->AddChildToVerticalBox(Hint)->SetPadding(FMargin(0.f, Style.Section, 0.f, 0.f));
		return Builder.Save();
	}

	/** 창고 창(75): 제목, 안내 글, 창고 칸(왼쪽)과 내 가방 칸(오른쪽)을 나란히(보이는 줄만 만드는 목록 위젯, 한 줄 5칸), 닫기. */
	bool CreateStorage()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Storage), UMmoStorageWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.ItemSlot * 10 + Style.Gap * 6 + Style.PanelPadding * 2, Style.Dim, false, TEXT("host_storage"), TEXT("npc.keeper"));
		Header(Builder, *Column, TEXT("storage.title"), true);
		UTextBlock* Hint = Builder.KeyText(TEXT("HintText"), TEXT("storage.hint"), Style.SmallSize + 2, false, Style.TextDim);
		Hint->SetAutoWrapText(true);
		AddWithGap(*Column, Hint, Style.Section);
		const auto Side = [&](const TCHAR* Name, const TCHAR* TitleKey)
		{
			UVerticalBox* Box = Builder.Add<UVerticalBox>(*FString::Printf(TEXT("%sBox"), Name));
			AddWithGap(*Box, Builder.KeyText(*FString::Printf(TEXT("%sTitle"), Name), TitleKey, Style.SmallSize + 2, false, Style.Label));
			UTileView* Tiles = ItemTiles(Builder, Name, Part<UMmoItemSlotWidget>(MmoUiPaths::ItemSlot));
			USizeBox* Size = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sSize"), Name));
			Size->SetWidthOverride(Style.ItemSlot * 5 + Style.Gap * 2);
			Size->SetHeightOverride(Style.ItemSlot * 5);
			Size->SetContent(Tiles);
			Box->AddChildToVerticalBox(Size);
			return Box;
		};
		AddWithGap(*Column, Row(Builder, TEXT("Sides"), { Side(TEXT("StorageGrid"), TEXT("storage.title")), Side(TEXT("BagGrid"), TEXT("storage.mine")) }), Style.Section);
		return Builder.Save();
	}

	/** 인벤토리 창(32): 제목, 칸의 목록 위젯(한 줄에 6칸, 보이는 줄만 만듦), 골드, 닫기. 골드의 글은 뷰모델(UMmoInventoryViewModel)에 묶는다. */
	bool CreateInventory()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Inventory), UMmoInventoryWidget::StaticClass());
		UVerticalBox* Column = TradeWindow(Builder, true);
		Header(Builder, *Column, TEXT("inventory.title"), true);
		// 입은 장비 여섯 칸(34): 무기, 투구, 갑옷, 장갑, 신발, 장신구.
		AddWithGap(*Column, Builder.KeyText(TEXT("EquipmentTitle"), TEXT("inventory.equipment"), Style.SmallSize + 2, false, Style.Label));
		UTileView* EquipGrid = ItemTiles(Builder, TEXT("EquipGrid"), Part<UMmoItemSlotWidget>(MmoUiPaths::ItemSlot));
		USizeBox* EquipSize = Builder.Add<USizeBox>(TEXT("EquipSize"));
		EquipSize->SetHeightOverride(Style.ItemSlot);
		EquipSize->SetContent(EquipGrid);
		AddWithGap(*Column, EquipSize, Style.Section);
		UTileView* Grid = ItemTiles(Builder, TEXT("Grid"), Part<UMmoItemSlotWidget>(MmoUiPaths::ItemSlot));
		USizeBox* GridSize = Builder.Add<USizeBox>(TEXT("GridSize"));
		GridSize->SetHeightOverride(Style.ItemSlot * 5);
		GridSize->SetContent(Grid);
		AddWithGap(*Column, GridSize);
		AddWithGap(*Column, GoldPlate(Builder, false));
		return Builder.Save();
	}

	/**
	 * 아이템 상세 창(32): 이름(등급의 색), 등급·필요 레벨·직업·파는 값, 설명, 쓰기·퀵슬롯의 줄(36)·떨어뜨리기(33)·닫기.
	 * 글, 아이템에 맞지 않는 버튼의 감춤, 답을 기다리는 버튼은 뷰모델(UMmoItemDetailViewModel)의 필드에 묶는다.
	 */
	bool CreateItemDetail()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::ItemDetail), UMmoItemDetailWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowWide, Style.Dim);
		// 창의 판과 내용 사이에 등급의 색으로 물든 머리띠를 끼운다.
		UImage* Band = Builder.Add<UImage>(TEXT("GradeBand"));
		FSlateBrush Glow;
		Glow.SetResourceObject(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_GradeBand.T_GradeBand")));
		Glow.SetImageSize(FVector2D(128., 134.));
		Band->SetBrush(Glow);
		Band->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlay* Frame = CastChecked<UOverlay>(Column->GetParent()->GetParent());
		UOverlaySlot* BandSlot = CastChecked<UOverlaySlot>(Frame->InsertChildAt(2, Band));
		BandSlot->SetHorizontalAlignment(HAlign_Fill);
		BandSlot->SetVerticalAlignment(VAlign_Top);

		// 머리: 큰 칸, 이름, 등급.
		UHorizontalBox* Head = Builder.Add<UHorizontalBox>(TEXT("HeadLine"));
		Head->AddChildToHorizontalBox(BigTile(Builder, TEXT("PictureTile"), 100.f));
		UVerticalBox* Words = Builder.Add<UVerticalBox>(TEXT("HeadWords"));
		UTextBlock* Name = Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.TitleSize);
		// 긴 이름은 닫기 버튼 앞에서 줄을 바꾼다.
		Name->SetAutoWrapText(true);
		Words->AddChildToVerticalBox(Name);
		Words->AddChildToVerticalBox(Builder.Text(TEXT("KindText"), FText::GetEmpty(), Style.SmallSize + 2))->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		UHorizontalBoxSlot* WordsSlot = Head->AddChildToHorizontalBox(Words);
		WordsSlot->SetSize(ESlateSizeRule::Fill);
		WordsSlot->SetVerticalAlignment(VAlign_Center);
		WordsSlot->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
		Header(Builder, *Column, Head, true);
		CastChecked<UHorizontalBoxSlot>(CastChecked<UHorizontalBox>(Head->GetParent())->GetChildAt(1)->Slot)->SetVerticalAlignment(VAlign_Top);

		UTextBlock* Stats = Builder.Text(TEXT("StatsText"), FText::GetEmpty(), Style.BodySize + 2);
		Stats->SetLineHeightPercentage(1.2f);
		AddWithGap(*Column, Stats, 12.f);
		UTextBlock* Warn = Builder.Text(TEXT("WarnText"), FText::GetEmpty(), Style.SmallSize + 2, false, Style.Negative);
		Warn->SetAutoWrapText(true);
		AddWithGap(*Column, Warn, 12.f);
		UVerticalBox* Lines = SlabLines(Builder, *Column, TEXT("InfoSheet"));
		UTextBlock* Info = Builder.Text(TEXT("InfoText"), FText::GetEmpty(), Style.SmallSize + 2, false, Style.TextDim);
		AddWithGap(*Lines, Info);
		UTextBlock* Desc = Builder.Text(TEXT("DescText"), FText::GetEmpty(), Style.BodySize);
		Desc->SetAutoWrapText(true);
		AddWithGap(*Lines, Desc);
		UMmoTextBlock* QuickslotTitle = Builder.KeyText(TEXT("QuickslotTitle"), TEXT("detail.quickslot"), Style.SmallSize + 2, false, Style.Label);
		AddWithGap(*Column, QuickslotTitle);
		UMmoQuickslotBarWidget* SlotBar = Builder.Add<UMmoQuickslotBarWidget>(Part<UMmoQuickslotBarWidget>(MmoUiPaths::QuickslotBar), TEXT("SlotBar"), true);
		AddWithGap(*Column, SlotBar, Style.Section);
		// 할 일은 아래의 한 줄에 모은다. 맞지 않는 버튼은 뷰모델이 감추고 남은 버튼이 폭을 나눈다.
		// 입기·벗기의 라벨은 뷰모델이 정하므로 키를 두지 않는다(키가 있으면 언어가 바뀔 때 버튼이 그 문장으로 덮음).
		ButtonsAcross(*Column, Row(Builder, TEXT("Buttons"), {
			Danger(Builder.Button(TEXT("DropButton"), TEXT("detail.drop"))),
			Builder.Button(TEXT("EnchantButton"), TEXT("detail.enchant")),
			Primary(Builder.Button(TEXT("UseButton"), TEXT("detail.use"))),
			Primary(Builder.Button(TEXT("EquipButton"), FText::GetEmpty())) }));
		return Builder.Save();
	}

	/** 캐릭터 창(31): 제목, 레벨, 경험치, 능력치 넷(여러 줄 글 하나), 닫기. 글은 기반 클래스가 채운다. */
	bool CreateCharacter()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Character), UMmoCharacterWidget::StaticClass());
		constexpr float Width = 500.f;
		UVerticalBox* Column = Builder.Window(Width, Style.SideDim, true);
		Header(Builder, *Column, TEXT("character.title"), true);
		UHorizontalBox* Rank = Builder.Add<UHorizontalBox>(TEXT("RankLine"));
		Rank->AddChildToHorizontalBox(Builder.Text(TEXT("LevelText"), FText::GetEmpty(), 34, true, Style.FrontGold))->SetSize(ESlateSizeRule::Fill);
		UHorizontalBoxSlot* ExpSlot = Rank->AddChildToHorizontalBox(Builder.Text(TEXT("ExpText"), FText::GetEmpty(), Style.SmallSize + 1, true, Style.TextDim));
		ExpSlot->SetVerticalAlignment(VAlign_Bottom);
		ExpSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
		AddWithGap(*Column, Rank, 4.f);
		AddWithGap(*Column, Bar(Builder, TEXT("Exp"), Style.Exp, Width - Style.PanelPadding * 2.f, 14.f, false), Style.Section);
		// 입은 장비 여섯 줄. 가방 창과 같은 항목이고 누르면 상세를 연다.
		AddWithGap(*Column, Builder.KeyText(TEXT("EquipmentTitle"), TEXT("inventory.equipment"), Style.SmallSize + 2, false, Style.Label));
		UTileView* Worn = ItemTiles(Builder, TEXT("EquipGrid"), Part<UMmoItemSlotWidget>(MmoUiPaths::ItemRow));
		Worn->SetEntryWidth((Width - Style.PanelPadding * 2.f) * .5f - 1.f);
		Worn->SetEntryHeight(Style.ItemRow);
		AddWithGap(*Column, Sized(Builder, TEXT("EquipSize"), 0.f, Style.ItemRow * 3.f, Worn), Style.Section);
		// 능력치는 판 위에 이름은 왼쪽, 값은 오른쪽으로 맞춘다.
		UBorder* Sheet = Slab(Builder, TEXT("StatsSheet"), FMargin(18.f, 14.f));
		UOverlay* Table = Builder.Add<UOverlay>(TEXT("StatsTable"));
		Sheet->SetContent(Table);
		const auto Side = [&](const TCHAR* Name, const FLinearColor& Color, EHorizontalAlignment Align, ETextJustify::Type Justify)
		{
			UTextBlock* Block = Builder.Text(Name, FText::GetEmpty(), Style.BodySize, true, Color);
			Block->SetJustification(Justify);
			Block->SetLineHeightPercentage(1.25f);
			Table->AddChildToOverlay(Block)->SetHorizontalAlignment(Align);
		};
		Side(TEXT("StatNamesText"), Style.TextDim, HAlign_Left, ETextJustify::Left);
		Side(TEXT("StatValuesText"), Style.Text, HAlign_Right, ETextJustify::Right);
		AddWithGap(*Column, Sheet, Style.Section);
		// 가진 펫과 부르기·넣기(96). 글은 뷰모델이 채운다.
		AddWithGap(*Column, Builder.Text(TEXT("PetText"), FText::GetEmpty(), Style.BodySize, true));
		AddWithGap(*Column, Builder.Button(TEXT("PetButton"), FText::GetEmpty()), Style.Section);
		return Builder.Save();
	}

	bool CreateCharacterSelect()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::CharacterSelect), UMmoCharacterSelectWidget::StaticClass());
		UVerticalBox* Column = FrontPage(Builder, false);
		UTextBlock* Title = Builder.KeyText(TEXT("Title"), TEXT("select.title"), 40, false, Style.FrontGold);
		Title->SetJustification(ETextJustify::Center);
		AddWithGap(*Column, Title, 10.f);
		FrontRule(Builder, *Column, TEXT("CharacterRule"), 32.f);

		for (int32 Index = 0; Index < 4; ++Index)
		{
			UOverlay* RowBox = Builder.Add<UOverlay>(*FString::Printf(TEXT("Row%d"), Index));
			FillFront(*RowBox, FrontButton(Builder.Button(*FString::Printf(TEXT("Slot%dButton"), Index), FText::GetEmpty()), false, 94.f));
			UMmoFrontTrim* Badge = Builder.Add<UMmoFrontTrim>(*FString::Printf(TEXT("Badge%d"), Index));
			Badge->Kind = EMmoFrontTrim::Badge;
			Badge->SetVisibility(ESlateVisibility::HitTestInvisible);
			FillFront(*RowBox, Badge);
			AddWithGap(*Column, RowBox, 13.f);
		}
		UHorizontalBox* Actions = Builder.Add<UHorizontalBox>(TEXT("Buttons"));
		UHorizontalBoxSlot* Create = Actions->AddChildToHorizontalBox(FrontButton(Builder.Button(TEXT("CreateButton"), TEXT("select.create")), false, 86.f));
		Create->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Create->SetPadding(FMargin(0.f, 2.f, 12.f, 2.f));
		FSlateChildSize Wide(ESlateSizeRule::Fill);
		Wide.Value = 1.6f;
		Actions->AddChildToHorizontalBox(FrontButton(Builder.Button(TEXT("StartButton"), TEXT("select.start")), true, 90.f))->SetSize(Wide);
		Column->AddChildToVerticalBox(Actions)->SetPadding(FMargin(0.f, 26.f, 0.f, 0.f));
		FrontStatus(Builder, *Column);
		return Builder.Save();
	}

	/** 캐릭터 만들기: 캐릭터 목록이 있던 자리에 뜬다. 직업과 그 설명, 특성의 바, 배우는 스킬, 이름, 체험 캐릭터, 만들기. */
	bool CreateCharacterCreate()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::CharacterCreate), UMmoCharacterCreateWidget::StaticClass());
		UOverlay* Root = Builder.Add<UOverlay>(TEXT("FrontPage"));
		Builder.SetRoot(Root);
		constexpr float Width = 540.f;
		UVerticalBox* Column = FrontColumn(Builder, *Root, FVector2D(Width, 940.));
		UTextBlock* Title = Builder.KeyText(TEXT("Title"), TEXT("create.title"), 36, false, Style.FrontGold);
		Title->SetJustification(ETextJustify::Center);
		AddWithGap(*Column, Title, 6.f);
		FrontRule(Builder, *Column, TEXT("CreateRule"), 20.f);
		const auto Even = [&Builder](const TCHAR* Name, std::initializer_list<UWidget*> Buttons)
		{
			UHorizontalBox* Line = Row(Builder, Name, Buttons);
			for (UPanelSlot* Slot : Line->GetSlots())
			{
				CastChecked<UHorizontalBoxSlot>(Slot)->SetSize(ESlateSizeRule::Fill);
			}
			return Line;
		};
		// 직업의 버튼은 캐릭터 목록과 같은 문장을 위에, 이름을 아래에 둔다.
		const auto Class = [&Builder](const FString& Name, const TCHAR* LabelKey) -> UWidget*
		{
			UOverlay* Stack = Builder.Add<UOverlay>(*(Name + TEXT("Class")));
			UMmoButtonWidget* Pick = Builder.Button(*(Name + TEXT("Button")), FText::GetEmpty());
			Pick->MinHeightPointer = 132.f;
			Pick->MinHeightTouch = 132.f;
			FillFront(*Stack, Pick);
			UMmoFrontTrim* Emblem = Builder.Add<UMmoFrontTrim>(*(Name + TEXT("Emblem")));
			Emblem->Kind = EMmoFrontTrim::Emblem;
			Emblem->SetVisibility(ESlateVisibility::HitTestInvisible);
			FillFront(*Stack, Emblem);
			UTextBlock* Label = Builder.KeyText(*(Name + TEXT("ClassText")), LabelKey, Style.BodySize, false, Style.ButtonText);
			Label->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* Under = Stack->AddChildToOverlay(Label);
			Under->SetHorizontalAlignment(HAlign_Center);
			Under->SetVerticalAlignment(VAlign_Bottom);
			Under->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
			return Stack;
		};
		AddWithGap(*Column, Even(TEXT("Classes"), { Class(TEXT("Knight"), TEXT("class.knight")), Class(TEXT("Mage"), TEXT("class.mage")),
			Class(TEXT("Archer"), TEXT("class.archer")) }), Style.Section);
		// 직업마다 글의 길이가 달라도 아래 버튼이 움직이지 않게 자리를 정해 둔다.
		UTextBlock* Description = Builder.Text(TEXT("DescriptionText"), FText::GetEmpty(), Style.BodySize, false, Style.Text);
		Description->SetAutoWrapText(true);
		USizeBox* Room = Builder.Add<USizeBox>(TEXT("DescriptionSize"));
		Room->SetHeightOverride(76.f);
		Room->SetContent(Description);
		// 뒤의 회랑 무늬에 글이 묻히지 않게 어두운 판에 담는다.
		UVerticalBox* Sheet = SlabLines(Builder, *Column, TEXT("ClassSheet"));
		CastChecked<UBorder>(Sheet->GetParent())->SetBrush(LineBox(FLinearColor(.014f, .017f, .024f, .84f), Style.LineDim, 2.f));
		AddWithGap(*Sheet, Room, 6.f);
		// 세 직업을 견주는 바. 이름은 왼쪽 열에 맞춘다.
		const TCHAR* Names[UMmoCharacterCreateWidget::TraitCount] = { TEXT("create.trait.hp"), TEXT("create.trait.attack"), TEXT("create.trait.defense"), TEXT("create.trait.range") };
		constexpr float NameWidth = 100.f;
		for (int32 Index = 0; Index < UMmoCharacterCreateWidget::TraitCount; ++Index)
		{
			UHorizontalBox* Line = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("Trait%dLine"), Index));
			Line->AddChildToHorizontalBox(Sized(Builder, *FString::Printf(TEXT("Trait%dNameSize"), Index), NameWidth, 0.f,
				Builder.KeyText(*FString::Printf(TEXT("Trait%dName"), Index), Names[Index], Style.BodySize, true, Style.TextDim)));
			Line->AddChildToHorizontalBox(Bar(Builder, *FString::Printf(TEXT("Trait%d"), Index), Style.Cast, Width - NameWidth - 48.f, 14.f, false));
			CastChecked<UHorizontalBoxSlot>(Line->GetChildAt(1)->Slot)->SetVerticalAlignment(VAlign_Center);
			AddWithGap(*Sheet, Line, 7.f);
		}
		UHorizontalBox* Skills = Builder.Add<UHorizontalBox>(TEXT("Skills"));
		for (int32 Index = 0; Index < UMmoCharacterCreateWidget::SkillCount; ++Index)
		{
			UVerticalBox* Skill = Builder.Add<UVerticalBox>(*FString::Printf(TEXT("Skill%d"), Index));
			UBorder* Socket = Builder.Add<UBorder>(*FString::Printf(TEXT("Skill%dSocket"), Index));
			Socket->SetBrush(LineBox(Style.RoundFill, Style.Line, 2.f));
			Socket->SetPadding(FMargin(2.f));
			Socket->SetContent(Builder.Add<UImage>(*FString::Printf(TEXT("Skill%dIcon"), Index)));
			Skill->AddChildToVerticalBox(Sized(Builder, *FString::Printf(TEXT("Skill%dSize"), Index), 68.f, 68.f, Socket))->SetHorizontalAlignment(HAlign_Center);
			// 영어 이름은 두 줄까지 쓴다.
			UTextBlock* Label = Builder.Text(*FString::Printf(TEXT("Skill%dName"), Index), FText::GetEmpty(), Style.SmallSize, false, Style.Text);
			Label->SetJustification(ETextJustify::Center);
			Label->SetAutoWrapText(true);
			Skill->AddChildToVerticalBox(Sized(Builder, *FString::Printf(TEXT("Skill%dNameSize"), Index), 0.f, 46.f, Label))->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
			Skills->AddChildToHorizontalBox(Skill)->SetSize(ESlateSizeRule::Fill);
		}
		Sheet->AddChildToVerticalBox(Skills)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
		UEditableTextBox* NameBox = Builder.Add<UEditableTextBox>(TEXT("NameBox"), true);
		FrontField(*NameBox);
		AddWithGap(*Column, NameBox, 14.f);
		// 체험 캐릭터(94). 서버가 만들 수 있다고 알렸을 때만 보인다(뷰모델이 정함).
		AddWithGap(*Column, Builder.Button(TEXT("DemoButton"), TEXT("create.demo")), Style.Section);
		AddWithGap(*Column, Even(TEXT("Buttons"), {
			FrontButton(Builder.Button(TEXT("CancelButton"), TEXT("common.cancel")), false, 78.f), FrontButton(Builder.Button(TEXT("CreateButton"), TEXT("create.create")), true, 82.f) }));
		FrontStatus(Builder, *Column);
		return Builder.Save();
	}

	/** 조작 안내(94): 두 단으로 나눈 칸(누르는 것, 하는 일). PC의 칸과 터치의 칸을 모두 만들고 UMmoGuideWidget이 그 기기의 것만 보인다. */
	bool CreateGuide()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Guide), UMmoGuideWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(860.f, Style.Dim);
		Header(Builder, *Column, TEXT("guide.title"), true);
		const auto Sheet = [&](const TCHAR* Kind, const TArray<FMmoGuideCell>& Cells, float CapWidth, float CapHeight)
		{
			UHorizontalBox* Both = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("%sCells"), Kind));
			UVerticalBox* Side = nullptr;
			for (int32 Index = 0; Index < Cells.Num(); ++Index)
			{
				if (Index % UMmoGuideWidget::RowsPerColumn == 0)
				{
					Side = Builder.Add<UVerticalBox>(*FString::Printf(TEXT("%sSide%d"), Kind, Index));
					Both->AddChildToHorizontalBox(Side)->SetSize(ESlateSizeRule::Fill);
				}
				const FMmoGuideCell& Cell = Cells[Index];
				const auto Name = [&](const TCHAR* Part) { return FString::Printf(TEXT("%s%s%d"), Kind, Part, Index); };
				UWidget* Sign = nullptr;
				if (Cell.Picture)
				{
					UImage* Picture = Builder.Add<UImage>(*Name(TEXT("Picture")));
					FSlateBrush Brush;
					Brush.SetResourceObject(LoadObject<UTexture2D>(nullptr, Cell.Picture));
					Brush.SetImageSize(FVector2D(CapHeight));
					Picture->SetBrush(Brush);
					Sign = Picture;
				}
				else
				{
					UTextBlock* Cap = Cell.Gesture ? Builder.KeyText(*Name(TEXT("Cap")), Cell.Gesture, Style.BodySize, false, Style.FrontGold)
						: Builder.Text(*Name(TEXT("Cap")), FText::GetEmpty(), Style.BodySize, false, Style.FrontGold);
					Cap->SetJustification(ETextJustify::Center);
					UBorder* Key = Builder.Add<UBorder>(*Name(TEXT("Key")));
					Key->SetBrush(LineBox(Style.ButtonHovered, Style.Line, 5.f));
					Key->SetPadding(FMargin(8.f, 2.f));
					Key->SetVerticalAlignment(VAlign_Center);
					Key->SetContent(Cap);
					Sign = Key;
				}
				USizeBox* Size = Builder.Add<USizeBox>(*Name(TEXT("Size")));
				Size->SetWidthOverride(CapWidth);
				Size->SetHeightOverride(CapHeight);
				Size->SetContent(Sign);
				if (Cell.Picture)
				{
					CastChecked<USizeBoxSlot>(Sign->Slot)->SetHorizontalAlignment(HAlign_Center);
				}
				UHorizontalBox* Line = Builder.Add<UHorizontalBox>(*Name(TEXT("Line")));
				Line->AddChildToHorizontalBox(Size);
				UHorizontalBoxSlot* What = Line->AddChildToHorizontalBox(Builder.KeyText(*Name(TEXT("What")), Cell.Label, Style.BodySize));
				What->SetPadding(FMargin(Style.Section, 0.f, 0.f, 0.f));
				What->SetVerticalAlignment(VAlign_Center);
				AddWithGap(*Side, Line);
			}
			Column->AddChildToVerticalBox(Both);
		};
		Sheet(TEXT("Pointer"), UMmoGuideWidget::PointerCells(), 136.f, 38.f);
		Sheet(TEXT("Touch"), UMmoGuideWidget::TouchCells(), 180.f, 52.f);
		return Builder.Save();
	}

	bool CreateConfirm()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Confirm), UMmoConfirmWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowNarrow, Style.Dim);
		UTextBlock* Message = Builder.Text(TEXT("MessageText"), FText::GetEmpty(), Style.BodySize, true);
		// 자동 줄바꿈은 한 번 그린 뒤에야 높이를 알아 뜨는 첫 프레임에 글이 버튼과 겹친다. 창의 폭이 정해져 있으므로 줄바꿈할 폭을 준다.
		Message->SetWrapTextAt(Style.WindowNarrow - Style.PanelPadding * 2.f);
		AddWithGap(*Column, Message, Style.Section);
		ButtonsAcross(*Column, Row(Builder, TEXT("Buttons"), {
			Builder.Button(TEXT("NoButton"), FText::GetEmpty()), Primary(Builder.Button(TEXT("YesButton"), FText::GetEmpty())) }));
		// 두 버튼의 글은 물음마다 달라(예·아니요, 수락·거절, 닫기) 키 없이 만들고 뷰모델이 채운다.
		return Builder.Save();
	}

	/** 파티 창(42): 제목, 파티가 없을 때 초대하는 방법, 최대 인원만큼의 줄(이름, 레벨과 직업, 체력, 내보내기 버튼), 떠나기·닫기. */
	bool CreateParty()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Party), UMmoPartyWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowWide + 130.f, Style.Dim);
		Header(Builder, *Column, TEXT("party.title"), true);
		UMmoTextBlock* Empty = Builder.KeyText(TEXT("EmptyText"), TEXT("party.empty"), Style.BodySize, true);
		Empty->SetAutoWrapText(true);
		Empty->SetVisibility(ESlateVisibility::Collapsed);
		Empty->SetJustification(ETextJustify::Center);
		UImage* Sign = Builder.Add<UImage>(TEXT("EmptySign"));
		Sign->SetBrushFromTexture(ImportIcon(TEXT("menu_party")));
		Sign->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, .3f));
		USizeBox* SignSize = Sized(Builder, TEXT("EmptySignSize"), 132.f, 132.f, Sign);
		SignSize->SetVisibility(ESlateVisibility::Collapsed);
		Column->AddChildToVerticalBox(SignSize)->SetHorizontalAlignment(HAlign_Center);
		AddWithGap(*Column, Empty);
		// 버튼 이름 [파티 초대]의 가운데에서 줄이 바뀌지 않게 폭을 줄인다.
		FMargin EmptyPad = Cast<UVerticalBoxSlot>(Empty->Slot)->GetPadding();
		EmptyPad.Left = EmptyPad.Right = 48.f;
		Cast<UVerticalBoxSlot>(Empty->Slot)->SetPadding(EmptyPad);
		for (int32 Index = 0; Index < UMmoPartyWidget::MaxMembers(); ++Index)
		{
			UHorizontalBox* Line = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("Member%dRow"), Index));
			Line->SetVisibility(ESlateVisibility::Collapsed);
			UVerticalBox* Info = Builder.Add<UVerticalBox>(*FString::Printf(TEXT("Member%dInfo"), Index));
			UHorizontalBox* Top = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("Member%dTop"), Index));
			UTextBlock* Name = Builder.Text(*FString::Printf(TEXT("Member%dText"), Index), FText::GetEmpty(), Style.BodySize);
			Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
			Top->AddChildToHorizontalBox(Name)->SetSize(ESlateSizeRule::Fill);
			UHorizontalBoxSlot* DetailSlot = Top->AddChildToHorizontalBox(Builder.Text(*FString::Printf(TEXT("Member%dDetail"), Index), FText::GetEmpty(), Style.SmallSize + 1, false, Style.TextDim));
			DetailSlot->SetVerticalAlignment(VAlign_Center);
			DetailSlot->SetPadding(FMargin(Style.Gap, 0.f, 0.f, 0.f));
			AddWithGap(*Info, Top, 4.f);
			USizeBox* Hp = Bar(Builder, *FString::Printf(TEXT("Member%dHp"), Index), Style.Hp, 0.f, 20.f);
			Hp->ClearWidthOverride();
			Info->AddChildToVerticalBox(Hp);
			UHorizontalBoxSlot* InfoSlot = Line->AddChildToHorizontalBox(Info);
			InfoSlot->SetSize(ESlateSizeRule::Fill);
			InfoSlot->SetVerticalAlignment(VAlign_Center);
			UHorizontalBoxSlot* KickSlot = Line->AddChildToHorizontalBox(Danger(Builder.Button(*UMmoPartyWidget::KickName(Index), TEXT("party.kick"))));
			KickSlot->SetPadding(FMargin(Style.Section, 0.f, 0.f, 0.f));
			KickSlot->SetVerticalAlignment(VAlign_Center);
			AddWithGap(*Column, Line, Style.Section);
		}
		Column->AddChildToVerticalBox(Builder.Add<USizeBox>(TEXT("Spacer")))->SetPadding(FMargin(0.0f, Style.Section * 0.5f, 0.0f, 0.0f));
		Column->AddChildToVerticalBox(Sized(Builder, TEXT("LeaveSize"), 180.f, 0.f, Danger(Builder.Button(TEXT("LeaveButton"), TEXT("party.leave")))))->SetHorizontalAlignment(HAlign_Right);
		return Builder.Save();
	}

	/** 수량 입력: 제목, 직접 쓰는 수와 최대, 합계 값(사고팔 때), −10·−1·+1·+10·최대, 취소·확인. */
	bool CreateQuantity()
	{
		FWidgetBlueprintBuilder Builder(*MmoUiPaths::Screen(MmoScreen::EScreen::Quantity), UMmoQuantityWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowWide, Style.Dim);
		AddWithGap(*Column, Builder.Text(TEXT("TitleText"), FText::GetEmpty(), Style.TitleSize, true), Style.Section);
		UEditableTextBox* Value = Builder.Add<UEditableTextBox>(TEXT("ValueBox"), true);
		FEditableTextBoxStyle Look = Value->GetWidgetStyle();
		FSlateFontInfo Font = Look.TextStyle.Font;
		Font.Size = Style.ValueSize - 4;
		Look.SetFont(Font);
		Value->SetWidgetStyle(Look);
		Value->SetJustification(ETextJustify::Center);
		Value->SetSelectAllTextWhenFocused(true);
		Value->KeyboardType = EVirtualKeyboardType::Number;
		USizeBox* ValueSize = Builder.Add<USizeBox>(TEXT("ValueSize"));
		ValueSize->SetWidthOverride(150.f);
		ValueSize->SetContent(Value);
		UHorizontalBox* Amount = Row(Builder, TEXT("Amount"), { ValueSize, Builder.Text(TEXT("MaxText"), FText::GetEmpty(), Style.TitleSize, false, Style.TextDim) });
		CastChecked<UHorizontalBoxSlot>(Amount->GetChildAt(1)->Slot)->SetVerticalAlignment(VAlign_Center);
		AddWithGap(*Column, Amount);
		Cast<UVerticalBoxSlot>(Amount->Slot)->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Total = Builder.Text(TEXT("TotalText"), FText::GetEmpty(), Style.BodySize + 2, false, Style.Label);
		Total->SetVisibility(ESlateVisibility::Collapsed);
		AddWithGap(*Column, Total);
		Cast<UVerticalBoxSlot>(Total->Slot)->SetHorizontalAlignment(HAlign_Center);
		UHorizontalBox* Steps = Row(Builder, TEXT("Steps"), {
			Builder.Button(TEXT("MinusTenButton"), FText::AsCultureInvariant(TEXT("−10"))), Builder.Button(TEXT("MinusOneButton"), FText::AsCultureInvariant(TEXT("−1"))),
			Builder.Button(TEXT("PlusOneButton"), FText::AsCultureInvariant(TEXT("+1"))), Builder.Button(TEXT("PlusTenButton"), FText::AsCultureInvariant(TEXT("+10"))),
			Builder.Button(TEXT("MaxButton"), TEXT("common.max")) });
		ButtonsAcross(*Column, Steps);
		Cast<UVerticalBoxSlot>(Steps->Slot)->SetPadding(FMargin(0.f, 0.f, 0.f, Style.Section));
		ButtonsAcross(*Column, Row(Builder, TEXT("Buttons"), {
			Builder.Button(TEXT("CancelButton"), TEXT("common.cancel")), Primary(Builder.Button(TEXT("OkButton"), TEXT("common.ok"))) }));
		return Builder.Save();
	}
}

UMmoCreateWidgetsCommandlet::UMmoCreateWidgetsCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

namespace
{
	/** mmo/art/icons/<Name>.png를 /Game/UI/Icons/<Name>으로 가져온다(UI용, 메뉴·행동·스킬·물약에 밉맵 사용). */

	/**
	 * 아이콘 표(73): Codex image_gen으로 만든 mmo/art/icons/의 그림(100. 프롬프트와 후처리는 mmo/art/icons/source/, 출처는 docs/art.md).
	 * 스킬(skill_<id>), 효과(effect_<id>), 장비의 종(family_<종>. 등급 1–4는 같은 그림이고 칸의 등급 색이 가름)은 파일 이름에서 번호를 읽고,
	 * 소모품과 재료(item_<이름>)는 아래의 줄로 아이템 id를 잇는다. 메뉴의 그림(menu_<이름>)은 HUD가 버튼에 정한다.
	 */
	bool CreateIcons()
	{
		const FString PackageName = FPackageName::ObjectPathToPackageName(FString(UMmoIcons::Path));
		const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
		IFileManager::Get().Delete(*Filename, false, true, true);
		UPackage* Package = CreatePackage(*PackageName);
		UMmoIcons* Icons = NewObject<UMmoIcons>(Package, *FPackageName::GetShortName(PackageName), RF_Public | RF_Standalone);
		TArray<TPair<int32, FString>> Items = {
			{ 2001, TEXT("item_potion_hp") }, { 2002, TEXT("item_potion_hp_greater") }, { 2003, TEXT("item_potion_mp") }, { 2004, TEXT("item_potion_mp_greater") },
			{ 2005, TEXT("item_scroll_recall") }, { 2006, TEXT("item_scroll_enchant") }, { 2301, TEXT("item_pet_cat_bell") }, { 2302, TEXT("item_pet_owl_feather") },
			{ 4001, TEXT("item_gold") },
			{ 3101, TEXT("item_jelly") }, { 3102, TEXT("item_mushroom_cap") }, { 3103, TEXT("item_boar_tusk") }, { 3104, TEXT("item_goblin_earring") },
			{ 3105, TEXT("item_wolf_pelt") }, { 3106, TEXT("item_broken_arrow") }, { 3107, TEXT("item_orc_tooth") }, { 3108, TEXT("item_old_bone") },
			{ 3109, TEXT("item_troll_blood") },
			{ 3201, TEXT("item_pine_log") }, { 3202, TEXT("item_copper_ore") }, { 3203, TEXT("item_mugwort") }, { 3204, TEXT("item_oak_log") },
			{ 3205, TEXT("item_iron_ore") }, { 3206, TEXT("item_ginseng") },
		};
		// 스킬북은 직업마다 한 그림이다(기사 2102–2106, 마법사 2202–2206, 엘프 궁수 2402–2406).
		for (const int32 Book : { 2102, 2103, 2104, 2105, 2106 })
		{
			Items.Add({ Book, TEXT("item_skillbook_knight") });
			Items.Add({ Book + 100, TEXT("item_skillbook_mage") });
			Items.Add({ Book + 300, TEXT("item_skillbook_archer") });
		}
		TArray<TPair<int32, FString>> Skills;
		// 냉기의 감속(5)은 다른 감속(2)과 같은 그림이다.
		TArray<TPair<int32, FString>> Effects = { { 5, TEXT("effect_2") } };
		TArray<TPair<int32, FString>> Npcs, Classes;
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(FPaths::ProjectDir() / TEXT("../art/icons/*.png")), true, false);
		for (const FString& File : Files)
		{
			const FString Name = FPaths::GetBaseFilename(File);
			const auto Number = [&Name](const TCHAR* Prefix) { return Name.StartsWith(Prefix) ? FCString::Atoi(*Name.RightChop(FCString::Strlen(Prefix))) : 0; };
			if (const int32 Family = Number(TEXT("family_")))
			{
				for (int32 Grade = 1; Grade <= 4; ++Grade)
				{
					Items.Add({ 1000 + Family * 10 + Grade, Name });
				}
			}
			else if (const int32 Skill = Number(TEXT("skill_")))
			{
				Skills.Add({ Skill, Name });
			}
			else if (const int32 Effect = Number(TEXT("effect_")))
			{
				Effects.Add({ Effect, Name });
			}
			else if (const int32 Npc = Number(TEXT("npc_")))
			{
				Npcs.Add({ Npc, Name });
			}
			else if (const int32 Class = Number(TEXT("class_")))
			{
				Classes.Add({ Class, Name });
			}
		}
		UE_LOG(LogMmoCreateWidgets, Display, TEXT("Icons: %d items, %d skills, %d effects."), Items.Num(), Skills.Num(), Effects.Num());
		TMap<FString, UTexture2D*> Imported;
		for (const auto& [Kind, Rows] : { TPair<EMmoIconKind, const TArray<TPair<int32, FString>>*>{ EMmoIconKind::Item, &Items },
				{ EMmoIconKind::Skill, &Skills }, { EMmoIconKind::Effect, &Effects }, { EMmoIconKind::Npc, &Npcs }, { EMmoIconKind::Class, &Classes } })
		{
			for (const auto& [Id, Name] : *Rows)
			{
				UTexture2D*& Texture = Imported.FindOrAdd(Name);
				if (!Texture && !(Texture = ImportIcon(Name)))
				{
					return false;
				}
				Icons->Rows.Add({ Kind, Id, Texture });
			}
		}
		FAssetRegistryModule::AssetCreated(Icons);
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		if (!UPackage::SavePackage(Package, Icons, *Filename, Args))
		{
			UE_LOG(LogMmoCreateWidgets, Error, TEXT("Could not save %s."), *Filename);
			return false;
		}
		return true;
	}
}

namespace
{
	/** 만드는 차례의 한 줄: 위젯 블루프린트 하나를 만들거나 그림을 들여온다. */
	struct FStep
	{
		const TCHAR* Name;
		bool (*Make)();
		/** 이 줄만 골라 다시 만드는 옵션들(빈칸으로 나눔). "Front"면 -FrontOnly다. */
		const TCHAR* Groups;
		/** 먼저 있어야 하는 부품(WBP_<이름>). 이번 실행의 앞 줄이 만들었거나 디스크에 있어야 한다. */
		const TCHAR* Needs;
		/** 묶음 옵션으로만 돈다(옵션 없이 돌릴 때는 Art가 같은 그림을 들여온다). */
		bool bGroupOnly = false;
	};

	/**
	 * 만드는 차례. 옵션 없이 돌리면 위에서 아래로 모두 만들고, -<묶음>Only를 주면 그 묶음의 줄만 만든다. 화면을 더하면 여기 한 줄을 더한다.
	 * 부품은 그것을 담는 화면보다 위에 적는다.
	 */
	const FStep Steps[] = {
		{ TEXT("Art"), [] { return Art.Import(); }, TEXT("Hud Windows"), TEXT("") },
		{ TEXT("FrontArt"), [] { return Art.ImportFront(); }, TEXT("Front"), TEXT(""), true },
		{ TEXT("LoadingArt"), &FMmoArt::ImportLoading, TEXT("Loading"), TEXT(""), true },
		{ TEXT("GalleryArt"), [] { return FMmoArt::BuildGallery(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/select_gallery.select_gallery"))); },
			TEXT("Gallery"), TEXT(""), true },
		{ TEXT("Plates"), &BakePlates, TEXT("Plates"), TEXT("") },
		{ TEXT("Gauges"), &BakeGauges, TEXT("Gauges"), TEXT("") },
		{ TEXT("Rounds"), &BakeRounds, TEXT("Hud Joystick"), TEXT("") },
		{ TEXT("MapVeil"), &BakeMapVeil, TEXT("Map"), TEXT("") },
		// 캐릭터 선택의 배치만 다시 만들 때: 그림을 다시 들여오지 않고 저장된 것을 쓴다.
		{ TEXT("SelectionArt"), []
			{
				Art.Gallery = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/select_gallery.select_gallery"));
				return Art.Gallery != nullptr;
			}, TEXT("Selection"), TEXT(""), true },
		{ TEXT("Button"), &CreateButton, TEXT(""), TEXT("") },
		// 구운 금속 판을 쓰는 버튼 양식 셋만 다시 저장한다. 화면은 양식을 경로로 참조하므로 다시 만들지 않는다.
		{ TEXT("ButtonStyles"), []
			{
				UMmoButtonWidget* Sample = NewObject<UMmoButtonWidget>(GetTransientPackage(), Part<UMmoButtonWidget>(MmoUiPaths::Button));
				return CommonButtonLook() && Primary(Sample) && Danger(Sample);
			}, TEXT("Plates"), TEXT("Button"), true },
		{ TEXT("Joystick"), &CreateJoystick, TEXT(""), TEXT("") },
		{ TEXT("ItemSlot"), &CreateItemSlot, TEXT("Item Slot"), TEXT("") },
		{ TEXT("ItemRow"), &CreateItemRow, TEXT("Craft"), TEXT("") },
		{ TEXT("QuickslotBar"), &CreateQuickslotBar, TEXT("Windows"), TEXT("Button") },
		{ TEXT("Chat"), &CreateChat, TEXT("Windows"), TEXT("Button") },
		{ TEXT("Login"), &CreateLogin, TEXT("Front"), TEXT("Button") },
		{ TEXT("CharacterSelect"), &CreateCharacterSelect, TEXT("Front Selection"), TEXT("Button") },
		{ TEXT("CharacterCreate"), &CreateCharacterCreate, TEXT("Classes Menu"), TEXT("Button") },
		{ TEXT("Hud"), &CreateHud, TEXT("Hud Windows"), TEXT("Button Joystick Chat") },
		{ TEXT("Notice"), &CreateNotice, TEXT("Notice"), TEXT("") },
		{ TEXT("NameTag"), &CreateNameTag, TEXT("NameTag"), TEXT("") },
		{ TEXT("Settings"), &CreateSettings, TEXT("Menu Settings"), TEXT("Button") },
		{ TEXT("Character"), &CreateCharacter, TEXT("Windows Character"), TEXT("Button ItemSlot") },
		{ TEXT("Inventory"), &CreateInventory, TEXT("Item Trade"), TEXT("Button ItemSlot") },
		{ TEXT("Enchant"), &CreateEnchant, TEXT("Windows Craft"), TEXT("Button ItemSlot") },
		{ TEXT("Skills"), &CreateSkills, TEXT("Windows Skills"), TEXT("Button QuickslotBar") },
		{ TEXT("Shop"), &CreateShop, TEXT("Windows Trade"), TEXT("Button ItemSlot ItemRow") },
		{ TEXT("Craft"), &CreateCraft, TEXT("Windows Craft"), TEXT("Button ItemRow") },
		{ TEXT("Quest"), &CreateQuest, TEXT("Windows"), TEXT("Button ItemSlot") },
		{ TEXT("Storage"), &CreateStorage, TEXT("Windows"), TEXT("Button ItemSlot") },
		{ TEXT("Map"), &CreateMap, TEXT("Map"), TEXT("Button") },
		{ TEXT("Party"), &CreateParty, TEXT("Windows"), TEXT("Button") },
		{ TEXT("ItemDetail"), &CreateItemDetail, TEXT("Item Windows"), TEXT("Button QuickslotBar ItemSlot") },
		{ TEXT("Confirm"), &CreateConfirm, TEXT("Menu"), TEXT("Button") },
		{ TEXT("Quantity"), &CreateQuantity, TEXT("Menu"), TEXT("Button") },
		{ TEXT("Guide"), &CreateGuide, TEXT("Menu"), TEXT("Button") },
		{ TEXT("Death"), &CreateDeath, TEXT("Menu"), TEXT("Button") },
		{ TEXT("Icons"), &CreateIcons, TEXT("Classes"), TEXT("") },
	};

	bool Run(const FStep& Step)
	{
		TArray<FString> Needs;
		FString(Step.Needs).ParseIntoArray(Needs, TEXT(" "));
		for (const FString& Need : Needs)
		{
			if (!Part<UUserWidget>(*(TEXT("/Game/UI/WBP_") + Need)))
			{
				UE_LOG(LogMmoCreateWidgets, Error, TEXT("%s needs WBP_%s. Run the commandlet without options first."), Step.Name, *Need);
				return false;
			}
		}
		if (!Step.Make())
		{
			UE_LOG(LogMmoCreateWidgets, Error, TEXT("Could not create %s (art comes from mmo/art/ui/)."), Step.Name);
			return false;
		}
		return true;
	}
}

int32 UMmoCreateWidgetsCommandlet::Main(const FString& Params)
{
	// 옵션 -<묶음>Only 가운데 준 것. 없으면 모두 만든다.
	FString Group;
	for (const FStep& Step : Steps)
	{
		TArray<FString> Groups;
		FString(Step.Groups).ParseIntoArray(Groups, TEXT(" "));
		for (const FString& Name : Groups)
		{
			if (FParse::Param(*Params, *(Name + TEXT("Only"))))
			{
				Group = Name;
			}
		}
	}
	// -HudOnly에 붙이는 옵션 둘: -ReuseArt는 그림을 다시 들여오지 않고(로그인·선택·로딩 그림을 다시 저장하지 않음),
	// -RebuildChat은 HUD가 담는 채팅창도 다시 만든다.
	const bool bReuseArt = Group == TEXT("Hud") && FParse::Param(*Params, TEXT("ReuseArt"));
	const bool bRebuildChat = Group == TEXT("Hud") && FParse::Param(*Params, TEXT("RebuildChat"));
	for (const FStep& Step : Steps)
	{
		TArray<FString> Groups;
		FString(Step.Groups).ParseIntoArray(Groups, TEXT(" "));
		const FStringView Name(Step.Name);
		if (bReuseArt && Name == TEXT("Art"))
		{
			continue;
		}
		if (((Group.IsEmpty() ? !Step.bGroupOnly : Groups.Contains(Group)) || (bRebuildChat && Name == TEXT("Chat"))) && !Run(Step))
		{
			return 1;
		}
	}
	return 0;
}
