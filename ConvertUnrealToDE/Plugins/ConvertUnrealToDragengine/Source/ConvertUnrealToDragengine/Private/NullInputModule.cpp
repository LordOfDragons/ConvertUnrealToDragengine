// Copyright Epic Games, Inc. All Rights Reserved.

#include "NullInputModule.h"
#include <dragengine/deEngine.h>
#include <dragengine/systems/deModuleSystem.h>
#include <dragengine/systems/modules/deBaseModule.h>
#include <dragengine/common/exceptions.h>

// FNullInputModule::cModule
FNullInputModule::cModule::cModule(deModuleSystem* system) :
	deInternalModule(system)
{
	SetName("NullInput");
	SetType(deModuleSystem::emtInput);
	SetDescription("Null Input Module");
	SetAuthor("Epic Games");
	SetVersion("1.0");
	SetDirectoryName("NullInput");
	SetDefaultLoggingName();
}

FNullInputModule::cModule::~cModule()
{
}

void FNullInputModule::cModule::CreateModule()
{
	SetModule(new FNullInputModule(*this));
	if (!GetModule())
	{
		SetErrorCode(eecCreateModuleFailed);
	}
}

// FNullInputModule
FNullInputModule::FNullInputModule(deLoadableModule& loadableModule) :
	deBaseInputModule(loadableModule)
{
}

FNullInputModule::~FNullInputModule()
{
}

bool FNullInputModule::Init()
{
	return true;
}

void FNullInputModule::CleanUp()
{
}

// Devices
int FNullInputModule::GetDeviceCount()
{
	return 0;
}

deInputDevice::Ref FNullInputModule::GetDeviceAt(int index)
{
	DETHROW(deeInvalidParam);
}

int FNullInputModule::IndexOfDeviceWithID(const char* id)
{
	return -1;
}

int FNullInputModule::IndexOfButtonWithID(int device, const char* id)
{
	return -1;
}

int FNullInputModule::IndexOfAxisWithID(int device, const char* id)
{
	return -1;
}

int FNullInputModule::IndexOfFeedbackWithID(int device, const char* id)
{
	return -1;
}

bool FNullInputModule::GetButtonPressed(int device, int button)
{
	DETHROW(deeInvalidParam);
}

float FNullInputModule::GetAxisValue(int device, int axis)
{
	DETHROW(deeInvalidParam);
}

float FNullInputModule::GetFeedbackValue(int device, int feedback)
{
	DETHROW(deeInvalidParam);
}

void FNullInputModule::SetFeedbackValue(int device, int feedback, float value)
{
	DETHROW(deeInvalidParam);
}

int FNullInputModule::ButtonMatchingKeyChar(int device, int character)
{
	DETHROW(deeInvalidParam);
}

int FNullInputModule::ButtonMatchingKeyCode(int device, deInputEvent::eKeyCodes keyCode)
{
	DETHROW(deeInvalidParam);
}

// Events
void FNullInputModule::ProcessEvents()
{
}

bool FNullInputModule::GetEvent(deInputEvent* event)
{
	return false;
}

void FNullInputModule::ClearEvents()
{
}
