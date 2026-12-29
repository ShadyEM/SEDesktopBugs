// Copyright Split-E, LLC. All Rights Reserved.
#import <Foundation/Foundation.h>
#import <ServiceManagement/ServiceManagement.h>
#include <App/SESettingsStore.h>
#include <App/SESettingsValues.h>
#include <App/SEText.h>

int SESettingsValues::Read( const wchar_t* _wszName, int _iFallback )
{
	NSNumber* pValue = [ NSUserDefaults.standardUserDefaults objectForKey:SEMakeText( _wszName ) ];
	return [ pValue isKindOfClass:NSNumber.class ] ? pValue.intValue : _iFallback;
}

void SESettingsValues::Write( const wchar_t* _wszName, int _iValue )
{
	[ NSUserDefaults.standardUserDefaults setInteger:_iValue forKey:SEMakeText( _wszName ) ];
}

bool SESettingsStore::StartsAtSignIn()
{
	return SMAppService.mainAppService.status == SMAppServiceStatusEnabled;
}

void SESettingsStore::SetStartsAtSignIn( bool _bStarts )
{
	NSError* pError = nil;
	SMAppService* pService = SMAppService.mainAppService;
	if ( !( _bStarts ? [ pService registerAndReturnError:&pError ] : [ pService unregisterAndReturnError:&pError ] ) )
	{
		NSLog( @"Cannot change whether SE Desktop Bugs starts at login: %@", pError );
	}
	if ( _bStarts && pService.status == SMAppServiceStatusRequiresApproval )
	{
		// the user turned it off there before, and only they can turn it on again
		[ SMAppService openSystemSettingsLoginItems ];
	}
}
