#include "MmoCreateWidgetsCommandlet.h"

#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "MmoStageShadows.h"
#include "MmoItemRecess.h"
#include "UI/MmoStage.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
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
#include "AssetImportTask.h"
#include "AssetToolsModule.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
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
#include "UI/MmoSkillsWidget.h"
#include "UI/MmoSettingsWidget.h"
#include "UI/MmoTextBlock.h"
#include "UI/MmoUiPaths.h"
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
		FLinearColor Dim{ 0.0f, 0.0f, 0.0f, 0.5f };
		/** 옆에 붙인 창(가방, 캐릭터, 스킬)의 바탕. 월드가 보이게 옅다(101). */
		FLinearColor SideDim{ 0.0f, 0.0f, 0.0f, 0.18f };
		FLinearColor Text{ 0.92f, 0.92f, 0.90f, 1.0f };
		FLinearColor Positive{ 0.45f, 0.9f, 0.55f, 1.0f };
		FLinearColor Negative{ 1.0f, 0.4f, 0.35f, 1.0f };
		FLinearColor Shadow{ 0.0f, 0.0f, 0.0f, 0.8f };
		FLinearColor NoticeBack{ 0.0f, 0.0f, 0.0f, 0.65f };
		/**
		 * 판과 버튼(101: 리니지 라이크 개편). 짙은 숯색 판에 1 px 금빛 선, 버튼은 어두운 바탕에 같은 선이다. 그림 없이 둥근 상자 브러시로 그려
		 * 어느 크기에서도 선이 같은 굵기다.
		 */
		FLinearColor PanelFill{ 0.014f, 0.014f, 0.016f, 0.94f };
		FLinearColor Line{ 0.62f, 0.50f, 0.30f, 1.0f };
		FLinearColor LineDim{ 0.62f, 0.50f, 0.30f, 0.35f };
		FLinearColor ButtonNormal{ 0.028f, 0.024f, 0.02f, 0.92f };
		FLinearColor ButtonHovered{ 0.06f, 0.05f, 0.038f, 0.95f };
		FLinearColor ButtonPressed{ 0.012f, 0.01f, 0.009f, 0.95f };
		FLinearColor ButtonDisabled{ 0.02f, 0.02f, 0.02f, 0.8f };
		FLinearColor ButtonText{ 0.95f, 0.90f, 0.80f, 1.0f };
		/** 절 제목과 설명 글의 색(101). */
		FLinearColor Label{ 0.86f, 0.72f, 0.46f, 1.0f };
		FLinearColor TextDim{ 0.68f, 0.65f, 0.6f, 1.0f };
		/** HUD의 원형 행동 버튼과 미니맵·칸의 바탕. */
		FLinearColor RoundFill{ 0.02f, 0.02f, 0.025f, 0.6f };
		/** 체력·마나 바의 채움과 바탕. */
		FGauge Hp{ { 0.75f, 0.12f, 0.10f, 1.0f }, TEXT("T_GaugeHp") };
		FGauge Mp{ { 0.15f, 0.35f, 0.85f, 1.0f }, TEXT("T_GaugeMp") };
		FGauge Exp{ { 0.55f, 0.75f, 0.2f, 1.0f }, TEXT("T_GaugeExp") };
		FLinearColor BarBack{ 0.0f, 0.0f, 0.0f, 0.6f };
		/** 진행 바(시전 등)의 채움, 상태 이상과 효과의 글자 아이콘, 퀵슬롯의 쿨다운 가림. */
		FGauge Cast{ { 0.95f, 0.75f, 0.2f, 1.0f }, TEXT("T_GaugeCast") };
		FLinearColor Status{ 1.0f, 0.6f, 0.3f, 1.0f };
		FLinearColor CooldownShade{ 0.0f, 0.0f, 0.0f, 0.65f };
		/** 고른 버튼(캐릭터 칸, 직업, 켠 자동 사냥)의 배경 곱. 버튼의 색과 곱한 뒤에 0–1로 잘리므로 1보다 커도 된다(어두운 바탕 → 호박색, 선 → 밝은 금). */
		FLinearColor Selected{ 8.0f, 5.5f, 2.5f, 1.0f };
		/** 채팅의 줄 색(주변, 파티, 전체, 귓속말, 시스템. 41)과 채팅창·말풍선의 바탕. */
		FLinearColor ChatNearby{ 0.92f, 0.92f, 0.90f, 1.0f };
		FLinearColor ChatParty{ 0.45f, 0.75f, 1.0f, 1.0f };
		FLinearColor ChatWorld{ 1.0f, 0.75f, 0.45f, 1.0f };
		FLinearColor ChatWhisper{ 1.0f, 0.55f, 0.9f, 1.0f };
		FLinearColor ChatSystem{ 0.95f, 0.85f, 0.3f, 1.0f };
		FLinearColor ChatBack{ .004f, .008f, .014f, .67f };

		int32 TitleSize = 22;
		int32 BodySize = 17;
		int32 SmallSize = 14;
		int32 KeySize = 11;
		int32 ValueSize = 32;

		/** 버튼의 최소 높이. 터치는 손가락으로 누를 크기를 겨냥한 값이고(101에서 리니지 라이크 HUD의 작은 버튼 55–90 px에 맞춰 줄임), 실제 휴대폰에서 재서 정한다(재지 않았습니다). */
		float ButtonHeightTouch = 76.0f;
		float ButtonHeightPointer = 40.0f;
		/** HUD의 작은 글 버튼(채팅, 파티)의 터치 높이(101). */
		float ButtonHeightCompact = 48.0f;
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
		FLinearColor FrontInk{ .003f, .007f, .016f, .87f };
		float WindowWide = 440.0f;
		/** 아이템 칸 한 변(32). */
		float ItemSlot = 64.0f;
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
		/** 채팅창의 폭, 줄 목록의 높이(41). 말풍선의 가장 넓은 폭. */
		float ChatWidth = 420.0f;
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
		const bool bMenu = bIcon && (Name.StartsWith(TEXT("menu_")) || Name.StartsWith(TEXT("action_")));
		const bool bSlot = bIcon && (Name.StartsWith(TEXT("skill_")) || Name.StartsWith(TEXT("item_potion_")));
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
	 * UI 그림(99): Codex image_gen으로 만든 그림(mmo/art/ui/. 프롬프트와 후처리는 mmo/art/ui/source/). 바의 광택 채움(밝기만이라 색을 곱함)과 조이스틱.
	 * Main이 맨 먼저 가져온다. 창 판, 버튼, 바의 바탕에는 둥근 상자와 선을 쓰고 아이템 칸은 따로 굽는다.
	 */
	struct FMmoArt
	{
		UTexture2D* JoystickBase = nullptr;
		UTexture2D* JoystickThumb = nullptr;

		UTexture2D* Login = nullptr;
		UTexture2D* Title = nullptr;
		UTexture2D* Action = nullptr;
		UTexture2D* Gallery = nullptr;

		/** 배경을 카메라 뒤판에 투영한다. 세로 화각을 고정한 카메라에서 발 위치를 기준으로 원화의 비율을 유지한다. */
		bool ImportFront()
		{
			const auto Get = [](const TCHAR* Name) { return ImportTexture(TEXT("ui"), TEXT("/Game/UI/Art"), Name); };
			Login = Get(TEXT("login_knight"));
			Title = Get(TEXT("front_title"));
			Action = Get(TEXT("front_action"));
			Gallery = Get(TEXT("select_gallery"));
			if (!Login || !Title || !Action || !Gallery)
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
			JoystickBase = Get(TEXT("joystick_base"));
			JoystickThumb = Get(TEXT("joystick_thumb"));
			return JoystickBase && JoystickThumb && ImportLoading() && ImportFront();
		}
	};

	FMmoArt Art;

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

	/** 공용 버튼의 바탕(구운 무쇠 판. 고르면 금빛 판). 놓는 버튼마다 넣는다: WBP_Button 클래스의 기본값에 두면 다른 화면의 트리에 놓인 버튼에는 가지 않았다(스타일이 빈 채 저장됨). */
	TSubclassOf<UCommonButtonStyle> CommonButtonLook()
	{
		const FButtonStyle Active = PlateLook(TEXT("T_PlateGold"));
		return ButtonLook(TEXT("Button"), PlateLook(TEXT("T_PlateIron")), Style.Selected, &Active);
	}
	/** 위젯 블루프린트 하나를 만드는 동안의 상태. 디스크의 옛 파일을 지우고 새로 만든다. */
	class FWidgetBlueprintBuilder
	{
	public:
		FWidgetBlueprintBuilder(const TCHAR* InPackageName, UClass* ParentClass)
			: PackageName(InPackageName)
			, Filename(FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension()))
		{
			IFileManager::Get().Delete(*Filename, false, true, true);
			UPackage* Package = CreatePackage(*PackageName);
			const FName Name(*FPackageName::GetShortName(PackageName));
			// 이 프로세스에서 이미 불러온 옛 위젯 블루프린트가 있으면 이름을 비켜 준다.
			if (UObject* Old = StaticFindObject(nullptr, Package, *Name.ToString()))
			{
				Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
			}
			Blueprint = CastChecked<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(
				ParentClass, Package, Name, BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
		}

		/** 위젯을 만든다. bBound면 기반 클래스의 BindWidget에 묶일 변수다. */
		template <typename T>
		T* Add(const TCHAR* Name, bool bBound = false)
		{
			return Add<T>(T::StaticClass(), Name, bBound);
		}

		template <typename T>
		T* Add(UClass* Class, const TCHAR* Name, bool bBound = false)
		{
			T* Widget = Blueprint->WidgetTree->ConstructWidget<T>(Class, Name);
			Widget->bIsVariable = bBound;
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
			FSlateFontInfo Font = Look.TextStyle.Font;
			Font.Size = Style.BodySize;
			Look.SetFont(Font);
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
			FSlateFontInfo Font = Block.GetFont();
			Font.Size = Size;
			Block.SetFont(Font);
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
			UMmoButtonWidget* Result = Add<UMmoButtonWidget>(ButtonClass, Name, true);
			Result->Label = Label;
			Result->SetLook(CommonButtonLook());
			Result->bTouchOnly = bTouchOnly;
			Result->MinHeightTouch = Style.ButtonHeightTouch;
			Result->MinHeightPointer = Style.ButtonHeightPointer;
			Result->IconLetterSize = Style.TitleSize;
			return Result;
		}

		/**
		 * 창과 팝업: 화면 전체를 덮는 바탕(Backdrop 또는 Dim) 위, 안전 영역 안의 가운데에 폭 Width의 판을 둔다. 판 안의 세로 상자를 낸다.
		 * 화면의 비율이 달라도 창은 가운데에 같은 폭으로 있다. bSide면 리니지 라이크 창처럼 오른쪽(메뉴 아이콘 줄 아래)에 붙여 월드가 보이게 한다(101).
		 */
		UVerticalBox* Window(float Width, const FLinearColor& Back, bool bSide = false)
		{
			UBorder* Root = Add<UBorder>(TEXT("Back"));
			Root->SetBrushColor(Back);
			Root->SetPadding(FMargin(0.0f));
			Blueprint->WidgetTree->RootWidget = Root;
			USafeZone* Safe = Add<USafeZone>(TEXT("Safe"));
			Root->SetContent(Safe);

			USizeBox* Size = Add<USizeBox>(TEXT("PanelSize"));
			Size->SetWidthOverride(Width);
			USafeZoneSlot* SizeSlot = Cast<USafeZoneSlot>(Safe->AddChild(Size));
			SizeSlot->SetHorizontalAlignment(bSide ? HAlign_Right : HAlign_Center);
			SizeSlot->SetVerticalAlignment(VAlign_Center);
			if (bSide)
			{
				SizeSlot->SetPadding(FMargin(0.0f, Style.MenuIcon + Style.Gap * 4.0f, Style.HudMargin, Style.HudMargin));
			}

			UBorder* Panel = Add<UBorder>(TEXT("Panel"));
			Panel->SetBrush(LineBox(Style.PanelFill, Style.Line, 4.0f));
			Panel->SetPadding(FMargin(Style.PanelPadding));
			Size->SetContent(Panel);
			UVerticalBox* Column = Add<UVerticalBox>(TEXT("Column"));
			Panel->SetContent(Column);
			return Column;
		}

		/** HUD 같은 층: 안전 영역 안을 채우는 캔버스. 요소는 Corner로 가까운 모서리에 붙인다. 입력은 자식만 받는다. */
		UCanvasPanel* SafeCanvas()
		{
			USafeZone* Safe = Add<USafeZone>(TEXT("Safe"));
			Safe->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			Blueprint->WidgetTree->RootWidget = Safe;
			UCanvasPanel* Canvas = Add<UCanvasPanel>(TEXT("Root"));
			Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			Safe->AddChild(Canvas);
			return Canvas;
		}

		void SetRoot(UWidget* Root)
		{
			Blueprint->WidgetTree->RootWidget = Root;
		}

		/** 컴파일해 저장한다. BindWidget 이름이 어긋나면 컴파일 오류로 실패한다. */
		bool Save()
		{
			FKismetEditorUtilities::CompileBlueprint(Blueprint);
			if (Blueprint->Status == BS_Error)
			{
				UE_LOG(LogMmoCreateWidgets, Error, TEXT("%s did not compile."), *PackageName);
				return false;
			}
			FAssetRegistryModule::AssetCreated(Blueprint);
			FSavePackageArgs Args;
			Args.TopLevelFlags = RF_Public | RF_Standalone;
			if (!UPackage::SavePackage(Blueprint->GetPackage(), Blueprint, *Filename, Args))
			{
				UE_LOG(LogMmoCreateWidgets, Error, TEXT("Could not save %s."), *Filename);
				return false;
			}
			UE_LOG(LogMmoCreateWidgets, Display, TEXT("Created %s"), *PackageName);
			return true;
		}

		UClass* GeneratedClass() const
		{
			return Blueprint->GeneratedClass;
		}

		/** 공용 버튼의 클래스. CreateButton이 맨 먼저 정한다. */
		static inline UClass* ButtonClass = nullptr;

	private:
		FString PackageName;
		FString Filename;
		UWidgetBlueprint* Blueprint = nullptr;

		/** ViewModel이 만든 뷰와 마지막으로 만든 뷰모델 자리(Bind가 묶는 쪽). 바인딩이 없는 화면은 비어 있다. */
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
	 * 창의 머리줄(101): 왼쪽에 제목(Title. Strings의 키), bClose면 오른쪽 위에 ✕(CloseButton. 창의 기반 클래스가 묶음), 그 아래 옅은 금빛 선.
	 * 리니지 라이크 창처럼 닫기는 아래 버튼이 아니라 머리줄에 있다.
	 */
	void Header(FWidgetBlueprintBuilder& Builder, UVerticalBox& Column, UWidget* TitleWidget, bool bClose)
	{
		UHorizontalBox* Bar = Builder.Add<UHorizontalBox>(TEXT("HeaderBar"));
		UHorizontalBoxSlot* TitleSlot = Bar->AddChildToHorizontalBox(TitleWidget);
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		if (bClose)
		{
			UMmoButtonWidget* Close = Builder.Button(TEXT("CloseButton"), FText::AsCultureInvariant(TEXT("\u00D7")));
			Close->MinHeightTouch = Style.ButtonHeightPointer;
			Close->SetLook(ButtonLook(TEXT("Close"), PlateLook(TEXT("T_PlateIron")), Style.Selected));
			Bar->AddChildToHorizontalBox(Close)->SetVerticalAlignment(VAlign_Center);
		}
		Column.AddChildToVerticalBox(Bar);
		UImage* Rule = Builder.Add<UImage>(TEXT("HeaderRule"));
		Rule->SetBrush(FSlateRoundedBoxBrush(Style.LineDim, 0.0f));
		USizeBox* RuleSize = Builder.Add<USizeBox>(TEXT("HeaderRuleSize"));
		RuleSize->SetHeightOverride(1.0f);
		RuleSize->SetContent(Rule);
		Column.AddChildToVerticalBox(RuleSize)->SetPadding(FMargin(0.0f, Style.Gap, 0.0f, Style.Section));
	}

	void Header(FWidgetBlueprintBuilder& Builder, UVerticalBox& Column, const TCHAR* TitleKey, bool bClose)
	{
		Header(Builder, Column, Builder.KeyText(TEXT("Title"), TitleKey, Style.TitleSize), bClose);
	}

	/** 창의 아래에 오른쪽 정렬로 버튼 줄을 둔다. */
	void ButtonsAtEnd(UVerticalBox& Column, UHorizontalBox* Buttons)
	{
		Column.AddChildToVerticalBox(Buttons)->SetHorizontalAlignment(HAlign_Right);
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
	UClass* CreateButton()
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
		return Builder.Save() ? Builder.GeneratedClass() : nullptr;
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
		USafeZone* Safe = Builder.Add<USafeZone>(TEXT("FrontSafe"));
		FillFront(*Root, Safe);
		UCanvasPanel* Canvas = Builder.Add<UCanvasPanel>(TEXT("FrontCanvas"));
		Safe->AddChild(Canvas);
		UVerticalBox* Column = Builder.Add<UVerticalBox>(TEXT("Column"));
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Column);
		Slot->SetAnchors(FAnchors(.78f, .5f));
		Slot->SetAlignment(FVector2D(.5, .5));
		Slot->SetPosition(FVector2D::ZeroVector);
		Slot->SetSize(bLogin ? FVector2D(564., 578.) : FVector2D(522., 722.));
		return Column;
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

	/** 첫 화면의 버튼: 주 버튼은 그림, 목록의 줄은 옅은 판, 나머지(만들기)는 공용 무쇠 판. */
	UMmoButtonWidget* FrontButton(UMmoButtonWidget* Button, bool bPrimary, float Height)
	{
		Button->MinHeightPointer = Height;
		Button->MinHeightTouch = Height;
		Button->CaptionSize = bPrimary ? 27 : 22;
		FButtonStyle Look;
		if (bPrimary)
		{
			FSlateBrush Frame;
			Frame.SetResourceObject(Art.Action);
			Frame.DrawAs = ESlateBrushDrawType::Image;
			// 그림 상하의 투명 여백을 제외해 테두리와 누름 영역을 맞춘다.
			Frame.SetUVRegion(FBox2f(FVector2f(0.f, .193f), FVector2f(1.f, .789f)));
			Frame.SetImageSize(FVector2D(140.f, Height));
			Look.SetNormal(Frame);
			Frame.TintColor = FLinearColor(1.42f, 1.35f, 1.2f);
			Look.SetHovered(Frame);
			Frame.TintColor = FLinearColor(.63f, .6f, .55f);
			Look.SetPressed(Frame);
			Look.SetDisabled(Frame);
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
		// 주 버튼은 그림의 크기가 높이를 따르므로 높이별로 에셋을 둔다.
		Button->SetLook(ButtonLook(bPrimary ? FString::Printf(TEXT("FrontPrimary%d"), FMath::RoundToInt32(Height)) : FString(TEXT("Front")), Look, FLinearColor(9.f, 2.8f, .8f, 1.f)));
		return Button;
	}

	bool CreateLogin()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Login, UMmoLoginWidget::StaticClass());
		UVerticalBox* Column = FrontPage(Builder, true);
		UImage* Title = Builder.Add<UImage>(TEXT("Title"));
		FrontImage(*Title, Art.Title, FVector2D(564., 188.));
		AddWithGap(*Column, Title, 78.f);
		UTextBlock* Hint = Builder.KeyText(TEXT("Hint"), TEXT("login.idHint"), 19, false, Style.FrontGold);
		Hint->SetJustification(ETextJustify::Center);
		AddWithGap(*Column, Hint, 15.f);
		UEditableTextBox* Box = Builder.Add<UEditableTextBox>(TEXT("LoginIdBox"), true);
		FEditableTextBoxStyle Field = Box->GetWidgetStyle();
		Field.SetBackgroundImageNormal(LineBox(Style.FrontInk, Style.LineDim, 2.f));
		Field.SetBackgroundImageHovered(LineBox(Style.FrontInk, Style.Line, 2.f));
		Field.SetBackgroundImageFocused(LineBox(Style.FrontInk, Style.FrontGold, 2.f));
		FSlateFontInfo Font = Field.TextStyle.Font;
		Font.Size = 24;
		Field.SetFont(Font);
		Field.SetPadding(FMargin(15.f, 17.f));
		Box->SetWidgetStyle(Field);
		Box->SetJustification(ETextJustify::Center);
		Column->AddChildToVerticalBox(Box)->SetPadding(FMargin(50.f, 0.f, 50.f, 24.f));
		Column->AddChildToVerticalBox(FrontButton(Builder.Button(TEXT("LogInButton"), TEXT("login.logIn")), true, 90.f))
			->SetPadding(FMargin(46.f, 0.f, 46.f, 24.f));
		FrontRule(Builder, *Column, TEXT("LoginRule"), 0.f);
		FrontStatus(Builder, *Column);
		return Builder.Save();
	}

	/** 조이스틱을 만들고 그 클래스를 낸다(HUD가 담는다). 실패하면 nullptr. */
	UClass* CreateJoystick()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Joystick, UMmoJoystickWidget::StaticClass());
		USizeBox* Root = Builder.Add<USizeBox>(TEXT("Root"));
		Root->SetWidthOverride(Style.JoystickSize);
		Root->SetHeightOverride(Style.JoystickSize);
		Builder.SetRoot(Root);
		UOverlay* Stack = Builder.Add<UOverlay>(TEXT("Stack"));
		Root->SetContent(Stack);

		UImage* Base = Builder.Add<UImage>(TEXT("Base"));
		Base->SetBrushFromTexture(Art.JoystickBase);
		// 리니지 라이크 HUD처럼 바탕은 흐릿하게(101).
		Base->SetRenderOpacity(0.55f);
		UOverlaySlot* BaseSlot = Stack->AddChildToOverlay(Base);
		BaseSlot->SetHorizontalAlignment(HAlign_Fill);
		BaseSlot->SetVerticalAlignment(VAlign_Fill);

		// 손잡이의 크기는 크기 상자로 정한다. 이미지의 크기(브러시 크기, 크기 덮어쓰기)는 게임에서 기본 32 px로 나왔다(99 전의 손잡이도 같았음).
		USizeBox* ThumbSize = Builder.Add<USizeBox>(TEXT("ThumbSize"));
		ThumbSize->SetWidthOverride(Style.JoystickSize * 0.42f);
		ThumbSize->SetHeightOverride(Style.JoystickSize * 0.42f);
		UImage* Thumb = Builder.Add<UImage>(TEXT("Thumb"), true);
		Thumb->SetBrushFromTexture(Art.JoystickThumb);
		ThumbSize->SetContent(Thumb);
		UOverlaySlot* ThumbSlot = Stack->AddChildToOverlay(ThumbSize);
		ThumbSlot->SetHorizontalAlignment(HAlign_Center);
		ThumbSlot->SetVerticalAlignment(VAlign_Center);
		return Builder.Save() ? Builder.GeneratedClass() : nullptr;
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
		return Size;
	}

	// 글자 길이는 공용 버튼에서 정하고 얇은 금속판은 그 뒤를 채운다. 누름과 호버는 버튼이 그린다.
	UOverlay* HudPlaque(FWidgetBlueprintBuilder& Builder, UMmoButtonWidget* Button, EMmoTrim Kind)
	{
		FButtonStyle Look;
		Look.SetNormal(FSlateNoResource());
		Look.SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.f, .74f, .32f, .14f), 6.f));
		Look.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, .38f), 6.f));
		Button->SetLook(ButtonLook(TEXT("HudPlaque"), Look, Style.Selected));
		Button->MinHeightTouch = Style.ButtonHeightCompact;
		Button->CaptionSize = Style.BodySize;
		const FString Prefix = Button->GetName();
		UOverlay* Stack = Builder.Add<UOverlay>(*(Prefix + TEXT("Stack")));
		Stack->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		UMmoHudTrim* Plate = Builder.Add<UMmoHudTrim>(*(Prefix + TEXT("Plate")));
		Plate->Kind = Kind;
		Plate->SetVisibility(ESlateVisibility::HitTestInvisible);
		FillFront(*Stack, Plate);
		FillFront(*Stack, Button);
		return Stack;
	}

	/**
	 * 채팅창(41): 반투명한 바탕 위에 줄 목록(스크롤)과 그 아래 채널 버튼, 받는 사람 칸(귓속말만), 입력 칸, 보내기 버튼. HUD가 담는다.
	 * 줄의 색과 크기는 HUD가 놓을 때 정한다(UMmoChatWidget의 KindColors, LineSize).
	 */
	UClass* CreateChat()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Chat, UMmoChatWidget::StaticClass());
		USizeBox* Size = Builder.Add<USizeBox>(TEXT("Size"));
		Size->SetWidthOverride(Style.ChatWidth);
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
		UHorizontalBox* Input = Builder.Add<UHorizontalBox>(TEXT("Input"));
		UMmoButtonWidget* Channel = Builder.Button(TEXT("ChannelButton"), FText::GetEmpty());
		Input->AddChildToHorizontalBox(HudPlaque(Builder, Channel, EMmoTrim::Channel));
		UEditableTextBox* To = Builder.Add<UEditableTextBox>(TEXT("ToBox"), true);
		To->SetHintText(FText::FromString(TEXT("chat.to")));
		// 긴 이름이 입력줄과 폭을 나눠 쓰지 않도록 귓속말에서만 그 위에 한 줄을 펼친다.
		Column->AddChildToVerticalBox(To)->SetPadding(FMargin(0.f, 0.f, 0.f, Style.Gap * .5f));
		UEditableTextBox* Line = Builder.Add<UEditableTextBox>(TEXT("InputBox"), true);
		Line->SetHintText(FText::FromString(TEXT("chat.hint")));
		for (UEditableTextBox* Field : {To, Line})
		{
			FEditableTextBoxStyle Ink = Field->GetWidgetStyle();
			const FLinearColor Base(.005f, .009f, .016f, .92f);
			Ink.SetBackgroundImageNormal(FSlateRoundedBoxBrush(Base, 5.f, FLinearColor(.27f, .14f, .04f), 1.5f));
			Ink.SetBackgroundImageHovered(FSlateRoundedBoxBrush(Base, 5.f, Style.Line, 1.5f));
			Ink.SetBackgroundImageFocused(FSlateRoundedBoxBrush(Base, 5.f, Style.FrontGold, 2.f));
			Field->SetWidgetStyle(Ink);
		}
		UHorizontalBoxSlot* LineSlot = Input->AddChildToHorizontalBox(Line);
		LineSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LineSlot->SetPadding(FMargin(Style.Gap * 0.5f, 0.0f));
		LineSlot->SetVerticalAlignment(VAlign_Center);
		UMmoButtonWidget* Send = Builder.Button(TEXT("SendButton"), TEXT("chat.send"));
		Input->AddChildToHorizontalBox(HudPlaque(Builder, Send, EMmoTrim::Send));
		Column->AddChildToVerticalBox(Input);
		return Builder.Save() ? Builder.GeneratedClass() : nullptr;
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
		FButtonStyle Round;
		Round.SetNormal(CircleBrush(FLinearColor(.012f, .018f, .026f, .32f), Outline, 1.f));
		Round.SetHovered(CircleBrush(FLinearColor(.25f, .15f, .04f, .25f), Style.FrontGold, 2.f));
		Round.SetPressed(CircleBrush(FLinearColor(0.f, 0.f, 0.f, .5f), Style.FrontGold, 3.f));
		Round.SetDisabled(CircleBrush(FLinearColor(.01f, .012f, .02f, .58f), Style.LineDim, 1.f));
		// 자동 사냥은 청록, 강제 공격은 주홍으로 켜고 두꺼운 고리로도 상태를 구분한다.
		const bool bAttack = Outline != Style.Line;
		const auto On = [bAttack](float Light, float Width)
		{
			const FLinearColor Glow = bAttack ? FLinearColor(.98f,.19f,.037f) : FLinearColor(.12f,.75f,.47f);
			const FLinearColor Disc = bAttack ? FLinearColor(.39f,.018f,.004f,.42f) : FLinearColor(.004f,.22f,.123f,.43f);
			return CircleBrush(Disc * FLinearColor(Light, Light, Light, 1.f), Glow, Width);
		};
		FButtonStyle Active;
		Active.SetNormal(On(1.f, 4.f));
		Active.SetHovered(On(1.35f, 5.f));
		Active.SetPressed(On(.54f, 5.f));
		Result->SetLook(ButtonLook(bAttack ? TEXT("RoundAttack") : TEXT("Round"), Round, Style.Selected, &Active));
		USizeBox* Box = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sSize"), Name));
		Box->SetWidthOverride(Size);
		Box->SetHeightOverride(Size);
		UOverlay* Disc = Builder.Add<UOverlay>(*FString::Printf(TEXT("%sDisc"), Name));
		Disc->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		UMmoHudTrim* Rim = Builder.Add<UMmoHudTrim>(*FString::Printf(TEXT("%sRim"), Name));
		Rim->Kind = !bTouchOnly ? EMmoTrim::Hunt : (bAttack ? EMmoTrim::Attack : EMmoTrim::Action);
		Rim->SetVisibility(ESlateVisibility::HitTestInvisible);
		FillFront(*Disc, Rim);
		FillFront(*Disc, Result);
		Box->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Box->SetContent(Disc);
		UCanvasPanelSlot* Slot = Cluster.AddChildToCanvas(Box);
		Slot->SetPosition(Center - FVector2D(Size * 0.5, Size * 0.5));
		Slot->SetSize(FVector2D(Size, Size));
		return Result;
	}

	/**
	 * HUD(101: 리니지 라이크 배치). 전투 시야는 열어 두고 가장자리 버튼과 체력 바에 금속 장식을 붙인다.
	 *   왼쪽 위: 체력·마나 바, 걸린 효과, 미니맵, 구역, 그 아래 파티. 오른쪽 위: 메뉴 아이콘 줄과 그 아래 퀘스트 추적.
	 *   위 가운데: 대상과 보스. 아래 가운데: 시전 바와 정사각형 퀵슬롯 8칸. 맨 아래: 전체 폭의 얇은 경험치 바(왼쪽 아래에 %).
	 *   오른쪽 아래: 큰 원형 공격 버튼과 그 둘레(왼쪽 위로 원호)의 자동 사냥·대상·상호작용·강제 공격. 왼쪽 아래: 조이스틱(터치)과 그 위 채팅.
	 * PC에서는 터치 버튼과 조이스틱이 감춰지고 채팅이 조이스틱 자리로 내려간다(UMmoHudWidget).
	 */
	bool CreateHud(UClass* JoystickClass, UClass* ChatClass)
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Hud, UMmoHudWidget::StaticClass());
		UCanvasPanel* Root = Builder.SafeCanvas();
		const float Bottom = Style.ExpBarHeight;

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

		// 채팅창(41)은 왼쪽 아래, 터치 기기에서는 조이스틱 위다(PC에서는 UMmoHudWidget이 퀵슬롯 바로 위로 내림).
		UMmoChatWidget* Chat = Builder.Add<UMmoChatWidget>(ChatClass, TEXT("ChatBox"), true);
		Chat->ChatPointerInset = Bottom + Style.SlotWidth + Style.Gap * 4.f;
		Chat->KindColors = { Style.ChatNearby, Style.ChatParty, Style.ChatWorld, Style.ChatWhisper, Style.ChatSystem };
		Chat->LineSize = Style.SmallSize;
		Corner(*Root, Chat, ECorner::BottomLeft, FVector2D(Style.HudMargin, Style.HudMargin * 2.5 + Style.JoystickSize + Style.Gap + Bottom));
		// 조이스틱은 왼쪽 아래(터치 기기에서만 보임. UMmoHudWidget).
		Corner(*Root, Builder.Add<UUserWidget>(JoystickClass, TEXT("Joystick"), true), ECorner::BottomLeft,
			FVector2D(Style.HudMargin * 2.5, Style.HudMargin * 2.5 + Bottom));

		// 왼쪽 위: 체력·마나 바, 걸린 효과의 아이콘과 남은 초(100), 그림이 없는 효과·전투 상태·소환수·선공 표시의 글 줄, 미니맵(76), 구역.
		UVerticalBox* Zone = Builder.Add<UVerticalBox>(TEXT("Zone"));
		Zone->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Corner(*Root, Zone, ECorner::TopLeft, FVector2D(Style.HudMargin, Style.Gap * 2.0f));
		const auto Trim = [&Builder](UOverlay& Stack, const TCHAR* Name, EMmoTrim Kind)
		{
			UMmoHudTrim* Art = Builder.Add<UMmoHudTrim>(Name);
			Art->Kind = Kind;
			Art->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* Layer = Stack.AddChildToOverlay(Art);
			Layer->SetHorizontalAlignment(HAlign_Fill);
			Layer->SetVerticalAlignment(VAlign_Fill);
		};
		UOverlay* Vitals = Builder.Add<UOverlay>(TEXT("Vitals"));
		Zone->AddChildToVerticalBox(Vitals)->SetPadding(FMargin(0, 0, 0, Style.Gap));
		Cast<UVerticalBoxSlot>(Vitals->Slot)->SetHorizontalAlignment(HAlign_Left);
		UVerticalBox* Bars = Builder.Add<UVerticalBox>(TEXT("VitalsBars"));
		Vitals->AddChildToOverlay(Bars)->SetPadding(FMargin(36, 0, 7, 0));
		Bars->AddChildToVerticalBox(Bar(Builder, TEXT("Hp"), Style.Hp, Style.BarWidth - 43));
		Bars->AddChildToVerticalBox(Bar(Builder, TEXT("Mp"), Style.Mp, Style.BarWidth - 43))->SetPadding(FMargin(0, 4, 0, 0));
		Trim(*Vitals, TEXT("Crest"), EMmoTrim::Vitals);
		UHorizontalBox* EffectIcons = Builder.Add<UHorizontalBox>(TEXT("EffectIcons"));
		for (int32 Index = 0; Index < UMmoEffectsViewModel::CellCount; ++Index)
		{
			USizeBox* Cell = Builder.Add<USizeBox>(*FString::Printf(TEXT("Effect%d"), Index));
			Cell->SetWidthOverride(Style.EffectIcon);
			Cell->SetHeightOverride(Style.EffectIcon);
			Cell->SetVisibility(ESlateVisibility::Collapsed);
			UOverlay* Stack = Builder.Add<UOverlay>(*FString::Printf(TEXT("Effect%dStack"), Index));
			Cell->SetContent(Stack);
			UOverlaySlot* IconSlot = Stack->AddChildToOverlay(Builder.Add<UImage>(*FString::Printf(TEXT("Effect%dIcon"), Index)));
			IconSlot->SetHorizontalAlignment(HAlign_Fill);
			IconSlot->SetVerticalAlignment(VAlign_Fill);
			UOverlaySlot* TimeSlot = Stack->AddChildToOverlay(Builder.Text(*FString::Printf(TEXT("Effect%dTime"), Index), FText::GetEmpty(), Style.KeySize + 1));
			TimeSlot->SetHorizontalAlignment(HAlign_Right);
			TimeSlot->SetVerticalAlignment(VAlign_Bottom);
			EffectIcons->AddChildToHorizontalBox(Cell)->SetPadding(FMargin(Index == 0 ? 0.0f : 4.0f, 0.0f, 0.0f, 0.0f));
		}
		Zone->AddChildToVerticalBox(EffectIcons);
		UTextBlock* EffectLine = Builder.Text(TEXT("EffectsText"), FText::GetEmpty(), Style.SmallSize, true, Style.Status);
		Outline(*EffectLine);
		Zone->AddChildToVerticalBox(EffectLine)->SetPadding(FMargin(2.f, 0.f, 0.f, 0.f));
		// 미니맵(76): 1 px 금빛 선의 틀 안에 투명한 버튼(누르면 지도), 바탕 그림, 점의 캔버스, 가운데의 내 화살표.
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
		UOverlay* Compass = Builder.Add<UOverlay>(TEXT("Compass"));
		Compass->AddChildToOverlay(MinimapFrame);
		Trim(*Compass, TEXT("CompassRose"), EMmoTrim::Compass);
		Zone->AddChildToVerticalBox(Compass)->SetPadding(FMargin(0.0f, Style.Gap, 0.0f, 4.0f));
		Cast<UVerticalBoxSlot>(Compass->Slot)->SetHorizontalAlignment(HAlign_Left);
		// 이름이 땅의 무늬에 묻히지 않게 미니맵의 폭만큼 옅은 판을 깐다.
		UVerticalBox* Place = Builder.Add<UVerticalBox>(TEXT("ZoneLabel"));
		Place->AddChildToVerticalBox(Builder.Text(TEXT("ZoneText"), FText::GetEmpty(), Style.SmallSize + 1, true));
		UMmoTextBlock* SafeZoneText = Builder.KeyText(TEXT("SafeZoneText"), TEXT("hud.safeZone"), Style.SmallSize, true, Style.Positive);
		SafeZoneText->SetVisibility(ESlateVisibility::Collapsed);
		Place->AddChildToVerticalBox(SafeZoneText);
		UBorder* PlaceBack = Builder.Add<UBorder>(TEXT("ZoneBack"));
		PlaceBack->SetBrush(LineBox(FLinearColor(.006f, .008f, .012f, .62f), FLinearColor(.42f, .29f, .13f, .55f), 1.f));
		PlaceBack->SetPadding(FMargin(8.f, 3.f, 8.f, 4.f));
		PlaceBack->SetContent(Place);
		PlaceBack->SetVisibility(ESlateVisibility::HitTestInvisible);
		USizeBox* PlaceSize = Builder.Add<USizeBox>(TEXT("ZoneSize"));
		PlaceSize->SetMinDesiredWidth(UMmoHudWidget::MinimapSize + 4.f);
		PlaceSize->SetContent(PlaceBack);
		Zone->AddChildToVerticalBox(PlaceSize);
		Cast<UVerticalBoxSlot>(PlaceSize->Slot)->SetHorizontalAlignment(HAlign_Left);

		// 위 가운데에 내 대상의 정보(이름과 레벨, 얇은 체력 바)와 그 아래 보스 체력 바. 한 상자에 쌓아, 대상 칸이 없으면(접힘) 보스 바가 그 자리를
		// 써서 알림과 피해 숫자가 보스 바를 덮지 않는다. 보이는지는 UMmoTargetViewModel이 정한다.
		UVerticalBox* TopCenter = Builder.Add<UVerticalBox>(TEXT("TopCenter"));
		TopCenter->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		// 안전 영역 폭의 가운데 부분만 쓴다. 5:4에서도 양쪽 HUD와 보스 장식 사이에 여백이 남는다.
		const float Guard = Style.HudMargin + FMath::Max(Style.BarWidth, 5.f * Style.MenuIcon + 4.f * Style.Gap) + Style.Gap * 6.f;
		UCanvasPanelSlot* Middle = Root->AddChildToCanvas(TopCenter);
		Middle->SetAnchors(FAnchors(0.f, 0.f, 1.f, 0.f));
		Middle->SetOffsets(FMargin(Guard, Style.Gap * 2.f, Guard, 0.f));
		Middle->SetAutoSize(true);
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
				Trim(*Legend, TEXT("BossTitleTrim"), EMmoTrim::BossTitle);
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
			Trim(*CastChecked<UOverlay>(Hp->GetContent()), bBoss ? TEXT("BossTrim") : TEXT("TargetTrim"), Kind);
			Panel.AddChildToVerticalBox(Hp)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		};
		AddTargetBar(*Target, EMmoTrim::Target);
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

		// 왼쪽, 미니맵과 구역 아래에 파티 버튼과 파티원 칸(42. 칸마다 이름 버튼과 작은 체력 바. 파티원이 없는 칸은 UMmoPartyViewModel이 감춤).
		UVerticalBox* Party = Builder.Add<UVerticalBox>(TEXT("Party"));
		Party->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		UVerticalBoxSlot* Roster = Zone->AddChildToVerticalBox(Party);
		Roster->SetPadding(FMargin(0.f, Style.Gap, 0.f, 0.f));
		Roster->SetHorizontalAlignment(HAlign_Left);
		UMmoButtonWidget* PartyButton = Builder.Button(TEXT("PartyButton"), TEXT("party.button"));
		USizeBox* Seal = Builder.Add<USizeBox>(TEXT("PartySeal"));
		Seal->SetMinDesiredWidth(128.f);
		Seal->SetContent(HudPlaque(Builder, PartyButton, EMmoTrim::Party));
		AddWithGap(*Party, Seal);
		Cast<UVerticalBoxSlot>(Party->GetChildAt(0)->Slot)->SetHorizontalAlignment(HAlign_Left);
		for (int32 Index = 0; Index < UMmoHudWidget::PartySlotCount(); ++Index)
		{
			UVerticalBox* Member = Builder.Add<UVerticalBox>(*FString::Printf(TEXT("PartyMember%dBox"), Index));
			Member->SetVisibility(ESlateVisibility::Collapsed);
			USizeBox* MemberSize = Builder.Add<USizeBox>(*FString::Printf(TEXT("PartyMember%dSize"), Index));
			MemberSize->SetWidthOverride(Style.PartySlotWidth);
			UMmoButtonWidget* MemberButton = Builder.Button(*FString::Printf(TEXT("PartyMember%d"), Index), FText::GetEmpty());
			MemberButton->MinHeightTouch = Style.ButtonHeightCompact;
			MemberSize->SetContent(MemberButton);
			Member->AddChildToVerticalBox(MemberSize);
			Member->AddChildToVerticalBox(Bar(Builder, *FString::Printf(TEXT("PartyMember%dHp"), Index), Style.Hp, Style.PartySlotWidth, Style.TagBarHeight, false))
				->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
			AddWithGap(*Party, Member);
		}

		// 아래 가운데에 내 진행 바(시전. 진행 중일 때만 보임)와 정사각형 퀵슬롯 8칸(칸마다 버튼 위에 쿨다운 가림). 칸은 UMmoHudWidget이 이름(Slot<n>)으로 찾는다.
		UVerticalBox* Actions = Builder.Add<UVerticalBox>(TEXT("Actions"));
		Corner(*Root, Actions, ECorner::BottomCenter, FVector2D(0.0, Bottom + Style.Gap * 2.0f));
		UVerticalBox* CastPanel = Builder.Add<UVerticalBox>(TEXT("CastPanel"), true);
		CastPanel->SetVisibility(ESlateVisibility::Collapsed);
		USizeBox* CastBar = Bar(Builder, TEXT("Cast"), Style.Cast, Style.BarWidth, 26.f);
		Trim(*CastChecked<UOverlay>(CastBar->GetContent()), TEXT("CastTrim"), EMmoTrim::Target);
		CastPanel->AddChildToVerticalBox(CastBar);
		Actions->AddChildToVerticalBox(CastPanel)->SetHorizontalAlignment(HAlign_Center);
		UHorizontalBox* Slots = Builder.Add<UHorizontalBox>(TEXT("Slots"));
		UOverlay* Belt = Builder.Add<UOverlay>(TEXT("Belt"));
		Belt->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Trim(*Belt, TEXT("BeltTrim"), EMmoTrim::Belt);
		FillFront(*Belt, Slots);
		Actions->AddChildToVerticalBox(Belt)->SetPadding(FMargin(0.f, Style.Gap * 2.f, 0.f, 0.f));
		FButtonStyle Well;
		Well.SetNormal(FSlateRoundedBoxBrush(FLinearColor(.008f, .012f, .02f), 6.f, FLinearColor(.22f,.12f,.05f), 2.f));
		Well.SetHovered(FSlateRoundedBoxBrush(FLinearColor(.07f, .046f, .018f), 6.f, Style.FrontGold, 3.f));
		Well.SetPressed(FSlateRoundedBoxBrush(FLinearColor(.01f, .022f, .03f), 6.f, FLinearColor(.48f,.81f,.94f), 3.f));
		Well.SetDisabled(Well.Normal);
		for (int32 Index = 0; Index < UMmoHudWidget::QuickslotCount(); ++Index)
		{
			USizeBox* Size = Builder.Add<USizeBox>(*FString::Printf(TEXT("Slot%dSize"), Index));
			Size->SetWidthOverride(Style.SlotWidth);
			Size->SetHeightOverride(Style.SlotWidth);
			UOverlay* Stack = Builder.Add<UOverlay>(*FString::Printf(TEXT("Slot%dStack"), Index));
			Size->SetContent(Stack);
			UMmoButtonWidget* SlotButton = Builder.Button(*FString::Printf(TEXT("Slot%d"), Index), FText::GetEmpty());
			SlotButton->SetLook(ButtonLook(TEXT("HudSocket"), Well, Style.Selected));
			SlotButton->MinHeightTouch = Style.SlotWidth;
			SlotButton->MinHeightPointer = Style.SlotWidth;
			UOverlaySlot* ButtonSlot = Stack->AddChildToOverlay(SlotButton);
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);
			UProgressBar* Shade = Builder.Add<UProgressBar>(*FString::Printf(TEXT("Slot%dCooldown"), Index));
			FProgressBarStyle ShadeStyle = Shade->GetWidgetStyle();
			ShadeStyle.BackgroundImage = FSlateNoResource();
			ShadeStyle.FillImage = FSlateRoundedBoxBrush(FLinearColor::White, Style.ButtonRadius);
			Shade->SetWidgetStyle(ShadeStyle);
			Shade->SetFillColorAndOpacity(Style.CooldownShade);
			Shade->SetBarFillType(EProgressBarFillType::BottomToTop);
			Shade->SetPercent(0.0f);
			Shade->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* ShadeSlot = Stack->AddChildToOverlay(Shade);
			ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
			ShadeSlot->SetVerticalAlignment(VAlign_Fill);
			Trim(*Stack, *FString::Printf(TEXT("Slot%dTrim"), Index), EMmoTrim::Slot);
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
		Corner(*Root, ClusterSize, ECorner::BottomRight, FVector2D(Style.HudMargin, Bottom + Style.Gap * 2.0f));

		// 오른쪽 위에 청동 테두리의 메뉴 아이콘 줄(PC와 터치 기기 모두. 키 표시와 누를 수 있는지는 UMmoHudWidget이 정함), 그 아래 퀘스트 추적과 시연 표시.
		UVerticalBox* TopRight = Builder.Add<UVerticalBox>(TEXT("TopRight"));
		TopRight->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Corner(*Root, TopRight, ECorner::TopRight, FVector2D(Style.HudMargin, Style.Gap * 2.0f));
		const auto MenuButton = [&Builder](const TCHAR* Name, const TCHAR* LabelKey, const TCHAR* Icon)
		{
			UMmoButtonWidget* Result = Builder.Button(Name, LabelKey);
			Result->Icon = ImportIcon(Icon);
			Result->MinHeightTouch = Style.MenuIcon;
			Result->MinHeightPointer = Style.MenuIcon;
			FButtonStyle Plain;
			Plain.SetNormal(FSlateNoResource());
			Plain.SetHovered(CircleBrush(FLinearColor(1.0f, 0.9f, 0.6f, 0.12f), FLinearColor::Transparent, 0.0f));
			Plain.SetPressed(CircleBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.3f), FLinearColor::Transparent, 0.0f));
			Result->SetLook(ButtonLook(TEXT("MenuIcon"), Plain, Style.Selected));
			UOverlay* Stack = Builder.Add<UOverlay>(*FString::Printf(TEXT("%sStack"), Name));
			Stack->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			UMmoHudTrim* Rim = Builder.Add<UMmoHudTrim>(*FString::Printf(TEXT("%sRim"), Name));
			Rim->Kind = EMmoTrim::Menu;
			Rim->SetVisibility(ESlateVisibility::HitTestInvisible);
			FillFront(*Stack, Rim);
			FillFront(*Stack, Result);
			return Stack;
		};
		TopRight->AddChildToVerticalBox(Row(Builder, TEXT("MenuButtons"), {
			MenuButton(TEXT("BagButton"), TEXT("menu.bag"), TEXT("menu_bag")),
			MenuButton(TEXT("CharacterButton"), TEXT("menu.character"), TEXT("menu_character")),
			MenuButton(TEXT("SkillsButton"), TEXT("menu.skills"), TEXT("menu_skills")),
			MenuButton(TEXT("QuestButton"), TEXT("menu.quest"), TEXT("menu_quest")),
			MenuButton(TEXT("SettingsButton"), TEXT("menu.settings"), TEXT("menu_settings")),
		}))->SetHorizontalAlignment(HAlign_Right);
		// 받은 퀘스트의 진행(50): 바탕 없이 그림자만 준 글. 받은 것이 없으면 UMmoQuestViewModel이 감춘다.
		UTextBlock* QuestText = Builder.Text(TEXT("QuestText"), FText::GetEmpty(), Style.SmallSize + 2, true, Style.ChatSystem);
		QuestText->SetVisibility(ESlateVisibility::Collapsed);
		QuestText->SetJustification(ETextJustify::Right);
		TopRight->AddChildToVerticalBox(QuestText)->SetPadding(FMargin(0.0f, Style.Gap, 0.0f, 0.0f));
		Cast<UVerticalBoxSlot>(QuestText->Slot)->SetHorizontalAlignment(HAlign_Right);
		UTextBlock* Stats = Builder.Text(TEXT("StatsText"), FText::GetEmpty(), Style.SmallSize, true);
		Stats->SetVisibility(ESlateVisibility::Collapsed);
		TopRight->AddChildToVerticalBox(Stats)->SetHorizontalAlignment(HAlign_Right);

		// 그리는 값은 모두 뷰모델의 필드에 묶는다(108). UMmoHudWidget은 뷰모델을 자리에 넣고 버튼을 잇기만 한다.
		for (int32 Index = 0; Index < UMmoEffectsViewModel::CellCount; ++Index)
		{
		}
		for (int32 Index = 0; Index < UMmoHudWidget::PartySlotCount(); ++Index)
		{
		}
		for (int32 Index = 0; Index < UMmoHudWidget::QuickslotCount(); ++Index)
		{
			// 그림을 먼저 묶는다: 그림이 라벨의 자리와 크기를 정하고, 라벨의 글은 뷰모델이 따로 넣는다.
		}
		return Builder.Save();
	}

	/** 알림은 메뉴와 퀘스트 아래에 네 줄까지 쌓는다. 줄은 UMmoNoticeWidget이 보이고 감춘다. */
	bool CreateNotice()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Notice, UMmoNoticeWidget::StaticClass());
		USafeZone* Safe = Builder.Add<USafeZone>(TEXT("Safe"));
		Safe->SetVisibility(ESlateVisibility::HitTestInvisible);
		Builder.SetRoot(Safe);
		UVerticalBox* Lines = Builder.Add<UVerticalBox>(TEXT("Lines"));
		USafeZoneSlot* LinesSlot = Cast<USafeZoneSlot>(Safe->AddChild(Lines));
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
			UOverlaySlot* Body = Line->AddChildToOverlay(Label);
			Body->SetPadding(FMargin(47.f, 6.f, 32.f, 6.f));
			Body->SetHorizontalAlignment(HAlign_Right);
			UVerticalBoxSlot* LineSlot = Lines->AddChildToVerticalBox(Line);
			LineSlot->SetHorizontalAlignment(HAlign_Right);
			LineSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Style.Gap * 0.5f));
		}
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
		UTextBlock* Status = Builder.Text(TEXT("StatusText"), FText::GetEmpty(), Style.SmallSize, true, Style.Status);
		Status->SetVisibility(ESlateVisibility::Collapsed);
		Column->AddChildToVerticalBox(Status)->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Name = Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.SmallSize, true);
		// 눈과 밝은 석재 위에서도 작은 글씨 획이 남도록 한다. 테두리 안에 들어가는 그림자는 따로 그리지 않는다.
		for (UTextBlock* Label : { Name, Status })
		{
			FSlateFontInfo Font = Label->GetFont();
			Font.OutlineSettings.OutlineSize = 2;
			Font.OutlineSettings.OutlineColor = FLinearColor(.009f, .005f, .006f, .98f);
			Label->SetFont(Font);
			Label->SetShadowOffset(FVector2D::ZeroVector);
		}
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

	/** 사망 화면: 어두운 바탕 위 가운데 창에 제목과 부활 버튼. */
	bool CreateDeath()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Death, UMmoDeathWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowNarrow, Style.Dim);
		Header(Builder, *Column, TEXT("death.title"), false);
		// 잃은 경험치와 떨어뜨린 것(45). 글은 뷰모델이 채운다.
		UTextBlock* Penalty = Builder.Text(TEXT("PenaltyText"), FText::GetEmpty(), Style.SmallSize, true);
		Penalty->SetAutoWrapText(true);
		AddWithGap(*Column, Penalty, Style.Section);
		Column->AddChildToVerticalBox(Primary(Builder.Button(TEXT("ReviveButton"), TEXT("death.revive"))));
		return Builder.Save();
	}

	bool CreateSettings()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Settings, UMmoSettingsWidget::StaticClass());
		// 그래픽 품질과 카메라 흔들림의 값까지 한 줄에 담는다.
		UVerticalBox* Column = Builder.Window(Style.WindowWide + 112.f, Style.Dim);
		Header(Builder, *Column, TEXT("settings.title"), true);
		// 기기에 남기는 설정의 줄(77)과 시연 표시(30)를 두 칸씩. 글(지금 값)은 뷰모델이 채운다.
		const auto Pair = [&](const TCHAR* Name, const TCHAR* Left, const TCHAR* Right)
		{
			UHorizontalBox* Line = Builder.Add<UHorizontalBox>(Name);
			for (const TCHAR* Button : { Left, Right })
			{
				UHorizontalBoxSlot* Slot = Line->AddChildToHorizontalBox(Builder.Button(Button, FText::GetEmpty()));
				Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				Slot->SetPadding(FMargin(Button == Left ? 0.0f : Style.Gap * 0.5f, 0.0f, Button == Left ? Style.Gap * 0.5f : 0.0f, 0.0f));
			}
			AddWithGap(*Column, Line);
		};
		Pair(TEXT("Volumes"), TEXT("EffectVolumeButton"), TEXT("MusicVolumeButton"));
		Pair(TEXT("Graphics"), TEXT("QualityButton"), TEXT("FrameButton"));
		Pair(TEXT("Options"), TEXT("LanguageButton"), TEXT("ShakeButton"));
		AddWithGap(*Column, Builder.Button(TEXT("StatsButton"), FText::GetEmpty()), Style.Section);
		AddWithGap(*Column, Builder.Button(TEXT("CharacterSelectButton"), TEXT("settings.characterSelect")));
		AddWithGap(*Column, Builder.Button(TEXT("LogOutButton"), TEXT("settings.logOut")));
		AddWithGap(*Column, Builder.Button(TEXT("GuideButton"), TEXT("settings.guide")));
		AddWithGap(*Column, Danger(Builder.Button(TEXT("QuitButton"), TEXT("settings.quit"))));
		for (const TCHAR* Line : { TEXT("EffectVolume"), TEXT("MusicVolume"), TEXT("Quality"), TEXT("Frame"), TEXT("Language"), TEXT("Shake"), TEXT("Stats") })
		{
		}
		return Builder.Save();
	}

	/**
	 * 아이템 칸(32): 등급의 색 테두리 안에 아이콘(그림이나 글자)과 오른쪽 아래의 겹친 수. 목록 위젯의 항목이라 크기가 정해져 있다.
	 * 그리는 값은 모두 항목인 칸 뷰모델(UMmoItemSlotViewModel)의 필드에 묶는다.
	 */
	UClass* CreateItemSlot()
	{
		UTexture2D* Lining = BakeItemRecess();
		if (!Lining)
		{
			return nullptr;
		}
		FWidgetBlueprintBuilder Builder(MmoUiPaths::ItemSlot, UMmoItemSlotWidget::StaticClass());
		USizeBox* Size = Builder.Add<USizeBox>(TEXT("Size"));
		Size->SetWidthOverride(Style.ItemSlot);
		Size->SetHeightOverride(Style.ItemSlot);
		Builder.SetRoot(Size);
		// 등급의 색(뷰모델의 Grade를 곱함)인 1.5 px 테두리 안에 어두운 바탕(101).
		UBorder* Grade = Builder.Add<UBorder>(TEXT("GradeBorder"));
		Grade->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 3.0f));
		Grade->SetPadding(FMargin(1.5f));
		Size->SetContent(Grade);
		UBorder* Inner = Builder.Add<UBorder>(TEXT("Inner"));
		Inner->SetBrushFromTexture(Lining);
		Inner->SetPadding(FMargin(3.0f));
		Grade->SetContent(Inner);
		UOverlay* Stack = Builder.Add<UOverlay>(TEXT("Stack"));
		Inner->SetContent(Stack);
		UImage* Icon = Builder.Add<UImage>(TEXT("IconImage"));
		Icon->SetVisibility(ESlateVisibility::Collapsed);
		UOverlaySlot* IconSlot = Stack->AddChildToOverlay(Icon);
		IconSlot->SetHorizontalAlignment(HAlign_Fill);
		IconSlot->SetVerticalAlignment(VAlign_Fill);
		UTextBlock* Letter = Builder.Text(TEXT("LetterText"), FText::GetEmpty(), Style.TitleSize);
		UOverlaySlot* LetterSlot = Stack->AddChildToOverlay(Letter);
		LetterSlot->SetHorizontalAlignment(HAlign_Center);
		LetterSlot->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Count = Builder.Text(TEXT("CountText"), FText::GetEmpty(), Style.KeySize);
		UOverlaySlot* CountSlot = Stack->AddChildToOverlay(Count);
		CountSlot->SetHorizontalAlignment(HAlign_Right);
		CountSlot->SetVerticalAlignment(VAlign_Bottom);
		return Builder.Save() ? Builder.GeneratedClass() : nullptr;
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

	/** 퀵슬롯의 자리를 고르는 줄(36): 자리 8개를 4칸씩 두 줄로(좁은 창에도 들어가게). 스킬 창과 아이템 상세 창이 넣어 쓴다. */
	UClass* CreateQuickslotBar()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::QuickslotBar, UMmoQuickslotBarWidget::StaticClass());
		Builder.SetRoot(ButtonGrid(Builder, TEXT("Grid"), TEXT("Slot"), UMmoHudWidget::QuickslotCount(), 4));
		// 자리마다 HUD와 같은 칸 뷰모델. 그림을 먼저 묶는다(그림이 글의 모양을 정함).
		for (int32 Index = 0; Index < UMmoHudWidget::QuickslotCount(); ++Index)
		{
		}
		return Builder.Save() ? Builder.GeneratedClass() : nullptr;
	}

	/** 스킬 창(36): 제목, 직업의 스킬 버튼(2열. 3열은 긴 이름이 칸을 넘침), 고른 스킬의 설명, 안내 글, 퀵슬롯의 줄, 비우기·닫기. */
	bool CreateSkills(UClass* QuickslotBarClass)
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Skills, UMmoSkillsWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowWide, Style.SideDim, true);
		Header(Builder, *Column, TEXT("skills.title"), true);
		UUniformGridPanel* Skills = ButtonGrid(Builder, TEXT("SkillGrid"), TEXT("Skill"), UMmoSkillsViewModel::CellCount, 2);
		for (UWidget* Skill : Skills->GetAllChildren())
		{
			// 이름 왼쪽에 스킬 그림이 들어가는 높이.
			CastChecked<UMmoButtonWidget>(Skill)->MinHeightPointer = 56.f;
		}
		AddWithGap(*Column, Skills, Style.Section);
		AddWithGap(*Column, Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.TitleSize, true, Style.Label), 2.f);
		UTextBlock* Detail = Builder.Text(TEXT("DetailText"), FText::GetEmpty(), Style.BodySize, true);
		Detail->SetAutoWrapText(true);
		AddWithGap(*Column, Detail, Style.Section);
		AddWithGap(*Column, Builder.Text(TEXT("HintText"), FText::GetEmpty(), Style.SmallSize + 2, true, Style.TextDim));
		AddWithGap(*Column, Builder.Add<UMmoQuickslotBarWidget>(QuickslotBarClass, TEXT("SlotBar"), true), Style.Section);
		ButtonsAtEnd(*Column, Row(Builder, TEXT("Buttons"), {
			Builder.Button(TEXT("ClearButton"), TEXT("skills.clear")) }));
		for (int32 Index = 0; Index < UMmoSkillsViewModel::CellCount; ++Index)
		{
		}
		return Builder.Save();
	}

	/** 아이템 칸을 까는 목록 위젯. 어느 창이든 같은 청동색 스크롤 손잡이를 쓴다. */
	UTileView* ItemTiles(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, UClass* ItemSlotClass)
	{
		UTileView* Tiles = Builder.Add<UTileView>(Name, true);
		FScrollBarStyle& Bar = *FindFProperty<FStructProperty>(UListView::StaticClass(), TEXT("ScrollBarStyle"))->ContainerPtrToValuePtr<FScrollBarStyle>(Tiles);
		Bar.SetThickness(7.f)
			.SetNormalThumbImage(FSlateRoundedBoxBrush(FLinearColor(.38f,.22f,.09f), 3.f))
			.SetHoveredThumbImage(FSlateRoundedBoxBrush(Style.Label, 3.f))
			.SetDraggedThumbImage(FSlateRoundedBoxBrush(Style.Label, 3.f));
		Tiles->SetEntryWidth(Style.ItemSlot);
		Tiles->SetEntryHeight(Style.ItemSlot);
		FindFProperty<FClassProperty>(UListViewBase::StaticClass(), TEXT("EntryWidgetClass"))->SetObjectPropertyValue_InContainer(Tiles, ItemSlotClass);
		return Tiles;
	}

	/** 글을 얹는 어두운 무쇠 판. */
	UBorder* Slab(FWidgetBlueprintBuilder& Builder, const TCHAR* Name, const FMargin& Padding)
	{
		UBorder* Sheet = Builder.Add<UBorder>(Name);
		Sheet->SetBrush(Plate(TEXT("T_PlateIron"), .55f));
		Sheet->SetPadding(Padding);
		return Sheet;
	}

	/** 무쇠 판을 세로 상자에 놓고 그 안의 세로 상자를 답한다. bPicture면 왼쪽에 고른 아이템의 큰 그림(PictureImage)을 둔다. */
	UVerticalBox* SlabLines(FWidgetBlueprintBuilder& Builder, UVerticalBox& Column, const TCHAR* Name, bool bPicture = false)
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
			UBorder* Rim = Builder.Add<UBorder>(TEXT("PictureRim"));
			Rim->SetBrush(FSlateRoundedBoxBrush(FLinearColor(.54f, .31f, .11f), 3.f));
			Rim->SetPadding(FMargin(1.5f));
			Size->SetContent(Rim);
			UBorder* Well = Builder.Add<UBorder>(TEXT("PictureWell"));
			Well->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/T_ItemRecess.T_ItemRecess")));
			Well->SetPadding(FMargin(5.f));
			Rim->SetContent(Well);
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
		return Lines;
	}

	/** 가진 골드: 금화 그림과 금액(GoldText)을 금속 판에 올린다. */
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

	/** 강화 창(35): 제목, 대상 장비의 목록 위젯, 글(주문서 수, 다음 단계와 확률, 위험), 결과, 강화하기·닫기. */
	bool CreateEnchant(UClass* ItemSlotClass)
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Enchant, UMmoEnchantWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.ItemSlot * 7 + Style.Gap * 2, Style.Dim);
		Header(Builder, *Column, TEXT("enchant.title"), true);
		UTileView* Targets = ItemTiles(Builder, TEXT("Targets"), ItemSlotClass);
		USizeBox* TargetSize = Builder.Add<USizeBox>(TEXT("TargetSize"));
		TargetSize->SetHeightOverride(Style.ItemSlot * 2);
		TargetSize->SetContent(Targets);
		AddWithGap(*Column, TargetSize, Style.Section);
		UVerticalBox* Lines = SlabLines(Builder, *Column, TEXT("InfoSheet"), true);
		for (UTextBlock* Text : { Builder.Text(TEXT("InfoText"), FText::GetEmpty(), Style.BodySize, true), Builder.Text(TEXT("ResultText"), FText::GetEmpty(), Style.BodySize, true, Style.Positive) })
		{
			Text->SetAutoWrapText(true);
			AddWithGap(*Lines, Text);
		}
		AddWithGap(*Column, Primary(Builder.Button(TEXT("GoButton"), TEXT("enchant.go"))));
		return Builder.Save();
	}

	/** 상점 창(37): 제목, 사기 목록(한 줄 6칸), 팔 내 인벤토리(보이는 줄만), 고른 것의 이름과 값, 골드, 사기·팔기와 닫기. */
	/** 거래와 소지품 창은 같은 안쪽 테두리를 쓴다. */
	UVerticalBox* TradeWindow(FWidgetBlueprintBuilder& Builder, bool bSide)
	{
		UVerticalBox* Column = Builder.Window(Style.ItemSlot * 6 + Style.PanelPadding * 2 + 18.f, bSide ? Style.SideDim : Style.Dim, bSide);
		UBorder* Panel = CastChecked<UBorder>(Column->GetParent());
		Panel->SetBrush(LineBox(FLinearColor(.014f, .018f, .022f, .97f), FLinearColor(.54f,.31f,.11f), 6.f));
		return Column;
	}

	bool CreateShop(UClass* ItemSlotClass)
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Shop, UMmoShopWidget::StaticClass());
		UVerticalBox* Column = TradeWindow(Builder, false);
		Header(Builder, *Column, TEXT("shop.title"), true);
		const auto Grid = [&](const TCHAR* Name, const TCHAR* TitleName, const TCHAR* TitleKey, int32 Rows)
		{
			AddWithGap(*Column, Builder.KeyText(TitleName, TitleKey, Style.SmallSize + 2, false, Style.Label));
			UTileView* Tiles = ItemTiles(Builder, Name, ItemSlotClass);
			USizeBox* Size = Builder.Add<USizeBox>(*FString::Printf(TEXT("%sSize"), Name));
			Size->SetHeightOverride(Style.ItemSlot * Rows);
			Size->SetContent(Tiles);
			AddWithGap(*Column, Size, Style.Section);
		};
		Grid(TEXT("BuyGrid"), TEXT("BuyTitle"), TEXT("shop.buy"), 2);
		Grid(TEXT("SellGrid"), TEXT("SellTitle"), TEXT("shop.sell"), 3);
		AddWithGap(*Column, Builder.Text(TEXT("InfoText"), FText::GetEmpty(), Style.BodySize, true));
		AddWithGap(*Column, GoldPlate(Builder, true), Style.Section);
		ButtonsAtEnd(*Column, Row(Builder, TEXT("Buttons"), {
			Primary(Builder.Button(TEXT("ActButton"), TEXT("shop.buy"))) }));
		return Builder.Save();
	}

	/** 퀘스트 창(50): 제목, 이름, 설명, 조건과 진행, 보상, 목표로·받기·끝내기·닫기. */
	bool CreateQuest()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Quest, UMmoQuestWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.ItemSlot * 7, Style.Dim);
		Header(Builder, *Column, TEXT("quest.title"), true);
		AddWithGap(*Column, Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.BodySize + 2, true));
		UTextBlock* Description = Builder.Text(TEXT("DescriptionText"), FText::GetEmpty(), Style.BodySize, true);
		Description->SetAutoWrapText(true);
		AddWithGap(*Column, Description, Style.Section);
		UVerticalBox* Lines = SlabLines(Builder, *Column, TEXT("GoalSheet"));
		AddWithGap(*Lines, Builder.Text(TEXT("ConditionText"), FText::GetEmpty(), Style.BodySize, true, Style.Label));
		UTextBlock* Reward = Builder.Text(TEXT("RewardText"), FText::GetEmpty(), Style.BodySize, true);
		Reward->SetAutoWrapText(true);
		AddWithGap(*Lines, Reward);
		ButtonsAtEnd(*Column, Row(Builder, TEXT("Buttons"), {
			Builder.Button(TEXT("GoalButton"), TEXT("quest.goal")), Primary(Builder.Button(TEXT("AcceptButton"), TEXT("quest.accept"))),
			Primary(Builder.Button(TEXT("CompleteButton"), TEXT("quest.complete"))) }));
		return Builder.Save();
	}

	/** 제작 창(48): 제목, 제작법 목록(32의 아이템 칸, 한 줄 8칸), 결과, 필요 레벨, 재료 줄 셋, 골드, 등급의 확률, 자리 없음, 만들기와 닫기. */
	bool CreateCraft(UClass* ItemSlotClass)
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Craft, UMmoCraftWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.ItemSlot * 8 + Style.Gap * 2, Style.Dim);
		Header(Builder, *Column, TEXT("craft.title"), true);
		UTileView* Tiles = ItemTiles(Builder, TEXT("RecipeGrid"), ItemSlotClass);
		USizeBox* Size = Builder.Add<USizeBox>(TEXT("RecipeGridSize"));
		Size->SetHeightOverride(Style.ItemSlot * 2);
		Size->SetContent(Tiles);
		AddWithGap(*Column, Size, Style.Section);
		UVerticalBox* Sheet = SlabLines(Builder, *Column, TEXT("RecipeSheet"), true);
		AddWithGap(*Sheet, Builder.Text(TEXT("ResultText"), FText::GetEmpty(), Style.BodySize + 2, true, Style.Label));
		for (const TCHAR* Name : { TEXT("LevelText"), TEXT("Material0Text"), TEXT("Material1Text"), TEXT("Material2Text"), TEXT("GoldText"), TEXT("GradesText"), TEXT("RoomText") })
		{
			UTextBlock* Text = Builder.Text(Name, FText::GetEmpty(), Style.BodySize, true);
			Text->SetAutoWrapText(true);
			AddWithGap(*Sheet, Text);
		}
		ButtonsAtEnd(*Column, Row(Builder, TEXT("Buttons"), {
			Primary(Builder.Button(TEXT("ActButton"), TEXT("craft.make"))) }));
		return Builder.Save();
	}

	/** 전체 지도(76): 제목, 지도 그림(점과 구역 이름의 캔버스, 내 화살표를 겹침), 닫기. */
	bool CreateMap()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Map, UMmoMapWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(UMmoMapWidget::MapSize + Style.PanelPadding * 2, Style.Dim);
		Header(Builder, *Column, TEXT("menu.map"), true);
		USizeBox* Size = Builder.Add<USizeBox>(TEXT("MapSize"));
		Size->SetWidthOverride(UMmoMapWidget::MapSize);
		Size->SetHeightOverride(UMmoMapWidget::MapSize);
		UOverlay* Stack = Builder.Add<UOverlay>(TEXT("MapStack"));
		Size->SetContent(Stack);
		UOverlaySlot* ImageSlot = Stack->AddChildToOverlay(Builder.Add<UImage>(TEXT("MapImage"), true));
		ImageSlot->SetHorizontalAlignment(HAlign_Fill);
		ImageSlot->SetVerticalAlignment(VAlign_Fill);
		UCanvasPanel* Dots = Builder.Add<UCanvasPanel>(TEXT("MapDots"), true);
		Dots->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* DotsSlot = Stack->AddChildToOverlay(Dots);
		DotsSlot->SetHorizontalAlignment(HAlign_Fill);
		DotsSlot->SetVerticalAlignment(VAlign_Fill);
		UMmoHudTrim* Arrow = Builder.Add<UMmoHudTrim>(TEXT("SelfArrow"), true);
		Arrow->Kind = EMmoTrim::Bearing;
		Arrow->SetVisibility(ESlateVisibility::HitTestInvisible);
		Arrow->SetRenderTransformPivot(FVector2D(0.5, 0.5));
		UCanvasPanelSlot* ArrowSlot = Dots->AddChildToCanvas(Arrow);
		ArrowSlot->SetAutoSize(true);
		ArrowSlot->SetAlignment(FVector2D(0.5, 0.5));
		AddWithGap(*Column, Size, Style.Section);
		return Builder.Save();
	}

	/** 창고 창(75): 제목, 안내 글, 창고 칸(왼쪽)과 내 가방 칸(오른쪽)을 나란히(보이는 줄만 만드는 목록 위젯, 한 줄 5칸), 닫기. */
	bool CreateStorage(UClass* ItemSlotClass)
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Storage, UMmoStorageWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.ItemSlot * 10 + Style.Gap * 6 + Style.PanelPadding * 2, Style.Dim);
		Header(Builder, *Column, TEXT("storage.title"), true);
		UTextBlock* Hint = Builder.KeyText(TEXT("HintText"), TEXT("storage.hint"), Style.SmallSize + 2, false, Style.TextDim);
		Hint->SetAutoWrapText(true);
		AddWithGap(*Column, Hint, Style.Section);
		const auto Side = [&](const TCHAR* Name, const TCHAR* TitleKey)
		{
			UVerticalBox* Box = Builder.Add<UVerticalBox>(*FString::Printf(TEXT("%sBox"), Name));
			AddWithGap(*Box, Builder.KeyText(*FString::Printf(TEXT("%sTitle"), Name), TitleKey, Style.SmallSize + 2, false, Style.Label));
			UTileView* Tiles = ItemTiles(Builder, Name, ItemSlotClass);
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
	bool CreateInventory(UClass* ItemSlotClass)
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Inventory, UMmoInventoryWidget::StaticClass());
		UVerticalBox* Column = TradeWindow(Builder, true);
		Header(Builder, *Column, TEXT("inventory.title"), true);
		// 입은 장비 여섯 칸(34): 무기, 투구, 갑옷, 장갑, 신발, 장신구.
		AddWithGap(*Column, Builder.KeyText(TEXT("EquipmentTitle"), TEXT("inventory.equipment"), Style.SmallSize + 2, false, Style.Label));
		UTileView* EquipGrid = ItemTiles(Builder, TEXT("EquipGrid"), ItemSlotClass);
		USizeBox* EquipSize = Builder.Add<USizeBox>(TEXT("EquipSize"));
		EquipSize->SetHeightOverride(Style.ItemSlot);
		EquipSize->SetContent(EquipGrid);
		AddWithGap(*Column, EquipSize, Style.Section);
		UTileView* Grid = ItemTiles(Builder, TEXT("Grid"), ItemSlotClass);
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
	bool CreateItemDetail(UClass* QuickslotBarClass)
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::ItemDetail, UMmoItemDetailWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowNarrow, Style.Dim);
		UTextBlock* Name = Builder.Text(TEXT("NameText"), FText::GetEmpty(), Style.TitleSize);
		Header(Builder, *Column, Name, true);
		UTextBlock* Info = Builder.Text(TEXT("InfoText"), FText::GetEmpty(), Style.SmallSize + 2, false, Style.TextDim);
		AddWithGap(*Column, Info);
		UTextBlock* Stats = Builder.Text(TEXT("StatsText"), FText::GetEmpty(), Style.BodySize);
		AddWithGap(*Column, Stats);
		UTextBlock* Warn = Builder.Text(TEXT("WarnText"), FText::GetEmpty(), Style.SmallSize + 2, false, Style.Negative);
		AddWithGap(*Column, Warn);
		UTextBlock* Desc = Builder.Text(TEXT("DescText"), FText::GetEmpty(), Style.BodySize);
		Desc->SetAutoWrapText(true);
		AddWithGap(*Column, Desc, Style.Section);
		// 입기·벗기의 라벨은 뷰모델이 정하므로 키를 두지 않는다(키가 있으면 언어가 바뀔 때 버튼이 그 문장으로 덮음).
		UMmoButtonWidget* Equip = Primary(Builder.Button(TEXT("EquipButton"), FText::GetEmpty()));
		AddWithGap(*Column, Equip);
		UMmoButtonWidget* Enchant = Builder.Button(TEXT("EnchantButton"), TEXT("detail.enchant"));
		AddWithGap(*Column, Enchant);
		UMmoButtonWidget* Use = Primary(Builder.Button(TEXT("UseButton"), TEXT("detail.use")));
		AddWithGap(*Column, Use);
		UMmoTextBlock* QuickslotTitle = Builder.KeyText(TEXT("QuickslotTitle"), TEXT("detail.quickslot"), Style.SmallSize + 2, false, Style.Label);
		AddWithGap(*Column, QuickslotTitle);
		UMmoQuickslotBarWidget* SlotBar = Builder.Add<UMmoQuickslotBarWidget>(QuickslotBarClass, TEXT("SlotBar"), true);
		AddWithGap(*Column, SlotBar);
		UMmoButtonWidget* Drop = Danger(Builder.Button(TEXT("DropButton"), TEXT("detail.drop")));
		AddWithGap(*Column, Drop);
		return Builder.Save();
	}

	/** 캐릭터 창(31): 제목, 레벨, 경험치, 능력치 넷(여러 줄 글 하나), 닫기. 글은 기반 클래스가 채운다. */
	bool CreateCharacter()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Character, UMmoCharacterWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowNarrow, Style.SideDim, true);
		Header(Builder, *Column, TEXT("character.title"), true);
		AddWithGap(*Column, Builder.Text(TEXT("LevelText"), FText::GetEmpty(), Style.TitleSize, true, Style.Label), 2.f);
		AddWithGap(*Column, Builder.Text(TEXT("ExpText"), FText::GetEmpty(), Style.SmallSize + 1, true, Style.TextDim), 4.f);
		AddWithGap(*Column, Bar(Builder, TEXT("Exp"), Style.Exp, Style.WindowNarrow - Style.PanelPadding * 2.f, 14.f, false), Style.Section);
		// 능력치는 무쇠 판 위에 이름은 왼쪽, 값은 오른쪽으로 맞춘다.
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
		FWidgetBlueprintBuilder Builder(MmoUiPaths::CharacterSelect, UMmoCharacterSelectWidget::StaticClass());
		UVerticalBox* Column = FrontPage(Builder, false);
		UTextBlock* Title = Builder.KeyText(TEXT("Title"), TEXT("select.title"), 40, false, Style.FrontGold);
		Title->SetJustification(ETextJustify::Center);
		AddWithGap(*Column, Title, 10.f);
		FrontRule(Builder, *Column, TEXT("CharacterRule"), 32.f);

		const TCHAR* Order[] = { TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV") };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Order); ++Index)
		{
			UOverlay* RowBox = Builder.Add<UOverlay>(*FString::Printf(TEXT("Row%d"), Index));
			FillFront(*RowBox, FrontButton(Builder.Button(*FString::Printf(TEXT("Slot%dButton"), Index), FText::GetEmpty()), false, 94.f));
			UMmoFrontTrim* Badge = Builder.Add<UMmoFrontTrim>(*FString::Printf(TEXT("Badge%d"), Index));
			Badge->Kind = EMmoFrontTrim::Badge;
			Badge->SetVisibility(ESlateVisibility::HitTestInvisible);
			FillFront(*RowBox, Badge);
			UTextBlock* Number = Builder.Text(*FString::Printf(TEXT("Order%d"), Index), FText::AsCultureInvariant(Order[Index]), 16, false, Style.FrontGold);
			Number->SetJustification(ETextJustify::Center);
			Number->SetMinDesiredWidth(60.f);
			Number->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* Left = RowBox->AddChildToOverlay(Number);
			Left->SetPadding(FMargin(18.f, 0.f, 0.f, 0.f));
			Left->SetVerticalAlignment(VAlign_Center);
			Left->SetHorizontalAlignment(HAlign_Left);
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
		for (int32 Index = 0; Index < UMmoCharacterSelectViewModel::SlotCount; ++Index)
		{
			const FString Button = FString::Printf(TEXT("Slot%dButton"), Index);
		}
		return Builder.Save();
	}

	bool CreateCharacterCreate()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::CharacterCreate, UMmoCharacterCreateWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowNarrow, Style.Dim);
		Header(Builder, *Column, TEXT("create.title"), false);
		UEditableTextBox* NameBox = Builder.Add<UEditableTextBox>(TEXT("NameBox"), true);
		AddWithGap(*Column, NameBox, Style.Section);
		AddWithGap(*Column, Row(Builder, TEXT("Classes"), {
			Builder.Button(TEXT("KnightButton"), TEXT("class.knight")), Builder.Button(TEXT("MageButton"), TEXT("class.mage")),
			Builder.Button(TEXT("ArcherButton"), TEXT("class.archer")) }), Style.Section);
		// 체험 캐릭터(94). 서버가 만들 수 있다고 알렸을 때만 보인다(뷰모델이 정함).
		AddWithGap(*Column, Builder.Button(TEXT("DemoButton"), TEXT("create.demo")), Style.Section);
		UHorizontalBox* Buttons = Row(Builder, TEXT("Buttons"), {
			Builder.Button(TEXT("CancelButton"), TEXT("common.cancel")), Primary(Builder.Button(TEXT("CreateButton"), TEXT("create.create"))) });
		Column->AddChildToVerticalBox(Buttons)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Style.Gap));
		Cast<UVerticalBoxSlot>(Buttons->Slot)->SetHorizontalAlignment(HAlign_Right);
		UTextBlock* Status = Builder.Text(TEXT("StatusText"), FText::GetEmpty(), Style.SmallSize + 2, true);
		Status->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(Status);
		return Builder.Save();
	}

	bool CreateConfirm()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Confirm, UMmoConfirmWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowNarrow, Style.Dim);
		UTextBlock* Message = Builder.Text(TEXT("MessageText"), FText::GetEmpty(), Style.BodySize, true);
		Message->SetAutoWrapText(true);
		AddWithGap(*Column, Message, Style.Section);
		ButtonsAtEnd(*Column, Row(Builder, TEXT("Buttons"), {
			Primary(Builder.Button(TEXT("YesButton"), FText::GetEmpty())), Builder.Button(TEXT("NoButton"), FText::GetEmpty()) }));
		// 두 버튼의 글은 물음마다 달라(예·아니요, 수락·거절, 닫기) 키 없이 만들고 뷰모델이 채운다.
		return Builder.Save();
	}

	/** 파티 창(42): 제목, 파티가 없을 때의 글, 최대 인원만큼의 줄(이름과 내보내기 버튼), 떠나기·닫기. */
	bool CreateParty()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Party, UMmoPartyWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowNarrow, Style.Dim);
		Header(Builder, *Column, TEXT("party.title"), true);
		UMmoTextBlock* Empty = Builder.KeyText(TEXT("EmptyText"), TEXT("party.empty"), Style.BodySize, true);
		Empty->SetVisibility(ESlateVisibility::Collapsed);
		AddWithGap(*Column, Empty);
		for (int32 Index = 0; Index < UMmoPartyWidget::MaxMembers(); ++Index)
		{
			UHorizontalBox* Line = Builder.Add<UHorizontalBox>(*FString::Printf(TEXT("Member%dRow"), Index));
			Line->SetVisibility(ESlateVisibility::Collapsed);
			UHorizontalBoxSlot* NameSlot = Line->AddChildToHorizontalBox(Builder.Text(*FString::Printf(TEXT("Member%dText"), Index), FText::GetEmpty(), Style.BodySize));
			NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			NameSlot->SetVerticalAlignment(VAlign_Center);
			Line->AddChildToHorizontalBox(Danger(Builder.Button(*UMmoPartyWidget::KickName(Index), TEXT("party.kick"))));
			AddWithGap(*Column, Line);
		}
		Column->AddChildToVerticalBox(Builder.Add<USizeBox>(TEXT("Spacer")))->SetPadding(FMargin(0.0f, Style.Section * 0.5f, 0.0f, 0.0f));
		ButtonsAtEnd(*Column, Row(Builder, TEXT("Buttons"), { Danger(Builder.Button(TEXT("LeaveButton"), TEXT("party.leave"))) }));
		for (int32 Index = 0; Index < UMmoPartyWidget::MaxMembers(); ++Index)
		{
		}
		return Builder.Save();
	}

	/** 수량 입력: 제목, 고른 수, −10·−1·+1·+10·최대, 취소·확인. */
	bool CreateQuantity()
	{
		FWidgetBlueprintBuilder Builder(MmoUiPaths::Quantity, UMmoQuantityWidget::StaticClass());
		UVerticalBox* Column = Builder.Window(Style.WindowWide, Style.Dim);
		AddWithGap(*Column, Builder.Text(TEXT("TitleText"), FText::GetEmpty(), Style.TitleSize, true), Style.Section);
		UTextBlock* Value = Builder.Text(TEXT("ValueText"), FText::GetEmpty(), Style.ValueSize, true);
		AddWithGap(*Column, Value, Style.Section);
		Cast<UVerticalBoxSlot>(Value->Slot)->SetHorizontalAlignment(HAlign_Center);
		UHorizontalBox* Steps = Row(Builder, TEXT("Steps"), {
			Builder.Button(TEXT("MinusTenButton"), FText::AsCultureInvariant(TEXT("−10"))), Builder.Button(TEXT("MinusOneButton"), FText::AsCultureInvariant(TEXT("−1"))),
			Builder.Button(TEXT("PlusOneButton"), FText::AsCultureInvariant(TEXT("+1"))), Builder.Button(TEXT("PlusTenButton"), FText::AsCultureInvariant(TEXT("+10"))),
			Builder.Button(TEXT("MaxButton"), TEXT("common.max")) });
		AddWithGap(*Column, Steps, Style.Section);
		Cast<UVerticalBoxSlot>(Steps->Slot)->SetHorizontalAlignment(HAlign_Center);
		ButtonsAtEnd(*Column, Row(Builder, TEXT("Buttons"), {
			Builder.Button(TEXT("CancelButton"), TEXT("common.cancel")), Primary(Builder.Button(TEXT("OkButton"), TEXT("common.ok"))) }));
		for (const TCHAR* Button : { TEXT("MinusTenButton"), TEXT("MinusOneButton") })
		{
		}
		for (const TCHAR* Button : { TEXT("PlusOneButton"), TEXT("PlusTenButton"), TEXT("MaxButton") })
		{
		}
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
		TArray<TPair<int32, FString>> Effects;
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
		}
		UE_LOG(LogMmoCreateWidgets, Display, TEXT("Icons: %d items, %d skills, %d effects."), Items.Num(), Skills.Num(), Effects.Num());
		TMap<FString, UTexture2D*> Imported;
		for (const auto& [Kind, Rows] : { TPair<EMmoIconKind, const TArray<TPair<int32, FString>>*>{ EMmoIconKind::Item, &Items },
				{ EMmoIconKind::Skill, &Skills }, { EMmoIconKind::Effect, &Effects } })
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

int32 UMmoCreateWidgetsCommandlet::Main(const FString& Params)
{
	if (FParse::Param(*Params, TEXT("ClassesOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		return FWidgetBlueprintBuilder::ButtonClass && CreateCharacterCreate() && CreateIcons() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("SlotOnly")))
	{
		return CreateItemSlot() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("GalleryOnly")))
	{
		return FMmoArt::BuildGallery(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/select_gallery.select_gallery"))) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("SelectionOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		Art.Action = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/front_action.front_action"));
		Art.Gallery = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Art/select_gallery.select_gallery"));
		return FWidgetBlueprintBuilder::ButtonClass && Art.Action && Art.Gallery && CreateCharacterSelect() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("FrontOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		return FWidgetBlueprintBuilder::ButtonClass && Art.ImportFront() && CreateLogin() && CreateCharacterSelect() ? 0 : 1;
	}
	// 설정·사망 화면과 팝업(확인, 수량, 캐릭터 만들기)만 다시 만든다. UI 그림을 쓰지 않아 다시 들여오지 않는다.
	if (FParse::Param(*Params, TEXT("MenuOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		return FWidgetBlueprintBuilder::ButtonClass && CreateSettings() && CreateDeath() && CreateConfirm() && CreateQuantity() && CreateCharacterCreate() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("LoadingOnly")))
	{
		return FMmoArt::ImportLoading() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("NoticeOnly")))
	{
		return CreateNotice() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("NameTagOnly")))
	{
		return CreateNameTag() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("ItemOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		UClass* QuickslotBar = MmoUiPaths::ClassOf(MmoUiPaths::QuickslotBar).TryLoadClass<UMmoQuickslotBarWidget>();
		UClass* Slot = FWidgetBlueprintBuilder::ButtonClass && QuickslotBar ? CreateItemSlot() : nullptr;
		return Slot && CreateInventory(Slot) && CreateItemDetail(QuickslotBar) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("SettingsOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		return FWidgetBlueprintBuilder::ButtonClass && CreateSettings() ? 0 : 1;
	}
	// 버튼의 금속 판을 다시 굽고 그 판을 쓰는 버튼 양식 셋만 다시 저장한다. 화면은 양식을 경로로 참조하므로 다시 만들지 않는다.
	if (FParse::Param(*Params, TEXT("PlatesOnly")))
	{
		UMmoButtonWidget* Sample = NewObject<UMmoButtonWidget>(GetTransientPackage(), LoadClass<UMmoButtonWidget>(nullptr, *MmoUiPaths::ClassOf(MmoUiPaths::Button).ToString()));
		return BakePlates() && CommonButtonLook() && Primary(Sample) && Danger(Sample) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("GaugesOnly")))
	{
		return BakeGauges() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("CharacterOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		return FWidgetBlueprintBuilder::ButtonClass && CreateCharacter() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("SkillsOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		UClass* QuickslotBar = MmoUiPaths::ClassOf(MmoUiPaths::QuickslotBar).TryLoadClass<UMmoQuickslotBarWidget>();
		return FWidgetBlueprintBuilder::ButtonClass && QuickslotBar && CreateSkills(QuickslotBar) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("MapOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		return FWidgetBlueprintBuilder::ButtonClass && CreateMap() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("HudOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		UClass* Joystick = MmoUiPaths::ClassOf(MmoUiPaths::Joystick).TryLoadClass<UUserWidget>();
		UClass* Chat = FWidgetBlueprintBuilder::ButtonClass && FParse::Param(*Params, TEXT("RebuildChat"))
			? CreateChat() : MmoUiPaths::ClassOf(MmoUiPaths::Chat).TryLoadClass<UMmoChatWidget>();
		// HUD 배치만 조정할 때 로그인·선택·로딩 화면의 텍스처를 다시 저장하지 않는다.
		if (!FParse::Param(*Params, TEXT("ReuseArt")) && !Art.Import())
		{
			return 1;
		}
		return FWidgetBlueprintBuilder::ButtonClass && Joystick && Chat && CreateHud(Joystick, Chat) ? 0 : 1;
	}
	// 창들(MVVM 3단계의 범위)과 그 창을 넣어 쓰는 HUD·아이템 상세만 다시 만든다. UI 그림도 다시 들여온다(HUD가 씀).
	if (FParse::Param(*Params, TEXT("WindowsOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		UClass* Joystick = MmoUiPaths::ClassOf(MmoUiPaths::Joystick).TryLoadClass<UUserWidget>();
		UClass* Slot = MmoUiPaths::ClassOf(MmoUiPaths::ItemSlot).TryLoadClass<UMmoItemSlotWidget>();
		if (!FWidgetBlueprintBuilder::ButtonClass || !Joystick || !Slot || !Art.Import())
		{
			return 1;
		}
		UClass* QuickslotBar = CreateQuickslotBar();
		UClass* Chat = CreateChat();
		return QuickslotBar && Chat && CreateHud(Joystick, Chat) && CreateSkills(QuickslotBar) && CreateItemDetail(QuickslotBar) && CreateEnchant(Slot) && CreateShop(Slot)
			&& CreateQuest() && CreateCraft(Slot) && CreateStorage(Slot) && CreateCharacter() && CreateParty() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("TradeOnly")))
	{
		FWidgetBlueprintBuilder::ButtonClass = MmoUiPaths::ClassOf(MmoUiPaths::Button).TryLoadClass<UMmoButtonWidget>();
		UClass* Slot = MmoUiPaths::ClassOf(MmoUiPaths::ItemSlot).TryLoadClass<UMmoItemSlotWidget>();
		return FWidgetBlueprintBuilder::ButtonClass && Slot && CreateInventory(Slot) && CreateShop(Slot) ? 0 : 1;
	}
	if (!Art.Import() || !BakePlates() || !BakeGauges())
	{
		UE_LOG(LogMmoCreateWidgets, Error, TEXT("The UI art (mmo/art/ui/, made by mmo/art/ui/source/process.py) is missing."));
		return 1;
	}
	FWidgetBlueprintBuilder::ButtonClass = CreateButton();
	UClass* Joystick = CreateJoystick();
	UClass* ItemSlot = CreateItemSlot();
	UClass* QuickslotBar = CreateQuickslotBar();
	UClass* Chat = CreateChat();
	const bool bOk = FWidgetBlueprintBuilder::ButtonClass && Joystick && ItemSlot && QuickslotBar && Chat && CreateLogin() && CreateCharacterSelect() && CreateCharacterCreate()
		&& CreateHud(Joystick, Chat) && CreateNotice() && CreateNameTag() && CreateSettings() && CreateCharacter() && CreateInventory(ItemSlot) && CreateEnchant(ItemSlot) && CreateSkills(QuickslotBar) && CreateShop(ItemSlot) && CreateCraft(ItemSlot) && CreateQuest() && CreateStorage(ItemSlot) && CreateMap() && CreateParty() && CreateItemDetail(QuickslotBar) && CreateConfirm() && CreateQuantity() && CreateDeath() && CreateIcons();
	return bOk ? 0 : 1;
}

