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

// NullScriptModule::cModule
NullScriptModule::cModule::cModule(deModuleSystem* system) :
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

NullScriptModule::cModule::~cModule()
{
}

void NullScriptModule::cModule::CreateModule()
{
	SetModule(new NullScriptModule(*this));
	if (!GetModule())
	{
		SetErrorCode(eecCreateModuleFailed);
	}
}

// NullScriptModule
NullScriptModule::NullScriptModule(deLoadableModule& loadableModule) :
	deBaseScriptingModule(loadableModule)
{
}

NullScriptModule::~NullScriptModule()
{
}

// Module Management
bool NullScriptModule::Init(const char* scriptDirectory, const char* gameObject)
{
	return true;
}

void NullScriptModule::ShutDown()
{
}

// Peer Management
deBaseScriptingCollider* NullScriptModule::CreateCollider(deCollider* collider)
{
	return new deBaseScriptingCollider;
}

deBaseScriptingConnection* NullScriptModule::CreateConnection(deConnection* connection)
{
	return new deBaseScriptingConnection;
}

deBaseScriptingNetworkState* NullScriptModule::CreateNetworkState(deNetworkState* state)
{
	return new deBaseScriptingNetworkState;
}

deBaseScriptingServer* NullScriptModule::CreateServer(deServer* server)
{
	return new deBaseScriptingServer;
}

deBaseScriptingTouchSensor* NullScriptModule::CreateTouchSensor(deTouchSensor* touchSensor)
{
	return new deBaseScriptingTouchSensor;
}

deBaseScriptingPropField* NullScriptModule::CreatePropField(dePropField* propField)
{
	return new deBaseScriptingPropField;
}

deBaseScriptingParticleEmitterInstance* NullScriptModule::CreateParticleEmitterInstance(
	deParticleEmitterInstance* instance)
{
	return nullptr;
}

deBaseScriptingSoundLevelMeter* NullScriptModule::CreateSoundLevelMeter(deSoundLevelMeter* meter)
{
	return nullptr;
}

deBaseScriptingSpeaker* NullScriptModule::CreateSpeaker(deSpeaker* speaker)
{
	return nullptr;
}

// Events
const char* NullScriptModule::GetSharedDataDir() const
{
	return nullptr;
}

const char* NullScriptModule::GetVFSSharedDataDir() const
{
	return nullptr;
}

bool NullScriptModule::InitGame()
{
	return true;
}

bool NullScriptModule::ExitGame()
{
	return true;
}

bool NullScriptModule::OnFrameUpdate()
{
	return true;
}

bool NullScriptModule::OnResizeRenderWindow()
{
	return true;
}

bool NullScriptModule::SendEvent(deInputEvent* event)
{
	return true;
}

void NullScriptModule::UserRequestQuit()
{
}
