#include "SGTuning.h"

#include "Dom/JsonObject.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogSGTuning, Log, All);

bool SGTuning::LoadStruct(const FString& RelativePath, const UScriptStruct* StructType, void* OutStruct)
{
	check(StructType && OutStruct);

	const FString FullPath = FPaths::ProjectContentDir() / TEXT("Data/Tuning") / RelativePath;
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *FullPath))
	{
		UE_LOG(LogSGTuning, Warning, TEXT("Tuning file %s not found; using built-in defaults for %s."), *FullPath, *StructType->GetName());
		return false;
	}

	TSharedPtr<FJsonObject> Json;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
	{
		UE_LOG(LogSGTuning, Error, TEXT("Tuning file %s is not valid JSON; using built-in defaults."), *FullPath);
		return false;
	}

	// Only the fields present in the file are written, so C++ defaults fill the gaps.
	if (!FJsonObjectConverter::JsonObjectToUStruct(Json.ToSharedRef(), StructType, OutStruct, 0, 0, /*bStrictMode*/ false))
	{
		UE_LOG(LogSGTuning, Error, TEXT("Tuning file %s does not match %s."), *FullPath, *StructType->GetName());
		return false;
	}

	UE_LOG(LogSGTuning, Log, TEXT("Loaded tuning %s"), *RelativePath);
	return true;
}
