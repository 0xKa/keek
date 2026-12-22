find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)

set(KEEK_TEST_HOME ${CMAKE_BINARY_DIR}/test-home)

function(keek_test_environment name)
    set(KEEK_TEST_ENVIRONMENT
        QT_QPA_PLATFORM=offscreen:configfile=${CMAKE_CURRENT_SOURCE_DIR}/offscreen.json
        QT_QUICK_BACKEND=software
        QT_SCALE_FACTOR=1
        QT_FONT_DPI=96
        LC_ALL=C.UTF-8
        TZ=UTC
        KEEK_AUTOPLAY=0
        KEEK_SHORTCUT_SCRIPT=${PROJECT_SOURCE_DIR}/scripts/dolphin-shortcut.sh
        XDG_CONFIG_HOME=${KEEK_TEST_HOME}/${name}/config
        XDG_DATA_HOME=${KEEK_TEST_HOME}/${name}/data
        XDG_CACHE_HOME=${KEEK_TEST_HOME}/${name}/cache
        XDG_STATE_HOME=${KEEK_TEST_HOME}/${name}/state
        ${ARGN}
    )
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "${KEEK_TEST_ENVIRONMENT}")
endfunction()

function(keek_add_test name)
    qt_add_executable(tst_${name} tst_${name}.cpp)
    target_link_libraries(tst_${name} PRIVATE Qt6::Test ${ARGN})
    target_compile_definitions(tst_${name} PRIVATE
        KEEK_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
        KEEK_REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/reference"
        KEEK_TEST_OUTPUT_DIR="${CMAKE_BINARY_DIR}/test-output"
        KEEK_TEST_HOME="${KEEK_TEST_HOME}/${name}"
    )
endfunction()

keek_add_test(renderers keekcore keekcoreplugin)
add_test(NAME renderers COMMAND tst_renderers)
keek_test_environment(renderers)
set_tests_properties(renderers PROPERTIES LABELS unit)

keek_add_test(listing keekcore keekcoreplugin)
add_test(NAME listing COMMAND tst_listing)
keek_test_environment(listing)
set_tests_properties(listing PROPERTIES LABELS unit)

keek_add_test(controller keekcore keekcoreplugin)
add_test(NAME controller COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:tst_controller>)
keek_test_environment(controller)
set_tests_properties(controller PROPERTIES LABELS offscreen)

keek_add_test(previews keekcore keekcoreplugin)
add_test(NAME previews COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:tst_previews>)
keek_test_environment(previews)
set_tests_properties(previews PROPERTIES LABELS offscreen)

keek_add_test(selection keekcore keekcoreplugin)
add_test(NAME selection COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:tst_selection>)
keek_test_environment(selection)
set_tests_properties(selection PROPERTIES LABELS offscreen)

keek_add_test(zoom keekcore keekcoreplugin)
add_test(NAME zoom COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:tst_zoom>)
keek_test_environment(zoom)
set_tests_properties(zoom PROPERTIES LABELS offscreen)

keek_add_test(search keekcore keekcoreplugin)
add_test(NAME search COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:tst_search>)
keek_test_environment(search)
set_tests_properties(search PROPERTIES LABELS offscreen)

keek_add_test(markdown keekcore keekcoreplugin)
add_test(NAME markdown COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:tst_markdown>)
keek_test_environment(markdown)
set_tests_properties(markdown PROPERTIES LABELS offscreen)

keek_add_test(table keekcore keekcoreplugin)
add_test(NAME table COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:tst_table>)
keek_test_environment(table)
set_tests_properties(table PROPERTIES LABELS offscreen)

keek_add_test(dolphinselection keekcore keekcoreplugin Qt6::DBus)
add_test(NAME dolphinselection COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:tst_dolphinselection>)
keek_test_environment(dolphinselection KEEK_TEST_PRIVATE_BUS=1)
set_tests_properties(dolphinselection PROPERTIES LABELS session)

keek_add_test(cli Qt6::Gui Qt6::DBus)
add_test(NAME cli COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:tst_cli>)
keek_test_environment(cli KEEK_TEST_PRIVATE_BUS=1 KEEK_BIN=$<TARGET_FILE:keek> KEEKD_BIN=$<TARGET_FILE:keekd>)
set_tests_properties(cli PROPERTIES LABELS session)

add_test(NAME shortcut COMMAND ${DBUS_RUN_SESSION} -- ${CMAKE_CURRENT_SOURCE_DIR}/shortcut-test.sh)
set_tests_properties(shortcut PROPERTIES LABELS unit)

add_test(NAME dolphin COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/dolphin-session.sh)
set_tests_properties(dolphin PROPERTIES
    ENVIRONMENT "KEEK_BIN_DIR=$<TARGET_FILE_DIR:keek>;KEEK_SERVICE_MENU=${CMAKE_BINARY_DIR}/data/keek.desktop;KEEK_FIXTURES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    SKIP_RETURN_CODE 77
    TIMEOUT 120
    LABELS dolphin
)
