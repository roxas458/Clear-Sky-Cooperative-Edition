cmake_minimum_required(VERSION 3.16)
project(ClearSkyCooperativeEdition VERSION 0.79.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Threads REQUIRED)
foreach(app server client)
  add_executable(cst_${app} src/${app}.cpp)
  target_link_libraries(cst_${app} PRIVATE Threads::Threads)
  if(WIN32)
    target_link_libraries(cst_${app} PRIVATE ws2_32)
  endif()
endforeach()
add_library(cst_bridge SHARED src/bridge.cpp)
target_compile_definitions(cst_bridge PRIVATE CST_BUILD)
target_link_libraries(cst_bridge PRIVATE Threads::Threads)
if(WIN32)
  target_link_libraries(cst_bridge PRIVATE ws2_32)
endif()

enable_testing()
add_executable(cst_remote_test tests/remote_test.cpp)
add_test(NAME remote_players COMMAND cst_remote_test)

add_executable(cst_profile_test tests/profile_test.cpp)
add_test(NAME actor_profiles COMMAND cst_profile_test)
add_executable(cst_adapter_test tests/adapter_test.cpp)
add_test(NAME world_adapter COMMAND cst_adapter_test)
add_executable(cst_npc_test tests/npc_replica_test.cpp)
add_test(NAME npc_replication COMMAND cst_npc_test)

if(WIN32)
  add_executable(cst_launcher src/cst_launcher.cpp)
  add_test(NAME launcher_profile_selftest COMMAND cst_launcher --self-test)
endif()

add_executable(cst_living_test tests/living_test.cpp)
add_test(NAME living_zone COMMAND cst_living_test)

if(WIN32)
  add_executable(cst_gui WIN32 src/cst_gui.cpp)
  target_link_libraries(cst_gui PRIVATE user32 gdi32 shell32 ws2_32)
  add_test(NAME launcher_gui_selftest COMMAND cst_gui --self-test)
endif()

add_executable(cst_native_npc_test tests/native_npc_test.cpp)
add_test(NAME native_npc_reconciliation COMMAND cst_native_npc_test)

add_executable(cst_expansion_test tests/expansion_test.cpp)
add_test(NAME alife_expansion COMMAND cst_expansion_test)

add_executable(cst_zone_test tests/zone_test.cpp)
add_test(NAME zone_census COMMAND cst_zone_test)

if(MSVC)
  target_compile_options(cst_gui PRIVATE /utf-8)
  target_compile_options(cst_launcher PRIVATE /utf-8)
endif()

add_executable(cst_player_buffer_test tests/player_buffer_test.cpp)
add_test(NAME player_buffer COMMAND cst_player_buffer_test)

add_executable(cst_presence_test tests/player_presence_test.cpp)
add_test(NAME player_presence COMMAND cst_presence_test)

add_executable(cst_party_test tests/party_test.cpp)
add_test(NAME party_roster COMMAND cst_party_test)

add_executable(cst_alife_scale_test tests/alife_scale_test.cpp)
add_test(NAME alife_scale COMMAND cst_alife_scale_test)

add_executable(cst_authority_test tests/alife_authority_test.cpp)
add_test(NAME alife_authority COMMAND cst_authority_test)

add_executable(cst_native_stash_test tests/native_stash_test.cpp)
add_test(NAME native_stash COMMAND cst_native_stash_test)

add_executable(cst_campaign_sync_test tests/campaign_sync_test.cpp)
add_test(NAME campaign_sync COMMAND cst_campaign_sync_test)

add_executable(cst_dynamic_world_test tests/dynamic_world_test.cpp)
add_test(NAME dynamic_world COMMAND cst_dynamic_world_test)

add_executable(cst_persistent_world_test tests/persistent_world_test.cpp)
add_test(NAME persistent_world COMMAND cst_persistent_world_test)

add_executable(cst_netopt_test tests/netopt_test.cpp)
add_test(NAME network_optimization COMMAND cst_netopt_test)

add_executable(cst_native_ui_test tests/native_ui_test.cpp)
add_test(NAME native_interface COMMAND cst_native_ui_test)

add_executable(cst_campaign_gate_test tests/campaign_gate_test.cpp)
add_test(NAME campaign_gate COMMAND cst_campaign_gate_test)

add_executable(cst_teamplay_test tests/teamplay_test.cpp)
add_test(NAME teamplay COMMAND cst_teamplay_test)

add_executable(cst_save_history_test tests/save_history_test.cpp)
add_test(NAME save_history COMMAND cst_save_history_test)

add_executable(cst_engine_opt_test tests/engine_opt_test.cpp)
add_test(NAME engine_optimization COMMAND cst_engine_opt_test)

add_executable(cst_shared_world_test tests/shared_world_test.cpp)
add_test(NAME shared_world COMMAND cst_shared_world_test)

add_executable(cst_campaign_catalog_test tests/campaign_catalog_test.cpp)
add_test(NAME campaign_catalog COMMAND cst_campaign_catalog_test)

add_executable(cst_give_native_test tests/give_native_test.cpp)
add_test(NAME give_native COMMAND cst_give_native_test)
add_executable(cst_actor_registry_test tests/actor_registry_test.cpp)
add_test(NAME actor_registry COMMAND cst_actor_registry_test)

add_executable(cst_unified_alife_test tests/unified_alife_test.cpp)
add_test(NAME unified_alife COMMAND cst_unified_alife_test)

add_executable(cst_campaign_progress_test tests/campaign_progress_test.cpp)
add_test(NAME campaign_progress COMMAND cst_campaign_progress_test)

add_executable(cst_shared_saves_test tests/shared_saves_test.cpp)
add_test(NAME shared_saves COMMAND cst_shared_saves_test)

add_executable(cst_coop_menu_test tests/coop_menu_test.cpp)
add_test(NAME coop_menu_plan COMMAND cst_coop_menu_test)
if(WIN32)
  add_executable(cst_coop_menu WIN32 src/cst_coop_menu.cpp)
  target_link_libraries(cst_coop_menu PRIVATE user32 gdi32 shell32 ws2_32)
  add_test(NAME coop_menu_gui_selftest COMMAND cst_coop_menu --self-test)
endif()

add_executable(cst_server_browser_test tests/server_browser_test.cpp)
add_test(NAME server_browser COMMAND cst_server_browser_test)

add_executable(cst_scale_metrics_test tests/scale_metrics_test.cpp)
add_test(NAME scale_metrics COMMAND cst_scale_metrics_test)

add_executable(cst_admin_test tests/admin_test.cpp)
add_test(NAME admin_policy COMMAND cst_admin_test)

add_executable(cst_replica_identity_test tests/replica_identity_test.cpp)
add_test(NAME replica_identity COMMAND cst_replica_identity_test)

add_executable(cst_world_authority_test tests/world_authority_test.cpp)
add_test(NAME world_authority COMMAND cst_world_authority_test)

add_executable(cst_npc_lifecycle_test tests/npc_lifecycle_test.cpp)
add_test(NAME npc_lifecycle COMMAND cst_npc_lifecycle_test)

add_executable(cst_campaign_revision_test tests/campaign_revision_test.cpp)
add_test(NAME campaign_revision COMMAND cst_campaign_revision_test)

add_executable(cst_character_profiles_test tests/character_profiles_test.cpp)
add_test(NAME character_profiles COMMAND cst_character_profiles_test)

add_executable(cst_replication_lab_test tests/replication_lab_test.cpp)
add_test(NAME replication_lab COMMAND cst_replication_lab_test)

add_executable(cst_native_model_test tests/cst_native_model_test.cpp)
add_test(NAME native_menu_ux COMMAND cst_native_model_test)

add_executable(cst_lobby_test tests/lobby_test.cpp)
add_test(NAME cooperative_lobby COMMAND cst_lobby_test)

add_executable(cst_pre_session_test tests/pre_session_test.cpp)
add_test(NAME pre_session COMMAND cst_pre_session_test)

if(WIN32)
  add_executable(cst_transition_fixture tests/native_transition_fixture.cpp)
endif()

add_executable(cst_npc_binding_test tests/npc_binding_test.cpp)
add_test(NAME npc_binding_confirmation COMMAND cst_npc_binding_test)

add_executable(cst_shared_alife_test tests/shared_alife_test.cpp)
add_test(NAME shared_alife COMMAND cst_shared_alife_test)

add_executable(cst_entity_replication_test tests/entity_replication_test.cpp)
add_test(NAME entity_replication COMMAND cst_entity_replication_test)

add_executable(cst_ai_authority_test tests/ai_authority_test.cpp)
add_test(NAME ai_authority COMMAND cst_ai_authority_test)

add_executable(cst_combat_journal_test tests/combat_journal_test.cpp)
add_test(NAME shared_combat_journal COMMAND cst_combat_journal_test)

add_executable(cst_shared_squads_test tests/shared_squads_test.cpp)
add_test(NAME shared_squads COMMAND cst_shared_squads_test)

add_executable(cst_environment_sync_test tests/environment_sync_test.cpp)
add_test(NAME shared_environment COMMAND cst_environment_sync_test)

add_executable(cst_object_reservation_test tests/object_reservation_test.cpp)
add_test(NAME shared_objects COMMAND cst_object_reservation_test)

add_executable(cst_world_archive_test tests/world_archive_test.cpp)
add_test(NAME world_archive COMMAND cst_world_archive_test)

add_executable(cst_runtime_activation_test tests/cst_runtime_activation_test.cpp)
add_test(NAME runtime_activation COMMAND cst_runtime_activation_test)

add_executable(cst_profile_switch_test tests/cst_profile_switch_test.cpp)
add_test(NAME profile_switch COMMAND cst_profile_switch_test)

add_executable(cst_profile_consumers_test tests/cst_profile_consumers_test.cpp)
add_test(NAME profile_consumers COMMAND cst_profile_consumers_test)

add_executable(cst_campaign_boot_test tests/cst_campaign_boot_test.cpp)
add_test(NAME campaign_boot COMMAND cst_campaign_boot_test)

add_executable(cst_shared_start_test tests/cst_shared_start_test.cpp)
add_test(NAME shared_game_start COMMAND cst_shared_start_test)

add_executable(cst_cutscene_test tests/cst_cutscene_test.cpp)
add_test(NAME cutscene_state COMMAND cst_cutscene_test)

add_executable(cst_dialogue_test tests/cst_dialogue_test.cpp)
add_test(NAME shared_dialogue COMMAND cst_dialogue_test)

add_executable(cst_quest_progress_test tests/cst_quest_progress_test.cpp)
add_test(NAME shared_quest_progress COMMAND cst_quest_progress_test)
add_executable(cst_quest_journal_test tests/cst_quest_journal_test.cpp)
add_test(NAME shared_quest_journal COMMAND cst_quest_journal_test)

add_executable(cst_live_join_test tests/cst_live_join_test.cpp)
add_test(NAME join_in_progress COMMAND cst_live_join_test)

add_executable(cst_spawn_profile_test tests/spawn_profile_test.cpp)
add_test(NAME spawn_profile_catalogue COMMAND cst_spawn_profile_test)

add_executable(cst_population_test tests/population_test.cpp)
add_test(NAME shared_population COMMAND cst_population_test)

add_executable(cst_human_replication_test tests/human_replication_test.cpp)
add_test(NAME human_replication COMMAND cst_human_replication_test)

add_executable(cst_peer_markers_test tests/peer_markers_test.cpp)
add_test(NAME peer_markers COMMAND cst_peer_markers_test)

add_executable(cst_native_player_lifetime_test tests/native_player_lifetime_test.cpp)
add_test(NAME native_player_lifetime COMMAND cst_native_player_lifetime_test)

add_executable(cst_door_confirmations_test tests/door_confirmations_test.cpp)
add_test(NAME door_confirmations COMMAND cst_door_confirmations_test)

add_executable(cst_player_equipment_test tests/player_equipment_test.cpp)
add_test(NAME player_equipment COMMAND cst_player_equipment_test)

add_executable(cst_world_items_test tests/world_items_test.cpp)
add_test(NAME world_items_preview COMMAND cst_world_items_test)

if(WIN32)
    add_executable(cst_shutdown_trace_test tests/shutdown_trace_test.cpp)
endif()

add_executable(cst_lobby_table_test tests/cst_lobby_table_test.cpp)
add_test(NAME native_lobby_table COMMAND cst_lobby_table_test)

add_executable(cst_shared_quest_execution_test tests/shared_quest_execution_test.cpp)
add_test(NAME shared_quest_execution COMMAND cst_shared_quest_execution_test)

add_executable(cst_authority_mailbox_test tests/authority_mailbox_test.cpp)
add_test(NAME authority_mailbox COMMAND cst_authority_mailbox_test)

add_executable(cst_native_route_test tests/native_route_test.cpp)
add_test(NAME native_route_lease COMMAND cst_native_route_test)

# CST unattended validation: no indefinitely hanging tests.
get_property(CST_REGISTERED_TESTS DIRECTORY PROPERTY TESTS)
if(CST_REGISTERED_TESTS)
    set_tests_properties(${CST_REGISTERED_TESTS} PROPERTIES TIMEOUT 120)
endif()

add_executable(cst_save_reload_guard_test tests/save_reload_guard_test.cpp)
add_test(NAME save_reload_guard COMMAND cst_save_reload_guard_test)

add_executable(cst_remote_frame_budget_test tests/remote_frame_budget_test.cpp)
add_test(NAME remote_frame_budget COMMAND cst_remote_frame_budget_test)

add_executable(cst_network_interpolation_test tests/network_interpolation_test.cpp)
add_test(NAME network_interpolation COMMAND cst_network_interpolation_test)

add_executable(cst_player_animation_test tests/player_animation_test.cpp)
add_test(NAME player_animation COMMAND cst_player_animation_test)

add_executable(cst_player_lifecycle_test tests/player_lifecycle_test.cpp)
add_test(NAME player_lifecycle COMMAND cst_player_lifecycle_test)

add_executable(cst_npc_motion_test tests/npc_motion_test.cpp)
add_test(NAME npc_motion COMMAND cst_npc_motion_test)

add_executable(cst_npc_animation_test tests/npc_animation_test.cpp)
add_test(NAME npc_animation COMMAND cst_npc_animation_test)

add_executable(cst_census_order_test tests/census_order_test.cpp)
add_test(NAME census_order COMMAND cst_census_order_test)

add_executable(cst_multiplayer_stability_test tests/multiplayer_stability_test.cpp)
add_test(NAME multiplayer_stability COMMAND cst_multiplayer_stability_test)

add_executable(cst_native_actor_reload_test tests/native_actor_reload_test.cpp)
add_test(NAME native_actor_reload COMMAND cst_native_actor_reload_test)

add_executable(cst_guest_animation_recovery_test tests/guest_animation_recovery_test.cpp)
add_test(NAME guest_animation_recovery COMMAND cst_guest_animation_recovery_test)

add_executable(cst_npc_bulk_test tests/npc_bulk_test.cpp)
add_test(NAME npc_bulk_scheduling COMMAND cst_npc_bulk_test)
set_tests_properties(npc_bulk_scheduling PROPERTIES TIMEOUT 120)

add_executable(cst_npc_position_test tests/npc_position_test.cpp)
add_test(NAME npc_position_reconciliation COMMAND cst_npc_position_test)
set_tests_properties(npc_position_reconciliation PROPERTIES TIMEOUT 120)
