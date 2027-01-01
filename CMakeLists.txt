cmake_minimum_required(VERSION 3.16)
project(discord-compressor VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(GNUInstallDirs)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)

add_library(core STATIC src/encoder.cpp src/encoder.h src/plan.cpp src/plan.h src/lang.h)
target_include_directories(core PUBLIC src)
target_link_libraries(core PUBLIC Qt6::Core)
target_compile_options(core PUBLIC -Wall -Wextra)

add_executable(discord-compressor
  src/main.cpp src/mainwindow.cpp src/mainwindow.h src/dropzone.cpp src/dropzone.h)
target_link_libraries(discord-compressor PRIVATE core Qt6::Widgets)
target_compile_definitions(discord-compressor PRIVATE APP_VERSION="${PROJECT_VERSION}")

install(TARGETS discord-compressor RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/discord-compressor.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/discord-compressor.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

option(BUILD_TESTING "Build the tests" ON)
if(BUILD_TESTING)
  find_package(Qt6 REQUIRED COMPONENTS Test)
  enable_testing()
  foreach(t plan encoder)
    add_executable(test_${t} tests/test_${t}.cpp)
    target_link_libraries(test_${t} PRIVATE core Qt6::Test)
    add_test(NAME ${t} COMMAND test_${t})
  endforeach()
endif()

# Debian package: cpack -G DEB, in the build folder
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/discord-compressor RENAME copyright)
set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_CONTACT "jeremielud <jeremielud@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "makes videos small enough for Discord")
set(CPACK_PACKAGE_DESCRIPTION "Drop a video, get the best-looking MP4 that fits under the upload limit.")
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_STRIP_FILES ON)
set(CPACK_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION video)
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/jeremielud/discord-compressor")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
# Run or loaded at runtime, so invisible to shlibdeps
set(CPACK_DEBIAN_PACKAGE_DEPENDS "ffmpeg, qt6-svg-plugins")
include(CPack)
