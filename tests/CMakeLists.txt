# Existing Qt Test suites link the same implementations as the applications.
# No source duplication, no Widgets dependency.

add_executable(test_recurrence test_recurrence.cpp)
target_link_libraries(test_recurrence PRIVATE Qt6::Test calendar_core)
add_test(NAME test_recurrence COMMAND test_recurrence)

add_executable(test_execution test_execution.cpp)
target_link_libraries(test_execution PRIVATE Qt6::Test calendar_core)
add_test(NAME test_execution COMMAND test_execution)

add_executable(test_event_manager test_event_manager.cpp)
target_link_libraries(test_event_manager PRIVATE Qt6::Test calendar_core)
add_test(NAME test_event_manager COMMAND test_event_manager)

add_executable(test_reschedule_presets test_reschedule_presets.cpp)
target_link_libraries(test_reschedule_presets PRIVATE Qt6::Test calendar_core)
add_test(NAME test_reschedule_presets COMMAND test_reschedule_presets)

add_executable(test_pomodoro_timer test_pomodoro_timer.cpp)
target_link_libraries(test_pomodoro_timer PRIVATE Qt6::Test calendar_runtime)
add_test(NAME test_pomodoro_timer COMMAND test_pomodoro_timer)

add_executable(test_calendar_commands test_calendar_commands.cpp)
target_link_libraries(test_calendar_commands PRIVATE Qt6::Test calendar_core)
add_test(NAME test_calendar_commands COMMAND test_calendar_commands)

add_executable(test_event_validation test_event_validation.cpp)
target_link_libraries(test_event_validation PRIVATE Qt6::Test calendar_core)
add_test(NAME test_event_validation COMMAND test_event_validation)

add_executable(test_schema_migrations test_schema_migrations.cpp)
target_link_libraries(test_schema_migrations PRIVATE Qt6::Test calendar_core)
add_test(NAME test_schema_migrations COMMAND test_schema_migrations)
