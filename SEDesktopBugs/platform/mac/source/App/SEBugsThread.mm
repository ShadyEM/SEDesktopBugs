// Copyright Split-E, LLC. All Rights Reserved.
#import <Foundation/Foundation.h>
#include <atomic>
#include <pthread.h>
#include <App/SEBugsThread.h>
#include <App/SEMainThread.h>

void SEMainThread::Run( const std::function<void()>& _fnWork )
{
	if ( pthread_main_np() != 0 )
	{
		_fnWork();
		return;
	}
	// not the main queue: that one stands still while a block on it is waiting for us
	const dispatch_semaphore_t pDone = dispatch_semaphore_create( 0 );
	const std::function<void()>* pWork = &_fnWork;
	CFRunLoopPerformBlock( CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
		@autoreleasepool
		{
			( *pWork )();
		}
		dispatch_semaphore_signal( pDone );
	} );
	CFRunLoopWakeUp( CFRunLoopGetMain() );
	dispatch_semaphore_wait( pDone, DISPATCH_TIME_FOREVER );
}

void SEBugsThread::Open()
{
	pthread_setname_np( "SEBugs" );
	pthread_set_qos_class_self_np( QOS_CLASS_USER_INTERACTIVE, 0 );
}

void SEBugsThread::Close()
{
}

void SEBugsThread::PumpMessages()
{
	// they all go to the main thread
}

void SEBugsThread::Join( std::thread* _pThread )
{
	std::atomic<bool> bDone = false;
	std::thread Waiter( [ _pThread, &bDone ]()
	{
		_pThread->join();
		bDone = true;
		CFRunLoopWakeUp( CFRunLoopGetMain() );
	} );
	// closing the overlay is work for this thread
	while ( !bDone )
	{
		CFRunLoopRunInMode( kCFRunLoopDefaultMode, 0.02, true );
	}
	Waiter.join();
}
