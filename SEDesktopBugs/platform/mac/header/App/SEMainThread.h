// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <functional>

/// Windows and most of what goes with them only work on the main thread.
namespace SEMainThread
{
	/// waits until it is done; also while a menu is open and in SEBugsThread::Join
	void Run( const std::function<void()>& _fnWork );
}
