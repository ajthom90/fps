#include "Modules/ModuleManager.h"
#include "SGVideoDefaults.h"

class FSGCoreModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override
	{
		// Before the engine starts up and saves its video settings: were any on disk already?
		SGVideoDefaults::NoteStartup();
	}
};

IMPLEMENT_MODULE(FSGCoreModule, SGCore);
