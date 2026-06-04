#include "NullCrashRecoveryModule.h"
#include <dragengine/deEngine.h>
#include <dragengine/common/exceptions.h>
#include <dragengine/systems/deModuleSystem.h>
#include <dragengine/systems/modules/deBaseModule.h>

// NullCrashRecoveryModule::cModule
NullCrashRecoveryModule::cModule::cModule(deModuleSystem* system) :
	deInternalModule(system)
{
	SetName("NullCrashRecovery");
	SetType(deModuleSystem::emtCrashRecovery);
	SetDescription("Null CrashRecovery Module");
	SetAuthor("Epic Games");
	SetVersion("1.0");
	SetDirectoryName("NullCrashRecovery");
	SetDefaultLoggingName();
}

NullCrashRecoveryModule::cModule::~cModule()
{
}

void NullCrashRecoveryModule::cModule::CreateModule()
{
	SetModule(new NullCrashRecoveryModule(*this));
	if (!GetModule())
	{
		SetErrorCode(eecCreateModuleFailed);
	}
}

// NullCrashRecoveryModule
NullCrashRecoveryModule::NullCrashRecoveryModule(deLoadableModule& loadableModule) :
	deBaseCrashRecoveryModule(loadableModule)
{
}

NullCrashRecoveryModule::~NullCrashRecoveryModule()
{
}

bool NullCrashRecoveryModule::Init()
{
	return true;
}

void NullCrashRecoveryModule::CleanUp()
{
}

bool NullCrashRecoveryModule::RecoverFromError()
{
	return false;
}
