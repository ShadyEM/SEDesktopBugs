// Copyright Split-E, LLC. All Rights Reserved.
#include <string>
#include <glib.h>
#include <glib/gstdio.h>
#include <App/SESettingsFile.h>
#include <App/SESettingsStore.h>
#include <App/SESettingsValues.h>
#include <App/SEText.h>

namespace SESettingsValuesTools
{
	static constexpr const char* s_szGroup = "Settings";
	static guint s_uiFlush = 0;

	static std::string GetPath()
	{
		return std::string( g_get_user_config_dir() ) + "/SEDesktopBugs/settings.ini";
	}

	static GKeyFile* GetFile()
	{
		static GKeyFile* s_pFile = nullptr;
		if ( s_pFile == nullptr )
		{
			s_pFile = g_key_file_new();
			g_key_file_load_from_file( s_pFile, GetPath().c_str(), G_KEY_FILE_NONE, nullptr );
		}
		return s_pFile;
	}

	static void WriteText( const std::string& _Path, const std::string& _Text )
	{
		char* szFolder = g_path_get_dirname( _Path.c_str() );
		g_mkdir_with_parents( szFolder, 0700 );
		g_free( szFolder );
		GError* pError = nullptr;
		if ( !g_file_set_contents( _Path.c_str(), _Text.c_str(), static_cast<gssize>( _Text.size() ), &pError ) )
		{
			g_warning( "Cannot save %s: %s", _Path.c_str(), pError->message );
			g_error_free( pError );
		}
	}

	static gboolean OnFlush( gpointer )
	{
		s_uiFlush = 0;
		char* szText = g_key_file_to_data( GetFile(), nullptr, nullptr );
		WriteText( GetPath(), szText );
		g_free( szText );
		return G_SOURCE_REMOVE;
	}

	static std::string GetAutostartPath()
	{
		return std::string( g_get_user_config_dir() ) + "/autostart/SEDesktopBugs.desktop";
	}

	/// for the Exec line of a desktop file, which has rules of its own
	static std::string Quote( const char* _szPath )
	{
		std::string Quoted = "\"";
		for ( const char* pChar = _szPath; *pChar != 0; ++pChar )
		{
			switch ( *pChar )
			{
			case '"':
			case '`':
			case '$':
				Quoted += "\\\\";
				break;
			case '\\':
				Quoted += "\\\\\\";
				break;
			case '%':
				Quoted += '%';
				break;
			}
			Quoted += *pChar;
		}
		return Quoted + "\"";
	}
}

using namespace SESettingsValuesTools;

void SESettingsFile::Flush()
{
	if ( s_uiFlush != 0 )
	{
		g_source_remove( s_uiFlush );
		OnFlush( nullptr );
	}
}

int SESettingsValues::Read( const wchar_t* _wszName, int _iFallback )
{
	GError* pError = nullptr;
	const int iValue = g_key_file_get_integer( GetFile(), s_szGroup, SEMakeText( _wszName ).c_str(), &pError );
	const bool bFound = pError == nullptr;
	g_clear_error( &pError );
	return bFound ? iValue : _iFallback;
}

void SESettingsValues::Write( const wchar_t* _wszName, int _iValue )
{
	// different fallbacks for the same thing: nothing is there
	if ( Read( _wszName, 0 ) == _iValue && Read( _wszName, 1 ) == _iValue )
	{
		return;
	}
	g_key_file_set_integer( GetFile(), s_szGroup, SEMakeText( _wszName ).c_str(), _iValue );
	if ( s_uiFlush == 0 )
	{
		// they come in dozens, and a slider sends new ones all the time
		s_uiFlush = g_timeout_add( 300, OnFlush, nullptr );
	}
}

bool SESettingsStore::StartsAtSignIn()
{
	GKeyFile* pEntry = g_key_file_new();
	const bool bThere = g_key_file_load_from_file( pEntry, GetAutostartPath().c_str(), G_KEY_FILE_NONE, nullptr );
	// both are ways in which desktops turn one off without removing it
	const bool bHidden = g_key_file_get_boolean( pEntry, "Desktop Entry", "Hidden", nullptr );
	GError* pError = nullptr;
	const bool bEnabled = g_key_file_get_boolean( pEntry, "Desktop Entry", "X-GNOME-Autostart-enabled", &pError ) || pError != nullptr;
	g_clear_error( &pError );
	g_key_file_free( pEntry );
	return bThere && !bHidden && bEnabled;
}

void SESettingsStore::SetStartsAtSignIn( bool _bStarts )
{
	const std::string Path = GetAutostartPath();
	if ( !_bStarts )
	{
		g_remove( Path.c_str() );
		return;
	}
	char* szProgram = g_file_read_link( "/proc/self/exe", nullptr );
	if ( szProgram != nullptr )
	{
		WriteText( Path, "[Desktop Entry]\nType=Application\nName=SE Desktop Bugs\nExec=" + Quote( szProgram ) + " --tray\nX-GNOME-Autostart-enabled=true\n" );
		g_free( szProgram );
	}
}
