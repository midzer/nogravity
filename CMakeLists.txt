# No Gravity, for Linux and for the web (see web/build.sh)
cmake_minimum_required(VERSION 3.16)
project(nogravity C CXX)

if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Release, Debug or RelWithDebInfo" FORCE)
endif()

option(SOFTWARE_RENDERER "Render with the CPU instead of OpenGL (native only)" OFF)
option(SANITIZE "Build with the address and undefined behaviour sanitizers (native only)" OFF)
set(SOUND "openal" CACHE STRING "openal, sdl_mixer or none")

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS ON)

file(GLOB ENGINE rlx32/src/*.c rlx32/src/gui_os.cpp)
file(GLOB GAME src/*.c src/*.cpp)

add_executable(nogravity ${ENGINE} ${GAME}
	rlx32/src/_stub.cpp
	rlx32/src/linux/_stublinux.cpp
	rlx32/src/linux/sdl_video.c
	rlx32/src/linux/snd.c
	rlx32/src/linux/bench.c
	rlx32/src/linux/sysdbg.c
	rlx32/src/linux/sysjoy.c
	rlx32/src/linux/syskeyb.c
	rlx32/src/linux/sysmouse.c
	rlx32/src/linux/sysnet.c
	rlx32/src/linux/sysreg.c
	rlx32/src/linux/systime.c
	rlx32/src/linux/systool2.c
	src/Linux/preferences.c)

if(SOFTWARE_RENDERER)
	file(GLOB RENDERER rlx32/src/renderers/v3x_ref/*.c rlx32/src/renderers/gfx_ref/*.c)
	target_sources(nogravity PRIVATE ${RENDERER} rlx32/src/linux/gx_sdl.cpp)
else()
	target_sources(nogravity PRIVATE
		rlx32/src/renderers/opengl/gl_batch.cpp
		rlx32/src/renderers/opengl/gl_gx.cpp
		rlx32/src/renderers/opengl/gl_v3x.cpp
		rlx32/src/renderers/opengl/linux/sdl_gl.cpp)
endif()

target_include_directories(nogravity PRIVATE src rlx32/include rlx32/src rlx32/src/linux rlx32/src/renderers/opengl)
target_compile_definitions(nogravity PRIVATE __LINUX__ $<$<CONFIG:Debug>:_DEBUG>)
# The code relies on wrapping integers and on type punning.
target_compile_options(nogravity PRIVATE -fno-strict-aliasing -fwrapv
	# A Task that nobody waits for never runs, see task.h
	$<$<COMPILE_LANGUAGE:CXX>:-Wno-write-strings -Wno-writable-strings -Werror=unused-result>)

if(EMSCRIPTEN)
	set(PORTS -sUSE_SDL=2 -sUSE_LIBPNG=1 -sUSE_ZLIB=1 -sUSE_OGG=1 -sUSE_VORBIS=1)
	target_compile_options(nogravity PRIVATE ${PORTS})
	target_compile_definitions(nogravity PRIVATE USE_OPENAL)
	target_link_libraries(nogravity PRIVATE ${PORTS} -lopenal -sENVIRONMENT=web
		-sMIN_WEBGL_VERSION=1 -sMAX_WEBGL_VERSION=1
		# Phones like it if the memory doesn't have to grow. The game's data is in JavaScript's memory, not in here.
		-sINITIAL_MEMORY=67108864 -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1048576
		-sFORCE_FILESYSTEM=1 -sEXPORTED_RUNTIME_METHODS=FS_createDataFile,stringToNewUTF8
		-sEXPORTED_FUNCTIONS=_main,_malloc,_free)
	if(CMAKE_BUILD_TYPE STREQUAL "Release")
		target_compile_options(nogravity PRIVATE -O3 -flto)
		target_link_options(nogravity PRIVATE -O3 -flto --closure=1)
	else()
		target_link_options(nogravity PRIVATE -sASSERTIONS=2 -g)
	endif()
else()
	find_package(PkgConfig REQUIRED)
	pkg_check_modules(DEPS REQUIRED IMPORTED_TARGET sdl2 libpng zlib ogg vorbis)
	target_link_libraries(nogravity PRIVATE PkgConfig::DEPS m)
	if(NOT SOFTWARE_RENDERER)
		pkg_check_modules(GL REQUIRED IMPORTED_TARGET gl)
		target_link_libraries(nogravity PRIVATE PkgConfig::GL)
	endif()
	
	if(SOUND STREQUAL "openal")
		pkg_check_modules(OPENAL REQUIRED IMPORTED_TARGET openal)
		target_link_libraries(nogravity PRIVATE PkgConfig::OPENAL)
		target_compile_definitions(nogravity PRIVATE USE_OPENAL)
	elseif(SOUND STREQUAL "sdl_mixer")
		pkg_check_modules(MIXER REQUIRED IMPORTED_TARGET SDL2_mixer)
		target_link_libraries(nogravity PRIVATE PkgConfig::MIXER)
		target_compile_definitions(nogravity PRIVATE USE_SDL_MIXER)
	endif()
endif()

if(SANITIZE)
	target_compile_options(nogravity PRIVATE -fsanitize=address,undefined -fsanitize-recover=address -fno-omit-frame-pointer)
	target_link_options(nogravity PRIVATE -fsanitize=address,undefined -fsanitize-recover=address)
endif()
