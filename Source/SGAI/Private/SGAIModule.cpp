#include "Engine/World.h"
#include "Modules/ModuleManager.h"
#include "SGBotController.h"
#include "SGBotProvider.h"
#include "SGBotSubsystem.h"

namespace
{
	/** How game modes in SGGameplay, which cannot see this module, add and remove bots. */
	class FSGBotProvider final : public ISGBotProvider
	{
	public:
		virtual int32 AddBots(UWorld* World, int32 Count, const FString& Profile, uint8 Team) override
		{
			USGBotSubsystem* Bots = World ? World->GetSubsystem<USGBotSubsystem>() : nullptr;
			return Bots ? Bots->AddBots(Count, Profile, Team) : 0;
		}

		virtual void RemoveBots(UWorld* World, int32 Count) override
		{
			if (USGBotSubsystem* Bots = World ? World->GetSubsystem<USGBotSubsystem>() : nullptr)
			{
				Bots->RemoveBots(Count);
			}
		}

		virtual void PrepareRespawn(AController* Controller) override
		{
			ASGBotController* Bot = Cast<ASGBotController>(Controller);
			if (const USGBotSubsystem* Bots = Bot && Bot->GetWorld() ? Bot->GetWorld()->GetSubsystem<USGBotSubsystem>() : nullptr)
			{
				Bots->ChooseStart(Bot);
			}
		}

		virtual int32 GetBotCount(const UWorld* World) const override
		{
			const USGBotSubsystem* Bots = World ? World->GetSubsystem<USGBotSubsystem>() : nullptr;
			return Bots ? Bots->GetBotCount() : 0;
		}
	};

	FSGBotProvider GBotProvider;
}

class FSGAIModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		ISGBotProvider::Register(&GBotProvider);
	}

	virtual void ShutdownModule() override
	{
		ISGBotProvider::Register(nullptr);
	}
};

IMPLEMENT_GAME_MODULE(FSGAIModule, SGAI);
