qt_add_executable(CalendarQuickPrototype
    main.cpp
    DemoController.h
    DemoController.cpp
)
target_link_libraries(CalendarQuickPrototype PRIVATE
    calendar_core calendar_runtime Qt6::Qml Qt6::Quick Qt6::QuickControls2)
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
