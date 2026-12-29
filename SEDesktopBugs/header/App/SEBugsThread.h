// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <thread>

/// What a system wants from the thread that SEBugs runs on. Each has its own.
namespace SEBugsThread
{
	/// first and last thing on the thread
	void Open();
	void Close();
	/// once a frame on the thread
	void PumpMessages();
	/// for the thread with the windows: waits until the bugs' thread is done, which may need the windows for that
	void Join( std::thread* _pThread );
}
