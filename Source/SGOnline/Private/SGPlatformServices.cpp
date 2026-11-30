#include "SGPlatformServices.h"

namespace
{
	/** Used in editor, on dedicated servers and in builds without a store. */
	class FSGNullPlatformServices final : public ISGPlatformServices
	{
	public:
		virtual FName GetPlatformName() const override { return TEXT("Null"); }
		virtual void UnlockAchievement(FName AchievementId) override {}
		virtual bool HasEntitlement(FName EntitlementId) const override { return false; }
	};

	ISGPlatformServices* GRegisteredServices = nullptr;
}

ISGPlatformServices& ISGPlatformServices::Get()
{
	static FSGNullPlatformServices NullServices;
	return GRegisteredServices ? *GRegisteredServices : NullServices;
}

void ISGPlatformServices::Register(ISGPlatformServices* Implementation)
{
	GRegisteredServices = Implementation;
}
