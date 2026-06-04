// Copyright Epic Games, Inc. All Rights Reserved.

#include "NullScriptModule.h"
#include <dragengine/deEngine.h>
#include <dragengine/systems/deModuleSystem.h>
#include <dragengine/systems/modules/deBaseModule.h>
#include <dragengine/systems/modules/scripting/deBaseScriptingCollider.h>
#include <dragengine/systems/modules/scripting/deBaseScriptingConnection.h>
#include <dragengine/systems/modules/scripting/deBaseScriptingNetworkState.h>
#include <dragengine/systems/modules/scripting/deBaseScriptingServer.h>
#include <dragengine/systems/modules/scripting/deBaseScriptingTouchSensor.h>
#include <dragengine/systems/modules/scripting/deBaseScriptingPropField.h>
#include <dragengine/common/exceptions.h>

// FNullScriptModule::cModule
FNullScriptModule::cModule::cModule(deModuleSystem* system) :
	deInternalModule(system)
{
	SetName("NullScript");
	SetType(deModuleSystem::emtScript);
	SetDescription("Null Scripting Module");
	SetAuthor("Epic Games");
	SetVersion("1.0");
	SetDirectoryName("NullScript");
	SetDefaultLoggingName();
}

FNullScriptModule::cModule::~cModule()
{
}

void FNullScriptModule::cModule::CreateModule()
{
	SetModule(new FNullScriptModule(*this));
	if (!GetModule())
	{
		SetErrorCode(eecCreateModuleFailed);
	}
}

// FNullScriptModule
FNullScriptModule::FNullScriptModule(deLoadableModule& loadableModule) :
	deBaseScriptingModule(loadableModule)
{
}

FNullScriptModule::~FNullScriptModule()
{
}

// Module Management
bool FNullScriptModule::Init(const char* scriptDirectory, const char* gameObject)
{
	return true;
}

void FNullScriptModule::ShutDown()
{
}

// Peer Management
deBaseScriptingCollider* FNullScriptModule::CreateCollider(deCollider* collider)
{
	return new deBaseScriptingCollider;
}

deBaseScriptingConnection* FNullScriptModule::CreateConnection(deConnection* connection)
{
	return new deBaseScriptingConnection;
}

deBaseScriptingNetworkState* FNullScriptModule::CreateNetworkState(deNetworkState* state)
{
	return new deBaseScriptingNetworkState;
}

deBaseScriptingServer* FNullScriptModule::CreateServer(deServer* server)
{
	return new deBaseScriptingServer;
}

deBaseScriptingTouchSensor* FNullScriptModule::CreateTouchSensor(deTouchSensor* touchSensor)
{
	return new deBaseScriptingTouchSensor;
}

deBaseScriptingPropField* FNullScriptModule::CreatePropField(dePropField* propField)
{
	return new deBaseScriptingPropField;
}

deBaseScriptingParticleEmitterInstance* FNullScriptModule::CreateParticleEmitterInstance(
	deParticleEmitterInstance* instance)
{
	return nullptr;
}

deBaseScriptingSoundLevelMeter* FNullScriptModule::CreateSoundLevelMeter(deSoundLevelMeter* meter)
{
	return nullptr;
}

deBaseScriptingSpeaker* FNullScriptModule::CreateSpeaker(deSpeaker* speaker)
{
	return nullptr;
}

// Events
const char* FNullScriptModule::GetSharedDataDir() const
{
	return nullptr;
}

const char* FNullScriptModule::GetVFSSharedDataDir() const
{
	return nullptr;
}

bool FNullScriptModule::InitGame()
{
	return true;
}

bool FNullScriptModule::ExitGame()
{
	return true;
}

bool FNullScriptModule::OnFrameUpdate()
{
	return true;
}

bool FNullScriptModule::OnResizeRenderWindow()
{
	return true;
}

bool FNullScriptModule::SendEvent(deInputEvent* event)
{
	return true;
}

void FNullScriptModule::UserRequestQuit()
{
}
