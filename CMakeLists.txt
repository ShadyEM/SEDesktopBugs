# Builds SE Desktop Bugs where there is no Visual Studio. Windows uses SEDesktopBugs.sln.
#
# Everything in SEDesktopBugs/header and SEDesktopBugs/source is shared, and does without the system.
# A system brings the rest in SEDesktopBugs/platform/<name>, with headers of the same names as in
# platform/windows, and a CMakeLists.txt that makes the app.
cmake_minimum_required( VERSION 3.21 )
# only macOS reads these two, and only before the project
set( CMAKE_OSX_DEPLOYMENT_TARGET 13.0 CACHE STRING "" )
set( CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" )
project( SEDesktopBugs LANGUAGES CXX )

if( WIN32 )
	message( FATAL_ERROR "Open SEDesktopBugs.sln in Visual Studio on Windows." )
elseif( APPLE )
	set( SE_PLATFORM mac )
else()
	string( TOLOWER ${CMAKE_SYSTEM_NAME} SE_PLATFORM )
endif()

set( SE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/SEDesktopBugs )
set( SE_PLATFORM_ROOT ${SE_ROOT}/platform/${SE_PLATFORM} )
if( NOT EXISTS ${SE_PLATFORM_ROOT}/CMakeLists.txt )
	message( FATAL_ERROR "There is no version for ${SE_PLATFORM} yet: ${SE_PLATFORM_ROOT} is missing." )
endif()

get_property( SE_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG )
if( NOT SE_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE )
	set( CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE )
endif()

set( CMAKE_CXX_STANDARD 20 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )
set( CMAKE_CXX_EXTENSIONS OFF )

file( STRINGS ${SE_ROOT}/data/SEVersion.h SE_VERSION_LINE REGEX "SEDESKTOPBUGS_VERSION_TEXT" )
string( REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" SE_VERSION "${SE_VERSION_LINE}" )

file( GLOB SE_MODES CONFIGURE_DEPENDS ${SE_ROOT}/source/Modes/*.cpp )
add_library( SEDesktopBugsShared STATIC
	${SE_MODES}
	${SE_ROOT}/source/App/SEBugs.cpp
	${SE_ROOT}/source/App/SECreatureTexts.cpp
	${SE_ROOT}/source/App/SEPreview.cpp
	${SE_ROOT}/source/App/SESettingsStore.cpp
	${SE_ROOT}/source/Desktop/SEBodySprite.cpp
	${SE_ROOT}/source/Desktop/SECanvas.cpp
	${SE_ROOT}/source/Desktop/SEDesktopPixels.cpp
	${SE_ROOT}/source/Desktop/SEFilm.cpp
	${SE_ROOT}/source/Desktop/SESolid.cpp
	${SE_ROOT}/source/Desktop/SEWater.cpp
	${SE_ROOT}/source/Sound/SESoundMaker.cpp
	${SE_ROOT}/source/Sound/SESoundMixer.cpp
)
target_include_directories( SEDesktopBugsShared PUBLIC ${SE_PLATFORM_ROOT}/header ${SE_ROOT}/header ${SE_ROOT}/data )
target_compile_options( SEDesktopBugsShared PUBLIC -Wall -Wextra -Wno-missing-field-initializers )

add_subdirectory( ${SE_PLATFORM_ROOT} )
