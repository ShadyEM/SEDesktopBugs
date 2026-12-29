// Copyright Split-E, LLC. All Rights Reserved.
#include <dlfcn.h>
#include <string>
#include <App/SETray.h>

namespace SETrayConstants
{
	static constexpr const char* s_szName = "SEDesktopBugs";
	/// from app-indicator.h, whose library is loaded by hand so that the app also starts without it
	static constexpr int s_iCategoryApplication = 0;
	static constexpr int s_iStatusActive = 1;
}

using namespace SETrayConstants;

/// the panel is another program, and wants a file
bool SETray::WriteIcon( const char* _szFolder )
{
	GBytes* pIcon = g_resources_lookup_data( "/com/split_e/SEDesktopBugs/SEDesktopBugs.png", G_RESOURCE_LOOKUP_FLAGS_NONE, nullptr );
	if ( pIcon == nullptr )
	{
		return false;
	}
	g_mkdir_with_parents( _szFolder, 0700 );
	const std::string Path = std::string( _szFolder ) + "/" + s_szName + ".png";
	gsize uiSize = 0;
	const char* pData = static_cast<const char*>( g_bytes_get_data( pIcon, &uiSize ) );
	const bool bWritten = g_file_set_contents( Path.c_str(), pData, static_cast<gssize>( uiSize ), nullptr );
	g_bytes_unref( pIcon );
	return bWritten;
}

bool SETray::Initialize( GtkWidget* _pMenu, const char* _szTitle )
{
	void* pLibrary = dlopen( "libayatana-appindicator3.so.1", RTLD_NOW | RTLD_LOCAL );
	pLibrary = pLibrary != nullptr ? pLibrary : dlopen( "libappindicator3.so.1", RTLD_NOW | RTLD_LOCAL );
	if ( pLibrary == nullptr )
	{
		return false;
	}
	const auto fnNew = reinterpret_cast<GObject* ( * )( const char*, const char*, int, const char* )>( dlsym( pLibrary, "app_indicator_new_with_path" ) );
	const auto fnSetStatus = reinterpret_cast<void ( * )( GObject*, int )>( dlsym( pLibrary, "app_indicator_set_status" ) );
	const auto fnSetMenu = reinterpret_cast<void ( * )( GObject*, GtkMenu* )>( dlsym( pLibrary, "app_indicator_set_menu" ) );
	const auto fnSetTitle = reinterpret_cast<void ( * )( GObject*, const char* )>( dlsym( pLibrary, "app_indicator_set_title" ) );
	if ( fnNew == nullptr || fnSetStatus == nullptr || fnSetMenu == nullptr || fnSetTitle == nullptr )
	{
		return false;
	}
	const std::string Folder = std::string( g_get_user_cache_dir() ) + "/" + s_szName;
	WriteIcon( Folder.c_str() );
	// stays for as long as the app does
	GObject* pIndicator = fnNew( s_szName, s_szName, s_iCategoryApplication, Folder.c_str() );
	fnSetTitle( pIndicator, _szTitle );
	fnSetMenu( pIndicator, GTK_MENU( _pMenu ) );
	fnSetStatus( pIndicator, s_iStatusActive );
	return true;
}
