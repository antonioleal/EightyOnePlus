cmake_minimum_required(VERSION 3.16)

# macOS: one universal program for Apple Silicon and Intel Macs, from Big
# Sur (the first release for Apple Silicon) on.  Must be set before project().
if(CMAKE_HOST_APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Architectures to build for (both: a universal program)")
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS release to run on")
endif()

# EightyOne+'s version: the original EightyOne's (1.41), then a counter of
# its own in three digits, raised with each release of EightyOne+.  The
# About box, the Windows resources, the macOS Info.plist, and the names of
# the dmg, the zips and the Debian, Mint and Arch packages follow it; the
# package changelogs and Slackware's .info say it again (see PORTING.md).
project(EightyOne VERSION 1.41.000 LANGUAGES C CXX)
math(EXPR EO_VERSION_COUNTER "${PROJECT_VERSION_PATCH}")   # 000 -> 0 (Windows resources)

# Upstream code predates C++17 (it uses 'register', implicit conversions, ...).
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_EXTENSIONS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# Upstream forms rely on starting zero-filled (the VCL's TObject.InitInstance):
# TObject::operator new (port/compat/vcl_model.h) memsets them.  GCC treats an
# object's storage as undefined until its constructor runs and may delete that
# memset (GCC 16 does: TParallelPort::OKClick then fclose()d a garbage
# OutFile at start-up); -fno-lifetime-dse keeps it.  Only that optimisation
# changes; compilers without the option are left as they are.
include(CheckCXXCompilerFlag)
if(NOT MSVC)
  check_cxx_compiler_flag(-fno-lifetime-dse EO_HAVE_NO_LIFETIME_DSE)
endif()
if(EO_HAVE_NO_LIFETIME_DSE)
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-lifetime-dse>)
endif()

# A plain char is signed on Windows, which upstream was written for (and on
# x86 and Apple's ARM), but unsigned on ARM Linux (Raspberry Pi): there the
# -1 ("none") upstream keeps in its char settings became 255, e.g. an
# unplugged game controller stayed mapped.  Windows' meaning everywhere.
if(NOT MSVC)
  add_compile_options(-fsigned-char)
endif()
# macOS: C's tentative definitions as ordinary ones (GCC's default since
# version 10), not common symbols, which Apple's linker aligns by their
# size and then has to reduce ("reducing alignment of section
# __DATA,__common": upstream's PlusDDrives is 2.9 MB).
if(APPLE)
  add_compile_options($<$<COMPILE_LANGUAGE:C>:-fno-common>)
endif()

# Upstream's sources are Latin-1: the BASIC listers' keyword lists use '¦'
# (0xA6) as a separator.  Clang warns about every such byte in a string
# (over a thousand warnings, which Terminal shows as <A6>), though it keeps
# the bytes as written, which is what the code compares against.  GCC
# does not warn.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-Wno-invalid-source-encoding)
endif()

# Windows: Visual Studio's compiler.  zlib, SDL3 and wxWidgets are built
# by the project itself as static libraries (tools/windows/build-deps.ps1,
# for the architecture being built: x64 or ARM64), with the static C
# runtime as here, so the program needs no DLLs and no Visual C++
# redistributable.  The script does nothing when they are already built.
if(WIN32)
  if(NOT MSVC)
    message(FATAL_ERROR "On Windows, build with Visual Studio's compiler (tools/build.ps1)")
  endif()
  set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
  string(TOLOWER "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}" EO_WINDOWS_ARCH)
  if(NOT EO_WINDOWS_ARCH MATCHES "^(x64|arm64)$")
    message(FATAL_ERROR "Unsupported Windows architecture '${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}' (x64 or ARM64)")
  endif()
  set(EO_WINDOWS_DEPS ${CMAKE_CURRENT_SOURCE_DIR}/deps/windows-${EO_WINDOWS_ARCH})
  execute_process(COMMAND ${CMAKE_COMMAND} -E env CMAKE=${CMAKE_COMMAND}
                          powershell -NoProfile -ExecutionPolicy Bypass
                          -File ${CMAKE_CURRENT_SOURCE_DIR}/tools/windows/build-deps.ps1
                          -Arch ${EO_WINDOWS_ARCH}
                  RESULT_VARIABLE EO_DEPS_RESULT)
  if(NOT EO_DEPS_RESULT EQUAL 0)
    message(FATAL_ERROR "Building zlib, SDL3 and wxWidgets failed (tools/windows/build-deps.ps1)")
  endif()
  list(PREPEND CMAKE_PREFIX_PATH ${EO_WINDOWS_DEPS})
  file(GLOB EO_ZLIB_LIBRARY ${EO_WINDOWS_DEPS}/lib/*z*.lib)
  set(ZLIB_LIBRARY ${EO_ZLIB_LIBRARY} CACHE FILEPATH "zlib (static)" FORCE)
  set(ZLIB_INCLUDE_DIR ${EO_WINDOWS_DEPS}/include CACHE PATH "zlib's headers" FORCE)

  # Upstream's Latin-1 strings keep their bytes, as GCC and Clang keep them
  # (the port's own sources are ASCII): read and written as Windows-1252,
  # so nothing is converted.  The GUI's targets (property EO_UTF8) take
  # UTF-8 instead, as wxWidgets reads their "\u25B8"-style strings.  POSIX
  # names (strdup, unlink ...) and the C functions Visual Studio calls
  # unsafe are used as they are.  __cplusplus as the standard says (Visual
  # Studio reports C++98 without /Zc:__cplusplus; upstream's SP0256
  # types.h tests it).
  set(eo_utf8 $<BOOL:$<TARGET_PROPERTY:EO_UTF8>>)
  add_compile_options($<IF:${eo_utf8},/utf-8,/source-charset:windows-1252>
                      $<$<NOT:${eo_utf8}>:/execution-charset:windows-1252>
                      /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_WARNINGS /MP
                      $<$<COMPILE_LANGUAGE:CXX>:/Zc:__cplusplus>)
  # libdsk's header wants to know, under WIN32 (which CMake defines), that
  # it is not a DLL; its own Windows config.h says so too.
  add_compile_definitions(NOTWINDLL)
endif()

find_package(ZLIB REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# compile_commands.json for editors (clangd finds build/ automatically)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# No absolute paths in the programs: debug information and __FILE__ name
# sources relative to the build directory, where the programs are (gdb
# finds ../src/..., ../port/... and the generated ./forms/... from there).
# The last map is tried first; the compiler's working directory (the build
# directory) becomes ".".
if(NOT MSVC)
  add_compile_options(-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=..
                      -ffile-prefix-map=${CMAKE_CURRENT_BINARY_DIR}=.
                      $<$<NOT:$<CONFIG:Release>>:-gdwarf-4>)  # DWARF 5 (GCC 11) stores the build directory regardless
endif()

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(PORT ${CMAKE_CURRENT_SOURCE_DIR}/port)

# Same search order as the Borland project's INCLUDEPATH, with the
# compatibility headers (vcl4.h, io.h, windows.h, ...) in front.
set(EO_INCLUDE_DIRS
  ${PORT}/facade
  ${PORT}/core
  ${PORT}/forms
  ${CMAKE_CURRENT_BINARY_DIR}/forms
  ${PORT}/compat
  ${PORT}/host
  ${PORT}
  ${SRC}/Keypad ${SRC}/Joystick ${SRC}/Digitalker ${SRC}/SP0256
  ${SRC}/BasicLoader ${SRC}/BasicLister ${SRC}/Chroma ${SRC}/Spectra
  ${SRC}/RomCartridge ${SRC}/zxpand ${SRC}/cr81 ${SRC}/1541 ${SRC}/IECBus
  ${SRC}/rzx ${SRC}/1772 ${SRC}/ide ${SRC}/libdsk ${SRC}/lib765
  ${SRC}/Spectrum ${SRC}/Ace ${SRC}/tzx ${SRC}/peripherals ${SRC}/Timer
  ${SRC}/zlib/minizip
  ${SRC}/sound ${SRC}/DebugWin ${SRC}/wavtape ${SRC}/zxprinter
  ${SRC}/zx81 ${SRC}/z80
  ${SRC}
)
# Upstream includes <Windows.h>: an alias for file systems that tell case
# apart (on a Mac or Windows it would clash with windows.h, which they find
# by either name).
if(NOT APPLE AND NOT WIN32)
  list(APPEND EO_INCLUDE_DIRS ${PORT}/compat/case-aliases)
endif()
# io.h and direct.h: the Windows C library's names (_open, _getcwd ...) on
# POSIX.  Windows has the real ones, and instead the few POSIX names the
# port uses (port/compat/win: unistd.h, strings.h, dirent.h, and
# eo_posix.h, which every unit of the core includes first).
if(WIN32)
  list(APPEND EO_INCLUDE_DIRS ${PORT}/compat/win)
  set(EO_POSIX_FIRST /FI${PORT}/compat/win/eo_posix.h)
  # Every program: file names and the "A" API in UTF-8, as elsewhere.
  set(EO_WIN_MANIFEST ${PORT}/compat/win/utf8.manifest)
else()
  list(APPEND EO_INCLUDE_DIRS ${PORT}/compat/posix)
  set(EO_POSIX_FIRST)
  set(EO_WIN_MANIFEST)
endif()

# Warnings.  Normally the build is quiet: the warnings below are left out
# because upstream's code is full of them by its style, not its faults.
# EO_ALL_WARNINGS=ON (tools/build.sh -w, tools\build.ps1 -AllWarnings) leaves nothing
# out, and adds -Wextra (MSVC: level 4), for an occasional audit, e.g.
# before a release.  Either way the bundled libraries (libdsk, minizip)
# stay quiet, and so does Clang about upstream's Latin-1 bytes (above).
option(EO_ALL_WARNINGS "Every warning, for an audit: -Wall -Wextra (MSVC /W4) without the build's exceptions" OFF)
if(EO_ALL_WARNINGS)
  if(MSVC)
    set(EO_WARNINGS /W4)
    set(EO_NO_WARNINGS /w)
  else()
    set(EO_WARNINGS -Wall -Wextra)
    set(EO_NO_WARNINGS -w)
  endif()
elseif(MSVC)
  # Level 3, without the conversions upstream's code is full of (int to
  # char, size_t to int, double to float, signed and unsigned compared,
  # constants such as 0xff stored in a char, bool compared with int), nor
  # C++Builder's pragmas (package, resource) or unused variables, as the
  # GCC flags below.
  set(EO_WARNINGS /W3 /wd4244 /wd4267 /wd4305 /wd4018 /wd4146 /wd4800
    /wd4309 /wd4838 /wd4805 /wd4068 /wd4101)
  set(EO_NO_WARNINGS /w)
else()
  set(EO_WARNINGS -Wall -Wno-unknown-pragmas -Wno-unused-variable
    -Wno-unused-but-set-variable -Wno-unused-function -Wno-parentheses
    -Wno-sign-compare -Wno-char-subscripts -Wno-misleading-indentation)
  set(EO_NO_WARNINGS -w)
endif()
# Clang (not GCC) reports private fields that are never used: upstream's
# classes keep fields for the Windows code the port replaces (CMidi's
# fields are used only by sound/midi.cpp).  After -Wall, which turns it on.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT EO_ALL_WARNINGS)
  list(APPEND EO_WARNINGS -Wno-unused-private-field)
endif()

# ---------------------------------------------------------------- libdsk ---
# Bundled copy, built with the port's config.h (src/libdsk/config.h: Linux
# and macOS, or Windows).
# compbz2.c is left out: it is all inside #ifdef HAVE_LIBBZ2, which
# config.h does not set, so it would be an object with no symbols (the
# macOS ranlib warns about those).
set(LIBDSK_SOURCES
  compgz.c compress.c compsq.c crc16.c crctable.c
  drvadisk.c drvcfi.c drvcpcem.c drvmyz80.c drvnwasp.c drvposix.c drvqm.c
  drvrcpm.c
  dskcheck.c dskcmt.c dskdirty.c dskerror.c dskfmt.c dskgeom.c dsklphys.c
  dskopen.c dskpars.c dskread.c dskreprt.c dskretry.c dskrtrd.c dsksecid.c
  dskseek.c dsksgeom.c dskstat.c dsktread.c dsktrkid.c dskwrite.c
  remote.c rpccli.c rpcmap.c rpcpack.c rpcserv.c)
list(TRANSFORM LIBDSK_SOURCES PREPEND ${SRC}/libdsk/)
add_library(eo_libdsk STATIC ${LIBDSK_SOURCES})
target_include_directories(eo_libdsk PUBLIC ${SRC}/libdsk)
target_compile_options(eo_libdsk PRIVATE ${EO_NO_WARNINGS})
if(WIN32)   # src/libdsk/config.h's Windows branch
  target_compile_definitions(eo_libdsk PRIVATE EO_LINUX_PORT)
  target_include_directories(eo_libdsk PRIVATE ${PORT}/compat/win)
  target_compile_options(eo_libdsk PRIVATE ${EO_POSIX_FIRST})
endif()
target_link_libraries(eo_libdsk PUBLIC ZLIB::ZLIB)

# Windows: what eo_posix.h and dirent.h need from the Win32 API, and the
# serial ports and sockets behind comms.cpp, built on their own with the
# real <windows.h> (the core sees the compatibility one).
if(WIN32)
  add_library(eo_win STATIC ${PORT}/compat/win/eo_win.c ${PORT}/compat/win/eo_comms_win.c)
  target_include_directories(eo_win PRIVATE ${PORT}/compat/win)
  target_link_libraries(eo_win PUBLIC shell32 ws2_32)
endif()

# ------------------------------------------------------------- emu core ---
# Every non-form unit of EightyOne.bpr, minus the DirectX/Win32 back ends
# (AccDraw_, sound/SoundDX, sound/midi) which the port replaces, and
# 1541/1541.c, which is all inside #ifdef ENABLE1541 (set nowhere, here or
# upstream), so an object with no symbols.
set(CORE_SOURCES
  z80/z80.c z80/z80_ops.c
  zx81/zx81.cpp zx81/snap.cpp zx81/rompatch.cpp
  zx81/zx80BasicLoader.cpp zx81/zx81BasicLoader.cpp
  Spectrum/spec48.cpp Spectrum/spec48snap.cpp
  Spectrum/specBasicLoader.cpp
  Ace/ace.cpp
  BasicLoader/IBasicLoader.cpp
  BasicLister/IBasicLister.cpp
  zx81/zx80BasicLister.cpp zx81/zx81BasicLister.cpp
  Spectrum/spec48BasicLister.cpp Spectrum/spec128BasicLister.cpp
  zx81config.cpp Utils.cpp symbolstore.cpp kbstatus.cpp floppy.c
  1772/1770disk.c 1772/wd1770.c IECBus/iecbus.c
  Chroma/Chroma.cpp Spectra/Spectra.cpp
  Digitalker/Digitalk.cpp Digitalker/Digitalkdrv.cpp
  SP0256/sp0256.c SP0256/sp0256_012.cpp SP0256/sp0256_al2.cpp SP0256/sp0256drv.cpp
  Joystick/Joystick.cpp Keypad/keypad.cpp
  ide/ide.cpp peripherals/dev8255.c rzx/rzx.c
  RomCartridge/IF2RomCartridge.cpp
  lib765/765drive.c lib765/765dsk.c lib765/765fdc.c lib765/765ldsk.c lib765/error.c
  sound/sound.cpp
  wavtape/WavCInterface.cpp wavtape/WavFile.cpp
  tzx/TZXFILE.cpp tzx/tzxadd.cpp tzx/tzxevent.cpp tzx/tzxEventGeneral.cpp
  tzx/tzxEventMisc.cpp tzx/tzxEventTurbo.cpp tzx/tzxload.cpp tzx/tzxsave.cpp
  zxpand/ZXpand-emu.cpp zxpand/diskio.cpp zxpand/ff.cpp
  zxpand/smbsd.cpp zxpand/wildcard.cpp zxpand/zxpandclass.cpp
  zxpand/zxpandcom.cpp zxpand/zxpandcore.cpp
  zlib/minizip/unzip.c zlib/minizip/ioapi.c
)
list(TRANSFORM CORE_SOURCES PREPEND ${SRC}/)

set(PORT_SOURCES
  ${PORT}/core/display.cpp
  ${PORT}/core/emulator.cpp
  ${PORT}/forms/forms.cpp
  ${PORT}/compat/vcl_model.cpp
  ${PORT}/core/tape.cpp
  ${PORT}/compat/vcl_compat.cpp
  ${PORT}/compat/comms.cpp
  ${PORT}/compat/gdi.cpp
  ${PORT}/host/host.cpp
  ${PORT}/compat/win32_compat.c
  ${PORT}/host/sound_host.cpp
  ${PORT}/host/zxpand_dirlib.cpp
)

# ------------------------------------------------------------ forms ---
# Upstream forms compiled unchanged against the headless VCL.  Their
# controls are created from the .dfm by code generated with dfm2cpp.py.
# The .cpp files are compiled from copies in the build tree so that quoted
# includes of other forms (main_.h, Speed_.h ...) find the facades in
# port/facade instead of the real form headers next to them in src/.
set(FORM_GEN ${CMAKE_CURRENT_BINARY_DIR}/forms)
file(MAKE_DIRECTORY ${FORM_GEN})
set(FORM_SOURCES)

# eo_form(<name> <class> <header> <dfm> [<source.cpp>]): generate <name>_dfm.cpp
# from the .dfm; if a source is given, compile a copy of it with the
# generated header force-included.
function(eo_form name class header dfm)
  add_custom_command(
    OUTPUT ${FORM_GEN}/${name}_dfm.cpp ${FORM_GEN}/${name}_dfm.h
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/dfm2cpp.py
            --dfm ${dfm} --header ${header} --class ${class}
            --include ${header}
            --out ${FORM_GEN}/${name}_dfm.cpp --out-header ${FORM_GEN}/${name}_dfm.h
    DEPENDS ${dfm} ${header} ${CMAKE_CURRENT_SOURCE_DIR}/tools/dfm2cpp.py
    COMMENT "Generating ${name} form from ${dfm}")
  set(sources ${FORM_GEN}/${name}_dfm.cpp)
  if(ARGC GREATER 4)
    configure_file(${ARGV4} ${FORM_GEN}/${name}.cpp COPYONLY)
    if(MSVC)
      set(force_include "/FI${FORM_GEN}/${name}_dfm.h")
    else()
      set(force_include "-include;${FORM_GEN}/${name}_dfm.h")
    endif()
    set_source_files_properties(${FORM_GEN}/${name}.cpp PROPERTIES
      COMPILE_OPTIONS "${force_include}"
      OBJECT_DEPENDS ${FORM_GEN}/${name}_dfm.h)
    list(APPEND sources ${FORM_GEN}/${name}.cpp)
  endif()
  set(FORM_SOURCES ${FORM_SOURCES} ${sources} PARENT_SCOPE)
endfunction()

eo_form(HW_       THW       ${SRC}/HW_.h             ${SRC}/HW_.dfm             ${SRC}/HW_.cpp)
eo_form(kb_       TKb       ${SRC}/kb_.h             ${SRC}/kb_.dfm             ${SRC}/kb_.cpp)
eo_form(SoundForm TMidiForm ${SRC}/sound/SoundForm.h ${SRC}/sound/SoundForm.dfm ${SRC}/sound/SoundForm.cpp)
eo_form(TZXMan    TTZX      ${SRC}/tzx/TZXMan.h      ${SRC}/tzx/TZXMan.dfm      ${SRC}/tzx/TZXMan.cpp)
eo_form(BasicLoaderOptions_ TLoadBasicListingOptionsForm
        ${SRC}/BasicLoader/BasicLoaderOptions_.h ${SRC}/BasicLoader/BasicLoaderOptions_.dfm
        ${SRC}/BasicLoader/BasicLoaderOptions_.cpp)
eo_form(Artifacts_ TArtifacts ${SRC}/Artifacts_.h      ${SRC}/Artifacts_.dfm      ${SRC}/Artifacts_.cpp)
eo_form(Speed_    TSpeed    ${SRC}/Speed_.h          ${SRC}/Speed_.dfm          ${SRC}/Speed_.cpp)
eo_form(wavload_  TWavLoad  ${SRC}/wavtape/wavload_.h  ${SRC}/wavtape/wavload_.dfm ${SRC}/wavtape/wavload_.cpp)
eo_form(Fullscreen TFSSettings ${SRC}/FullScreen.h    ${SRC}/Fullscreen.dfm      ${SRC}/Fullscreen.cpp)
eo_form(Keyboard_ TKeyboard ${SRC}/Keyboard_.h         ${SRC}/Keyboard_.dfm       ${SRC}/Keyboard_.cpp)
eo_form(KeyboardFunctions_ TKeyboardFunctions ${SRC}/KeyboardFunctions_.h ${SRC}/KeyboardFunctions_.dfm ${SRC}/KeyboardFunctions_.cpp)
eo_form(Keypad_   TKeypad128 ${SRC}/Keypad_.h          ${SRC}/Keypad_.dfm         ${SRC}/Keypad_.cpp)
eo_form(MemSave_  TMemSave  ${SRC}/MemSave_.h          ${SRC}/MemSave_.dfm        ${SRC}/MemSave_.cpp)
eo_form(ZipFile_  TZipFile  ${SRC}/ZipFile_.h         ${SRC}/ZipFile_.dfm        ${SRC}/ZipFile_.cpp)
eo_form(About_    TAbout    ${SRC}/About_.h          ${SRC}/About_.dfm          ${SRC}/About_.cpp)
eo_form(tzxEditPause TEditPauseForm ${SRC}/tzx/tzxEditPause.h ${SRC}/tzx/tzxEditPause.dfm ${SRC}/tzx/tzxEditPause.cpp)
eo_form(tzxEditArchive TEditArchiveInfo ${SRC}/tzx/tzxEditArchive.h ${SRC}/tzx/tzxEditArchive.dfm ${SRC}/tzx/tzxEditArchive.cpp)
eo_form(tzxEditText TEditTextForm ${SRC}/tzx/tzxEditText.h ${SRC}/tzx/tzxEditText.dfm ${SRC}/tzx/tzxEditText.cpp)
eo_form(tzxEditHWInfo TEditHWInfoForm ${SRC}/tzx/tzxEditHWInfo.h ${SRC}/tzx/tzxEditHWInfo.dfm ${SRC}/tzx/tzxEditHWInfo.cpp)
eo_form(tzxEditGeneral TEditGeneralForm ${SRC}/tzx/tzxEditGeneral.h ${SRC}/tzx/tzxEditGeneral.dfm ${SRC}/tzx/tzxEditGeneral.cpp)
eo_form(tzxEditData TEditDataForm ${SRC}/tzx/tzxEditData.h ${SRC}/tzx/tzxEditData.dfm ${SRC}/tzx/tzxEditData.cpp)
eo_form(Interface1 TIF1  ${SRC}/Interface1.h      ${SRC}/Interface1.dfm      ${SRC}/Interface1.cpp)
eo_form(Plus3Drives TP3Drive ${SRC}/Plus3Drives.h     ${SRC}/Plus3Drives.dfm     ${SRC}/Plus3Drives.cpp)
eo_form(MakeHDF   TCreateHDF ${SRC}/MakeHDF.h         ${SRC}/MakeHDF.dfm         ${SRC}/MakeHDF.cpp)
eo_form(zxprinter TZXPrinter ${SRC}/zxprinter/zxprinter.h ${SRC}/zxprinter/zxprinter.dfm ${SRC}/zxprinter/zxprinter.cpp)
eo_form(SerialPort TSerialConfig ${SRC}/SerialPort.h  ${SRC}/SerialPort.dfm      ${SRC}/SerialPort.cpp)
eo_form(Parallel  TParallelPort ${SRC}/Parallel.h    ${SRC}/Parallel.dfm        ${SRC}/Parallel.cpp)
eo_form(DebugDbg TDbg ${SRC}/DebugWin/Debug.h ${SRC}/DebugWin/Debug.dfm ${SRC}/DebugWin/Debug.cpp)
eo_form(EditFlagsDbg TEditFlag ${SRC}/DebugWin/EditFlags.h ${SRC}/DebugWin/EditFlags.dfm ${SRC}/DebugWin/EditFlags.cpp)
eo_form(EditValueDbg TEditValue ${SRC}/DebugWin/EditValue_.h ${SRC}/DebugWin/EditValue_.dfm ${SRC}/DebugWin/EditValue_.cpp)
eo_form(HistDbg THistoryBox ${SRC}/DebugWin/Hist.h ${SRC}/DebugWin/Hist.dfm ${SRC}/DebugWin/Hist.cpp)
eo_form(ProfSampEditDbg TProfileSampleEdit ${SRC}/DebugWin/ProfSampEdit.h ${SRC}/DebugWin/ProfSampEdit.dfm ${SRC}/DebugWin/ProfSampEdit.cpp)
eo_form(ProfilePlotDbg TProfilePlot ${SRC}/DebugWin/ProfilePlot_.h ${SRC}/DebugWin/ProfilePlot_.dfm ${SRC}/DebugWin/ProfilePlot_.cpp)
eo_form(ProfilerDbg TProfiler ${SRC}/DebugWin/Profiler.h ${SRC}/DebugWin/Profiler.dfm ${SRC}/DebugWin/Profiler.cpp)
eo_form(SearchSequenceDbg TSearchSequence ${SRC}/DebugWin/SearchSequence_.h ${SRC}/DebugWin/SearchSequence_.dfm ${SRC}/DebugWin/SearchSequence_.cpp)
eo_form(SetBreakpointDbg TSetBreakpoint ${SRC}/DebugWin/SetBreakpoint_.h ${SRC}/DebugWin/SetBreakpoint_.dfm ${SRC}/DebugWin/SetBreakpoint_.cpp)
eo_form(SplashScreen TSplash ${SRC}/SplashScreen.h ${SRC}/SplashScreen.dfm ${SRC}/SplashScreen.cpp)
eo_form(BasicListerOptions TSaveBasicListingOptionsForm ${SRC}/BasicLister/BasicListerOptions_.h ${SRC}/BasicLister/BasicListerOptions_.dfm ${SRC}/BasicLister/BasicListerOptions_.cpp)
eo_form(BasicListingFormatInfo TBasicListingFormatInfoForm ${SRC}/BasicLister/BasicListingFormatInfo_.h ${SRC}/BasicLister/BasicListingFormatInfo_.dfm ${SRC}/BasicLister/BasicListingFormatInfo_.cpp)
eo_form(BasicLister TBasicLister ${SRC}/BasicLister/BasicLister_.h ${SRC}/BasicLister/BasicLister_.dfm ${SRC}/BasicLister/BasicLister_.cpp)
eo_form(SoundOP TSoundOutput ${SRC}/sound/SoundOP.h ${SRC}/sound/SoundOP.dfm ${SRC}/sound/SoundOP.cpp)
eo_form(memoryWindowDbg TMemoryWindow ${SRC}/memoryWindow.h ${SRC}/memoryWindow.dfm ${SRC}/memoryWindow.cpp)
eo_form(LiveMemoryWindowDbg TLiveMemoryWindow ${SRC}/LiveMemoryWindow_.h ${SRC}/LiveMemoryWindow_.dfm ${SRC}/LiveMemoryWindow_.cpp)
eo_form(SymBrowseDbg TSymbolBrowser ${SRC}/SymBrowse.h ${SRC}/SymBrowse.dfm ${SRC}/SymBrowse.cpp)
eo_form(zx97Config TZX97Dialog ${SRC}/zx97Config.h      ${SRC}/zx97Config.dfm      ${SRC}/zx97Config.cpp)
eo_form(main_     TForm1    ${PORT}/facade/main_.h   ${SRC}/main_.dfm)

# ------------------------------------------------------------ resources ---
# Files from port/resources compiled into the programs (tools/bin2c.py).
set(RES_GEN ${CMAKE_CURRENT_BINARY_DIR}/resources)
file(MAKE_DIRECTORY ${RES_GEN})
set(RESOURCE_SOURCES)
function(eo_resource file name)
  add_custom_command(
    OUTPUT ${RES_GEN}/${name}.cpp
    COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tools/bin2c.py
            ${PORT}/resources/${file} ${RES_GEN}/${name}.cpp ${name}
    DEPENDS ${PORT}/resources/${file} ${CMAKE_CURRENT_SOURCE_DIR}/tools/bin2c.py
    COMMENT "Embedding ${file}")
  set(RESOURCE_SOURCES ${RESOURCE_SOURCES} ${RES_GEN}/${name}.cpp PARENT_SCOPE)
endfunction()

eo_resource(zx81.png zx81_png)          # the program's icon and the About box's picture
eo_resource(info.png info_png)          # the hardware dialog's ZXpand "i"

# Replacements for upstream's pictures, as PNGs (see tools/bmp2png.py and
# tools/keyboards/README): port/resources/keyboards/NAME.png replaces the
# keyboard map picture NAME (zx81kb ...), port/resources/pictures/
# FORM.NAME.png the picture NAME of form FORM (HW.ZX80Btn ...).  Each is
# embedded, and a table of them (portPictures, port/forms/forms.cpp) is
# generated: adding a file is enough (the folders are scanned again when
# they change).
file(GLOB PORT_PICTURES CONFIGURE_DEPENDS ${PORT}/resources/keyboards/*.png
                                          ${PORT}/resources/pictures/*.png)
list(SORT PORT_PICTURES)
set(PICTURE_DECLS "")
set(PICTURE_ENTRIES "")
foreach(file ${PORT_PICTURES})
  get_filename_component(pic ${file} NAME_WLE)          # zx81kb, HW.ZX80Btn
  get_filename_component(fname ${file} NAME)
  get_filename_component(dir ${file} DIRECTORY)
  get_filename_component(dir ${dir} NAME)
  string(REPLACE "." "_" sym "${pic}_pic")
  eo_resource(${dir}/${fname} ${sym})
  string(APPEND PICTURE_DECLS "extern const unsigned char ${sym}[];\nextern const unsigned int ${sym}_size;\n")
  string(APPEND PICTURE_ENTRIES "        { \"${pic}\", ${sym}, &${sym}_size },\n")
endforeach()
file(WRITE ${RES_GEN}/port_pictures.cpp.new
  "/* Generated by CMakeLists.txt from port/resources/keyboards and pictures - do not edit. */\n"
  "struct PortPicture { const char* name; const unsigned char* data; const unsigned int* size; };\n"
  "${PICTURE_DECLS}"
  "extern const PortPicture portPictures[];\n"
  "const PortPicture portPictures[] = {\n${PICTURE_ENTRIES}        { 0, 0, 0 }\n};\n")
configure_file(${RES_GEN}/port_pictures.cpp.new ${RES_GEN}/port_pictures.cpp COPYONLY)
list(APPEND RESOURCE_SOURCES ${RES_GEN}/port_pictures.cpp)

add_library(eo_core STATIC ${CORE_SOURCES} ${PORT_SOURCES} ${FORM_SOURCES} ${RESOURCE_SOURCES})
# Internal include path (compatibility headers, facades, upstream sources)
# stays private; users of the library get the emulator API only.
target_include_directories(eo_core PRIVATE ${EO_INCLUDE_DIRS} PUBLIC ${PORT}/core ${PORT}/host)
target_compile_options(eo_core PRIVATE ${EO_WARNINGS} ${EO_POSIX_FIRST})
target_compile_definitions(eo_core PRIVATE EO_LINUX_PORT EO_VERSION="${PROJECT_VERSION}")
if(NOT MSVC)
  # The ZXpand firmware's tables narrow constants (GCC's error without
  # -Wno-narrowing), and it writes directory listings with sprintf, which
  # macOS's SDK marks as deprecated.
  if(EO_ALL_WARNINGS)
    set_source_files_properties(${SRC}/zxpand/zxpandcom.cpp PROPERTIES COMPILE_OPTIONS -Wno-narrowing)
  else()
    set_source_files_properties(${SRC}/zxpand/zxpandcom.cpp PROPERTIES
      COMPILE_OPTIONS "-Wno-narrowing;-Wno-deprecated-declarations")
  endif()
endif()
# minizip is bundled third-party code, in old-style C (function
# definitions without prototypes): built without warnings, as libdsk.
# MSVC would warn that /w overrides the target's level, so there the ones
# it reports are left out by number (at level 3 it reports none).
if(NOT MSVC)
  set_source_files_properties(${SRC}/zlib/minizip/unzip.c ${SRC}/zlib/minizip/ioapi.c
    PROPERTIES COMPILE_OPTIONS "${EO_NO_WARNINGS}")
elseif(EO_ALL_WARNINGS)
  set_source_files_properties(${SRC}/zlib/minizip/unzip.c ${SRC}/zlib/minizip/ioapi.c
    PROPERTIES COMPILE_OPTIONS "/wd4131;/wd4100;/wd4189;/wd4245")
endif()
# minizip's decryption keeps the CRC table as unsigned long, the system
# zlib's get_crc_table() returns z_crc_t (32 bits); ZipFile_.cpp never
# opens password-protected entries, so leave decryption out.
set_source_files_properties(${SRC}/zlib/minizip/unzip.c PROPERTIES COMPILE_DEFINITIONS NOUNCRYPT)
target_link_libraries(eo_core PUBLIC eo_libdsk ZLIB::ZLIB)
if(WIN32)
  target_link_libraries(eo_core PUBLIC eo_win)
endif()

# ---------------------------------------------------------- headless test ---
# Where the ROMs/ directory lives at run time.  By default the source
# tree's src/, compiled in relative to the programs' directory (build/ ->
# ../src), so the tree can be moved; an install sets an absolute path.
# A relative EO_DATADIR (e.g. share/eightyoneplus, as the AppImage uses) is
# taken from the install prefix and compiled in relative to the installed
# program (../share/eightyoneplus), so the install can be moved; the tests
# then still use the source tree.
set(EO_DATADIR "" CACHE STRING "Directory containing ROMs/ and Examples/: absolute, relative to the install prefix, or empty for the source tree")
include(GNUInstallDirs)
file(RELATIVE_PATH EO_SOURCE_DATADIR ${CMAKE_CURRENT_BINARY_DIR} ${SRC})
if(EO_DATADIR AND NOT EO_DATADIR STREQUAL SRC AND NOT IS_ABSOLUTE "${EO_DATADIR}")
  file(RELATIVE_PATH EO_DATADIR_DEFINE /prefix/${CMAKE_INSTALL_BINDIR} /prefix/${EO_DATADIR})
  set(EO_TEST_DATADIR_DEFINE ${EO_SOURCE_DATADIR})
elseif(EO_DATADIR AND NOT EO_DATADIR STREQUAL SRC)
  set(EO_DATADIR_DEFINE "${EO_DATADIR}")
  set(EO_TEST_DATADIR_DEFINE "${EO_DATADIR}")
else()
  set(EO_DATADIR_DEFINE ${EO_SOURCE_DATADIR})
  set(EO_TEST_DATADIR_DEFINE ${EO_SOURCE_DATADIR})
endif()

add_executable(eightyoneplus-headless ${PORT}/headless/main.cpp ${EO_WIN_MANIFEST})
target_link_libraries(eightyoneplus-headless PRIVATE eo_core)
target_include_directories(eightyoneplus-headless PRIVATE ${EO_INCLUDE_DIRS})
target_compile_options(eightyoneplus-headless PRIVATE ${EO_POSIX_FIRST})
target_compile_definitions(eightyoneplus-headless PRIVATE EO_LINUX_PORT)
target_compile_definitions(eightyoneplus-headless PRIVATE EO_DEFAULT_DATADIR="${EO_DATADIR_DEFINE}/")

# ------------------------------------------------------------------ tests ---
enable_testing()
add_executable(eo-core-tests ${PORT}/tests/core_tests.cpp ${EO_WIN_MANIFEST})
target_link_libraries(eo-core-tests PRIVATE eo_core)
if(WIN32)   # the socket test's local server, with the real Winsock
  add_library(eo_test_loopback STATIC ${PORT}/tests/loopback_win.c)
  target_link_libraries(eo_test_loopback PUBLIC ws2_32)
  target_link_libraries(eo-core-tests PRIVATE eo_test_loopback)
endif()
target_include_directories(eo-core-tests PRIVATE ${EO_INCLUDE_DIRS})
target_compile_options(eo-core-tests PRIVATE ${EO_POSIX_FIRST})
target_compile_definitions(eo-core-tests PRIVATE EO_LINUX_PORT)
target_compile_definitions(eo-core-tests PRIVATE EO_DEFAULT_DATADIR="${EO_TEST_DATADIR_DEFINE}/")
add_test(NAME core COMMAND eo-core-tests)

# -------------------------------------------------------------- GUI ---
# wxWidgets 3.2 front end.  Slackware may have wxGTK3 3.0 installed next to
# wxWidgets 3.2 (both SBo); pin wx-config to 3.2.
option(EO_BUILD_GUI "Build the wxWidgets front end" ON)
if(EO_BUILD_GUI AND APPLE)
  # macOS: wxWidgets and SDL3 are built by the project itself as static
  # universal libraries (tools/macos/build-deps.sh, the versions of
  # SlackBuilds.org), so the app needs nothing installed.  The script does
  # nothing when they are already built.
  set(EO_MACOS_DEPS ${CMAKE_CURRENT_SOURCE_DIR}/deps/macos)
  execute_process(COMMAND ${CMAKE_COMMAND} -E env CMAKE=${CMAKE_COMMAND}
                          ${CMAKE_CURRENT_SOURCE_DIR}/tools/macos/build-deps.sh
                  RESULT_VARIABLE EO_DEPS_RESULT)
  if(NOT EO_DEPS_RESULT EQUAL 0)
    message(FATAL_ERROR "Building wxWidgets and SDL3 failed (tools/macos/build-deps.sh)")
  endif()
  list(PREPEND CMAKE_PREFIX_PATH ${EO_MACOS_DEPS})
  set(wxWidgets_CONFIG_EXECUTABLE ${EO_MACOS_DEPS}/bin/wx-config)
  set(wxWidgets_CONFIG_OPTIONS --static=yes)
endif()
# Linux: -DEO_STATIC_DEPS=ON links wxWidgets and SDL3 statically, built by
# tools/linux/build-deps.sh like the macOS ones, and the C++ runtime too,
# so the program needs only GTK 3 and the C library (the AppImage,
# packages/AppImage).  The Linux packages use the system's libraries.
option(EO_STATIC_DEPS "Linux: link wxWidgets, SDL3 and the C++ runtime statically (tools/linux/build-deps.sh)" OFF)
if(EO_BUILD_GUI AND EO_STATIC_DEPS AND NOT APPLE AND NOT WIN32)
  set(EO_LINUX_DEPS ${CMAKE_CURRENT_SOURCE_DIR}/deps/linux-${CMAKE_SYSTEM_PROCESSOR})
  execute_process(COMMAND ${CMAKE_COMMAND} -E env CMAKE=${CMAKE_COMMAND}
                          ${CMAKE_CURRENT_SOURCE_DIR}/tools/linux/build-deps.sh
                  RESULT_VARIABLE EO_DEPS_RESULT)
  if(NOT EO_DEPS_RESULT EQUAL 0)
    message(FATAL_ERROR "Building wxWidgets and SDL3 failed (tools/linux/build-deps.sh)")
  endif()
  list(PREPEND CMAKE_PREFIX_PATH ${EO_LINUX_DEPS})
  set(wxWidgets_CONFIG_EXECUTABLE ${EO_LINUX_DEPS}/bin/wx-config)
  set(wxWidgets_CONFIG_OPTIONS --static=yes)
endif()
if(EO_BUILD_GUI)
  if(WIN32)
    # The CMake package wxWidgets installs (deps/windows-ARCH).
    find_package(wxWidgets 3.2 REQUIRED CONFIG COMPONENTS core base)
    set(wxWidgets_LIBRARIES wx::core wx::base)
  else()
    if(NOT APPLE AND NOT wxWidgets_CONFIG_OPTIONS)
      # 3.2 where several versions are installed (2.8, 3.0, 3.2 side by
      # side); where there is no 3.2 (Arch: 3.4), the default, still >= 3.2.
      find_program(wxWidgets_CONFIG_EXECUTABLE NAMES wx-config)
      if(wxWidgets_CONFIG_EXECUTABLE)
        execute_process(COMMAND ${wxWidgets_CONFIG_EXECUTABLE} --version=3.2 --version
                        RESULT_VARIABLE EO_WX32_RESULT OUTPUT_QUIET ERROR_QUIET)
        if(EO_WX32_RESULT EQUAL 0)
          set(wxWidgets_CONFIG_OPTIONS --version=3.2)
        endif()
      endif()
    endif()
    find_package(wxWidgets 3.2 REQUIRED COMPONENTS core base)
    include(${wxWidgets_USE_FILE})
  endif()
  find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3)

  add_executable(eightyoneplus WIN32 MACOSX_BUNDLE
    ${PORT}/gui/app.cpp
    ${PORT}/gui/mainframe.cpp
    ${PORT}/gui/displaypanel.cpp
    ${PORT}/gui/keymap.cpp
    ${PORT}/gui/audio_sdl.cpp
    ${PORT}/gui/formview.cpp
    ${PORT}/gui/menubar.cpp
    ${PORT}/gui/appicon.cpp
    ${PORT}/gui/gamepads.cpp
    ${PORT}/gui/gallery.cpp)
  if(APPLE)
    # Objective-C++: Cocoa details wxWidgets leaves out.
    enable_language(OBJCXX)
    target_sources(eightyoneplus PRIVATE ${PORT}/gui/macchoice.mm ${PORT}/gui/capture_mac.mm)
    target_sources(eightyoneplus PRIVATE ${PORT}/gui/crashhandler.cpp)
  elseif(WIN32)
    target_sources(eightyoneplus PRIVATE ${PORT}/gui/capture_win.cpp ${PORT}/gui/crashhandler_win.cpp)
    target_link_libraries(eightyoneplus PRIVATE dbghelp)   # the crash report's minidump
    # Icon, version, wxWidgets' resources; the manifest (port/resources/windows).
    set(EO_WIN_RESOURCES ${PORT}/resources/windows)
    configure_file(${EO_WIN_RESOURCES}/EightyOne.rc.in ${CMAKE_CURRENT_BINARY_DIR}/EightyOne.rc @ONLY)
    target_sources(eightyoneplus PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/EightyOne.rc
                                     ${EO_WIN_RESOURCES}/EightyOne.manifest)
    set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/EightyOne.rc PROPERTIES
      OBJECT_DEPENDS ${EO_WIN_RESOURCES}/EightyOne.ico)
    set_target_properties(eightyoneplus PROPERTIES OUTPUT_NAME EightyOnePlus)
  else()
    target_sources(eightyoneplus PRIVATE ${PORT}/gui/capture.cpp ${PORT}/gui/crashhandler.cpp)
  endif()
  set_target_properties(eightyoneplus PROPERTIES EO_UTF8 ON)   # (Windows: see above)
  if(NOT WIN32)
    # Function names in crash reports (crashhandler.cpp).
    set_target_properties(eightyoneplus PROPERTIES ENABLE_EXPORTS ON)
  endif()
  # The form view (and the form gallery) work directly on the headless VCL
  # controls: they alone see the compatibility headers (included after the
  # wx headers).
  if(WIN32)
    # Windows: the system's <windows.h>, <dos.h>, <mmsystem.h> and
    # <winioctl.h> (which wxWidgets includes) must not be ours: these files
    # get the other compatibility headers through forwarding ones.  (Ours
    # still come, quoted, from vcl4.h, in their overlay part:
    # port/compat/windows_overlay.h.)
    set(EO_GUI_COMPAT ${CMAKE_CURRENT_BINARY_DIR}/compat-gui)
    file(GLOB compat_headers RELATIVE ${PORT}/compat ${PORT}/compat/*.h ${PORT}/compat/*.hpp)
    list(REMOVE_ITEM compat_headers windows.h dos.h mmsystem.h winioctl.h)
    foreach(header ${compat_headers})
      file(CONFIGURE OUTPUT ${EO_GUI_COMPAT}/${header}
           CONTENT "#include \"${PORT}/compat/${header}\"\n")
    endforeach()
  else()
    set(EO_GUI_COMPAT ${PORT}/compat)
  endif()
  set_source_files_properties(${PORT}/gui/formview.cpp ${PORT}/gui/menubar.cpp ${PORT}/gui/gallery.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${PORT}/facade;${EO_GUI_COMPAT};${SRC}")
  # The GUI sees only the emulator API, not the Win32/VCL compatibility
  # headers (their macros and type names would clash with wx).
  # (${SRC} for zx81config.h's machine constants only.)
  target_include_directories(eightyoneplus PRIVATE ${PORT}/gui ${SRC})
  target_link_libraries(eightyoneplus PRIVATE eo_core ${wxWidgets_LIBRARIES} SDL3::SDL3)
  if(EO_STATIC_DEPS AND NOT APPLE AND NOT WIN32)
    # --as-needed: only the system libraries the program uses (wxWidgets'
    # link line names libSM and libICE too, which it does not use).
    target_link_options(eightyoneplus PRIVATE -static-libstdc++ -static-libgcc -Wl,--as-needed)
  endif()
  # wxGTK: the form view makes GTK's text boxes as compact as the Windows
  # ones the forms were laid out for (formview.cpp, CompactStyle).
  find_package(PkgConfig)
  if(PkgConfig_FOUND AND NOT APPLE)
    pkg_check_modules(GTK3 IMPORTED_TARGET gtk+-3.0)
    if(GTK3_FOUND)
      target_link_libraries(eightyoneplus PRIVATE PkgConfig::GTK3)
      target_compile_definitions(eightyoneplus PRIVATE EO_HAVE_GTK3)
    endif()
  endif()
  if(APPLE)
    # EightyOnePlus.app: the program in Contents/MacOS, its icon and data (ROMs,
    # examples, documentation) in Contents/Resources, so the app can be
    # moved anywhere, e.g. to /Applications.
    set(EO_BUNDLE_ID "io.github.antonioleal.EightyOnePlus" CACHE STRING "The macOS app's bundle identifier")
    set(EO_PLIST ${CMAKE_CURRENT_BINARY_DIR}/Info.plist)
    configure_file(${PORT}/resources/macos/Info.plist.in ${EO_PLIST} @ONLY)

    # The icon, in every size from port/resources/zx81.png, the program's
    # icon on Linux too (sips and iconutil come with macOS; above its 128
    # pixels it is scaled up).
    set(EO_ICON_PNG ${PORT}/resources/zx81.png)
    set(EO_ICONSET ${CMAKE_CURRENT_BINARY_DIR}/EightyOnePlus.iconset)
    set(EO_ICNS ${CMAKE_CURRENT_BINARY_DIR}/EightyOnePlus.icns)
    set(EO_ICON_COMMANDS)
    foreach(size_name 16:icon_16x16 32:icon_16x16@2x 32:icon_32x32 64:icon_32x32@2x
                      128:icon_128x128 256:icon_128x128@2x 256:icon_256x256 512:icon_256x256@2x
                      512:icon_512x512 1024:icon_512x512@2x)
      string(REPLACE ":" ";" pair ${size_name})
      list(GET pair 0 size)
      list(GET pair 1 name)
      list(APPEND EO_ICON_COMMANDS COMMAND sips -z ${size} ${size} ${EO_ICON_PNG}
                                   --out ${EO_ICONSET}/${name}.png >/dev/null)
    endforeach()
    add_custom_command(OUTPUT ${EO_ICNS}
      COMMAND ${CMAKE_COMMAND} -E make_directory ${EO_ICONSET}
      ${EO_ICON_COMMANDS}
      COMMAND iconutil -c icns -o ${EO_ICNS} ${EO_ICONSET}
      DEPENDS ${EO_ICON_PNG}
      COMMENT "Making the app icon")
    target_sources(eightyoneplus PRIVATE ${EO_ICNS})
    set_source_files_properties(${EO_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(eightyoneplus PROPERTIES
      OUTPUT_NAME EightyOnePlus
      MACOSX_BUNDLE_INFO_PLIST ${EO_PLIST})

    # The data (about 8 MB), brought up to date in the app at every build:
    # rsync copies what changed and, folder by folder, removes what was
    # deleted.  Unpacked copies of the large example disk images are left
    # out (each user's copy of Examples gets them from the .tar.xz on first
    # run).
    set(EO_RESOURCES $<TARGET_BUNDLE_CONTENT_DIR:eightyoneplus>/Resources)
    set(EO_DATA_COMMANDS)
    foreach(dir ROMs "ROM Cartridges" Documentation NV_Memory ZXpand_SD_Card Examples)
      list(APPEND EO_DATA_COMMANDS COMMAND rsync -a --delete
           --exclude divIDETest.hdf --exclude ZXCFTest.hdf --exclude FatTest.vhd
           "${SRC}/${dir}/" "${EO_RESOURCES}/${dir}/")
    endforeach()
    add_custom_target(eightyoneplus-data ALL
      ${EO_DATA_COMMANDS}
      COMMAND rsync -a "${SRC}/Release history.txt" "${EO_RESOURCES}/"
      COMMENT "Updating the data in EightyOnePlus.app"
      VERBATIM)
    add_dependencies(eightyoneplus-data eightyoneplus)
    target_compile_definitions(eightyoneplus PRIVATE EO_DEFAULT_DATADIR="../Resources/")
  else()
    target_compile_definitions(eightyoneplus PRIVATE EO_DEFAULT_DATADIR="${EO_DATADIR_DEFINE}/")
  endif()
  target_compile_options(eightyoneplus PRIVATE ${EO_WARNINGS})

  # The SDL3 game controller source, tested with SDL's virtual gamepad.
  add_executable(eo-gamepad-tests ${PORT}/tests/gamepad_tests.cpp ${PORT}/gui/gamepads.cpp)
  set_target_properties(eo-gamepad-tests PROPERTIES EO_UTF8 ON)
  target_include_directories(eo-gamepad-tests PRIVATE ${PORT}/gui)
  target_link_libraries(eo-gamepad-tests PRIVATE SDL3::SDL3)
  target_compile_options(eo-gamepad-tests PRIVATE ${EO_WARNINGS})
  add_test(NAME gamepads COMMAND eo-gamepad-tests)
endif()

# ------------------------------------------------------------- install ---
# make install: the program, a desktop entry and its icon; with
# -DEO_DATADIR=<dir> (e.g. /usr/share/eightyoneplus, as the Linux packages
# use) also the data it reads there.  Folders the emulator writes
# to (and the examples) are copied to each user's ~/.config/EightyOnePlus on
# first run (seedUserFolders in port/core/emulator.cpp).
if(WIN32)
  # Windows: no install; packages/Windows makes the zip and the MSI from
  # the build (make-zip.ps1, make-msi.ps1).
  return()
endif()
if(APPLE)
  # macOS: the app is self-contained; "cmake --install" puts it in
  # <prefix>/Applications (packages/macOS makes a disk image instead).
  if(EO_BUILD_GUI)
    install(TARGETS eightyoneplus BUNDLE DESTINATION Applications)
  endif()
  return()
endif()
if(EO_BUILD_GUI)
  install(TARGETS eightyoneplus RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
install(FILES ${PORT}/resources/eightyoneplus.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${PORT}/resources/zx81.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/128x128/apps
        RENAME eightyoneplus.png)
if(EO_DATADIR AND NOT EO_DATADIR STREQUAL SRC)
  install(DIRECTORY ${SRC}/ROMs "${SRC}/ROM Cartridges" ${SRC}/Documentation
                    ${SRC}/NV_Memory ${SRC}/ZXpand_SD_Card
          DESTINATION ${EO_DATADIR})
  # Large disk images stay <image>.tar.xz (unpacked into each user's copy
  # of Examples on first run); copies unpacked by older builds are left out.
  install(DIRECTORY ${SRC}/Examples DESTINATION ${EO_DATADIR}
          PATTERN "divIDETest.hdf" EXCLUDE PATTERN "ZXCFTest.hdf" EXCLUDE PATTERN "FatTest.vhd" EXCLUDE)
  install(FILES "${SRC}/Release history.txt" DESTINATION ${EO_DATADIR})
else()
  install(CODE "message(WARNING \"EO_DATADIR not set: the installed program will look for its data in the source tree (${SRC})\")")
endif()
