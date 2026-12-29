# The Linux version
find_package( PkgConfig REQUIRED )
find_package( Threads REQUIRED )
pkg_check_modules( SE_X11 REQUIRED IMPORTED_TARGET x11 xext xfixes xrandr xrender xcomposite xdamage )
pkg_check_modules( SE_GTK REQUIRED IMPORTED_TARGET gtk+-3.0 )
pkg_check_modules( SE_PULSE REQUIRED IMPORTED_TARGET libpulse-simple )
find_program( SE_GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED )

# the icon goes into the program, so that it is a single file
set( SE_RESOURCES ${CMAKE_CURRENT_BINARY_DIR}/SEResources.c )
add_custom_command( OUTPUT ${SE_RESOURCES}
	COMMAND ${SE_GLIB_COMPILE_RESOURCES} --sourcedir=${SE_ROOT}/data --generate-source --target=${SE_RESOURCES} ${CMAKE_CURRENT_SOURCE_DIR}/data/SEDesktopBugs.gresource.xml
	DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/data/SEDesktopBugs.gresource.xml ${SE_ROOT}/data/SEDesktopBugs.png
	VERBATIM
)
enable_language( C )

add_library( SEDesktopBugsLinux STATIC
	source/Desktop/SEDesktop.cpp
	source/Desktop/SEDesktopCapture.cpp
	source/Desktop/SEXErrors.cpp
)
target_link_libraries( SEDesktopBugsLinux PUBLIC SEDesktopBugsShared PkgConfig::SE_X11 Threads::Threads )

add_executable( SEDesktopBugs
	source/Main.cpp
	source/App/SEBugsThread.cpp
	source/App/SEMainWindow.cpp
	source/App/SESettingsValues.cpp
	source/App/SETray.cpp
	source/Sound/SESounds.cpp
	${SE_RESOURCES}
)
target_link_libraries( SEDesktopBugs PRIVATE SEDesktopBugsLinux SEDesktopBugsShared PkgConfig::SE_GTK PkgConfig::SE_PULSE ${CMAKE_DL_LIBS} )
# not beside it: CMake has a folder of that name there
set_target_properties( SEDesktopBugs PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin )

# only when asked for: cmake --build build --target SEDesktopTest
add_executable( SEDesktopTest EXCLUDE_FROM_ALL test/SEDesktopTest.cpp )
target_link_libraries( SEDesktopTest PRIVATE SEDesktopBugsLinux SEDesktopBugsShared )
set_target_properties( SEDesktopTest PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin )
