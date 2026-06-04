// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include <dragengine/systems/modules/deInternalModule.h>
#include <dragengine/systems/modules/input/deBaseInputModule.h>

/**
 * Null Input Module.
 * Provides a no-op input module as input is handled by the Unreal editor.
 */
class FNullInputModule : public deBaseInputModule
{
public:
	class cModule : public deInternalModule
	{
	public:
		using Ref = deTObjectReference<cModule>;
		cModule(deModuleSystem* system);
		
	protected:
		~cModule() override;
		
	public:
		void CreateModule() override;
	};
	
public:
	/** Constructor */
	FNullInputModule(deLoadableModule& loadableModule);
	
	/** Destructor */
	~FNullInputModule() override;
	
	/** Initialize module */
	bool Init() override;
	
	/** Clean up module */
	void CleanUp() override;
	
	// Devices
	/** Number of input devices */
	int GetDeviceCount() override;
	
	/** Information for input device at index */
	deInputDevice::Ref GetDeviceAt(int index) override;
	
	/** Index of device with identifier or -1 if absent */
	int IndexOfDeviceWithID(const char* id) override;
	
	/** Index of button with identifier on device at index or -1 if absent */
	int IndexOfButtonWithID(int device, const char* id) override;
	
	/** Index of axis with identifier on device at index or -1 if absent */
	int IndexOfAxisWithID(int device, const char* id) override;
	
	/** Index of feedback with identifier on device at index or -1 if absent */
	int IndexOfFeedbackWithID(int device, const char* id) override;
	
	/** Button at index on device at index is pressed down */
	bool GetButtonPressed(int device, int button) override;
	
	/** Value of axis at index on device at index */
	float GetAxisValue(int device, int axis) override;
	
	/** Value of feedback at index on device at index */
	float GetFeedbackValue(int device, int feedback) override;
	
	/** Set value of feedback at index on device at index */
	void SetFeedbackValue(int device, int feedback, float value) override;
	
	/** Index of button best matching key code or -1 if not found */
	int ButtonMatchingKeyCode(int device, deInputEvent::eKeyCodes keyCode) override;
	
	/** Index of button best matching character or -1 if not found */
	int ButtonMatchingKeyChar(int device, int character) override;
	
	// Events
	/** Process events */
	void ProcessEvents() override;
	
	/** Get event */
	virtual bool GetEvent(deInputEvent* event);
	
	/** Clear events */
	void ClearEvents() override;
};
