set(SRC ${CMAKE_SOURCE_DIR}/src)
qt_add_executable(CalendarQuickPrototype
    main.cpp
    DemoController.h
    DemoController.cpp
    ${SRC}/models/Event.cpp
    ${SRC}/models/Execution.cpp
    ${SRC}/services/EventManager.cpp
    ${SRC}/services/AppSettings.cpp
    ${SRC}/services/PomodoroTimer.h
    ${SRC}/services/PomodoroTimer.cpp
    ${SRC}/ui/EventLayout.cpp
)
target_include_directories(CalendarQuickPrototype PRIVATE ${SRC})
target_link_libraries(CalendarQuickPrototype PRIVATE
    Qt6::Core Qt6::Gui Qt6::Sql Qt6::Qml Qt6::Quick Qt6::QuickControls2)
qt_add_qml_module(CalendarQuickPrototype
    URI Calendar.Prototype
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES Main.qml
)
if(NOT ANDROID AND TARGET Qt6::Test)
    add_test(NAME test_quick_prototype_smoke COMMAND CalendarQuickPrototype --smoke)
    set_tests_properties(test_quick_prototype_smoke PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 30)
endif()
