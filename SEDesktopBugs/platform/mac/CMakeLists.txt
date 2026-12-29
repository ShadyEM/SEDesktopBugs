# The Mac version: SE Desktop Bugs.app
enable_language( OBJCXX )
set( CMAKE_OBJCXX_STANDARD 20 )
set( CMAKE_OBJCXX_STANDARD_REQUIRED ON )

set( SE_SIGN_IDENTITY "-" CACHE STRING "Who signs the app. macOS forgets the screen recording permission with every build that is only signed ad hoc, which is what - means." )

# the icon in the sizes that macOS wants, from the one that Windows uses
set( SE_ICON_SOURCE ${SE_ROOT}/data/SEDesktopBugs.png )
set( SE_ICON_SET ${CMAKE_CURRENT_BINARY_DIR}/SEDesktopBugs.iconset )
set( SE_ICON ${CMAKE_CURRENT_BINARY_DIR}/SEDesktopBugs.icns )
add_custom_command( OUTPUT ${SE_ICON}
	COMMAND ${CMAKE_COMMAND} -E make_directory ${SE_ICON_SET}
	COMMAND sips -z 16 16 ${SE_ICON_SOURCE} --out ${SE_ICON_SET}/icon_16x16.png > /dev/null
	COMMAND sips -z 32 32 ${SE_ICON_SOURCE} --out ${SE_ICON_SET}/icon_16x16@2x.png > /dev/null
	COMMAND sips -z 32 32 ${SE_ICON_SOURCE} --out ${SE_ICON_SET}/icon_32x32.png > /dev/null
	COMMAND sips -z 64 64 ${SE_ICON_SOURCE} --out ${SE_ICON_SET}/icon_32x32@2x.png > /dev/null
	COMMAND sips -z 128 128 ${SE_ICON_SOURCE} --out ${SE_ICON_SET}/icon_128x128.png > /dev/null
	COMMAND ${CMAKE_COMMAND} -E copy ${SE_ICON_SOURCE} ${SE_ICON_SET}/icon_128x128@2x.png
	COMMAND ${CMAKE_COMMAND} -E copy ${SE_ICON_SOURCE} ${SE_ICON_SET}/icon_256x256.png
	COMMAND iconutil -c icns -o ${SE_ICON} ${SE_ICON_SET}
	DEPENDS ${SE_ICON_SOURCE}
	VERBATIM
)

add_executable( SEDesktopBugs MACOSX_BUNDLE
	source/Main.mm
	source/App/SEBugsThread.mm
	source/App/SEMainWindow.mm
	source/App/SESettingsValues.mm
	source/Desktop/SEDesktop.mm
	source/Desktop/SEDesktopCapture.mm
	source/Sound/SESounds.cpp
	${SE_ICON}
	${SE_ICON_SOURCE}
)
set_source_files_properties( ${SE_ICON} ${SE_ICON_SOURCE} PROPERTIES MACOSX_PACKAGE_LOCATION Resources )
target_compile_options( SEDesktopBugs PRIVATE -Wno-unused-parameter $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc> )
target_link_libraries( SEDesktopBugs PRIVATE SEDesktopBugsShared
	"-framework AppKit" "-framework AudioToolbox" "-framework Carbon" "-framework CoreMedia" "-framework CoreVideo"
	"-framework Metal" "-framework QuartzCore" "-framework ScreenCaptureKit" "-framework ServiceManagement" )
set_target_properties( SEDesktopBugs PROPERTIES
	OUTPUT_NAME "SE Desktop Bugs"
	RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
	MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/data/Info.plist.in
	MACOSX_BUNDLE_GUI_IDENTIFIER com.split-e.SEDesktopBugs
	MACOSX_BUNDLE_SHORT_VERSION_STRING ${SE_VERSION}
	MACOSX_BUNDLE_BUNDLE_VERSION ${SE_VERSION}
)
add_custom_command( TARGET SEDesktopBugs POST_BUILD
	COMMAND codesign --force --options runtime --sign ${SE_SIGN_IDENTITY} $<TARGET_BUNDLE_DIR:SEDesktopBugs>
	VERBATIM
)
