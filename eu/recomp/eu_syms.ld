/*
 * EU-only host patch symbols (eu/src/splitscreen_host.cpp).
 * Linked alongside upstream patches/syms.ld by eu/tools/build_patches_eu.py.
 */

pw64_split_enabled      = 0x8F002000;
pw64_player_switch      = 0x8F002004;
pw64_players_sync       = 0x8F002008;
pw64_active_player      = 0x8F00200C;
pw64_set_split_enabled  = 0x8F002010;
pw64_split_collision_mode = 0x8F002014;
