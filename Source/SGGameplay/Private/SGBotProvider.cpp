#include "SGBotProvider.h"

namespace
{
	ISGBotProvider* GRegisteredBotProvider = nullptr;
}

ISGBotProvider* ISGBotProvider::Get()
{
	return GRegisteredBotProvider;
}

void ISGBotProvider::Register(ISGBotProvider* Implementation)
{
	GRegisteredBotProvider = Implementation;
}
