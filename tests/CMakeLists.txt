# ── Test target: model + engine layers only, no gtkmm ───────────────────────
#
# Deliberately does NOT link PkgConfig::GTKMM or include any src/ui, src/command,
# src/application.*, or src/main_window.* sources. This is enforced by construction
# (the source list below), not by a build flag — if a future change to src/model or
# src/engine starts pulling in gtkmm headers transitively, this target will fail to
# compile and that is the intended signal (see docs/audit/2026-08-21-test-framework-choice.md).
#
# ENG-01 adds engine_process.cpp/engine_controller.cpp to this target, which
# pulls in giomm/glibmm (Gio::Subprocess, Glib::signal_timeout) — NOT gtkmm.
# giomm/glibmm need no display server (confirmed: no DISPLAY/WAYLAND_DISPLAY
# required, same headless-safe property documented for sigc++-3.0 above), so
# this does not violate the "no gtkmm" invariant this target enforces by
# construction.

find_package(PkgConfig REQUIRED)

# PORT-03: portable stand-in engines (replace the /bin/cat + /bin/true
# POSIX hardcodes). Paths handed to the test targets as compile defs below.
add_subdirectory(mock_engine)

add_executable(ranls-gui-tests
    test_main.cpp
    test_move_history.cpp
    test_gomocup_protocol.cpp
    test_proto09_stable_rounds.cpp
    test_proto09_overlay_animator.cpp
    test_uir02_curve.cpp
    test_uir03_layout.cpp
    test_uir04_display.cpp
    test_uir05_labels.cpp
    test_proto03_protocol_extension.cpp
    test_game_state.cpp
    test_rt01_throttle.cpp
    test_rt04_tree_signal.cpp
    test_engine_log_model.cpp
    test_cons01_command_completer.cpp
    test_cons02_autocorrect.cpp
    test_pal01_palette_search.cpp
    test_pal03_settings_registry.cpp
    test_pal02_palette_catalog.cpp
    test_settings_storage.cpp
    test_eng01_engine_state.cpp
    test_eng02_revert_predicate.cpp
    test_eng03_pdeathsig.cpp
    test_eng04_drain.cpp
    test_eng05_exit.cpp
    test_eng06_shutdown.cpp
    test_eng08_health.cpp
    test_ui01_winrate_attribution.cpp
    test_ui13_wingraph_eval_coverage.cpp
    test_anlz01_analyze_mode_coverage.cpp
    test_anlz05_stop_then_move.cpp
    test_anlz06_search_intent_gate.cpp
    test_arch02_analysis_coordinator.cpp
    test_arch05_game_file_service.cpp
    test_proto04_stop_flush_race.cpp
    test_proto11_session.cpp
    test_proto07_yxanalz.cpp
    test_ui02_tree_row_highlight.cpp
    test_ui03_renju_forbidden.cpp
    test_ui03_standard_overline.cpp
    test_io01_game_io.cpp
    test_ui04_pv_reset.cpp
    test_ui07_pv_cross_position.cpp
    test_ui05_gutter_clipboard.cpp
    test_ui10_sticky_scroll.cpp
    test_ux06_wingraph_series.cpp
    test_anlz04_wingraph_bridge.cpp
    test_rdb01_container.cpp
    test_rdb01_game_graph.cpp
    test_rdb02_archive.cpp
    test_rdb03_node_analysis.cpp
    test_i18n01_catalog.cpp
    test_i18n02_wiring.cpp
    test_i18n03_language_setting.cpp
    test_i18n04_palette_titles.cpp

    # Sources under test (model/engine only — no UI, no gtkmm).
    ${CMAKE_SOURCE_DIR}/src/model/search_overlay_animator.cpp
    ${CMAKE_SOURCE_DIR}/src/i18n/i18n.cpp
    ${CMAKE_SOURCE_DIR}/src/i18n/i18n_lint.cpp
    ${CMAKE_SOURCE_DIR}/src/command/palette_search.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/palette_catalog.cpp
    ${CMAKE_SOURCE_DIR}/src/model/move_history.cpp
    ${CMAKE_SOURCE_DIR}/src/model/board_state.cpp
    ${CMAKE_SOURCE_DIR}/src/model/game_state.cpp
    ${CMAKE_SOURCE_DIR}/src/model/variation_tree.cpp
    ${CMAKE_SOURCE_DIR}/src/model/settings_storage.cpp
    ${CMAKE_SOURCE_DIR}/src/model/game_io.cpp
    ${CMAKE_SOURCE_DIR}/src/model/game_file_service.cpp
    ${CMAKE_SOURCE_DIR}/src/model/renju_rule.cpp
    ${CMAKE_SOURCE_DIR}/src/model/rdb/compressor.cpp
    ${CMAKE_SOURCE_DIR}/src/model/rdb/rdb_container.cpp
    ${CMAKE_SOURCE_DIR}/src/model/rdb/game_graph_cbor.cpp
    ${CMAKE_SOURCE_DIR}/src/model/rdb/game_graph_convert.cpp
    ${CMAKE_SOURCE_DIR}/src/model/rdb/game_archive.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/engine_process.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/engine_controller.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/analysis_coordinator.cpp
)

target_include_directories(ranls-gui-tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ranls-gui-tests PRIVATE
    ranls-gomocup
    PkgConfig::SIGCXX
    PkgConfig::GIOMM
    ZLIB::ZLIB
)

target_compile_features(ranls-gui-tests PRIVATE cxx_std_20)
add_dependencies(ranls-gui-tests session_peer mock_engine mock_engine_quit)

# PORT-03: on-disk paths of the portable stand-in engines (see mock_engine/).
target_compile_definitions(ranls-gui-tests PRIVATE
    SESSION_PEER_PATH="$<TARGET_FILE:session_peer>"
    MOCK_ENGINE_PATH="$<TARGET_FILE:mock_engine>"
    MOCK_ENGINE_QUIT_PATH="$<TARGET_FILE:mock_engine_quit>"
    PALETTE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/palette"
    PALETTE_LEXICON_PATH="${CMAKE_SOURCE_DIR}/src/resources/palette_lexicon.tsv"
    I18N_SRC_DIR="${CMAKE_SOURCE_DIR}/src"
    I18N_VI_PATH="${CMAKE_SOURCE_DIR}/src/resources/lang/vi.tsv"
)

# PAL-01: dev-only benchmark driver for the palette search engine (Model A);
# scripts/palette_bench.py runs it and the Whoosh baseline over the shared dataset.
# src/command/palette_search.cpp needs only the standard library + GLib (no gtkmm).
pkg_check_modules(GLIB2 REQUIRED IMPORTED_TARGET glib-2.0)
add_executable(ranls-palette-eval
    palette_eval_main.cpp
    ${CMAKE_SOURCE_DIR}/src/command/palette_search.cpp
)
target_include_directories(ranls-palette-eval PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(ranls-palette-eval PRIVATE PkgConfig::GLIB2)
target_compile_features(ranls-palette-eval PRIVATE cxx_std_20)

include(CTest)

# doctest ships a CMake helper (doctest_discover_tests) that registers one
# ctest case per TEST_CASE; we don't vendor that helper, so register the
# whole binary as a single ctest case instead — simpler and sufficient for
# this harness's size.
add_test(NAME ranls-gui-tests COMMAND ranls-gui-tests)
set_tests_properties(ranls-gui-tests PROPERTIES TIMEOUT 120)

# ── REL-02: CLI --version must equal the CMake PROJECT_VERSION ───────────────
#
# Script-based ctest case (links no gtkmm): runs the real ranls-gui binary
# headless with --version / -v and asserts the output equals PROJECT_VERSION,
# the single source of truth set in the top-level project(... VERSION ...).
add_test(NAME rel02-version-single-source
    COMMAND ${CMAKE_COMMAND}
        -DRANLS_GUI_BIN=$<TARGET_FILE:ranls-gui>
        -DEXPECTED_VERSION=${PROJECT_VERSION}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_version.cmake
)

# ── ARCH-01: src/model must not include engine/ (layer rule) ────────────────
add_test(NAME arch01-model-no-engine-includes
    COMMAND ${CMAKE_COMMAND}
        -DMODEL_DIR=${PROJECT_SOURCE_DIR}/src/model
        -P ${CMAKE_CURRENT_SOURCE_DIR}/arch01_check_model_includes.cmake
)

# ── PORT-04: no POSIX M_PI-style constants in src/ (strict C++20 on MinGW) ───
add_test(NAME port04-no-posix-math-constants
    COMMAND ${CMAKE_COMMAND}
        -DSRC_DIR=${PROJECT_SOURCE_DIR}/src
        -P ${CMAKE_CURRENT_SOURCE_DIR}/port04_check_no_posix_math_constants.cmake
)

# ── Second target: widget-level UI tests (DOES link gtkmm) ──────────────────
#
# UI-07 (second pass) proved that a defect can live entirely inside a widget's
# own bookkeeping — PVView::update() shrank its `rows_` vector while GTK
# refused the corresponding listBox_.remove(), leaving orphaned rows on screen
# — with every model/engine-layer assertion still perfectly green. Nothing in
# ranls-gui-tests could ever see that, by construction.
#
# So this is a SEPARATE binary rather than an addition to ranls-gui-tests: the
# "no gtkmm in ranls-gui-tests" invariant documented above (and in
# docs/audit/2026-08-21-test-framework-choice.md) stays enforced by
# construction for that target, while real widgets get real coverage here.
# The binary skips its cases with a clean exit 0 when no display server is
# available, so it is safe in a headless CI.
pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-4.0)

# NAME-03: the UI tests link their own copy of the app's GResource bundle.
set(RANLS_UI_TEST_GRESOURCE_C ${CMAKE_CURRENT_BINARY_DIR}/ranls_gresource.c)
file(GLOB_RECURSE RANLS_UI_TEST_RESOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/resources/*)
add_custom_command(
    OUTPUT  ${RANLS_UI_TEST_GRESOURCE_C}
    COMMAND ${GLIB_COMPILE_RESOURCES}
            --target=${RANLS_UI_TEST_GRESOURCE_C}
            --sourcedir=${CMAKE_SOURCE_DIR}/src/resources
            --generate-source
            ${RANLS_GRESOURCE_XML}
    DEPENDS ${RANLS_GRESOURCE_XML} ${RANLS_UI_TEST_RESOURCES}
    VERBATIM
)
set_source_files_properties(${RANLS_UI_TEST_GRESOURCE_C} PROPERTIES
    COMPILE_OPTIONS "$<IF:$<BOOL:${MSVC}>,/w,-w>")

add_executable(ranls-gui-ui-tests
    ${RANLS_UI_TEST_GRESOURCE_C}
    test_name03_app_icon.cpp
    test_ui07_pv_view_rows.cpp
    test_ui08_no_empty_state_text.cpp
    test_ui10_engine_log_scroll_target.cpp
    test_ui12_move_log_scroll_target.cpp
    test_ui11_about_dialog.cpp
    test_port01_engine_path_check.cpp
    test_name01_window_title.cpp
    test_anlz01_analyze_mode_action.cpp
    test_anlz05_no_automove_action.cpp
    test_cons01_command_autocomplete.cpp
    test_cons02_autocorrect_dispatch.cpp
    test_anlz07_analyze_restart_convergence.cpp
    test_proto05_incremental_stream.cpp
    test_proto06_analysis_overlay.cpp
    test_fix_winrate_engine_scale.cpp
    test_ui16_hover_occupied.cpp
    test_ui17_renderer_state_isolation.cpp
    test_ui19_best_ring_clears_tag_text.cpp
    test_ui20_stone_number_centered.cpp
    test_ui22_board_padding.cpp
    test_ui23_paned_min_measure.cpp
    test_ui23_monospace_stack.cpp
    test_ui24_gutter_tag_fits.cpp
    test_ui26_tag_label_no_plate.cpp
    test_rt05_board_background_cache.cpp
    test_uir01_theme.cpp
    test_uir02_motion.cpp
    test_uir03_workspace.cpp
    test_uir04_controls.cpp
    test_uir05_tree.cpp
    test_uir06_logs.cpp
    test_uir08_keyboard.cpp
    test_ux07_board_mark_model.cpp
    test_fix_database_marker_winrate.cpp
    test_ux07_board_marks_render.cpp
    test_ux08_tooltip_model.cpp
    test_ux08_hover_crosshair.cpp
    test_ux08_board_view_tooltip.cpp
    test_proto07_yxanalz_console.cpp
    test_proto11_console.cpp
    test_arch03_help_pinned.cpp
    test_eng03_close_request.cpp
    test_eng08_health_bar.cpp
    test_rdb02_save_open.cpp
    test_rdb03_ui_node_analysis.cpp
    test_pal03_settings_dialog.cpp
    test_pal02_command_palette.cpp
    test_i18n02_live_refresh.cpp
    test_i18n03_ui.cpp
    test_i18n04_ui.cpp
    test_i18n07_confirm_buttons.cpp
    test_ux09_apply_invalid_engine_path.cpp

    # UI sources under test.
    ${CMAKE_SOURCE_DIR}/src/i18n/i18n.cpp
    ${CMAKE_SOURCE_DIR}/src/main_window.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/about_dialog.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/confirm_dialog.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/health_bar.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/bottom_panel.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/pv_view.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/analysis_panel.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/empty_state.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/engine_status.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/tree_explorer.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/tree_node_view.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/win_graph_view.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/board_view.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/motion.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/board_renderer.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/settings_dialog.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/language_setting.cpp
    ${CMAKE_SOURCE_DIR}/src/i18n/i18n_resource.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/command_palette.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/palette_catalog.cpp
    ${CMAKE_SOURCE_DIR}/src/command/palette_search.cpp
    ${CMAKE_SOURCE_DIR}/src/command/command.cpp
    ${CMAKE_SOURCE_DIR}/src/command/command_dispatcher.cpp

    # Model/engine sources they depend on.
    ${CMAKE_SOURCE_DIR}/src/model/move_history.cpp
    ${CMAKE_SOURCE_DIR}/src/model/board_state.cpp
    ${CMAKE_SOURCE_DIR}/src/model/game_state.cpp
    ${CMAKE_SOURCE_DIR}/src/model/variation_tree.cpp
    ${CMAKE_SOURCE_DIR}/src/model/renju_rule.cpp
    ${CMAKE_SOURCE_DIR}/src/model/board_view_model.cpp
    ${CMAKE_SOURCE_DIR}/src/model/search_overlay_animator.cpp
    ${CMAKE_SOURCE_DIR}/src/model/settings_storage.cpp
    ${CMAKE_SOURCE_DIR}/src/model/game_io.cpp
    ${CMAKE_SOURCE_DIR}/src/model/game_file_service.cpp
    ${CMAKE_SOURCE_DIR}/src/model/rdb/compressor.cpp
    ${CMAKE_SOURCE_DIR}/src/model/rdb/rdb_container.cpp
    ${CMAKE_SOURCE_DIR}/src/model/rdb/game_graph_cbor.cpp
    ${CMAKE_SOURCE_DIR}/src/model/rdb/game_graph_convert.cpp
    ${CMAKE_SOURCE_DIR}/src/model/rdb/game_archive.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/engine_process.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/engine_controller.cpp
    ${CMAKE_SOURCE_DIR}/src/engine/analysis_coordinator.cpp
)

target_include_directories(ranls-gui-ui-tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_BINARY_DIR}/generated   # UI-11: generated version.h / build_info.h
)

target_link_libraries(ranls-gui-ui-tests PRIVATE
    ranls-gomocup
    PkgConfig::GTKMM
    PkgConfig::SIGCXX
    PkgConfig::GIOMM
    ZLIB::ZLIB
)

target_compile_features(ranls-gui-ui-tests PRIVATE cxx_std_20)

# PORT-03: on-disk paths of the portable stand-in engines (see mock_engine/).
target_compile_definitions(ranls-gui-ui-tests PRIVATE
    PALETTE_LEXICON_PATH="${CMAKE_SOURCE_DIR}/src/resources/palette_lexicon.tsv"
    I18N_VI_PATH="${CMAKE_SOURCE_DIR}/src/resources/lang/vi.tsv"
    STYLE_CSS_PATH="${CMAKE_SOURCE_DIR}/src/resources/style.css"
    SESSION_PEER_PATH="$<TARGET_FILE:session_peer>"
    MOCK_ENGINE_PATH="$<TARGET_FILE:mock_engine>"
    MOCK_ENGINE_QUIT_PATH="$<TARGET_FILE:mock_engine_quit>"
)

add_dependencies(ranls-gui-ui-tests session_peer)

add_test(NAME ranls-gui-ui-tests COMMAND ranls-gui-ui-tests)
