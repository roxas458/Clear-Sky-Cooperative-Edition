cmake_minimum_required(VERSION 3.16)
project(ClearSkyCooperativeEdition VERSION 0.79.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Threads REQUIRED)
foreach(app server client)
  add_executable(csce_${app} src/${app}.cpp)
  target_link_libraries(csce_${app} PRIVATE Threads::Threads)
  if(WIN32)
    target_link_libraries(csce_${app} PRIVATE ws2_32)
  endif()
endforeach()
add_library(csce_bridge SHARED src/bridge.cpp)
target_compile_definitions(csce_bridge PRIVATE CST_BUILD)
target_link_libraries(csce_bridge PRIVATE Threads::Threads)
if(WIN32)
  target_link_libraries(csce_bridge PRIVATE ws2_32)
endif()

enable_testing()
add_executable(csce_remote_test tests/remote_test.cpp)
add_test(NAME remote_players COMMAND csce_remote_test)

add_executable(csce_profile_test tests/profile_test.cpp)
add_test(NAME actor_profiles COMMAND csce_profile_test)
add_executable(csce_adapter_test tests/adapter_test.cpp)
add_test(NAME world_adapter COMMAND csce_adapter_test)
add_executable(csce_npc_test tests/npc_replica_test.cpp)
add_test(NAME npc_replication COMMAND csce_npc_test)

if(WIN32)
  add_executable(csce_launcher src/csce_launcher.cpp)
  add_test(NAME launcher_profile_selftest COMMAND csce_launcher --self-test)
endif()

add_executable(csce_living_test tests/living_test.cpp)
add_test(NAME living_zone COMMAND csce_living_test)

if(WIN32)
  add_executable(csce_gui WIN32 src/csce_gui.cpp)
  target_link_libraries(csce_gui PRIVATE user32 gdi32 shell32 ws2_32)
  add_test(NAME launcher_gui_selftest COMMAND csce_gui --self-test)
endif()

add_executable(csce_native_npc_test tests/native_npc_test.cpp)
add_test(NAME native_npc_reconciliation COMMAND csce_native_npc_test)

add_executable(csce_expansion_test tests/expansion_test.cpp)
add_test(NAME alife_expansion COMMAND csce_expansion_test)

add_executable(csce_zone_test tests/zone_test.cpp)
add_test(NAME zone_census COMMAND csce_zone_test)

if(MSVC)
  target_compile_options(csce_gui PRIVATE /utf-8)
  target_compile_options(csce_launcher PRIVATE /utf-8)
endif()

add_executable(csce_player_buffer_test tests/player_buffer_test.cpp)
add_test(NAME player_buffer COMMAND csce_player_buffer_test)

add_executable(csce_presence_test tests/player_presence_test.cpp)
add_test(NAME player_presence COMMAND csce_presence_test)

add_executable(csce_party_test tests/party_test.cpp)
add_test(NAME party_roster COMMAND csce_party_test)

add_executable(csce_alife_scale_test tests/alife_scale_test.cpp)
add_test(NAME alife_scale COMMAND csce_alife_scale_test)

add_executable(csce_authority_test tests/alife_authority_test.cpp)
add_test(NAME alife_authority COMMAND csce_authority_test)

add_executable(csce_native_stash_test tests/native_stash_test.cpp)
add_test(NAME native_stash COMMAND csce_native_stash_test)

add_executable(csce_campaign_sync_test tests/campaign_sync_test.cpp)
add_test(NAME campaign_sync COMMAND csce_campaign_sync_test)

add_executable(csce_dynamic_world_test tests/dynamic_world_test.cpp)
add_test(NAME dynamic_world COMMAND csce_dynamic_world_test)

add_executable(csce_persistent_world_test tests/persistent_world_test.cpp)
add_test(NAME persistent_world COMMAND csce_persistent_world_test)

add_executable(csce_netopt_test tests/netopt_test.cpp)
add_test(NAME network_optimization COMMAND csce_netopt_test)

add_executable(csce_native_ui_test tests/native_ui_test.cpp)
add_test(NAME native_interface COMMAND csce_native_ui_test)

add_executable(csce_campaign_gate_test tests/campaign_gate_test.cpp)
add_test(NAME campaign_gate COMMAND csce_campaign_gate_test)

add_executable(csce_teamplay_test tests/teamplay_test.cpp)
add_test(NAME teamplay COMMAND csce_teamplay_test)

add_executable(csce_save_history_test tests/save_history_test.cpp)
add_test(NAME save_history COMMAND csce_save_history_test)

add_executable(csce_engine_opt_test tests/engine_opt_test.cpp)
add_test(NAME engine_optimization COMMAND csce_engine_opt_test)

add_executable(csce_shared_world_test tests/shared_world_test.cpp)
add_test(NAME shared_world COMMAND csce_shared_world_test)

add_executable(csce_campaign_catalog_test tests/campaign_catalog_test.cpp)
add_test(NAME campaign_catalog COMMAND csce_campaign_catalog_test)

add_executable(csce_give_native_test tests/give_native_test.cpp)
add_test(NAME give_native COMMAND csce_give_native_test)
add_executable(csce_actor_registry_test tests/actor_registry_test.cpp)
add_test(NAME actor_registry COMMAND csce_actor_registry_test)

add_executable(csce_unified_alife_test tests/unified_alife_test.cpp)
add_test(NAME unified_alife COMMAND csce_unified_alife_test)

add_executable(csce_campaign_progress_test tests/campaign_progress_test.cpp)
add_test(NAME campaign_progress COMMAND csce_campaign_progress_test)

add_executable(csce_shared_saves_test tests/shared_saves_test.cpp)
add_test(NAME shared_saves COMMAND csce_shared_saves_test)

add_executable(csce_coop_menu_test tests/coop_menu_test.cpp)
add_test(NAME coop_menu_plan COMMAND csce_coop_menu_test)
if(WIN32)
  add_executable(csce_coop_menu WIN32 src/csce_coop_menu.cpp)
  target_link_libraries(csce_coop_menu PRIVATE user32 gdi32 shell32 ws2_32)
  add_test(NAME coop_menu_gui_selftest COMMAND csce_coop_menu --self-test)
endif()

add_executable(csce_server_browser_test tests/server_browser_test.cpp)
add_test(NAME server_browser COMMAND csce_server_browser_test)

add_executable(csce_scale_metrics_test tests/scale_metrics_test.cpp)
add_test(NAME scale_metrics COMMAND csce_scale_metrics_test)

add_executable(csce_admin_test tests/admin_test.cpp)
add_test(NAME admin_policy COMMAND csce_admin_test)

add_executable(csce_replica_identity_test tests/replica_identity_test.cpp)
add_test(NAME replica_identity COMMAND csce_replica_identity_test)

add_executable(csce_world_authority_test tests/world_authority_test.cpp)
add_test(NAME world_authority COMMAND csce_world_authority_test)

add_executable(csce_npc_lifecycle_test tests/npc_lifecycle_test.cpp)
add_test(NAME npc_lifecycle COMMAND csce_npc_lifecycle_test)

add_executable(csce_campaign_revision_test tests/campaign_revision_test.cpp)
add_test(NAME campaign_revision COMMAND csce_campaign_revision_test)

add_executable(csce_character_profiles_test tests/character_profiles_test.cpp)
add_test(NAME character_profiles COMMAND csce_character_profiles_test)

add_executable(csce_replication_lab_test tests/replication_lab_test.cpp)
add_test(NAME replication_lab COMMAND csce_replication_lab_test)

add_executable(csce_native_model_test tests/csce_native_model_test.cpp)
add_test(NAME native_menu_ux COMMAND csce_native_model_test)

add_executable(csce_lobby_test tests/lobby_test.cpp)
add_test(NAME cooperative_lobby COMMAND csce_lobby_test)

add_executable(csce_pre_session_test tests/pre_session_test.cpp)
add_test(NAME pre_session COMMAND csce_pre_session_test)

if(WIN32)
  add_executable(csce_transition_fixture tests/native_transition_fixture.cpp)
endif()

add_executable(csce_npc_binding_test tests/npc_binding_test.cpp)
add_test(NAME npc_binding_confirmation COMMAND csce_npc_binding_test)

add_executable(csce_shared_alife_test tests/shared_alife_test.cpp)
add_test(NAME shared_alife COMMAND csce_shared_alife_test)

add_executable(csce_entity_replication_test tests/entity_replication_test.cpp)
add_test(NAME entity_replication COMMAND csce_entity_replication_test)

add_executable(csce_ai_authority_test tests/ai_authority_test.cpp)
add_test(NAME ai_authority COMMAND csce_ai_authority_test)

add_executable(csce_combat_journal_test tests/combat_journal_test.cpp)
add_test(NAME shared_combat_journal COMMAND csce_combat_journal_test)

add_executable(csce_shared_squads_test tests/shared_squads_test.cpp)
add_test(NAME shared_squads COMMAND csce_shared_squads_test)

add_executable(csce_environment_sync_test tests/environment_sync_test.cpp)
add_test(NAME shared_environment COMMAND csce_environment_sync_test)

add_executable(csce_object_reservation_test tests/object_reservation_test.cpp)
add_test(NAME shared_objects COMMAND csce_object_reservation_test)

add_executable(csce_world_archive_test tests/world_archive_test.cpp)
add_test(NAME world_archive COMMAND csce_world_archive_test)

add_executable(csce_runtime_activation_test tests/csce_runtime_activation_test.cpp)
add_test(NAME runtime_activation COMMAND csce_runtime_activation_test)

add_executable(csce_profile_switch_test tests/csce_profile_switch_test.cpp)
add_test(NAME profile_switch COMMAND csce_profile_switch_test)

add_executable(csce_profile_consumers_test tests/csce_profile_consumers_test.cpp)
add_test(NAME profile_consumers COMMAND csce_profile_consumers_test)

add_executable(csce_campaign_boot_test tests/csce_campaign_boot_test.cpp)
add_test(NAME campaign_boot COMMAND csce_campaign_boot_test)

add_executable(csce_shared_start_test tests/csce_shared_start_test.cpp)
add_test(NAME shared_game_start COMMAND csce_shared_start_test)

add_executable(csce_cutscene_test tests/csce_cutscene_test.cpp)
add_test(NAME cutscene_state COMMAND csce_cutscene_test)

add_executable(csce_dialogue_test tests/csce_dialogue_test.cpp)
add_test(NAME shared_dialogue COMMAND csce_dialogue_test)

add_executable(csce_quest_progress_test tests/csce_quest_progress_test.cpp)
add_test(NAME shared_quest_progress COMMAND csce_quest_progress_test)
add_executable(csce_quest_journal_test tests/csce_quest_journal_test.cpp)
add_test(NAME shared_quest_journal COMMAND csce_quest_journal_test)

add_executable(csce_live_join_test tests/csce_live_join_test.cpp)
add_test(NAME join_in_progress COMMAND csce_live_join_test)

add_executable(csce_spawn_profile_test tests/spawn_profile_test.cpp)
add_test(NAME spawn_profile_catalogue COMMAND csce_spawn_profile_test)

add_executable(csce_population_test tests/population_test.cpp)
add_test(NAME shared_population COMMAND csce_population_test)

add_executable(csce_human_replication_test tests/human_replication_test.cpp)
add_test(NAME human_replication COMMAND csce_human_replication_test)

add_executable(csce_peer_markers_test tests/peer_markers_test.cpp)
add_test(NAME peer_markers COMMAND csce_peer_markers_test)

add_executable(csce_native_player_lifetime_test tests/native_player_lifetime_test.cpp)
add_test(NAME native_player_lifetime COMMAND csce_native_player_lifetime_test)

add_executable(csce_door_confirmations_test tests/door_confirmations_test.cpp)
add_test(NAME door_confirmations COMMAND csce_door_confirmations_test)

add_executable(csce_player_equipment_test tests/player_equipment_test.cpp)
add_test(NAME player_equipment COMMAND csce_player_equipment_test)

add_executable(csce_world_items_test tests/world_items_test.cpp)
add_test(NAME world_items_preview COMMAND csce_world_items_test)

if(WIN32)
    add_executable(csce_shutdown_trace_test tests/shutdown_trace_test.cpp)
endif()

add_executable(csce_lobby_table_test tests/csce_lobby_table_test.cpp)
add_test(NAME native_lobby_table COMMAND csce_lobby_table_test)

add_executable(csce_shared_quest_execution_test tests/shared_quest_execution_test.cpp)
add_test(NAME shared_quest_execution COMMAND csce_shared_quest_execution_test)

add_executable(csce_authority_mailbox_test tests/authority_mailbox_test.cpp)
add_test(NAME authority_mailbox COMMAND csce_authority_mailbox_test)

add_executable(csce_native_route_test tests/native_route_test.cpp)
add_test(NAME native_route_lease COMMAND csce_native_route_test)

# CST unattended validation: no indefinitely hanging tests.
get_property(CST_REGISTERED_TESTS DIRECTORY PROPERTY TESTS)
if(CST_REGISTERED_TESTS)
    set_tests_properties(${CST_REGISTERED_TESTS} PROPERTIES TIMEOUT 120)
endif()

add_executable(csce_save_reload_guard_test tests/save_reload_guard_test.cpp)
add_test(NAME save_reload_guard COMMAND csce_save_reload_guard_test)

add_executable(csce_remote_frame_budget_test tests/remote_frame_budget_test.cpp)
add_test(NAME remote_frame_budget COMMAND csce_remote_frame_budget_test)

add_executable(csce_network_interpolation_test tests/network_interpolation_test.cpp)
add_test(NAME network_interpolation COMMAND csce_network_interpolation_test)

add_executable(csce_player_animation_test tests/player_animation_test.cpp)
add_test(NAME player_animation COMMAND csce_player_animation_test)

add_executable(csce_player_lifecycle_test tests/player_lifecycle_test.cpp)
add_test(NAME player_lifecycle COMMAND csce_player_lifecycle_test)

add_executable(csce_npc_motion_test tests/npc_motion_test.cpp)
add_test(NAME npc_motion COMMAND csce_npc_motion_test)

add_executable(csce_npc_animation_test tests/npc_animation_test.cpp)
add_test(NAME npc_animation COMMAND csce_npc_animation_test)

add_executable(csce_census_order_test tests/census_order_test.cpp)
add_test(NAME census_order COMMAND csce_census_order_test)

add_executable(csce_multiplayer_stability_test tests/multiplayer_stability_test.cpp)
add_test(NAME multiplayer_stability COMMAND csce_multiplayer_stability_test)

add_executable(csce_native_actor_reload_test tests/native_actor_reload_test.cpp)
add_test(NAME native_actor_reload COMMAND csce_native_actor_reload_test)

add_executable(csce_guest_animation_recovery_test tests/guest_animation_recovery_test.cpp)
add_test(NAME guest_animation_recovery COMMAND csce_guest_animation_recovery_test)

add_executable(csce_npc_bulk_test tests/npc_bulk_test.cpp)
add_test(NAME npc_bulk_scheduling COMMAND csce_npc_bulk_test)
set_tests_properties(npc_bulk_scheduling PROPERTIES TIMEOUT 120)

add_executable(csce_npc_position_test tests/npc_position_test.cpp)
add_test(NAME npc_position_reconciliation COMMAND csce_npc_position_test)
set_tests_properties(npc_position_reconciliation PROPERTIES TIMEOUT 120)

# These standalone tests use assert for both setup and verification. Keep
# those expressions in optimized builds without changing shipping targets.
get_property(csce_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(target IN LISTS csce_targets)
  if(target MATCHES "^csce_.*_test$")
    if(MSVC)
      target_compile_options(${target} PRIVATE /UNDEBUG)
    else()
      target_compile_options(${target} PRIVATE -UNDEBUG)
    endif()
  endif()
endforeach()
