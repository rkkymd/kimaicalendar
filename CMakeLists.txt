cmake_minimum_required(VERSION 3.21)
project(KimaiCalendar VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick Network)
qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(kimaicalendar src/main.cpp)
set_target_properties(kimaicalendar PROPERTIES WIN32_EXECUTABLE TRUE)  # no console window on Windows

qt_add_qml_module(kimaicalendar
    URI KimaiCalendar
    VERSION 1.0
    SOURCES
        src/kimaiclient.h src/kimaiclient.cpp
        src/timesheetmodel.h src/timesheetmodel.cpp
    QML_FILES
        qml/Main.qml
        qml/CalendarView.qml
        qml/EventItem.qml
        qml/MonthView.qml
        qml/SettingsDialog.qml
)

target_link_libraries(kimaicalendar PRIVATE Qt6::Quick Qt6::Network)

option(KIMAI_DEV_HOOKS "Compile env-gated dev hooks (scripted drag, screenshots)" ON)
if(KIMAI_DEV_HOOKS)
    target_compile_definitions(kimaicalendar PRIVATE KIMAI_DEV_HOOKS)
endif()
target_include_directories(kimaicalendar PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Standalone read-only (GET only) connectivity check for production servers
find_package(Qt6 REQUIRED COMPONENTS Core Network)
qt_add_executable(kimai_readonly_check tools/kimai_readonly_check.cpp)
target_link_libraries(kimai_readonly_check PRIVATE Qt6::Core Qt6::Network)

# Unit tests (no network, no GUI)
enable_testing()
find_package(Qt6 REQUIRED COMPONENTS Test Qml)
qt_add_executable(tst_timesheetmodel tests/tst_timesheetmodel.cpp src/timesheetmodel.cpp)
target_include_directories(tst_timesheetmodel PRIVATE src)
target_link_libraries(tst_timesheetmodel PRIVATE Qt6::Test Qt6::Qml Qt6::Gui)
set_target_properties(tst_timesheetmodel PROPERTIES AUTOMOC ON)
add_test(NAME timesheetmodel COMMAND tst_timesheetmodel)
