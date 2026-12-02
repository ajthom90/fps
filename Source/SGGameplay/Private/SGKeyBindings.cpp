#include "SGKeyBindings.h"

#include "SGUserSettings.h"

#define LOCTEXT_NAMESPACE "SGKeyBindings"

namespace SGKeyBindings
{
	static constexpr int32 NumActions = static_cast<int32>(ESGBindableAction::Count);

	struct FEntry
	{
		const TCHAR* Name;
		FText Label;
		FKey Default;
	};

	static const FEntry& GetEntry(int32 Index)
	{
		static const FEntry Entries[NumActions] = {
			{ TEXT("MoveForward"), LOCTEXT("MoveForward", "Move forward"), EKeys::W },
			{ TEXT("MoveBack"), LOCTEXT("MoveBack", "Move back"), EKeys::S },
			{ TEXT("MoveLeft"), LOCTEXT("MoveLeft", "Move left"), EKeys::A },
			{ TEXT("MoveRight"), LOCTEXT("MoveRight", "Move right"), EKeys::D },
			{ TEXT("Jump"), LOCTEXT("Jump", "Jump"), EKeys::SpaceBar },
			{ TEXT("Sprint"), LOCTEXT("Sprint", "Sprint (hold)"), EKeys::LeftShift },
			{ TEXT("Fire"), LOCTEXT("Fire", "Fire"), EKeys::LeftMouseButton },
			{ TEXT("Aim"), LOCTEXT("Aim", "Aim down sights (hold)"), EKeys::RightMouseButton },
			{ TEXT("Reload"), LOCTEXT("Reload", "Reload"), EKeys::R },
			{ TEXT("Interact"), LOCTEXT("Interact", "Use (hold)"), EKeys::F },
		};
		return Entries[Index];
	}

	static FString ConfigKey(int32 Index)
	{
		return FString::Printf(TEXT("Key.%s"), GetEntry(Index).Name);
	}

	struct FState
	{
		FKey Keys[NumActions];
		bool bLoaded = false;
		FSimpleMulticastDelegate Changed;
	};

	static FState& GetState()
	{
		static FState State;
		if (!State.bLoaded)
		{
			State.bLoaded = true;
			// A hand-edited file can name a key twice or one that cannot be bound. Saved keys that are
			// valid and not yet taken go in first; the rest get their default, or if a saved key took
			// that, the first default nobody uses, so no two actions ever share a key.
			auto IsTaken = [](const FKey& Key)
			{
				for (const FKey& Used : State.Keys)
				{
					if (Used == Key)
					{
						return true;
					}
				}
				return false;
			};
			for (int32 Index = 0; Index < NumActions; ++Index)
			{
				const FKey Saved(*SGUserSettings::GetString(*ConfigKey(Index)));
				if (IsBindable(Saved) && !IsTaken(Saved))
				{
					State.Keys[Index] = Saved;
				}
			}
			for (int32 Index = 0; Index < NumActions; ++Index)
			{
				if (State.Keys[Index].IsValid())
				{
					continue;
				}
				for (int32 Offset = 0; Offset < NumActions; ++Offset)
				{
					const FKey Candidate = GetEntry((Index + Offset) % NumActions).Default;
					if (!IsTaken(Candidate))
					{
						State.Keys[Index] = Candidate;
						break;
					}
				}
			}
		}
		return State;
	}

	static void Save(int32 Index)
	{
		const FState& State = GetState();
		if (State.Keys[Index] == GetEntry(Index).Default)
		{
			SGUserSettings::RemoveString(*ConfigKey(Index));
		}
		else
		{
			SGUserSettings::SetString(*ConfigKey(Index), State.Keys[Index].GetFName().ToString());
		}
	}
}

FText SGKeyBindings::GetLabel(ESGBindableAction Action)
{
	return GetEntry(static_cast<int32>(Action)).Label;
}

FKey SGKeyBindings::GetKey(ESGBindableAction Action)
{
	return GetState().Keys[static_cast<int32>(Action)];
}

FKey SGKeyBindings::GetDefaultKey(ESGBindableAction Action)
{
	return GetEntry(static_cast<int32>(Action)).Default;
}

bool SGKeyBindings::IsBindable(const FKey& Key)
{
	if (!Key.IsValid() || Key.IsGamepadKey() || Key.IsTouch() || Key.IsAnalog() || !Key.IsBindableInBlueprints())
	{
		return false;
	}
	// Escape opens the menu; Tilde (the ` key) opens the console.
	return Key != EKeys::Escape && Key != EKeys::Tilde;
}

void SGKeyBindings::SetKey(ESGBindableAction Action, const FKey& Key)
{
	FState& State = GetState();
	const int32 Index = static_cast<int32>(Action);
	if (!IsBindable(Key) || State.Keys[Index] == Key)
	{
		return;
	}
	for (int32 Other = 0; Other < NumActions; ++Other)
	{
		if (Other != Index && State.Keys[Other] == Key)
		{
			State.Keys[Other] = State.Keys[Index];
			Save(Other);
		}
	}
	State.Keys[Index] = Key;
	Save(Index);
	State.Changed.Broadcast();
}

void SGKeyBindings::ResetToDefaults()
{
	FState& State = GetState();
	for (int32 Index = 0; Index < NumActions; ++Index)
	{
		State.Keys[Index] = GetEntry(Index).Default;
		Save(Index);
	}
	State.Changed.Broadcast();
}

bool SGKeyBindings::IsKeyInUse(const FKey& Key)
{
	const FState& State = GetState();
	for (int32 Index = 0; Index < NumActions; ++Index)
	{
		if (State.Keys[Index] == Key)
		{
			return true;
		}
	}
	return false;
}

FSimpleMulticastDelegate& SGKeyBindings::OnChanged()
{
	return GetState().Changed;
}

#undef LOCTEXT_NAMESPACE
