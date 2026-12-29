// Copyright Split-E, LLC. All Rights Reserved.
#include <windows.h>
#include <objbase.h>
#include <App/SEBugsThread.h>

namespace SEBugsThreadTools
{
	static thread_local bool s_bCom = false;
}

void SEBugsThread::Open()
{
	SEBugsThreadTools::s_bCom = SUCCEEDED( CoInitializeEx( nullptr, COINIT_MULTITHREADED ) );
}

void SEBugsThread::Close()
{
	if ( SEBugsThreadTools::s_bCom )
	{
		CoUninitialize();
		SEBugsThreadTools::s_bCom = false;
	}
}

void SEBugsThread::PumpMessages()
{
	MSG Message = {};
	while ( PeekMessageW( &Message, nullptr, 0, 0, PM_REMOVE ) )
	{
		TranslateMessage( &Message );
		DispatchMessageW( &Message );
	}
}

void SEBugsThread::Join( std::thread* _pThread )
{
	// closing the overlay may send messages to our other windows and wait, so keep answering here
	const HANDLE hThread = _pThread->native_handle();
	while ( MsgWaitForMultipleObjects( 1, &hThread, FALSE, INFINITE, QS_SENDMESSAGE ) == WAIT_OBJECT_0 + 1 )
	{
		MSG Message = {};
		PeekMessageW( &Message, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE );
	}
	_pThread->join();
}
