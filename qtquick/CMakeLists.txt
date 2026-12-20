cmake_minimum_required(VERSION 3.16)
project(FDSEdit VERSION 0.16 LANGUAGES CXX)

option(FDSEDIT_BUILD_GUI "Build the Qt Quick 3D editor" ON)
option(FDSEDIT_BUILD_TESTS "Build parser and scene tests" ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui)
add_library(fds_core STATIC
    core/diagnostics.cpp
    core/fdsdocument.cpp core/fdsdocument.h
    core/edit.cpp core/edit.h
    core/coordinates.cpp
    core/materials.cpp
    core/geometry.cpp core/geometry.h
    core/section.cpp
    core/intersections.cpp
    core/simulation.cpp core/simulation.h
    core/runstats.cpp core/runstats.h
    core/series.cpp core/series.h
)
set_target_properties(fds_core PROPERTIES AUTOMOC ON)
target_compile_features(fds_core PUBLIC cxx_std_17)
target_include_directories(fds_core PUBLIC core)
target_link_libraries(fds_core PUBLIC Qt6::Core Qt6::Gui)

if(FDSEDIT_BUILD_TESTS)
    enable_testing()
    foreach(test IN ITEMS materials_test diagnostics_test document_test scene_test edit_test section_test coordinates_test objects_test intersections_test simulation_test)
        add_executable(${test} tests/${test}.cpp)
        target_link_libraries(${test} PRIVATE fds_core)
        add_test(NAME ${test} COMMAND ${test})
    endforeach()
endif()

if(NOT FDSEDIT_BUILD_GUI)
    return()
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick Concurrent)

qt_standard_project_setup(REQUIRES 6.5)

configure_file(example_hrr.csv example_hrr.csv COPYONLY)
qt_add_executable(appFDSEdit
    main.cpp preferences.cpp preferences.h
)

qt_add_qml_module(appFDSEdit
    URI FDSEdit
    VERSION 1.0
    QML_FILES
        Main.qml
        Materials.qml
        Diagnostics.qml
        MainView.qml
        RunPanel.qml
        RunSettings.qml
        Preview.qml
        ViewTools.qml
        ResizeBox.qml
        Intersections.qml
        Batch.qml SectionCache.qml
        Objects.qml
        CoordinateDialog.qml
        ObjectAction.qml
    SOURCES
        fdsroot.h fdsroot.cpp fdshighlighter.h fdshighlighter.cpp
        fdsscene.cpp fdsscene.h
        softwareview.cpp softwareview.h raster.h
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appFDSEdit PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appFDSEdit
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appFDSEdit
    PRIVATE fds_core Qt6::Quick Qt6::Concurrent
)

include(GNUInstallDirs)
install(TARGETS appFDSEdit
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(FDSEDIT_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    add_executable(software_test tests/software_test.cpp softwareview.cpp softwareview.h raster.h)
    target_include_directories(software_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(software_test PRIVATE Qt6::Quick)
    add_test(NAME software_test COMMAND software_test)
    set_tests_properties(software_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

    get_target_property(qmake_path Qt6::qmake LOCATION)
    execute_process(COMMAND "${qmake_path}" -query QT_HOST_BINS OUTPUT_VARIABLE qt_bin OUTPUT_STRIP_TRAILING_WHITESPACE)
    find_program(qml_test_runner NAMES qmltestrunner6 qmltestrunner HINTS "${qt_bin}" NO_DEFAULT_PATH)
    if(qml_test_runner)
        add_test(NAME resize_test COMMAND "${qml_test_runner}" -input "${CMAKE_CURRENT_SOURCE_DIR}/tests/tst_resize.qml")
        add_test(NAME batch_test COMMAND "${qml_test_runner}" -input "${CMAKE_CURRENT_SOURCE_DIR}/tests/tst_batch.qml")
        set_tests_properties(resize_test batch_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
    endif()
endif()

# Qt tools are also distributed separately from the LinguistTools CMake module.
get_target_property(qmake_exe Qt6::qmake LOCATION)
execute_process(COMMAND "${qmake_exe}" -query QT_HOST_BINS OUTPUT_VARIABLE tools_dir OUTPUT_STRIP_TRAILING_WHITESPACE)
find_program(LRELEASE NAMES lrelease lrelease6 HINTS "${tools_dir}" REQUIRED)
find_program(LUPDATE NAMES lupdate lupdate6 HINTS "${tools_dir}")
set(ru_ts "${CMAKE_CURRENT_SOURCE_DIR}/i18n/qfdsedit_ru.ts")
set(ru_qm "${CMAKE_CURRENT_BINARY_DIR}/qfdsedit_ru.qm")
add_custom_command(OUTPUT "${ru_qm}"
    COMMAND "${LRELEASE}" "${ru_ts}" -nounfinished -qm "${ru_qm}"
    DEPENDS "${ru_ts}" VERBATIM)
add_custom_target(compile_translations DEPENDS "${ru_qm}")
add_dependencies(appFDSEdit compile_translations)
qt_add_resources(appFDSEdit translations PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}" FILES "${ru_qm}")
if(LUPDATE)
    file(GLOB translation_inputs "*.qml" "*.cpp" "*.h" "core/*.cpp" "core/*.h")
    add_custom_target(update_translations COMMAND "${LUPDATE}" ${translation_inputs}
        -locations none -no-obsolete -ts "${ru_ts}" VERBATIM)
endif()

if(FDSEDIT_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    add_executable(language_test tests/language_test.cpp preferences.cpp preferences.h)
    target_include_directories(language_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(language_test PRIVATE Qt6::Core)
    add_dependencies(language_test compile_translations)
    qt_add_resources(language_test test_translations PREFIX "/i18n" BASE "${CMAKE_CURRENT_BINARY_DIR}" FILES "${ru_qm}")
    foreach(locale IN ITEMS ru en de)
        set(expected en)
        if(locale STREQUAL "ru")
            set(expected ru)
        endif()
        add_test(NAME language_${locale} COMMAND language_test ${expected})
        set_tests_properties(language_${locale} PROPERTIES ENVIRONMENT "LANGUAGE=${locale};LC_ALL=en_US.UTF-8")
    endforeach()
endif()
