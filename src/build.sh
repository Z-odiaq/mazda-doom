#!/bin/sh
# usage: build.sh car|host output
set -e
OUT=$(realpath "$2"); cd "$(dirname "$0")/doom"
SRC="dummy am_map doomdef doomstat dstrings d_event d_items d_iwad d_loop d_main d_mode d_net f_finale f_wipe g_game hu_lib hu_stuff info i_cdmus i_endoom i_joystick i_scale i_sound i_system i_timer memio m_argv m_bbox m_cheat m_config m_controls m_fixed m_menu m_misc m_random p_ceilng p_doors p_enemy p_floor p_inter p_lights p_map p_maputl p_mobj p_plats p_pspr p_saveg p_setup p_sight p_spec p_switch p_telept p_tick p_user r_bsp r_data r_draw r_main r_plane r_segs r_sky r_things sha1 sounds statdump st_lib st_stuff s_sound tables v_video wi_stuff w_checksum w_file w_main w_wad z_zone w_file_stdc i_input i_video doomgeneric mus2mid midifile i_oplmusic opl_queue opl3 car_sound doomgeneric_car"
case $1 in
  car) CC="python3 -m ziglang cc -target arm-linux-musleabihf -mcpu=cortex_a9 -static -s" ;;
  host) CC="gcc -g" ;;
esac
$CC -O2 -fno-strict-aliasing -fwrapv -w -DNORMALUNIX -DLINUX -D_GNU_SOURCE -DFEATURE_SOUND -DCMAP256 \
  -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -Dmusic_opl_module=DG_music_module \
  $(for s in $SRC; do echo $s.c; done) -o "$OUT" -lm -lpthread
