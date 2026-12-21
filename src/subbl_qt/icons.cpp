// Copyright (c) 2026, the Subbl authors
//
// Permission to use, copy, modify, and distribute this software for any purpose with or without
// fee is hereby granted, provided that the above copyright notice and this permission notice
// appear in all copies.
//
// THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS
// SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE
// AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
// WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT,
// NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE
// OF THIS SOFTWARE.
//
// Aegisub Project http://www.aegisub.org/

/// @file icons.cpp
/// @brief The toolbar icons, out of the pictures packed into the program
/// @ingroup subbl_qt

#include "subbl_qt/icons.h"

#include "libresrc.h"

#include <QHash>
#include <QImage>
#include <QPixmap>

namespace subbl_qt {
namespace {

struct Picture {
	const unsigned char *data;
	size_t size;
};

struct Packed {
	const char *name;
	std::initializer_list<Picture> pictures;
};

#define BLOB(a) Picture{a, sizeof(a)}

/// Every picture this program shows on a button, under the name Aegisub's command gives it. Each
/// is packed at the sizes Aegisub packs it at -- 16, 20, 24, 32, 48 and 64 -- so a button takes the
/// one that fits rather than stretching another, and the sizes the pictures from the perspective
/// tool's own set were drawn at are the ones listed for them.
const Packed packed[] = {
    // the edit box's own buttons
    {"button_color_one", {BLOB(button_color_one_16), BLOB(button_color_one_20), BLOB(button_color_one_24), BLOB(button_color_one_32), BLOB(button_color_one_48), BLOB(button_color_one_64)}},
    {"button_color_two", {BLOB(button_color_two_16), BLOB(button_color_two_20), BLOB(button_color_two_24), BLOB(button_color_two_32), BLOB(button_color_two_48), BLOB(button_color_two_64)}},
    {"button_color_three", {BLOB(button_color_three_16), BLOB(button_color_three_20), BLOB(button_color_three_24), BLOB(button_color_three_32), BLOB(button_color_three_48), BLOB(button_color_three_64)}},
    {"button_color_four", {BLOB(button_color_four_16), BLOB(button_color_four_20), BLOB(button_color_four_24), BLOB(button_color_four_32), BLOB(button_color_four_48), BLOB(button_color_four_64)}},
    {"button_bold", {BLOB(button_bold_16), BLOB(button_bold_20), BLOB(button_bold_24), BLOB(button_bold_32), BLOB(button_bold_48), BLOB(button_bold_64)}},
    {"button_italics", {BLOB(button_italics_16), BLOB(button_italics_20), BLOB(button_italics_24), BLOB(button_italics_32), BLOB(button_italics_48), BLOB(button_italics_64)}},
    {"button_underline", {BLOB(button_underline_16), BLOB(button_underline_20), BLOB(button_underline_24), BLOB(button_underline_32), BLOB(button_underline_48), BLOB(button_underline_64)}},
    {"button_strikeout", {BLOB(button_strikeout_16), BLOB(button_strikeout_20), BLOB(button_strikeout_24), BLOB(button_strikeout_32), BLOB(button_strikeout_48), BLOB(button_strikeout_64)}},
    {"button_fontname", {BLOB(button_fontname_16), BLOB(button_fontname_20), BLOB(button_fontname_24), BLOB(button_fontname_32), BLOB(button_fontname_48), BLOB(button_fontname_64)}},
    {"button_audio_commit", {BLOB(button_audio_commit_16), BLOB(button_audio_commit_20), BLOB(button_audio_commit_24), BLOB(button_audio_commit_32), BLOB(button_audio_commit_48), BLOB(button_audio_commit_64)}},
    {"new_toolbutton", {BLOB(new_toolbutton_16), BLOB(new_toolbutton_20), BLOB(new_toolbutton_24), BLOB(new_toolbutton_32), BLOB(new_toolbutton_48), BLOB(new_toolbutton_64)}},
    {"open_toolbutton", {BLOB(open_toolbutton_16), BLOB(open_toolbutton_20), BLOB(open_toolbutton_24), BLOB(open_toolbutton_32), BLOB(open_toolbutton_48), BLOB(open_toolbutton_64)}},
    {"save_toolbutton", {BLOB(save_toolbutton_16), BLOB(save_toolbutton_20), BLOB(save_toolbutton_24), BLOB(save_toolbutton_32), BLOB(save_toolbutton_48), BLOB(save_toolbutton_64)}},
    {"zoom_in_button", {BLOB(zoom_in_button_16), BLOB(zoom_in_button_20), BLOB(zoom_in_button_24), BLOB(zoom_in_button_32), BLOB(zoom_in_button_48), BLOB(zoom_in_button_64)}},
    {"zoom_out_button", {BLOB(zoom_out_button_16), BLOB(zoom_out_button_20), BLOB(zoom_out_button_24), BLOB(zoom_out_button_32), BLOB(zoom_out_button_48), BLOB(zoom_out_button_64)}},
    {"style_toolbutton", {BLOB(style_toolbutton_16), BLOB(style_toolbutton_20), BLOB(style_toolbutton_24), BLOB(style_toolbutton_32), BLOB(style_toolbutton_48), BLOB(style_toolbutton_64)}},
    {"properties_toolbutton", {BLOB(properties_toolbutton_16), BLOB(properties_toolbutton_20), BLOB(properties_toolbutton_24), BLOB(properties_toolbutton_32), BLOB(properties_toolbutton_48), BLOB(properties_toolbutton_64)}},
    {"attach_button", {BLOB(attach_button_16), BLOB(attach_button_20), BLOB(attach_button_24), BLOB(attach_button_32), BLOB(attach_button_48), BLOB(attach_button_64)}},
    {"font_collector_button", {BLOB(font_collector_button_16), BLOB(font_collector_button_20), BLOB(font_collector_button_24), BLOB(font_collector_button_32), BLOB(font_collector_button_48), BLOB(font_collector_button_64)}},
    {"automation_toolbutton", {BLOB(automation_toolbutton_16), BLOB(automation_toolbutton_20), BLOB(automation_toolbutton_24), BLOB(automation_toolbutton_32), BLOB(automation_toolbutton_48), BLOB(automation_toolbutton_64)}},
    {"styling_toolbutton", {BLOB(styling_toolbutton_16), BLOB(styling_toolbutton_20), BLOB(styling_toolbutton_24), BLOB(styling_toolbutton_32), BLOB(styling_toolbutton_48), BLOB(styling_toolbutton_64)}},
    {"translation_toolbutton", {BLOB(translation_toolbutton_16), BLOB(translation_toolbutton_20), BLOB(translation_toolbutton_24), BLOB(translation_toolbutton_32), BLOB(translation_toolbutton_48), BLOB(translation_toolbutton_64)}},
    {"spellcheck_toolbutton", {BLOB(spellcheck_toolbutton_16), BLOB(spellcheck_toolbutton_20), BLOB(spellcheck_toolbutton_24), BLOB(spellcheck_toolbutton_32), BLOB(spellcheck_toolbutton_48), BLOB(spellcheck_toolbutton_64)}},
    {"options_button", {BLOB(options_button_16), BLOB(options_button_20), BLOB(options_button_24), BLOB(options_button_32), BLOB(options_button_48), BLOB(options_button_64)}},
    {"toggle_tag_hiding", {BLOB(toggle_tag_hiding_16), BLOB(toggle_tag_hiding_20), BLOB(toggle_tag_hiding_24), BLOB(toggle_tag_hiding_32), BLOB(toggle_tag_hiding_48), BLOB(toggle_tag_hiding_64)}},
    {"visual_standard", {BLOB(visual_standard_16), BLOB(visual_standard_20), BLOB(visual_standard_24), BLOB(visual_standard_32), BLOB(visual_standard_48), BLOB(visual_standard_64)}},
    {"visual_move", {BLOB(visual_move_16), BLOB(visual_move_20), BLOB(visual_move_24), BLOB(visual_move_32), BLOB(visual_move_48), BLOB(visual_move_64)}},
    {"visual_rotatez", {BLOB(visual_rotatez_16), BLOB(visual_rotatez_20), BLOB(visual_rotatez_24), BLOB(visual_rotatez_32), BLOB(visual_rotatez_48), BLOB(visual_rotatez_64)}},
    {"visual_rotatexy", {BLOB(visual_rotatexy_16), BLOB(visual_rotatexy_20), BLOB(visual_rotatexy_24), BLOB(visual_rotatexy_32), BLOB(visual_rotatexy_48), BLOB(visual_rotatexy_64)}},
    {"visual_perspective", {BLOB(visual_perspective_16), BLOB(visual_perspective_24), BLOB(visual_perspective_32), BLOB(visual_perspective_48), BLOB(visual_perspective_64)}},
    {"visual_scale", {BLOB(visual_scale_16), BLOB(visual_scale_20), BLOB(visual_scale_24), BLOB(visual_scale_32), BLOB(visual_scale_48), BLOB(visual_scale_64)}},
    {"visual_clip", {BLOB(visual_clip_16), BLOB(visual_clip_20), BLOB(visual_clip_24), BLOB(visual_clip_32), BLOB(visual_clip_48), BLOB(visual_clip_64)}},
    {"visual_vector_clip", {BLOB(visual_vector_clip_16), BLOB(visual_vector_clip_20), BLOB(visual_vector_clip_24), BLOB(visual_vector_clip_32), BLOB(visual_vector_clip_48), BLOB(visual_vector_clip_64)}},
    {"visual_vector_clip_drag", {BLOB(visual_vector_clip_drag_16), BLOB(visual_vector_clip_drag_20), BLOB(visual_vector_clip_drag_24), BLOB(visual_vector_clip_drag_32), BLOB(visual_vector_clip_drag_48), BLOB(visual_vector_clip_drag_64)}},
    {"visual_vector_clip_line", {BLOB(visual_vector_clip_line_16), BLOB(visual_vector_clip_line_20), BLOB(visual_vector_clip_line_24), BLOB(visual_vector_clip_line_32), BLOB(visual_vector_clip_line_48), BLOB(visual_vector_clip_line_64)}},
    {"visual_vector_clip_bicubic", {BLOB(visual_vector_clip_bicubic_16), BLOB(visual_vector_clip_bicubic_20), BLOB(visual_vector_clip_bicubic_24), BLOB(visual_vector_clip_bicubic_32), BLOB(visual_vector_clip_bicubic_48), BLOB(visual_vector_clip_bicubic_64)}},
    {"visual_vector_clip_convert", {BLOB(visual_vector_clip_convert_16), BLOB(visual_vector_clip_convert_20), BLOB(visual_vector_clip_convert_24), BLOB(visual_vector_clip_convert_32), BLOB(visual_vector_clip_convert_48), BLOB(visual_vector_clip_convert_64)}},
    {"visual_vector_clip_insert", {BLOB(visual_vector_clip_insert_16), BLOB(visual_vector_clip_insert_20), BLOB(visual_vector_clip_insert_24), BLOB(visual_vector_clip_insert_32), BLOB(visual_vector_clip_insert_48), BLOB(visual_vector_clip_insert_64)}},
    {"visual_vector_clip_remove", {BLOB(visual_vector_clip_remove_16), BLOB(visual_vector_clip_remove_20), BLOB(visual_vector_clip_remove_24), BLOB(visual_vector_clip_remove_32), BLOB(visual_vector_clip_remove_48), BLOB(visual_vector_clip_remove_64)}},
    {"visual_vector_clip_freehand", {BLOB(visual_vector_clip_freehand_16), BLOB(visual_vector_clip_freehand_20), BLOB(visual_vector_clip_freehand_24), BLOB(visual_vector_clip_freehand_32), BLOB(visual_vector_clip_freehand_48), BLOB(visual_vector_clip_freehand_64)}},
    {"visual_vector_clip_freehand_smooth", {BLOB(visual_vector_clip_freehand_smooth_16), BLOB(visual_vector_clip_freehand_smooth_20), BLOB(visual_vector_clip_freehand_smooth_24), BLOB(visual_vector_clip_freehand_smooth_32), BLOB(visual_vector_clip_freehand_smooth_48), BLOB(visual_vector_clip_freehand_smooth_64)}},
    {"visual_perspective_plane", {BLOB(visual_perspective_plane_16), BLOB(visual_perspective_plane_24), BLOB(visual_perspective_plane_32), BLOB(visual_perspective_plane_48), BLOB(visual_perspective_plane_64)}},
    {"visual_perspective_lock_outer", {BLOB(visual_perspective_lock_outer_16), BLOB(visual_perspective_lock_outer_24), BLOB(visual_perspective_lock_outer_32), BLOB(visual_perspective_lock_outer_48), BLOB(visual_perspective_lock_outer_64)}},
    {"visual_perspective_grid", {BLOB(visual_perspective_grid_16), BLOB(visual_perspective_grid_24), BLOB(visual_perspective_grid_32), BLOB(visual_perspective_grid_48), BLOB(visual_perspective_grid_64)}},
    {"visual_perspective_orgmode_center", {BLOB(visual_perspective_orgmode_center_16), BLOB(visual_perspective_orgmode_center_24), BLOB(visual_perspective_orgmode_center_32), BLOB(visual_perspective_orgmode_center_48), BLOB(visual_perspective_orgmode_center_64)}},
    {"visual_perspective_orgmode_nofax", {BLOB(visual_perspective_orgmode_nofax_16), BLOB(visual_perspective_orgmode_nofax_24), BLOB(visual_perspective_orgmode_nofax_32), BLOB(visual_perspective_orgmode_nofax_48), BLOB(visual_perspective_orgmode_nofax_64)}},
    {"visual_perspective_orgmode_keep", {BLOB(visual_perspective_orgmode_keep_16), BLOB(visual_perspective_orgmode_keep_24), BLOB(visual_perspective_orgmode_keep_32), BLOB(visual_perspective_orgmode_keep_48), BLOB(visual_perspective_orgmode_keep_64)}},
    // the pictures Aegisub's menus show, by way of the commands that wear them
    {"about_menu", {BLOB(about_menu_16), BLOB(about_menu_20), BLOB(about_menu_24), BLOB(about_menu_32), BLOB(about_menu_48), BLOB(about_menu_64)}},
    {"arrow_sort", {BLOB(arrow_sort_16), BLOB(arrow_sort_20), BLOB(arrow_sort_24), BLOB(arrow_sort_32), BLOB(arrow_sort_48), BLOB(arrow_sort_64)}},
    {"bugtracker_button", {BLOB(bugtracker_button_16), BLOB(bugtracker_button_20), BLOB(bugtracker_button_24), BLOB(bugtracker_button_32), BLOB(bugtracker_button_48), BLOB(bugtracker_button_64)}},
    {"button_audio_goto", {BLOB(button_audio_goto_16), BLOB(button_audio_goto_20), BLOB(button_audio_goto_24), BLOB(button_audio_goto_32), BLOB(button_audio_goto_48), BLOB(button_audio_goto_64)}},
    {"button_leadin", {BLOB(button_leadin_16), BLOB(button_leadin_20), BLOB(button_leadin_24), BLOB(button_leadin_32), BLOB(button_leadin_48), BLOB(button_leadin_64)}},
    {"button_leadout", {BLOB(button_leadout_16), BLOB(button_leadout_20), BLOB(button_leadout_24), BLOB(button_leadout_32), BLOB(button_leadout_48), BLOB(button_leadout_64)}},
    {"button_next", {BLOB(button_next_16), BLOB(button_next_20), BLOB(button_next_24), BLOB(button_next_32), BLOB(button_next_48), BLOB(button_next_64)}},
    {"button_pause", {BLOB(button_pause_16), BLOB(button_pause_20), BLOB(button_pause_24), BLOB(button_pause_32), BLOB(button_pause_48), BLOB(button_pause_64)}},
    {"button_play", {BLOB(button_play_16), BLOB(button_play_20), BLOB(button_play_24), BLOB(button_play_32), BLOB(button_play_48), BLOB(button_play_64)}},
    {"button_playfirstfiveh", {BLOB(button_playfirstfiveh_16), BLOB(button_playfirstfiveh_20), BLOB(button_playfirstfiveh_24), BLOB(button_playfirstfiveh_32), BLOB(button_playfirstfiveh_48), BLOB(button_playfirstfiveh_64)}},
    {"button_playfivehafter", {BLOB(button_playfivehafter_16), BLOB(button_playfivehafter_20), BLOB(button_playfivehafter_24), BLOB(button_playfivehafter_32), BLOB(button_playfivehafter_48), BLOB(button_playfivehafter_64)}},
    {"button_playfivehbefore", {BLOB(button_playfivehbefore_16), BLOB(button_playfivehbefore_20), BLOB(button_playfivehbefore_24), BLOB(button_playfivehbefore_32), BLOB(button_playfivehbefore_48), BLOB(button_playfivehbefore_64)}},
    {"button_playlastfiveh", {BLOB(button_playlastfiveh_16), BLOB(button_playlastfiveh_20), BLOB(button_playlastfiveh_24), BLOB(button_playlastfiveh_32), BLOB(button_playlastfiveh_48), BLOB(button_playlastfiveh_64)}},
    {"button_playline", {BLOB(button_playline_16), BLOB(button_playline_20), BLOB(button_playline_24), BLOB(button_playline_32), BLOB(button_playline_48), BLOB(button_playline_64)}},
    {"button_playsel", {BLOB(button_playsel_16), BLOB(button_playsel_20), BLOB(button_playsel_24), BLOB(button_playsel_32), BLOB(button_playsel_48), BLOB(button_playsel_64)}},
    {"button_playtoend", {BLOB(button_playtoend_16), BLOB(button_playtoend_20), BLOB(button_playtoend_24), BLOB(button_playtoend_32), BLOB(button_playtoend_48), BLOB(button_playtoend_64)}},
    {"button_prev", {BLOB(button_prev_16), BLOB(button_prev_20), BLOB(button_prev_24), BLOB(button_prev_32), BLOB(button_prev_48), BLOB(button_prev_64)}},
    {"button_stop", {BLOB(button_stop_16), BLOB(button_stop_20), BLOB(button_stop_24), BLOB(button_stop_32), BLOB(button_stop_48), BLOB(button_stop_64)}},
    {"close_audio_menu", {BLOB(close_audio_menu_16), BLOB(close_audio_menu_20), BLOB(close_audio_menu_24), BLOB(close_audio_menu_32), BLOB(close_audio_menu_48), BLOB(close_audio_menu_64)}},
    {"close_keyframes_menu", {BLOB(close_keyframes_menu_16), BLOB(close_keyframes_menu_20), BLOB(close_keyframes_menu_24), BLOB(close_keyframes_menu_32), BLOB(close_keyframes_menu_48), BLOB(close_keyframes_menu_64)}},
    {"close_timecodes_menu", {BLOB(close_timecodes_menu_16), BLOB(close_timecodes_menu_20), BLOB(close_timecodes_menu_24), BLOB(close_timecodes_menu_32), BLOB(close_timecodes_menu_48), BLOB(close_timecodes_menu_64)}},
    {"close_video_menu", {BLOB(close_video_menu_16), BLOB(close_video_menu_20), BLOB(close_video_menu_24), BLOB(close_video_menu_32), BLOB(close_video_menu_48), BLOB(close_video_menu_64)}},
    {"contents_button", {BLOB(contents_button_16), BLOB(contents_button_20), BLOB(contents_button_24), BLOB(contents_button_32), BLOB(contents_button_48), BLOB(contents_button_64)}},
    {"copy_button", {BLOB(copy_button_16), BLOB(copy_button_20), BLOB(copy_button_24), BLOB(copy_button_32), BLOB(copy_button_48), BLOB(copy_button_64)}},
    {"cut_button", {BLOB(cut_button_16), BLOB(cut_button_20), BLOB(cut_button_24), BLOB(cut_button_32), BLOB(cut_button_48), BLOB(cut_button_64)}},
    {"delete_button", {BLOB(delete_button_16), BLOB(delete_button_20), BLOB(delete_button_24), BLOB(delete_button_32), BLOB(delete_button_48), BLOB(delete_button_64)}},
    {"detach_video_menu", {BLOB(detach_video_menu_16), BLOB(detach_video_menu_20), BLOB(detach_video_menu_24), BLOB(detach_video_menu_32), BLOB(detach_video_menu_48), BLOB(detach_video_menu_64)}},
    {"export_menu", {BLOB(export_menu_16), BLOB(export_menu_20), BLOB(export_menu_24), BLOB(export_menu_32), BLOB(export_menu_48), BLOB(export_menu_64)}},
    {"find_button", {BLOB(find_button_16), BLOB(find_button_20), BLOB(find_button_24), BLOB(find_button_32), BLOB(find_button_48), BLOB(find_button_64)}},
    {"find_next_menu", {BLOB(find_next_menu_16), BLOB(find_next_menu_20), BLOB(find_next_menu_24), BLOB(find_next_menu_32), BLOB(find_next_menu_48), BLOB(find_next_menu_64)}},
    {"find_replace_menu", {BLOB(find_replace_menu_16), BLOB(find_replace_menu_20), BLOB(find_replace_menu_24), BLOB(find_replace_menu_32), BLOB(find_replace_menu_48), BLOB(find_replace_menu_64)}},
    {"irc_button", {BLOB(irc_button_16), BLOB(irc_button_20), BLOB(irc_button_24), BLOB(irc_button_32), BLOB(irc_button_48), BLOB(irc_button_64)}},
    {"jumpto_button", {BLOB(jumpto_button_16), BLOB(jumpto_button_20), BLOB(jumpto_button_24), BLOB(jumpto_button_32), BLOB(jumpto_button_48), BLOB(jumpto_button_64)}},
    {"kara_mode", {BLOB(kara_mode_16), BLOB(kara_mode_20), BLOB(kara_mode_24), BLOB(kara_mode_32), BLOB(kara_mode_48), BLOB(kara_mode_64)}},
    {"kara_timing_copier", {BLOB(kara_timing_copier_16), BLOB(kara_timing_copier_20), BLOB(kara_timing_copier_24), BLOB(kara_timing_copier_32), BLOB(kara_timing_copier_48), BLOB(kara_timing_copier_64)}},
    {"languages_menu", {BLOB(languages_menu_16), BLOB(languages_menu_20), BLOB(languages_menu_24), BLOB(languages_menu_32), BLOB(languages_menu_48), BLOB(languages_menu_64)}},
    {"new_window_menu", {BLOB(new_window_menu_16), BLOB(new_window_menu_20), BLOB(new_window_menu_24), BLOB(new_window_menu_32), BLOB(new_window_menu_48), BLOB(new_window_menu_64)}},
    {"open_audio_from_video_menu", {BLOB(open_audio_from_video_menu_16), BLOB(open_audio_from_video_menu_20), BLOB(open_audio_from_video_menu_24), BLOB(open_audio_from_video_menu_32), BLOB(open_audio_from_video_menu_48), BLOB(open_audio_from_video_menu_64)}},
    {"open_audio_menu", {BLOB(open_audio_menu_16), BLOB(open_audio_menu_20), BLOB(open_audio_menu_24), BLOB(open_audio_menu_32), BLOB(open_audio_menu_48), BLOB(open_audio_menu_64)}},
    {"open_keyframes_menu", {BLOB(open_keyframes_menu_16), BLOB(open_keyframes_menu_20), BLOB(open_keyframes_menu_24), BLOB(open_keyframes_menu_32), BLOB(open_keyframes_menu_48), BLOB(open_keyframes_menu_64)}},
    {"open_timecodes_menu", {BLOB(open_timecodes_menu_16), BLOB(open_timecodes_menu_20), BLOB(open_timecodes_menu_24), BLOB(open_timecodes_menu_32), BLOB(open_timecodes_menu_48), BLOB(open_timecodes_menu_64)}},
    {"open_video_menu", {BLOB(open_video_menu_16), BLOB(open_video_menu_20), BLOB(open_video_menu_24), BLOB(open_video_menu_32), BLOB(open_video_menu_48), BLOB(open_video_menu_64)}},
    {"open_with_toolbutton", {BLOB(open_with_toolbutton_16), BLOB(open_with_toolbutton_20), BLOB(open_with_toolbutton_24), BLOB(open_with_toolbutton_32), BLOB(open_with_toolbutton_48), BLOB(open_with_toolbutton_64)}},
    {"paste_button", {BLOB(paste_button_16), BLOB(paste_button_20), BLOB(paste_button_24), BLOB(paste_button_32), BLOB(paste_button_48), BLOB(paste_button_64)}},
    {"redo_button", {BLOB(redo_button_16), BLOB(redo_button_20), BLOB(redo_button_24), BLOB(redo_button_32), BLOB(redo_button_48), BLOB(redo_button_64)}},
    {"resample_toolbutton", {BLOB(resample_toolbutton_16), BLOB(resample_toolbutton_20), BLOB(resample_toolbutton_24), BLOB(resample_toolbutton_32), BLOB(resample_toolbutton_48), BLOB(resample_toolbutton_64)}},
    {"save_as_toolbutton", {BLOB(save_as_toolbutton_16), BLOB(save_as_toolbutton_20), BLOB(save_as_toolbutton_24), BLOB(save_as_toolbutton_32), BLOB(save_as_toolbutton_48), BLOB(save_as_toolbutton_64)}},
    {"save_keyframes_menu", {BLOB(save_keyframes_menu_16), BLOB(save_keyframes_menu_20), BLOB(save_keyframes_menu_24), BLOB(save_keyframes_menu_32), BLOB(save_keyframes_menu_48), BLOB(save_keyframes_menu_64)}},
    {"save_timecodes_menu", {BLOB(save_timecodes_menu_16), BLOB(save_timecodes_menu_20), BLOB(save_timecodes_menu_24), BLOB(save_timecodes_menu_32), BLOB(save_timecodes_menu_48), BLOB(save_timecodes_menu_64)}},
    {"select_lines_button", {BLOB(select_lines_button_16), BLOB(select_lines_button_20), BLOB(select_lines_button_24), BLOB(select_lines_button_32), BLOB(select_lines_button_48), BLOB(select_lines_button_64)}},
    {"select_visible_button", {BLOB(select_visible_button_16), BLOB(select_visible_button_20), BLOB(select_visible_button_24), BLOB(select_visible_button_32), BLOB(select_visible_button_48), BLOB(select_visible_button_64)}},
    {"shift_times_toolbutton", {BLOB(shift_times_toolbutton_16), BLOB(shift_times_toolbutton_20), BLOB(shift_times_toolbutton_24), BLOB(shift_times_toolbutton_32), BLOB(shift_times_toolbutton_48), BLOB(shift_times_toolbutton_64)}},
    {"shift_to_frame", {BLOB(shift_to_frame_16), BLOB(shift_to_frame_20), BLOB(shift_to_frame_24), BLOB(shift_to_frame_32), BLOB(shift_to_frame_48), BLOB(shift_to_frame_64)}},
    {"show_video_details_menu", {BLOB(show_video_details_menu_16), BLOB(show_video_details_menu_20), BLOB(show_video_details_menu_24), BLOB(show_video_details_menu_32), BLOB(show_video_details_menu_48), BLOB(show_video_details_menu_64)}},
    {"snap_subs_to_scene", {BLOB(snap_subs_to_scene_16), BLOB(snap_subs_to_scene_20), BLOB(snap_subs_to_scene_24), BLOB(snap_subs_to_scene_32), BLOB(snap_subs_to_scene_48), BLOB(snap_subs_to_scene_64)}},
    {"subend_to_video", {BLOB(subend_to_video_16), BLOB(subend_to_video_20), BLOB(subend_to_video_24), BLOB(subend_to_video_32), BLOB(subend_to_video_48), BLOB(subend_to_video_64)}},
    {"substart_to_video", {BLOB(substart_to_video_16), BLOB(substart_to_video_20), BLOB(substart_to_video_24), BLOB(substart_to_video_32), BLOB(substart_to_video_48), BLOB(substart_to_video_64)}},
    {"timing_processor_toolbutton", {BLOB(timing_processor_toolbutton_16), BLOB(timing_processor_toolbutton_20), BLOB(timing_processor_toolbutton_24), BLOB(timing_processor_toolbutton_32), BLOB(timing_processor_toolbutton_48), BLOB(timing_processor_toolbutton_64)}},
    {"toggle_audio_autocommit", {BLOB(toggle_audio_autocommit_16), BLOB(toggle_audio_autocommit_20), BLOB(toggle_audio_autocommit_24), BLOB(toggle_audio_autocommit_32), BLOB(toggle_audio_autocommit_48), BLOB(toggle_audio_autocommit_64)}},
    {"toggle_audio_autoscroll", {BLOB(toggle_audio_autoscroll_16), BLOB(toggle_audio_autoscroll_20), BLOB(toggle_audio_autoscroll_24), BLOB(toggle_audio_autoscroll_32), BLOB(toggle_audio_autoscroll_48), BLOB(toggle_audio_autoscroll_64)}},
    {"toggle_audio_link", {BLOB(toggle_audio_link_16), BLOB(toggle_audio_link_20), BLOB(toggle_audio_link_24), BLOB(toggle_audio_link_32), BLOB(toggle_audio_link_48), BLOB(toggle_audio_link_64)}},
    {"toggle_audio_medusa", {BLOB(toggle_audio_medusa_16), BLOB(toggle_audio_medusa_20), BLOB(toggle_audio_medusa_24), BLOB(toggle_audio_medusa_32), BLOB(toggle_audio_medusa_48), BLOB(toggle_audio_medusa_64)}},
    {"toggle_audio_nextcommit", {BLOB(toggle_audio_nextcommit_16), BLOB(toggle_audio_nextcommit_20), BLOB(toggle_audio_nextcommit_24), BLOB(toggle_audio_nextcommit_32), BLOB(toggle_audio_nextcommit_48), BLOB(toggle_audio_nextcommit_64)}},
    {"toggle_audio_spectrum", {BLOB(toggle_audio_spectrum_16), BLOB(toggle_audio_spectrum_20), BLOB(toggle_audio_spectrum_24), BLOB(toggle_audio_spectrum_32), BLOB(toggle_audio_spectrum_48), BLOB(toggle_audio_spectrum_64)}},
    {"toggle_video_autoscroll", {BLOB(toggle_video_autoscroll_16), BLOB(toggle_video_autoscroll_20), BLOB(toggle_video_autoscroll_24), BLOB(toggle_video_autoscroll_32), BLOB(toggle_video_autoscroll_48), BLOB(toggle_video_autoscroll_64)}},
    {"undo_button", {BLOB(undo_button_16), BLOB(undo_button_20), BLOB(undo_button_24), BLOB(undo_button_32), BLOB(undo_button_48), BLOB(undo_button_64)}},
    {"use_dummy_video_menu", {BLOB(use_dummy_video_menu_16), BLOB(use_dummy_video_menu_20), BLOB(use_dummy_video_menu_24), BLOB(use_dummy_video_menu_32), BLOB(use_dummy_video_menu_48), BLOB(use_dummy_video_menu_64)}},
    {"video_to_subend", {BLOB(video_to_subend_16), BLOB(video_to_subend_20), BLOB(video_to_subend_24), BLOB(video_to_subend_32), BLOB(video_to_subend_48), BLOB(video_to_subend_64)}},
    {"video_to_substart", {BLOB(video_to_substart_16), BLOB(video_to_substart_20), BLOB(video_to_substart_24), BLOB(video_to_substart_32), BLOB(video_to_substart_48), BLOB(video_to_substart_64)}},
    {"visual_help", {BLOB(visual_help_16), BLOB(visual_help_20), BLOB(visual_help_24), BLOB(visual_help_32), BLOB(visual_help_48), BLOB(visual_help_64)}},
    {"website_button", {BLOB(website_button_16), BLOB(website_button_20), BLOB(website_button_24), BLOB(website_button_32), BLOB(website_button_48), BLOB(website_button_64)}},
};

#undef BLOB

const Packed *Find(const char *name) {
	for (const auto &one : packed)
		if (qstrcmp(one.name, name) == 0) return &one;
	return nullptr;
}

}   // namespace

QIcon Icon(const char *name) {
	static QHash<QByteArray, QIcon> made;   // the pictures are unpacked once and kept
	const QByteArray key(name);
	const auto found = made.constFind(key);
	if (found != made.constEnd()) return found.value();

	QIcon icon;
	if (const Packed *one = Find(name)) {
		for (const Picture &picture : one->pictures) {
			QImage image;
			if (image.loadFromData(picture.data, int(picture.size), "PNG"))
				icon.addPixmap(QPixmap::fromImage(image));
		}
	}
	made.insert(key, icon);
	return icon;
}

bool HaveIcon(const char *name) { return Find(name) != nullptr; }

const char *CommandIcon(QString const &command) {
	// Aegisub's commands and the pictures they wear, as their CMD_ICON gives them in src/command,
	// every one whose picture is packed. Aegisub's menus take an entry's picture from its command,
	// so a menu entry here takes it from the command of the same name.
	static const QHash<QString, const char *> wears = {
		{"am/manager", "automation_toolbutton"},
		{"am/meta", "automation_toolbutton"},
		{"app/about", "about_menu"},
		{"app/language", "languages_menu"},
		{"app/log", "about_menu"},
		{"app/new_window", "new_window_menu"},
		{"app/options", "options_button"},
		{"app/toggle/global_hotkeys", "toggle_audio_medusa"},
		{"audio/close", "close_audio_menu"},
		{"audio/commit", "button_audio_commit"},
		{"audio/go_to", "button_audio_goto"},
		{"audio/karaoke", "kara_mode"},
		{"audio/open", "open_audio_menu"},
		{"audio/open/video", "open_audio_from_video_menu"},
		{"audio/opt/autocommit", "toggle_audio_autocommit"},
		{"audio/opt/autonext", "toggle_audio_nextcommit"},
		{"audio/opt/autoscroll", "toggle_audio_autoscroll"},
		{"audio/opt/spectrum", "toggle_audio_spectrum"},
		{"audio/opt/vertical_link", "toggle_audio_link"},
		{"audio/play/line", "button_playline"},
		{"audio/play/selection", "button_playsel"},
		{"audio/play/selection/after", "button_playfivehafter"},
		{"audio/play/selection/before", "button_playfivehbefore"},
		{"audio/play/selection/begin", "button_playfirstfiveh"},
		{"audio/play/selection/end", "button_playlastfiveh"},
		{"audio/play/to_end", "button_playtoend"},
		{"audio/stop", "button_stop"},
		{"edit/color/outline", "button_color_three"},
		{"edit/color/primary", "button_color_one"},
		{"edit/color/secondary", "button_color_two"},
		{"edit/color/shadow", "button_color_four"},
		{"edit/find_replace", "find_replace_menu"},
		{"edit/font", "button_fontname"},
		{"edit/line/copy", "copy_button"},
		{"edit/line/cut", "cut_button"},
		{"edit/line/delete", "delete_button"},
		{"edit/line/paste", "paste_button"},
		{"edit/redo", "redo_button"},
		{"edit/style/bold", "button_bold"},
		{"edit/style/italic", "button_italics"},
		{"edit/style/strikeout", "button_strikeout"},
		{"edit/style/underline", "button_underline"},
		{"edit/undo", "undo_button"},
		{"grid/line/next/create", "button_audio_commit"},
		{"grid/swap", "arrow_sort"},
		{"grid/tag/cycle_hiding", "toggle_tag_hiding"},
		{"help/bugs", "bugtracker_button"},
		{"help/contents", "contents_button"},
		{"help/irc", "irc_button"},
		{"help/video", "visual_help"},
		{"help/website", "website_button"},
		{"keyframe/close", "close_keyframes_menu"},
		{"keyframe/open", "open_keyframes_menu"},
		{"keyframe/save", "save_keyframes_menu"},
		{"subtitle/attachment", "attach_button"},
		{"subtitle/close", "new_toolbutton"},
		{"subtitle/find", "find_button"},
		{"subtitle/find/next", "find_next_menu"},
		{"subtitle/new", "new_toolbutton"},
		{"subtitle/open", "open_toolbutton"},
		{"subtitle/open/charset", "open_with_toolbutton"},
		{"subtitle/properties", "properties_toolbutton"},
		{"subtitle/save", "save_toolbutton"},
		{"subtitle/save/as", "save_as_toolbutton"},
		{"subtitle/select/visible", "select_visible_button"},
		{"subtitle/spellcheck", "spellcheck_toolbutton"},
		{"time/frame/current", "shift_to_frame"},
		{"time/lead/in", "button_leadin"},
		{"time/lead/out", "button_leadout"},
		{"time/next", "button_next"},
		{"time/prev", "button_prev"},
		{"time/shift", "shift_times_toolbutton"},
		{"time/snap/end_video", "subend_to_video"},
		{"time/snap/scene", "snap_subs_to_scene"},
		{"time/snap/start_video", "substart_to_video"},
		{"timecode/close", "close_timecodes_menu"},
		{"timecode/open", "open_timecodes_menu"},
		{"timecode/save", "save_timecodes_menu"},
		{"tool/export", "export_menu"},
		{"tool/font_collector", "font_collector_button"},
		{"tool/line/select", "select_lines_button"},
		{"tool/resampleres", "resample_toolbutton"},
		{"tool/style/assistant", "styling_toolbutton"},
		{"tool/style/manager", "style_toolbutton"},
		{"tool/time/kanji", "kara_timing_copier"},
		{"tool/time/postprocess", "timing_processor_toolbutton"},
		{"tool/translation_assistant", "translation_toolbutton"},
		{"video/close", "close_video_menu"},
		{"video/detach", "detach_video_menu"},
		{"video/details", "show_video_details_menu"},
		{"video/jump", "jumpto_button"},
		{"video/jump/end", "video_to_subend"},
		{"video/jump/start", "video_to_substart"},
		{"video/open", "open_video_menu"},
		{"video/open/dummy", "use_dummy_video_menu"},
		{"video/opt/autoscroll", "toggle_video_autoscroll"},
		{"video/play", "button_play"},
		{"video/play/line", "button_playline"},
		{"video/stop", "button_pause"},
		{"video/tool/clip", "visual_clip"},
		{"video/tool/cross", "visual_standard"},
		{"video/tool/drag", "visual_move"},
		{"video/tool/rotate/xy", "visual_rotatexy"},
		{"video/tool/rotate/z", "visual_rotatez"},
		{"video/tool/scale", "visual_scale"},
		{"video/tool/vclip/bicubic", "visual_vector_clip_bicubic"},
		{"video/tool/vclip/convert", "visual_vector_clip_convert"},
		{"video/tool/vclip/drag", "visual_vector_clip_drag"},
		{"video/tool/vclip/freehand", "visual_vector_clip_freehand"},
		{"video/tool/vclip/freehand_smooth", "visual_vector_clip_freehand_smooth"},
		{"video/tool/vclip/insert", "visual_vector_clip_insert"},
		{"video/tool/vclip/line", "visual_vector_clip_line"},
		{"video/tool/vclip/remove", "visual_vector_clip_remove"},
		{"video/tool/vector_clip", "visual_vector_clip"},
		{"video/zoom/in", "zoom_in_button"},
		{"video/zoom/out", "zoom_out_button"},
		// Subbl's names for Aegisub's video commands, which wear what those do
		{"screen/open", "open_video_menu"},
		{"screen/close", "close_video_menu"},
		{"screen/detach", "detach_video_menu"},
	};
	return wears.value(command, nullptr);
}

}   // namespace subbl_qt
