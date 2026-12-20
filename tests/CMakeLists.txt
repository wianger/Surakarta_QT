find_package(Qt6 REQUIRED COMPONENTS Test QuickTest)

# Each test runs in its own folder under the build tree (they write record/ and log/).
function(surakarta_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Test ${ARGN})
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${name}.run)
    file(MAKE_DIRECTORY ${dir})
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${dir})
    set(env "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
    if(WIN32)  # offscreen on Windows looks for fonts in Qt's own folder, which ships none
        file(TO_CMAKE_PATH "$ENV{WINDIR}/Fonts" fonts)
        list(APPEND env "QT_QPA_FONTDIR=${fonts}")
    endif()
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "${env}")
endfunction()

surakarta_test(tst_core protocol)
surakarta_test(tst_server server_lib)
surakarta_test(tst_session server_lib)
surakarta_test(tst_controller surakarta_app server_lib)
surakarta_test(tst_ui surakarta_app surakarta_appplugin Qt6::QuickControls2 Qt6::QuickTest)
surakarta_test(tst_programs Qt6::Network)
target_compile_definitions(tst_programs PRIVATE
    SERVER_EXE="$<TARGET_FILE:Server_Team_7>" CLIENT_EXE="$<TARGET_FILE:Client_Team_7>")
add_dependencies(tst_programs Server_Team_7 Client_Team_7)
