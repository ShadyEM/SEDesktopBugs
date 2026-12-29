// Copyright Split-E, LLC. All Rights Reserved.
#pragma once
#include <gtk/gtk.h>

/// The icon in the panel. GNOME only shows it with the AppIndicator extension, which Ubuntu has; without the
/// library for it there is no icon, and starting the app again is the way back to its window.
class SETray
{
public:
	/// keeps the menu; false when there is no library for it
	bool Initialize( GtkWidget* _pMenu, const char* _szTitle );

private:
	static bool WriteIcon( const char* _szFolder );
};
