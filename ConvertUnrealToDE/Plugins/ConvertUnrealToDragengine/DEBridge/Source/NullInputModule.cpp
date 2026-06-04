#include "NullInputModule.h"
#include <dragengine/deEngine.h>
#include <dragengine/systems/deModuleSystem.h>
#include <dragengine/systems/modules/deBaseModule.h>
#include <dragengine/common/exceptions.h>

// NullInputModule::cModule
NullInputModule::cModule::cModule(deModuleSystem* system) :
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

NullInputModule::cModule::~cModule()
{
}

void NullInputModule::cModule::CreateModule()
{
	SetModule(new NullInputModule(*this));
	if (!GetModule())
	{
		SetErrorCode(eecCreateModuleFailed);
	}
}

// NullInputModule
NullInputModule::NullInputModule(deLoadableModule& loadableModule) :
	deBaseInputModule(loadableModule)
{
}

NullInputModule::~NullInputModule()
{
}

bool NullInputModule::Init()
{
	return true;
}

void NullInputModule::CleanUp()
{
}

// Devices
int NullInputModule::GetDeviceCount()
{
	return 0;
}

deInputDevice::Ref NullInputModule::GetDeviceAt(int index)
{
	DETHROW(deeInvalidParam);
}

int NullInputModule::IndexOfDeviceWithID(const char* id)
{
	return -1;
}

int NullInputModule::IndexOfButtonWithID(int device, const char* id)
{
	return -1;
}

int NullInputModule::IndexOfAxisWithID(int device, const char* id)
{
	return -1;
}

int NullInputModule::IndexOfFeedbackWithID(int device, const char* id)
{
	return -1;
}

bool NullInputModule::GetButtonPressed(int device, int button)
{
	DETHROW(deeInvalidParam);
}

float NullInputModule::GetAxisValue(int device, int axis)
{
	DETHROW(deeInvalidParam);
}

float NullInputModule::GetFeedbackValue(int device, int feedback)
{
	DETHROW(deeInvalidParam);
}

void NullInputModule::SetFeedbackValue(int device, int feedback, float value)
{
	DETHROW(deeInvalidParam);
}

int NullInputModule::ButtonMatchingKeyChar(int device, int character)
{
	DETHROW(deeInvalidParam);
}

int NullInputModule::ButtonMatchingKeyCode(int device, deInputEvent::eKeyCodes keyCode)
{
	DETHROW(deeInvalidParam);
}

// Events
void NullInputModule::ProcessEvents()
{
}

bool NullInputModule::GetEvent(deInputEvent* event)
{
	return false;
}

void NullInputModule::ClearEvents()
{
}
