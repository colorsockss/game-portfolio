#include "UiWidgetBlueprintBuilder.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "HAL/FileManager.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogUiWidgetBuilder, Log, All);

FUiWidgetBlueprintBuilder::FUiWidgetBlueprintBuilder(const TCHAR* InPackageName, UClass* ParentClass)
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

void FUiWidgetBlueprintBuilder::SetRoot(UWidget* Root)
{
	Blueprint->WidgetTree->RootWidget = Root;
}

bool FUiWidgetBlueprintBuilder::Save()
{
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	if (Blueprint->Status == BS_Error)
	{
		UE_LOG(LogUiWidgetBuilder, Error, TEXT("%s did not compile."), *PackageName);
		return false;
	}
	FAssetRegistryModule::AssetCreated(Blueprint);
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	if (!UPackage::SavePackage(Blueprint->GetPackage(), Blueprint, *Filename, Args))
	{
		UE_LOG(LogUiWidgetBuilder, Error, TEXT("Could not save %s."), *Filename);
		return false;
	}
	UE_LOG(LogUiWidgetBuilder, Display, TEXT("Created %s"), *PackageName);
	return true;
}
