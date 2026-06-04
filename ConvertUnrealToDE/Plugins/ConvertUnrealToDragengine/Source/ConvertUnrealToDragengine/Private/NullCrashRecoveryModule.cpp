// Copyright Epic Games, Inc. All Rights Reserved.

#include "NullCrashRecoveryModule.h"
#include <dragengine/deEngine.h>
#include <dragengine/common/exceptions.h>
#include <dragengine/systems/deModuleSystem.h>
#include <dragengine/systems/modules/deBaseModule.h>

// FNullCrashRecoveryModule::cModule
FNullCrashRecoveryModule::cModule::cModule(deModuleSystem* system) :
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

FNullCrashRecoveryModule::cModule::~cModule()
{
}

void FNullCrashRecoveryModule::cModule::CreateModule()
{
	SetModule(new FNullCrashRecoveryModule(*this));
	if (!GetModule())
	{
		SetErrorCode(eecCreateModuleFailed);
	}
}

// FNullCrashRecoveryModule
FNullCrashRecoveryModule::FNullCrashRecoveryModule(deLoadableModule& loadableModule) :
	deBaseCrashRecoveryModule(loadableModule)
{
}

FNullCrashRecoveryModule::~FNullCrashRecoveryModule()
{
}

bool FNullCrashRecoveryModule::Init()
{
	return true;
}

void FNullCrashRecoveryModule::CleanUp()
{
}

bool FNullCrashRecoveryModule::RecoverFromError()
{
	return false;
}
