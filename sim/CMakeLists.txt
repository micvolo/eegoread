# Host simulator: builds the real CrossPoint firmware for macOS/Linux with
# simulated hardware (framebuffer -> image, buttons/touch from a local web UI,
# SD card -> sim/sdcard). Host-only; not part of any firmware build.
cmake_minimum_required(VERSION 3.20)
project(crosspoint_sim C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(SDK ${ROOT}/freeink-sdk/libs)
set(LIBDEPS ${ROOT}/.pio/libdeps/eego_a4)
set(SIM ${CMAKE_CURRENT_SOURCE_DIR})

find_package(Python3 REQUIRED COMPONENTS Interpreter)
file(GLOB I18N_YAML CONFIGURE_DEPENDS ${ROOT}/lib/I18n/translations/*.yaml)
file(GLOB_RECURSE I18N_INPUTS CONFIGURE_DEPENDS
  ${ROOT}/src/*.h ${ROOT}/src/*.cpp ${ROOT}/lib/*.h ${ROOT}/lib/*.cpp)
list(FILTER I18N_INPUTS EXCLUDE REGEX "/lib/I18n/I18n(Keys|Strings)\\.(h|cpp)$")
set(I18N_GENERATED ${ROOT}/lib/I18n/I18nKeys.h ${ROOT}/lib/I18n/I18nStrings.h
                   ${ROOT}/lib/I18n/I18nStrings.cpp)
add_custom_command(OUTPUT ${I18N_GENERATED}
  COMMAND ${Python3_EXECUTABLE} ${ROOT}/scripts/gen_i18n.py --strip-unused --builtin-langs all
  WORKING_DIRECTORY ${ROOT}
  DEPENDS ${ROOT}/scripts/gen_i18n.py ${I18N_YAML} ${I18N_INPUTS}
  COMMENT "Generate current firmware translations")
add_custom_target(sim-i18n DEPENDS ${I18N_GENERATED})

# ---- sources ---------------------------------------------------------------
file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS ${ROOT}/src/*.cpp)

file(GLOB_RECURSE LIB_SOURCES CONFIGURE_DEPENDS ${ROOT}/lib/*.cpp ${ROOT}/lib/*.c)
list(APPEND LIB_SOURCES ${ROOT}/lib/I18n/I18nStrings.cpp)
list(REMOVE_DUPLICATES LIB_SOURCES)
list(FILTER LIB_SOURCES EXCLUDE REGEX "/lib/hal/")
list(FILTER LIB_SOURCES EXCLUDE REGEX "/test/")
list(FILTER LIB_SOURCES EXCLUDE REGEX "/scripts/")
list(FILTER LIB_SOURCES EXCLUDE REGEX "/lib/miniz/third_party/")  # #included by miniz_impl.c
# expat: only the three translation units (the rest are #included).
list(FILTER LIB_SOURCES EXCLUDE REGEX "/lib/expat/xmltok_(impl|ns)\\.c$")

# Replaced by sim/hal stubs: network servers, OTA/flash and USB-JTAG plumbing.
list(FILTER APP_SOURCES EXCLUDE REGEX "/src/network/(CrossPointWebServer|WebDAVHandler|OtaUpdater|FirmwareFlasher|OtaBootSwitch)\\.cpp$")
list(FILTER APP_SOURCES EXCLUDE REGEX "/src/platform/UsbSerialJtagHandoff\\.cpp$")

set(SDK_LIBS
  assets/ImageToneMapper
  assets/ProgressiveJpeg
  book/ContentProtection
  font/FreeInkFont
  ui/FreeInkUI
  network/CatalogList
  network/JsonSax
  network/Opds
  network/SecureNet
  hardware/MemoryManager
)
set(SDK_SOURCES)
foreach(l ${SDK_LIBS})
  file(GLOB_RECURSE s CONFIGURE_DEPENDS ${SDK}/${l}/src/*.cpp ${SDK}/${l}/src/*.c)
  list(APPEND SDK_SOURCES ${s})
endforeach()
list(FILTER SDK_SOURCES EXCLUDE REGEX "/WolfsslCrypto\\.cpp$")

set(THIRD_PARTY_SOURCES
  ${LIBDEPS}/PNGdec/src/PNGdec.cpp
  ${LIBDEPS}/PNGdec/src/adler32.c
  ${LIBDEPS}/PNGdec/src/crc32.c
  ${LIBDEPS}/PNGdec/src/infback.c
  ${LIBDEPS}/PNGdec/src/inffast.c
  ${LIBDEPS}/PNGdec/src/inflate.c
  ${LIBDEPS}/PNGdec/src/inftrees.c
  ${LIBDEPS}/PNGdec/src/zutil.c
  ${LIBDEPS}/JPEGDEC/src/JPEGDEC.cpp
  ${LIBDEPS}/AnimatedGIF/src/AnimatedGIF.cpp
  ${LIBDEPS}/QRCode/src/qrcode.c
)

file(GLOB SIM_SOURCES CONFIGURE_DEPENDS ${SIM}/hal/*.cpp ${SIM}/host/*.cpp)
# Portable HAL pieces reused as-is.
list(APPEND SIM_SOURCES ${ROOT}/lib/hal/HalMemory.cpp)

add_executable(crosspoint-sim
  ${APP_SOURCES} ${LIB_SOURCES} ${SDK_SOURCES} ${THIRD_PARTY_SOURCES} ${SIM_SOURCES})
add_dependencies(crosspoint-sim sim-i18n)

# ---- include paths -----------------------------------------------------------
# Simulator stubs first so they shadow Arduino/ESP-IDF headers.
set(INCLUDES ${SIM}/stubs ${SIM}/hal ${ROOT}/src ${ROOT}/lib/hal)
file(GLOB LIB_DIRS LIST_DIRECTORIES true ${ROOT}/lib/*)
foreach(d ${LIB_DIRS})
  if(IS_DIRECTORY ${d})
    list(APPEND INCLUDES ${d})
    if(IS_DIRECTORY ${d}/include)
      list(APPEND INCLUDES ${d}/include)
    endif()
    if(IS_DIRECTORY ${d}/src)
      list(APPEND INCLUDES ${d}/src)
    endif()
  endif()
endforeach()
file(GLOB SDK_DIRS LIST_DIRECTORIES true ${SDK}/*/*)
foreach(d ${SDK_DIRS})
  if(IS_DIRECTORY ${d}/include)
    list(APPEND INCLUDES ${d}/include)
  endif()
endforeach()
list(APPEND INCLUDES
  ${SDK}/font/FreeInkFont/third_party/stb
  ${SDK}/font/FreeInkFont/third_party/freetype/include
  ${LIBDEPS}/ArduinoJson/src
  ${LIBDEPS}/PNGdec/src
  ${LIBDEPS}/JPEGDEC/src
  ${LIBDEPS}/AnimatedGIF/src
  ${LIBDEPS}/QRCode/src
)
target_include_directories(crosspoint-sim PRIVATE ${INCLUDES})

# ---- configuration (mirrors [env:eego_a4] + [base]) -------------------------
target_compile_definitions(crosspoint-sim PRIVATE
  CROSSPOINT_SIM=1
  CROSSPOINT_EMULATED=1
  FREEINK_DEVICE_EEGO_A4=1
  FREEINK_CAP_USB_MSC=0
  FREEINK_CAP_BLE_HID_HOST=0
  BOARD_HAS_PSRAM=1
  CROSSPOINT_VERSION="2.0.0-eego_a4-sim"
  ENABLE_SERIAL_LOG=1
  LOG_LEVEL=2
  EINK_DISPLAY_SINGLE_BUFFER_MODE=1
  DISABLE_FS_H_WARNING=1
  DESTRUCTOR_CLOSES_FILE=1
  XML_GE=0
  XML_CONTEXT_BYTES=0
  USE_UTF8_LONG_NAMES=1
  MAX_WIDTH=3072
  PNG_MAX_BUFFERED_PIXELS=16416
  FREEINK_FONT_ENABLE_AUTOHINT=1
  CONTENT_EXTERNAL_MINIZ=1
  FREEINK_CONTENT_WOLFSSL=1
  ARDUINOJSON_ENABLE_ARDUINO_STRING=1
  ARDUINOJSON_ENABLE_ARDUINO_STREAM=1
  ARDUINOJSON_ENABLE_ARDUINO_PRINT=1
  ARDUINOJSON_ENABLE_PROGMEM=0
  SIM_SOURCE_DIR="${SIM}"
)
target_compile_options(crosspoint-sim PRIVATE
  -include ${SIM}/stubs/sim_prelude.h
  -w
  -fno-strict-aliasing
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
)
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)
target_link_libraries(crosspoint-sim PRIVATE Threads::Threads ZLIB::ZLIB)
