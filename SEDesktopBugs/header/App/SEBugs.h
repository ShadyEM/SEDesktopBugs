// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <Desktop/SEDesktop.h>
#include <Modes/SEMode.h>
#include <Modes/SEPool.h>
#include <Modes/SEToolbox.h>
#include <Sound/SESounds.h>

/// Runs the chosen mode over the desktop on a thread of its own, so that windows and menus never hold it up.
class SEBugs
{
public:
	~SEBugs();

	/// _fnOnScreen is called on the bugs' thread: false when the desktop cannot be drawn on for now, true when it can again
	/// _fnToolTaken is called on that thread too, with the eSETool that the user holds now
	void Initialize( std::function<void( bool )> _fnOnScreen, std::function<void( int )> _fnToolTaken );
	void Start();
	void Stop();
	/// takes effect with the next frame
	void SetSettings( const SEBugsSettings* _pSettings );
	/// an eSETool; the overlay then has the mouse until the user puts it away
	void TakeTool( int _iTool );

	bool IsRunning() const
	{
		return m_Thread.joinable();
	}

private:
	void ThreadMain();
	bool OpenDesktop();
	void RunFrames();
	/// only while the material is water
	void UpdatePool( const SEBugsSettings* _pSettings, float _fDeltaTime );
	/// takes the bugs, the tool and all damage off the desktop
	void ClearDesktop();
	void UpdateTool( const SEModeContext* _pContext );

	std::function<void( bool )> m_fnOnScreen;
	std::function<void( int )> m_fnToolTaken;
	std::thread m_Thread;
	/// eSETool_Count when the user has not asked for another
	std::atomic<int> m_iWantedTool = eSETool_Count;
	std::atomic<bool> m_bStop = false;
	std::mutex m_SettingsMutex;
	SEBugsSettings m_Settings;

	/// from here on, only for the thread
	SEDesktop m_Desktop;
	std::unique_ptr<SEMode> m_pMode;
	std::unique_ptr<SESounds> m_pSounds;
	std::unique_ptr<SEToolbox> m_pToolbox;
	std::unique_ptr<SEPool> m_pPool;
	/// something may be out
	bool m_bBugs = false;
	int m_iTool = eSETool_None;
	int m_iMode = -1;
};
