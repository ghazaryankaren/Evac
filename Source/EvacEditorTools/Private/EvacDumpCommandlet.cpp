#include "EvacDumpCommandlet.h"

#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "UObject/Package.h"
#include "UObject/UObjectHash.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogEvacDump, Log, All);

namespace UE::EvacEditorTools::Private
{
	/** Appends "<object path>.<property>[<index>]=<value>" for every saved property of the object. */
	void DumpObject(UObject* Object, TArray<FString>& OutLines)
	{
		const FString ObjectPath = Object->GetPathName();
		for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
		{
			const FProperty* const Property = *It;
			// Transient values differ from run to run and are not part of the game's content.
			if (Property->HasAnyPropertyFlags(CPF_Transient | CPF_DuplicateTransient))
			{
				continue;
			}
			for (int32 Index = 0; Index < Property->ArrayDim; ++Index)
			{
				FString Value;
				Property->ExportText_InContainer(Index, Value, Object, /*Delta=*/nullptr, Object, PPF_None);
				OutLines.Add(FString::Printf(TEXT("%s.%s[%d]=%s"), *ObjectPath, *Property->GetName(), Index, *Value));
			}
		}
	}

	/** Returns the packages of the game's own assets, sorted. Includes levels and their external actors only if bWithMaps. */
	TArray<FName> FindPackages(const bool bWithMaps)
	{
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		Registry.SearchAllAssets(/*bSynchronousSearch=*/true);

		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(TEXT("/Game/Evac"), Assets, /*bRecursive=*/true);
		if (bWithMaps)
		{
			Registry.GetAssetsByPath(TEXT("/Game/__ExternalActors__/Evac"), Assets, /*bRecursive=*/true);
		}

		TSet<FName> Packages;
		const FTopLevelAssetPath WorldClass = UWorld::StaticClass()->GetClassPathName();
		for (const FAssetData& Asset : Assets)
		{
			if (bWithMaps || Asset.AssetClassPath != WorldClass)
			{
				Packages.Add(Asset.PackageName);
			}
		}
		TArray<FName> Sorted = Packages.Array();
		Sorted.Sort(FNameLexicalLess());
		return Sorted;
	}
}

UEvacDumpCommandlet::UEvacDumpCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UEvacDumpCommandlet::Main(const FString& Params)
{
	using namespace UE::EvacEditorTools::Private;

	FString OutPath;
	if (!FParse::Value(*Params, TEXT("Out="), OutPath))
	{
		UE_LOG(LogEvacDump, Error, TEXT("EvacDump needs -Out=<file>"));
		return 1;
	}
	const bool bWithMaps = FParse::Param(*Params, TEXT("Maps"));

	TArray<FString> Lines;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		UClass* const Class = *It;
		if (Class->GetOutermost()->GetName() == TEXT("/Script/Evac"))
		{
			DumpObject(Class->GetDefaultObject(), Lines);
		}
	}

	const TArray<FName> Packages = FindPackages(bWithMaps);
	for (const FName PackageName : Packages)
	{
		UPackage* const Package = LoadPackage(nullptr, *PackageName.ToString(), LOAD_None);
		if (!IsValid(Package))
		{
			UE_LOG(LogEvacDump, Warning, TEXT("%s does not load"), *PackageName.ToString());
			Lines.Add(FString::Printf(TEXT("%s does not load"), *PackageName.ToString()));
			continue;
		}
		// A mesh fills in some of its properties when its build finishes. Without the wait their values would depend on what
		// loaded first.
		FAssetCompilingManager::Get().FinishAllCompilation();
		ForEachObjectWithPackage(Package, [&Lines](UObject* Object)
		{
			DumpObject(Object, Lines);
			return true;
		});
	}

	Lines.Sort();
	if (!FFileHelper::SaveStringArrayToFile(Lines, *OutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogEvacDump, Error, TEXT("Could not write %s"), *OutPath);
		return 1;
	}
	UE_LOG(LogEvacDump, Display, TEXT("EVAC_DUMP %d lines from %d packages into %s"), Lines.Num(), Packages.Num(), *OutPath);
	return 0;
}
