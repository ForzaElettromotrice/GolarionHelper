cmake_minimum_required(VERSION 3.25)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    message(FATAL_ERROR "Configure from the repository root with -DGOLARION_TARGET=golarion_play")
endif()

find_package(Threads REQUIRED)

add_library(golarion_play STATIC
    client/src/campaign_library_client.cpp
    client/src/client_audio_manager.cpp
    client/src/client_connection.cpp
    client/src/client_permission_manager.cpp
    client/src/client_room_manager.cpp
    client/src/client_room_images.cpp
    client/src/client_sheet_manager.cpp
    client/src/client_sheet_replica.cpp
    client/src/session_client.cpp
    server/src/admission.cpp
    server/src/campaign_library_commands.cpp
    server/src/campaign_library.cpp
    server/src/campaign_library_audio.cpp
    server/src/campaign_library_images.cpp
    server/src/campaign_library_storage.cpp
    server/src/hosting.cpp
    server/src/image_import_command.cpp
    server/src/identity_storage.cpp
    server/src/participants.cpp
    server/src/permission_commands.cpp
    server/src/permission_manager.cpp
    server/src/room_storage.cpp
    server/src/room_manager.cpp
    server/src/session_audio_manager.cpp
    server/src/session_server.cpp
    server/src/sheet_events.cpp
    server/src/sheet_actions.cpp
    server/src/sheet_manager.cpp
    server/src/user_tokens.cpp
    server/src/server_protocol.cpp
    client/src/client_protocol.cpp
    src/protocol.cpp
    src/resource_manager.cpp
    src/session_code.cpp
    src/user_token.cpp
)

target_compile_features(golarion_play PUBLIC cxx_std_20)
set_target_properties(golarion_play PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(golarion_play
    PUBLIC include server/include client/include
    PRIVATE src server/src client/src
)
target_link_libraries(golarion_play PUBLIC nlohmann_json::nlohmann_json golarion_model PRIVATE Threads::Threads)

if(WIN32)
    target_link_libraries(golarion_play PRIVATE ws2_32 bcrypt)
endif()

if(MSVC)
    target_compile_options(golarion_play PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(golarion_play PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING)
    add_executable(play_campaign_library_test tests/campaign_library_test.cpp)
    target_link_libraries(play_campaign_library_test PRIVATE golarion_play)
    add_test(NAME play_campaign_library_test COMMAND play_campaign_library_test)

    add_executable(play_campaign_library_images_test tests/campaign_library_images_test.cpp)
    target_link_libraries(play_campaign_library_images_test PRIVATE golarion_play)
    add_test(NAME play_campaign_library_images_test COMMAND play_campaign_library_images_test)
    add_executable(play_campaign_library_audio_test tests/campaign_library_audio_test.cpp)
    target_link_libraries(play_campaign_library_audio_test PRIVATE golarion_play)
    add_test(NAME play_campaign_library_audio_test COMMAND play_campaign_library_audio_test)

    add_executable(play_room_sync_test tests/room_sync_test.cpp)
    add_executable(play_room_storage_test tests/room_storage_test.cpp)
    target_link_libraries(play_room_storage_test PRIVATE golarion_play)
    add_test(NAME play_room_storage_test COMMAND play_room_storage_test)
    target_include_directories(play_room_sync_test PRIVATE client/src)
    target_link_libraries(play_room_sync_test PRIVATE golarion_play)
    add_test(NAME play_room_sync_test COMMAND play_room_sync_test)
    set_tests_properties(play_room_sync_test PROPERTIES TIMEOUT 20)

    add_executable(play_sheet_manager_test tests/sheet_manager_test.cpp)
    target_link_libraries(play_sheet_manager_test PRIVATE race_test_fixtures golarion_play)
    add_test(NAME play_sheet_manager_test COMMAND play_sheet_manager_test)

    add_executable(play_participants_test tests/participants_test.cpp)
    target_include_directories(play_participants_test PRIVATE server/src client/src ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(play_participants_test PRIVATE golarion_play)
    add_test(NAME play_participants_test COMMAND play_participants_test)
    set_tests_properties(play_participants_test PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} TIMEOUT 40)

    add_executable(play_events_test tests/events_test.cpp)
    target_include_directories(play_events_test PRIVATE client/src ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(play_events_test PRIVATE golarion_play)
    add_test(NAME play_events_test COMMAND play_events_test)
    set_tests_properties(play_events_test PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} TIMEOUT 40)

    add_executable(play_permission_commands_test tests/permission_commands_test.cpp)
    target_include_directories(play_permission_commands_test PRIVATE client/src ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(play_permission_commands_test PRIVATE golarion_play)
    add_test(NAME play_permission_commands_test COMMAND play_permission_commands_test)
    set_tests_properties(play_permission_commands_test PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} TIMEOUT 30)

    add_executable(play_permission_set_test tests/permission_set_test.cpp)
    target_link_libraries(play_permission_set_test PRIVATE golarion_play)
    add_test(NAME play_permission_set_test COMMAND play_permission_set_test)

    add_executable(play_permission_manager_test tests/permission_manager_test.cpp)
    target_link_libraries(play_permission_manager_test PRIVATE golarion_play)
    add_test(NAME play_permission_manager_test COMMAND play_permission_manager_test)
    set_tests_properties(play_permission_manager_test PROPERTIES TIMEOUT 15)

    add_executable(play_send_command_test tests/send_command_test.cpp)
    target_include_directories(play_send_command_test PRIVATE client/src ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(play_send_command_test PRIVATE golarion_play)
    add_test(NAME play_send_command_test COMMAND play_send_command_test)
    set_tests_properties(play_send_command_test PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} TIMEOUT 30)

    add_executable(play_client_test tests/client_test.cpp)
    target_include_directories(play_client_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(play_client_test PRIVATE golarion_play)
    add_test(NAME play_client_test COMMAND play_client_test)
    set_tests_properties(play_client_test PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} TIMEOUT 40)

    add_executable(play_admission_test tests/admission_test.cpp)
    target_include_directories(play_admission_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(play_admission_test PRIVATE golarion_play)
    add_test(NAME play_admission_test COMMAND play_admission_test)
    set_tests_properties(play_admission_test PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} TIMEOUT 40)

    add_executable(play_user_token_test tests/user_token_test.cpp)
    target_link_libraries(play_user_token_test PRIVATE golarion_play)
    add_test(NAME play_user_token_test COMMAND play_user_token_test)

    add_executable(play_user_tokens_test tests/user_tokens_test.cpp)
    target_include_directories(play_user_tokens_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/server/src)
    target_link_libraries(play_user_tokens_test PRIVATE golarion_play)
    add_test(NAME play_user_tokens_test COMMAND play_user_tokens_test)

    add_executable(play_identity_persistence_test tests/identity_persistence_test.cpp)
    target_link_libraries(play_identity_persistence_test PRIVATE golarion_play)
    add_test(NAME play_identity_persistence_test COMMAND play_identity_persistence_test)
    set_tests_properties(play_identity_persistence_test PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

    add_executable(play_session_code_test tests/session_code_test.cpp)
    target_link_libraries(play_session_code_test PRIVATE golarion_play)
    add_test(NAME play_session_code_test COMMAND play_session_code_test)

    add_executable(play_hosting_test tests/hosting_test.cpp)
    target_include_directories(play_hosting_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(play_hosting_test PRIVATE golarion_play)
    add_test(NAME play_hosting_test COMMAND play_hosting_test)
    set_tests_properties(play_hosting_test PROPERTIES TIMEOUT 20)

    add_executable(play_json_protocol_test tests/json_protocol_test.cpp)
    target_include_directories(play_json_protocol_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(play_json_protocol_test PRIVATE golarion_play)
    add_test(NAME play_json_protocol_test COMMAND play_json_protocol_test)

    add_executable(play_session_test tests/session_test.cpp)
    target_link_libraries(play_session_test PRIVATE golarion_play)
    add_test(NAME play_session_test COMMAND play_session_test)

    add_executable(play_protocol_manager_test tests/protocol_manager_test.cpp)
    target_link_libraries(play_protocol_manager_test PRIVATE golarion_play)
    add_test(NAME play_protocol_manager_test COMMAND play_protocol_manager_test)
    set_tests_properties(play_protocol_manager_test PROPERTIES TIMEOUT 20)

    add_executable(play_resource_manager_test tests/resource_manager_test.cpp)
    target_link_libraries(play_resource_manager_test PRIVATE golarion_play)
    add_test(NAME play_resource_manager_test COMMAND play_resource_manager_test)
endif()
