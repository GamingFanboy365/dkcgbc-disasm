"""Descriptive names for the local labels of the engine and the player code.

tools/localnames.py names every jump target after the shape of the code around
it (.loop, .skip, .else_5a84). Here the labels of bank $00 (the engine) and
bank $09 (the player and everything he touches) get names for what the code
there does, from reading it. A label not listed keeps its structural name,
where that already says it (.loop around a copy, .done before a ret).

TEXT: bank -> lines of "Routine: address=name ...", continued on indented
lines. Addresses are the CPU's. names() checks that every entry still is a
local label of the routine it is listed under.
"""

TEXT = {
    0x00: """
Init: 0155=restart 017d=clear_hram 01a9=clear_wram_bank 01b2=clear_wram
    01d8=copy_oam_dma 01e8=wait_release 021c=main_loop 0248=wait_vblank
SetDoubleSpeed: 00b0=wait_switch
SetNormalSpeed: 00cb=wait_switch
NotGBC: 0293=wait_vblank 02ca=hang
Random: 0370=check_bit_1 0376=shift
HDMACopy: 03ad=wait_not_hblank 03b8=wait_hdma
GetBitMask: 03cb=low_shift 03cd=shift_low 03d3=high_byte 03dc=high_shift 03de=shift_high
Decompress: 03ef=fill 03f7=not_a_run 03fe=copy_literals 0406=back_reference
    0414=copy_back
State_EnterCrankysCabin: 052e=enter
State_EnterShop: 05a8=candy 05bf=cranky 05d6=funky 05ed=banana_hoard
LCDSplitHandler: 0635=near_bottom 063c=set_edge_colour 0650=at_top 0658=blank_palette
    0667=at_bottom 0671=restore_palette
RandomBelow: 0696=first_draw 0699=reduce 069f=below
LoadTextString: 06d4=next_char 06e6=advance 06e9=new_line 06f9=end_of_text
WriteScrollEdges: 072e=column_tiles 0747=row_tiles 075d=column_attrs 0778=row_attrs
UpdateMapScroll: 0791=load_column 07a0=load_row 07a4=vertical 07ae=load_column_vertical
    07bd=load_row_vertical
LoadMapColumn: 07e3=got_tile_x 07ec=got_map_bank 0823=got_tile_y 083c=next_block
    0852=got_block_bank
LoadMapRow: 08b3=got_tile_y 0903=got_tile_x 090c=got_map_bank 0921=next_block
    0937=got_block_bank 097a=same_map_bank
LoadMapColumn_Vertical: 09a0=got_tile_x 09d4=got_tile_y 09dd=got_map_bank
    09fb=next_block 0a11=got_block_bank 0a65=same_map_bank
LoadMapRow_Vertical: 0a8b=got_tile_y 0a94=got_map_bank 0adc=got_tile_x 0afa=next_block
    0b10=got_block_bank
LoadMap: 0b9c=load_layer 0bc3=load_extra_layer
DrawMapArea: 0c26=next_row 0c29=next_block 0c33=got_map_bank 0c4a=got_block_bank
    0c56=got_plane 0c62=next_tile_row 0c64=next_tile 0c7f=same_map_bank 0ca2=wait_hdma
DrawMapArea_Vertical: 0ce6=next_row 0ce9=next_block 0cf3=got_map_bank
    0d13=got_block_bank 0d1f=got_plane 0d2d=next_tile_row 0d2f=next_tile 0d68=wait_hdma
ApplyMapPatch: 0d85=next_row 0d87=next_cell
SetMapCell: 0daf=got_map_bank 0dcc=vertical 0dd4=got_map_bank_vertical
    0df6=draw_if_visible 0e3c=got_block_bank 0e45=next_tile_row 0e47=wait_drawing
    0e4c=wait_hblank 0e56=copy_tiles 0e61=wait_drawing_2 0e66=wait_hblank_2
    0e73=copy_attrs
LoadCommonSpriteTiles: 0ea9=wait_not_hblank 0eb3=wait_hdma 0ecc=wait_not_hblank_2
    0ed6=wait_hdma_2
CopyOAMBuffersForward: 0f61=copy_layer_2 0f74=layer_1 0f80=copy_layer_1 0f93=layer_0
    0f9f=copy_layer_0 0fae=fill_rest 0fb3=hide_next
CopyOAMBuffersBackward: 0fca=copy_layer_0 0fe2=layer_1 0fee=copy_layer_1 1006=layer_2
    1012=copy_layer_2 102a=fill_rest 102b=hide_next
BuildOAM: 0f1d=backward
AnimateSpriteTiles: 0f4c=wait_hdma
DrawSpriteFrame: 1064=got_tile_count 1080=got_sprite_count 10a6=choose_flip
    10b5=next_sprite 10c4=got_x 10d6=got_y 10f8=advance 10fd=finish 1109=wait_hdma
    110e=done 1110=cancel_hdma 111e=hdma_over 1120=flip_x 112c=next_sprite_flip_x
    113b=got_x_flip_x 114d=got_y_flip_x 116f=advance_flip_x 1177=flip_y
    1183=next_sprite_flip_y 1192=got_x_flip_y 11a4=got_y_flip_y 11c6=advance_flip_y
    11ce=own_attrs 11d7=next_sprite_attrs 11e6=got_x_attrs 11f8=got_y_attrs
    121b=advance_attrs 1224=flip_x_attrs 1230=next_sprite_flip_x_attrs
    123f=got_x_flip_x_attrs 1251=got_y_flip_x_attrs 1274=advance_flip_x_attrs
AnimateObject: 1295=next_command 12b6=command 12db=cmd_jump 12e0=cmd_call 12ed=cmd_speed
    12f6=cmd_xor_attr 1301=cmd_clear_flag 130b=cmd_sfx_1 1312=cmd_sfx_2 1319=cmd_sfx_3
    1320=cmd_sfx_4 1327=cmd_hitbox 1331=cmd_word
DrawObject: 134f=draw
HUD_DrawBananas: 13d2=units_digit
HUD_DrawLives: 143f=units_digit
HUD_DrawItems: 148a=kong_letters 14ac=letter_o 14c7=letter_n 14e2=letter_g
    14fb=letters_done 1504=row_of_icons 151c=next_icon 1535=icons_done
    153a=icon_and_number 1587=units_digit 1590=number_done
CheckObjectOnScreen: 15d8=limit_bottom 15dc=got_bottom 15ea=next_piece
InitObjectSlots: 1689=fill_free_list
BuildSpawnGrid: 16b3=next_object 16cf=find_end 16d7=advance 16dd=vertical
    16e0=next_object_vertical 1707=find_end_vertical 170f=advance_vertical
LoadLevelObjects: 171b=next_object 1724=copy_fields 1737=copy_string 1740=banana_strings
    1747=next_banana_string 1757=copy_rows
SpawnLevelObjects: 17e0=spawn 1823=banana_string 1828=object_group 182b=next_object
SpawnObjectGroup: 1873=count_member 187e=spawn
ApplyObjInit: 188f=start_list 1893=next_field 18a2=word_field 18ad=control
    18b7=include_list
AllocObject: 18c8=take_slot 18dd=clear_slot
DeleteObject: 190f=free_slot
SpawnObjectsOnScroll: 1a04=next_column 1a15=vertical 1a34=next_row 1a36=next_cell
UpdateSpawnWindow: 1992=water_level
State_WorldMapInit: 1a73=play_song 1aee=copy_raster_table
State_WorldMapLook: 1b7b=scroll_left 1b80=check_right 1b90=scroll_right 1b93=draw_column
    1b97=stop_looking
State_WorldMapWalk: 1c18=scale_x 1c30=scale_y 1c5b=set_step_frames 1c66=start_step
    1c6e=arrived
WorldMapLCDHandler: 1d03=load_palette 1d0e=wait_hblank 1d26=set_next_line
WorldMap_ReadNode: 1d8d=enter_level 1d9c=change_map 1da6=enter_shop
    1db6=crosshair_cranky 1df8=got_direction
AddSignedWordTo24: 1ca7=add
DrawWorldMapColumn: 1e5c=copy_tiles 1e75=copy_attrs
GetWorldMapColumnToDraw: 1e99=moving_left
InitWorldMapGraphics: 1ea6=next_tile_set
AnimateWorldMapTiles: 1ed8=got_frame
DrawWorldMapScreen: 1f38=next_row 1f3a=next_tile
CopyWorldTileMap: 1f97=next_column 1f98=copy_column
GetWorldMapScrollTarget: 1fba=not_negative 1fc4=check_max
UpdateWorldMapScroll: 1fef=scroll_left 1ff5=scroll
UpdateWorldMapSprites: 20d3=hide_rest
WorldMap_UpdateNodeSong: 2032=got_attr 2058=next_char 2076=advance 207c=end_of_line
    2088=centre_line 2094=line_centred 209f=end_of_text 20a8=hide_rest
GetCameraRegionEdge: 21b9=got_edge
SetCameraRegion: 21cd=copy
UpdateCameraRegion: 20ec=check_region 2125=next_region 212d=found_region 214b=limit_left
    2151=got_left 2164=got_right 2189=limit_top 218f=got_top 21a2=got_bottom
GetTerrainUnderObject: 2231=get_row 2238=got_row 2252=got_map_bank 227e=found
    22a5=search_up 22b9=above_map 22bc=search_down 22d0=below_map 22d3=vertical
    22e1=get_row_vertical 22ea=got_row_vertical 2321=got_map_bank_vertical
    233d=found_vertical 2365=search_up_vertical 2379=got_bank_up 238e=above_map_vertical
    2390=search_down_vertical 23a5=got_bank_down 23bb=no_ground 23d3=solid_to_top
State_EnterLevel: 2490=got_entrance
State_LoadLevel: 258a=check_stop_go 2593=check_loopy_lights 259c=check_flicker
    25a5=check_snow 25ac=draw_level 25f7=check_entrance_1 260f=check_entrance_2
    262c=start_level
State_Level: 2664=play_frame 267d=pause 268e=paused 269c=unpause 26ad=select_pressed
    26b3=leave_level 26f6=add_bananas 2713=add_lives 272d=over_99_lives 273a=choose_next
    2758=game_over 275e=ending
UpdateCamera: 28cb=shift_x_positive 28cc=store_shift_x 28cf=move_x 2903=move_right
    2914=add_x 2929=update_y 293c=shift_y_step 293f=shift_y_positive 2940=store_shift_y
    2943=move_y 2956=got_target_y 297c=move_down 298d=add_y
GetCameraTargetX: 29df=got_left 29f0=got_right
GetCameraTargetY: 2a21=check_ground_line 2a38=got_player_y 2a4d=got_top 2a5e=got_bottom
RasterLCDHandler: 2457=return
Pause_LoadPalette: 2abf=wait_hblank
CommitPlatformList: 2b00=copy
State_RareLogo: 2b44=finished
CopyScreenTileMap: 2bfe=next_row 2bff=next_tile
PreloadObjPalettes: 2cc0=next_palette 2cda=copy_colours 2ced=list_free_slots
AllocObjPalette: 2d0c=none_free 2d12=load 2d43=copy_colours
UpdatePalettes: 2d87=to_white 2d8d=upload
UploadBGPalettes: 2dc5=next_palette
LoadOBJPalettesInHBlank: 2df8=next_palette
FadePalettesToBlack: 2e17=next_colour 2e22=next_bit 2e27=no_add 2e35=store
FadePalettesToWhite: 2e49=next_colour 2e58=next_bit 2e5d=no_add 2e6b=store
State_BeginFade: 2e8f=start_at_zero
State_Fading: 2eb1=store_fade_out 2eb6=fade_in 2ec5=store_fade_in 2ec8=apply
    2ed7=to_white 2edd=check_blank_palette
StartSFX: 2f64=start 2f79=not_channel_1
UpdateSFXChannel: 2fba=keep_note 2fd5=set_timer 2fe0=write_regs 2fe8=command
    2ff9=no_tick 3008=slide_step 301c=slide 3026=got_slide_sign 303a=vibrato
StartQueuedSFX: 3188=check_queue_2 3193=check_queue_3 319e=check_queue_4
    31a9=clear_queue
UpdateMusic: 31c2=next_channel 31e6=write_channel 31f2=check_nrx2 31fa=check_nrx3
    3202=check_nrx4 320d=next_registers
PlaySong: 3137=init_channel
UpdateMusicChannel: 323a=read_stream 323f=next_byte
Music_JumpHL: 3285=default_envelope 3288=store_envelope 3289=start_note 32b4=rest
Music_UpdateVibrato: 32d3=delay_over 32de=got_count 32ec=up 32ee=add_depth 32f3=got_high
Sound_WriteChannelRegisters: 3355=got_mask
MusCmd_Ret: 34d8=last_level
RunFlowScript: 38d5=follow_pointer 38ee=save_pointer 38f7=three_args 3905=two_args
    390f=one_arg 3915=one_arg_2
State_ChooseEndingMessage: 3965=by_language
ApplyXVelocity: 39c2=add 39d5=got_high
UndoYVelocity: 39f8=got_high
UpdateVelocity: 3a2c=x_increased 3a35=decrease_x 3a51=x_decreased 3a58=update_y
    3a89=y_increased 3a91=decrease_y 3aad=y_decreased
DespawnIfOutOfRange: 3ac9=check_spawn_point 3b02=check_position 3b34=despawn
CheckRangeLimit: 3b7b=minus_side 3b83=check_sign
TurnAtRangeLimit: 3b92=vertical 3b95=check
SwingingRope_Touch: 3c2e=no_grab 3c31=check_segments 3c74=next_segment
    3c89=segment_missed 3c8e=next_segment_flipped 3ca2=segment_missed_flipped
    3ca5=got_segment 3cd9=finish
State_FrontEnd: 3d51=store_file 3d5a=store_language 3d63=store_lives 3d6c=reset_lives
    3d79=set_flow 3d7f=resume
LoadBGPaletteSet: 3cf0=copy
""",
    0x09: """
SetOrbitPosition: 40ec=x_bit_4 40f3=x_bit_3 40fa=x_bit_2 4101=x_bit_1 4108=x_bit_0
    410f=x_scaled 4116=got_x_high 413d=y_bit_4 4144=y_bit_3 414b=y_bit_2 4152=y_bit_1
    4159=y_bit_0 4160=y_scaled 4167=got_y_high
DroppedEnemy: 4040=animate
Enemy_HandleContact: 4192=hit_by_object 4199=defeat 41b3=defeated 41b5=survived
ReturnExit_Touch: 407b=leave
GiveExtraLife: 40ab=over_99
LoseLife: 40c6=no_spares 40d3=last_life
Obj_PatrolOnTerrain: 423b=check_range
CheckPlayerContact: 43f5=store_object 4439=got_left_flipped 443d=not_flipped
    444b=got_left 444d=get_top 445c=got_top 4462=check_object 446e=check_collision
    448f=check_x_distance 44cf=got_other_top 44e2=check_y_distance
SpellBonus_CheckTouch: 451b=ignored
SpellBonus_Letter_Touch: 4543=right_letter 454a=wrong_letter
MatchBonus_Item_Touch: 45cd=any_order 45f0=check_same 45fc=matched 4615=lose
ShuffleBonus_Spot_Touch: 4653=right_spot
StompBonus_Klaptrap_Touch: 4698=hurt 469b=lose
StompBoss_Touch: 4730=check_attack 4758=apply_hit 4760=guarded 476e=bounce_off
    4773=roll_or_slap 4778=player_hurt 4789=defeated 479c=apply_defeat
QueenB_Touch: 47fd=hit_by_barrel 481d=apply_hit 4836=set_speed
KingKRool_Touch: 4890=not_guarded 48b8=apply_hit 48bb=bounce 48c0=fake_defeat
    48db=push_player 48f1=remove_crown 490b=play_sound 4913=roll_or_slap
Player_EnterLevel_Begin: 49be=choose_player 49d3=start_as_kong 49e8=on_land
    49ed=in_water 49f2=animal_level 4a00=keep_animal 4a0c=winky 4a11=rambi 4a16=expresso
    4a1b=enguarde 4a20=check_entry 4a2e=launched 4a69=launched_animal 4a81=set_animation
    4a89=walk_in
Player_EnterLevel_Walk: 4ab2=walk
Player_SetKongOnLand: 4ac5=set_palette 4ae0=set_accel
Player_OnGround: 4b0e=check_b 4b1d=check_select 4b24=check_down 4b2a=check_direction
    4b51=update 4b5c=start_crouch 4b78=held_right 4b86=walk_right 4baa=no_run_right
    4bc1=set_speed_right 4bdc=right_done 4bdf=held_left 4bed=walk_left 4c11=no_run_left
    4c28=set_speed_left 4c43=left_done 4c46=pressed_a 4c68=pressed_b 4ca0=roll_right
    4caa=roll_right_standing 4caf=roll_left 4cb9=roll_left_standing 4cbc=start_roll
    4cd9=set_roll_time 4cdf=swap_kongs 4cea=start_crawl
Player_InAir: 4d23=check_landing 4d3f=move
Player_Crouch: 4d6d=diddy 4d6f=check_stand_up 4d83=update
Player_HandSlap: 4dc0=place_hitbox 4dde=slap_done 4ddf=update
Player_HandSlapEnd: 4e18=update
Player_Roll: 4e38=check_end 4e51=roll_on 4e5d=stop_rolling 4e6e=coast 4e7a=move
    4e94=held_left 4eac=held_right 4eb6=turn_right 4ec8=jump 4ede=pause
Player_RollPause: 4f69=update 4f71=pause_over
Player_Crawl: 4f10=set_animation 4f19=check_ceiling 4f28=update 4f33=crawl_left
    4f49=crawl_right
Player_SetKongSwimming: 4f86=set_palette
Player_Swim: 4fb5=steer 4fc1=got_side_speed 4fd2=move 4fdd=held_down 4fe9=set_dive_speed
    4ff1=stroke 4ffc=get_stroke_speed 5008=check_down 501a=set_stroke_speed
    5022=swap_kongs
PlayerRambi: 5066=check_b 5080=check_a 50a7=check_direction 50d5=update 50e0=held_right
    50ee=walk_right 5112=get_speed_right 511e=set_speed_right 512b=held_left
    5139=walk_left 515e=get_speed_left 516a=set_speed_left 5178=dismount
PlayerRambi_InAir: 5198=check_landing 519f=move
PlayerExpresso: 522b=check_a 5232=check_direction 5260=update 526b=pressed_a
    5292=walk_right 52b6=set_speed_right 52c6=walk_left 52eb=set_speed_left
    52fd=dismount
PlayerExpresso_InAir: 532b=steer 5338=move 5346=pressed_a
PlayerExpresso_Flap: 5390=move
PlayerEnguarde: 53ea=check_stab 5411=up_down 5417=move 5422=stab 5427=held_right
    543a=held_left 544b=turn 545f=dismount
PlayerEnguarde_Stab: 547d=set_speed
PlayerWinky: 54cd=check_a 54d4=check_direction 5502=update 550d=pressed_a
    552f=walk_right 5553=set_speed_right 5563=walk_left 5588=set_speed_left
    559a=dismount
PlayerWinky_InAir: 55ea=check_landing
Player_LeaveAnimal: 5648=in_water
Player_Launched: 56d9=check_steer 56e3=check_coast 56ef=move 5701=hit_something
    5724=in_water 5729=riding_animal 573f=rambi 5744=expresso 5749=enguarde 574e=winky
Player_Defeated_Fall: 5664=move
Player_Defeated_Wait: 56a2=animate
Player_Defeated_Exit: 56bd=animate
Player_LiftBarrel: 58e1=move
Player_HoldBarrel: 5773=check_direction 579d=update 57b0=pressed_a 57d2=held_right
    57e0=walk_right 57f4=set_speed_right 5804=held_left 5812=walk_left
    5827=set_speed_left 5839=released_b 5856=throw
Player_HoldBarrel_InAir: 5884=set_accel 5890=move 58a6=throw
Player_ThrowBarrel: 5901=move
Player_ThrowCarried: 5926=set_speed
Player_PutDownBarrel: 596b=move
Player_OnRope: 59ef=check_turn 59fb=follow_rope 5a56=check_bottom 5a6d=look_and_move
    5a84=rope_carries 5a99=look_along_motion 5aa1=set_look 5ab5=climb_up
    5abf=set_climb_speed 5ad9=slide_down 5ae3=set_slide_speed 5afd=held_left
    5b15=held_right 5b2d=jump_off 5b47=set_jump_speed
Player_OnSwingingRope: 5c0d=update 5c18=jump_off
HurtKong_RunAway: 5c59=gone 5c66=set_palette 5c99=in_water 5cb5=check_look_ahead
CheckPlayerAttack: 5d1c=attack_works 5d1e=hand_slap 5d4c=give_banana 5d51=no_attack
    5d53=riding_animal 5d5d=winky 5d75=rambi 5da6=other_animal
HurtPlayer: 5dd2=in_mine_cart 5ddc=check_bonus_room 5e22=partner_takes_over
    5e61=set_partner_anim 5e72=set_partner_palette 5edf=set_hurt_anim
    5ef0=set_hurt_palette 5f3c=lose_animal
Player_LetGoWhenHurt: 5fa1=rope 5fb9=swinging_rope 5fd2=mine_cart
BouncePlayer: 6031=count_bounce 603e=extra_life 6046=launch 604e=rolling
    6068=rolling_left 6072=riding_animal
BouncePlayerOffBoss: 6105=check_right_edge
Player_Jump: 60a6=set_speed 60d1=holding_barrel 60df=riding_animal
Player_Recoil: 614e=set_animation
Player_SteerX: 617d=right 618b=left
PlayerEnguarde_UpDown: 61ae=down 61b2=up
Player_SetGravity: 61e5=set
Player_SwapKongs: 6204=check_partner 624c=set_partner_anim 625d=set_partner_palette
    62ca=set_leaving_anim 62db=set_leaving_palette
SwapKongs_Partner: 6351=arrived 635e=set_palette 6383=in_water
Obj_MoveForTime: 633c=time_over
Player_ApplySlope: 63a8=got_table 63bf=subtract
Player_InMineCart: 6405=check_launch 6413=move 6426=draw 6432=pressed_a 6467=jump_out
    6493=launch
Player_MineCartJump: 64b9=move
Player_SetMineCartFrame: 64e7=got_index
Player_RidingBarrel: 6568=check_wall 6591=turn_barrel 65a2=move 65c8=jump_off
Player_WinAndExit: 6659=diddy
Player_LoseAndExit: 66a8=diddy
Player_ExitAfterJingle: 673d=still_playing
Player_EnterInBarrel: 6764=animate
Player_ClampToLevel: 678c=left_is_link 6793=check_right 67b0=right_is_link
    67b7=check_vertical 67ce=check_bottom 67da=past_left 67df=past_right
    67e2=switch_region 67f0=stop_at_edge 6802=past_top 6807=past_bottom
    6840=leave_bonus_room 6850=switch_region_vertical
Player_GetFacingOffset: 6873=use_look_ahead 6877=got_look_ahead 6899=step_forward
    689a=store
Player_StoreFacing: 68c9=set_look
Obj_KnockAway: 68df=set_speed
SetPlayerAnimation: 68f8=got_index
KongLetter_Touch: 69c7=find_hud_x 69ef=letter_k 69f6=letter_o 69fd=letter_n
AnimalToken_Touch: 6a62=find_hud_x 6a64=next_place
Bananas_Touch: 6aae=next_row 6ac7=got_y_distance 6acc=next_banana 6ae1=got_x_distance
    6afd=advance_x 6b0f=advance_y
CollectedBanana_Fly: 6be4=count_down
SpawnCollectedBanana: 6c40=spawn
Barrel_Thrown: 6df1=start_rolling 6e30=break
Barrel_Rolling: 6e43=move 6e56=hit_wall 6e65=steel_barrel 6e90=turned 6e92=fall
BreakBarrel: 6f4c=not_held 6f59=smash 6f73=delete 6f7f=dk_barrel 6fa9=tnt_barrel
DKBarrel_Touch: 6ee5=dk_barrel
Barrel_BreakAfterDelay: 7081=animate
Zinger_Touch: 70a0=hurt 70a5=hit_by_barrel 70ac=defeat 70d9=winky
Klump_Touch: 711c=bounce 711f=defeat 712d=recoil 713c=hit_by_barrel
BouncingCoconut_Touch: 7165=rambi 716f=hit_by_barrel 7176=knock_away 7195=set_speed
Tire_Touch: 723a=tire_on_left 7244=tire_on_right 7252=push_tire 7259=got_high
Tire_Top_Touch: 72a4=squash
Tire_BouncePlayer: 72c4=small_bounce 72dc=big_bounce
Army_Touch: 736a=bounce 736d=defeat 737b=roll_up 738a=hit_by_barrel
Fish_HandleContact: 7400=hurt 7405=defeat
BuriedItem_Touch: 7424=check_landing 744b=dig_up 745d=set_speed
BreakableWall_Touch: 7480=patch_map
Entrance_Touch: 74da=check_button 74f1=enter 7517=go_through
Klaptrap_Touch: 75db=defeat 75ea=hit_by_barrel 75f3=hurt
Rockkroc_Run: 7620=animate
Rockkroc_CurledUp: 7667=animate
Rockkroc_Uncurl: 7694=animate
ArrowPlatform_Move: 77e4=update 77f1=fall
BlackDrum_Touch: 76f6=blow_up 770c=delete 7711=touched_by_player 7732=drum_above
    773b=drum_below 774a=hurt 7750=on_top 775f=push_y 7766=got_y_high 778b=check_side
    77a7=drum_on_left 77ac=drum_on_right 77b5=push_x 77bc=got_x_high
Krusha_Touch: 784b=bounce 784e=defeat 785c=recoil 785f=unhurt 7868=hit_by_barrel
Nut_Touch: 7890=hit_by_barrel
MankyBarrel_Touch: 78ea=hurt 78ef=hit_by_barrel
AnimalCrate_Touch: 79fd=open
AnimalCrate_Open: 7a4c=opened 7a73=resume 7a83=rambi 7a97=expresso 7aab=enguarde
    7abf=winky 7ad3=no_animal
""",
}


def parse():
    """{(bank, address): (routine, name)}"""
    res = {}
    for bank, text in TEXT.items():
        routine = None
        for line in text.splitlines():
            if not line.strip():
                continue
            if not line.startswith(" "):
                routine, line = line.split(":", 1)
            for item in line.split():
                addr, name = item.split("=")
                key = (bank, int(addr, 16))
                assert key not in res, "label listed twice: %02x:%s" % (bank, addr)
                res[key] = (routine, name)
    return res


def names(scopes):
    """scopes: {(bank, address): routine} of the local labels that exist.
    Returns {(bank, address): name}, or stops with the entries that are stale."""
    table = parse()
    stale = ["%02x:%04x %s.%s" % (k + v) for k, v in table.items() if scopes.get(k) != v[0]]
    if stale:
        raise SystemExit("tools/locallabels.py names labels that are not there: " + ", ".join(stale))
    return {k: v[1] for k, v in table.items()}
