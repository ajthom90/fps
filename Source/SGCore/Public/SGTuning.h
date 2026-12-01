#pragma once

#include "CoreMinimal.h"
#include "UObject/Class.h"

/**
 * Gameplay tuning lives in JSON under Content/Data/Tuning so changes show up in diffs (DESIGN.md 3.1).
 * Each tuned class keeps C++ defaults; the JSON file overrides whichever fields it names.
 * The folder is staged into every build (DefaultGame.ini, DirectoriesToAlwaysStageAsUFS).
 */
namespace SGTuning
{
	/**
	 * Loads Content/Data/Tuning/<RelativePath> into a USTRUCT. Fields missing from the file keep the value
	 * already in OutStruct. Returns false (and logs) when the file is missing or malformed.
	 */
	SGCORE_API bool LoadStruct(const FString& RelativePath, const UScriptStruct* StructType, void* OutStruct);

	template <typename TStruct>
	bool Load(const FString& RelativePath, TStruct& OutStruct)
	{
		return LoadStruct(RelativePath, TStruct::StaticStruct(), &OutStruct);
	}
}
