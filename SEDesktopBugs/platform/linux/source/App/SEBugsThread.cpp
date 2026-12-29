// Copyright Split-E, LLC. All Rights Reserved.
#include <pthread.h>
#include <App/SEBugsThread.h>

void SEBugsThread::Open()
{
	pthread_setname_np( pthread_self(), "SEBugs" );
}

void SEBugsThread::Close()
{
}

void SEBugsThread::PumpMessages()
{
	// SEDesktop::BeginFrame takes them from its own connection
}

void SEBugsThread::Join( std::thread* _pThread )
{
	_pThread->join();
}
