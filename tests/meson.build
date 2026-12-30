# Unit tests. Each test is a separate executable linked to starhaven_core and to
# Catch2 v3 (with main). Tests must be hermetic: they use synthetic fixtures only
# and never touch the user's game install.

test('save_repository',
  executable('test_save_repository', 'test_save_repository.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('new_game',
  executable('test_new_game', 'test_new_game.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('loading_plan',
  executable('test_loading_plan', 'test_loading_plan.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('startup_journey',
  executable('test_startup_journey', 'test_startup_journey.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('completion',
  executable('test_completion', 'test_completion.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('byte_reader',
  executable('test_byte_reader', 'test_byte_reader.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('random',
  executable('test_random', 'test_random.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('lod_archive',
  executable('test_lod_archive', 'test_lod_archive.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('game_lod',
  executable('test_game_lod', 'test_game_lod.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('bitmap',
  executable('test_bitmap', 'test_bitmap.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('sprite',
  executable('test_sprite', 'test_sprite.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('odm',
  executable('test_odm', 'test_odm.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('math3d',
  executable('test_math3d', 'test_math3d.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('rasterizer',
  executable('test_rasterizer', 'test_rasterizer.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('texture',
  executable('test_texture', 'test_texture.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('tile_set',
  executable('test_tile_set', 'test_tile_set.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('tile_table',
  executable('test_tile_table', 'test_tile_table.cpp',
    dependencies : [starhaven_dep, catch2_main, zlib_dep]),
  workdir : meson.current_build_dir(),
)

test('terrain_mesh',
  executable('test_terrain_mesh', 'test_terrain_mesh.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('map_event',
  executable('test_map_event', 'test_map_event.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('vid_archive',
  executable('test_vid_archive', 'test_vid_archive.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('smacker',
  executable('test_smacker', 'test_smacker.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('blv',
  executable('test_blv', 'test_blv.cpp',
    dependencies : [starhaven_dep, catch2_main, zlib_dep]),
  workdir : meson.current_build_dir(),
)

test('blv_sector',
  executable('test_blv_sector', 'test_blv_sector.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('collision',
  executable('test_collision', 'test_collision.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('wav',
  executable('test_wav', 'test_wav.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('snd_archive',
  executable('test_snd_archive', 'test_snd_archive.cpp',
    dependencies : [starhaven_dep, catch2_main, zlib_dep]),
  workdir : meson.current_build_dir(),
)

test('monster_list',
  executable('test_monster_list', 'test_monster_list.cpp',
    dependencies : [starhaven_dep, catch2_main, zlib_dep]),
  workdir : meson.current_build_dir(),
)

test('object_table',
  executable('test_object_table', 'test_object_table.cpp',
    dependencies : [starhaven_dep, catch2_main, zlib_dep]),
  workdir : meson.current_build_dir(),
)

test('scene',
  executable('test_scene', 'test_scene.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('mp3',
  executable('test_mp3', 'test_mp3.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('text_table',
  executable('test_text_table', 'test_text_table.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('sprite_frames',
  executable('test_sprite_frame_table', 'test_sprite_frame_table.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('sound_table',
  executable('test_sound_table', 'test_sound_table.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('chest_table',
  executable('test_chest_table', 'test_chest_table.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('overlay_table',
  executable('test_overlay_table', 'test_overlay_table.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('portrait_frame_table',
  executable('test_portrait_frame_table', 'test_portrait_frame_table.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('decoration_frame_table',
  executable('test_decoration_frame_table', 'test_decoration_frame_table.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('map_session',
  executable('test_map_session', 'test_map_session.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('font',
  executable('test_font', 'test_font.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('inspect',
  executable('test_inspect', 'test_inspect.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('building_stats',
  executable('test_building_stats', 'test_building_stats.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('npc_stats',
  executable('test_npc_stats', 'test_npc_stats.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('interface_strings',
  executable('test_interface_strings', 'test_interface_strings.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('name_table',
  executable('test_name_table', 'test_name_table.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('profession_text',
  executable('test_profession_text', 'test_profession_text.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('daylight',
  executable('test_daylight', 'test_daylight.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('map_script',
  executable('test_map_script', 'test_map_script.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('script_walk',
  executable('test_script_walk', 'test_script_walk.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('script_coverage',
  executable('test_script_coverage', 'test_script_coverage.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('script_commands',
  executable('test_script_commands', 'test_script_commands.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('script_decorations',
  executable('test_script_decorations', 'test_script_decorations.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('launches',
  executable('test_launches', 'test_launches.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('travel',
  executable('test_travel', 'test_travel.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('save',
  executable('test_save', 'test_save.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('training',
  executable('test_training', 'test_training.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('use_items',
  executable('test_use_items', 'test_use_items.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('spell_effects',
  executable('test_spell_effects', 'test_spell_effects.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('enchant',
  executable('test_enchant', 'test_enchant.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('traps',
  executable('test_traps', 'test_traps.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('promotion',
  executable('test_promotion', 'test_promotion.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('skills',
  executable('test_skills', 'test_skills.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('body_magic',
  executable('test_body_magic', 'test_body_magic.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('weapon_specials',
  executable('test_weapon_specials', 'test_weapon_specials.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('spell_damage',
  executable('test_spell_damage', 'test_spell_damage.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('buffs',
  executable('test_buffs', 'test_buffs.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('conditions',
  executable('test_conditions', 'test_conditions.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('hire',
  executable('test_hire', 'test_hire.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('temple',
  executable('test_temple', 'test_temple.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('conversation',
  executable('test_conversation', 'test_conversation.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('shop',
  executable('test_shop', 'test_shop.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('clock',
  executable('test_clock', 'test_clock.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('combat',
  executable('test_combat', 'test_combat.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('dice',
  executable('test_dice', 'test_dice.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('inventory',
  executable('test_inventory', 'test_inventory.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('party',
  executable('test_party', 'test_party.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('monster_ai',
  executable('test_monster_ai', 'test_monster_ai.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('monster_spawn',
  executable('test_monster_spawn', 'test_monster_spawn.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('journal',
  executable('test_journal', 'test_journal.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('startup_flow',
  executable('test_startup_flow', 'test_startup_flow.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('game_install',
  executable('test_game_install', 'test_game_install.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('startup_media',
  executable('test_startup_media', 'test_startup_media.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('items',
  executable('test_items', 'test_items.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('script_message',
  executable('test_script_message', 'test_script_message.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

test('script_items',
  executable('test_script_items', 'test_script_items.cpp',
    dependencies : [starhaven_dep, catch2_main]),
  workdir : meson.current_build_dir(),
)

# Current-decoration event state, interaction and save compatibility.
test('decoration_events',
  executable('test_decoration_events', 'test_decoration_events.cpp',
    dependencies: [starhaven_dep, catch2_main],
  ),
)

# Indoor face masks, collision, animation selection and persistence.
test('script_faces',
  executable('test_script_faces', 'test_script_faces.cpp',
    dependencies: [starhaven_dep, catch2_main],
  ),
)

# Opcode 34 decoding and independent descriptor/item ID spaces.
test('script_objects',
  executable('test_script_objects', 'test_script_objects.cpp',
    dependencies: [starhaven_dep, catch2_main],
  ),
)

# Restore the same live map memory used by the application adapter.
test('map_memory',
  executable('test_map_memory', 'test_map_memory.cpp',
    dependencies: [starhaven_dep, catch2_main],
  ),
)

# Live party context carried through event entry and continuations.
test('party_event',
  executable('test_party_event', 'test_party_event.cpp',
    dependencies: [starhaven_dep, catch2_main],
  ),
)

# Temporary event objects before broad opcode-34 dispatch.
test('temporary_objects',
  executable('test_temporary_objects', 'test_temporary_objects.cpp',
    dependencies: [starhaven_dep, catch2_main],
  ),
)

test('script_loot',
  executable('test_script_loot', 'test_script_loot.cpp',
    dependencies: [starhaven_dep, catch2_main, zlib_dep]),
)

test('game_session',
  executable('test_game_session', 'test_game_session.cpp',
    dependencies: [starhaven_dep, catch2_main]),
)

# Synthetic SDL events only. No window, devices or game resources.
test('input_router',
  executable('test_input_router', 'test_input_router.cpp', '../src/application/input_router.cpp',
    dependencies: [starhaven_dep, catch2_main, sdl3_dep]),
  workdir: meson.current_build_dir(),
)
