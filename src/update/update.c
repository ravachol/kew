#include "update.h"

#include "common/appstate.h"
#include "common/common.h"
#include "common/events.h"
#include "common/model.h"

#include "messages.h"

#include "data/directorytree.h"

#include "ops/library_ops.h"

#include "ops/playback_state.h"
#include "ops/playback_system.h"
#include "ops/playlist_ops.h"
#include "ops/search_ops.h"

#include "sys/sys_integration.h"

#include "ui/anims.h"
#include "ui/common_ui.h"
#include "ui/components.h"
#include "ui/control_ui.h"
#include "ui/visualizations.h"
#include "ui/termbox2_input.h"
#include "ui/visuals.h"

#include "utils/utils.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// kew uses the Model-View-Update pattern.
//
// How Model-View-Update is supposed to work:
//
// Update:
//
// Pure state transitions
// Takes (Model, Msg) -> (Model, Cmds)
// Decides how the model changes
// May emit commands/effects
//
// Commands/Effects:
//
// Side effects
// IO
// Timers
// Network
// File access
// Audio playback
// Threading
// Anything non-deterministic or external

static time_t refresh_set_time;

size_t string_hash(const char *str)
{
        if (str == NULL)
                return 0;
        size_t hash = 5381;
        int c;
        while ((c = *str++))
                hash = ((hash << 5) + hash) + c; /* hash * 33 + c */
        return hash;
}

void set_lyrics_line(Model *model)
{
        int lyricIndex = 0;
        if (model->songdata_ok && model->songdata->lyrics != NULL) {
                model->state.ui.lyrics_line = get_lyrics_line(model->songdata->lyrics, &lyricIndex, model->elapsed_seconds);
                if (model->songdata->lyrics->isKaraoke > 0) {
                        model->state.ui.wordOffset = get_word_offset(model->songdata->lyrics->lines[lyricIndex], model->elapsed_seconds);
                        if (model->state.ui.wordOffset >= 0) {
                                model->state.ui.wordLength = get_word_length(model->songdata->lyrics->lines[lyricIndex], model->state.ui.wordOffset);
                        } else {
                                model->state.ui.wordOffset = 0;
                                model->state.ui.wordLength = 0;
                        }
                } else {
                        model->state.ui.wordLength = 0;
                        model->state.ui.wordOffset = 0;
                }
        }

        if (!model->state.ui.lyrics_line || model->state.ui.lyrics_line[0] == '\0')
                return;

        static char prev_line[1024] = "";

        if (strcmp(model->state.ui.lyrics_line, prev_line) == 0)
                return;

        c_strcpy(prev_line, model->state.ui.lyrics_line, sizeof(prev_line) - 1);
        prev_line[sizeof(prev_line) - 1] = '\0';
}

int parse_volume_arg(const char *arg_str)
{
        if (!arg_str || !*arg_str)
                return 0;

        // Make a copy so we can strip characters like '%'
        char buf[64];
        size_t len = 0;

        // Skip leading spaces
        while (*arg_str && isspace((unsigned char)*arg_str))
                arg_str++;

        // Copy allowed characters (+, -, digits)
        while (*arg_str && len < sizeof(buf) - 1) {
                if (*arg_str == '+' || *arg_str == '-' || isdigit((unsigned char)*arg_str))
                        buf[len++] = *arg_str;
                else if (*arg_str == '%')
                        break; // stop at %
                else if (isspace((unsigned char)*arg_str))
                        break; // stop at space
                else
                        break; // stop on anything unexpected
                arg_str++;
        }

        buf[len] = '\0';

        if (len == 0)
                return 0;

        // Convert to integer
        return atoi(buf);
}

static int parse_seek_seconds(const Model *model, const char *arg)
{
        if (!arg || !*arg)
                return DEFAULT_SEEK_SECONDS;

        char *end = NULL;
        double value = strtod(arg, &end);

        if (end == arg || !isfinite(value) || value <= 0.0)
                return DEFAULT_SEEK_SECONDS;

        while (isspace((unsigned char)*end))
                end++;
        
        SongData *songdata = model ? model->songdata : NULL;
        double duration = songdata ? songdata->duration : 0.0;

        if (duration <= 0.0)
                return DEFAULT_SEEK_SECONDS;

        if (*end == '%') {
                end++;
                while (isspace((unsigned char)*end))
                        end++;

                if (*end != '\0')
                        return DEFAULT_SEEK_SECONDS;

                if (value > 100.0)
                        value = 100.0;
                value = duration * value / 100.0;
        } else if (*end != '\0') {
                return DEFAULT_SEEK_SECONDS;
        }

        if (value > duration)
                value = duration;

        int seconds = (int)value;
        return seconds > 0 ? seconds : 1;
}

void switch_to_prev_view(Model *model)
{
        AppState *state = get_app_state();

        switch (state->currentView) {
        case PLAYLIST_VIEW:
                state->currentView = HELP_VIEW;
                break;
        case LIBRARY_VIEW:
                state->currentView = PLAYLIST_VIEW;
                break;
        case TRACK_VIEW:
                state->currentView = LIBRARY_VIEW;
                break;
        case SEARCH_VIEW:
                state->currentView =
                    (get_current_song() != NULL) ? TRACK_VIEW : LIBRARY_VIEW;
                break;
        case HELP_VIEW:
                state->currentView = SEARCH_VIEW;
                break;
        }

        view_changed(model);
}

void switch_to_next_view(Model *model)
{
        AppState *state = &model->state;

        switch (state->currentView) {
        case PLAYLIST_VIEW:
                state->currentView = LIBRARY_VIEW;
                break;
        case LIBRARY_VIEW:
                state->currentView =
                    (get_current_song() != NULL) ? TRACK_VIEW : SEARCH_VIEW;
                break;
        case TRACK_VIEW:
                state->currentView = SEARCH_VIEW;
                break;
        case SEARCH_VIEW:
                state->currentView = HELP_VIEW;
                break;
        case HELP_VIEW:
                state->currentView = PLAYLIST_VIEW;
                break;
        }

        view_changed(model);
}

void scroll_next(Model *model)
{
        model->name_scroll.active = false;

        // FIXME Rewrite all of this garbage
        PlayList *unshuffled_playlist = model->unshuffled_playlist;

        if (model->state.currentView == PLAYLIST_VIEW) {
                model->state.ui.chosen_row++;
                model->state.ui.chosen_row = (model->state.ui.chosen_row >= unshuffled_playlist->count)
                                                 ? unshuffled_playlist->count - 1
                                                 : model->state.ui.chosen_row;
                set_dirty(DIRTY_PLAYLIST);
        } else if (model->state.currentView == LIBRARY_VIEW) {
                model->state.ui.chosen_lib_row++;

                if (model->state.ui.lib_row_count != 0 &&
                    (model->state.settings.autoCloseFolders
                         ? model->state.ui.chosen_lib_row > model->state.ui.lib_row_count
                         : model->state.ui.chosen_lib_row >= model->state.ui.lib_row_count))
                        model->state.ui.chosen_lib_row = model->state.ui.lib_row_count - 1;

                if (model->state.settings.autoCloseFolders &&
                    (model->state.ui.current_lib_entry && (model->state.ui.current_lib_entry->next == NULL || !is_contained_within(model->state.ui.current_lib_entry, model->state.ui.treeCtx.chosen_dir)) &&
                     ((model->state.ui.treeCtx.chosen_dir && model->state.ui.current_lib_entry->id != model->state.ui.treeCtx.chosen_dir->id)))) {

                        if (model->state.settings.collapseTopLevel) {

                                if (!(model->state.ui.current_lib_entry && model->state.ui.current_lib_entry->children &&
                                        model->state.ui.treeCtx.chosen_dir &&
                                      model->state.ui.current_lib_entry->parent->id == model->state.ui.treeCtx.chosen_dir->id) ||
                                    (model->state.ui.current_lib_entry && model->state.ui.current_lib_entry->parent &&
                                        model->state.ui.current_lib_entry->parent->parent &&
                                        model->state.ui.treeCtx.chosen_dir &&
                                        model->state.ui.current_lib_entry->parent->parent->id == model->state.ui.treeCtx.chosen_dir->id) ||
                                    (model->state.ui.current_lib_entry && model->state.ui.current_lib_entry->parent &&
                                        model->state.ui.treeCtx.chosen_dir &&
                                        model->state.ui.current_lib_entry->parent->id == model->state.ui.treeCtx.chosen_dir->id && !model->state.ui.current_lib_entry->next))
                                        library_collapse_view(model, 1);
                        } else {
                                library_collapse_view(model, 1);
                        }
                }

                set_dirty(DIRTY_LIBRARY);
        } else if (model->state.currentView == SEARCH_VIEW) {
                component_search_move_selection(model, 1);
        } else if (model->state.currentView == HELP_VIEW) {

                model->state.ui.chosen_help_row++;

                set_dirty(DIRTY_HELP);
        }
        else if (model->state.currentView == TRACK_VIEW && (model->state.ui.showLyricsPage)) {
                model->state.ui.chosen_lyrics_row++;
        }
}

void scroll_prev(Model *model)
{
        model->name_scroll.active = false;

        // FIXME Rewrite all of this garbage
        if (model->state.currentView == PLAYLIST_VIEW) {

                model->state.ui.chosen_row--;
                model->state.ui.chosen_row = (model->state.ui.chosen_row > 0) ? model->state.ui.chosen_row : 0;
                set_dirty(DIRTY_PLAYLIST);

        } else if (model->state.currentView == LIBRARY_VIEW) {

                model->state.ui.chosen_lib_row = (model->state.ui.chosen_lib_row > 0) ? model->state.ui.chosen_lib_row - 1 : 0;

                if (model->state.settings.autoCloseFolders && model->state.ui.current_lib_entry && (model->state.ui.current_lib_entry->parent &&
                                                          (model->state.ui.current_lib_entry == model->state.ui.current_lib_entry->parent->children ||
                                                           (model->state.ui.treeCtx.chosen_dir && model->state.ui.current_lib_entry->id == model->state.ui.treeCtx.chosen_dir->id))))
                        library_collapse_view(model, -1);

                set_dirty(DIRTY_LIBRARY);

        } else if (model->state.currentView == SEARCH_VIEW) {
                component_search_move_selection(model, -1);
        } else if (model->state.currentView == HELP_VIEW) {

                model->state.ui.chosen_help_row--;

                set_dirty(DIRTY_HELP);
        } else if (model->state.currentView == TRACK_VIEW && (model->state.ui.showLyricsPage)) {
                model->state.ui.chosen_lyrics_row--;
        }
}

void flip_next_page(Model *model)
{
        AppState *state = &model->state;
        PlayList *unshuffled_playlist = get_unshuffled_playlist();

        model->name_scroll.active = false;

        if (state->currentView == LIBRARY_VIEW) {

                model->state.ui.chosen_lib_row += model->state.ui.max_lib_rows - 1;

                model->state.ui.chosen_lib_row =
                    (model->state.ui.chosen_lib_row >= model->state.ui.lib_row_count)
                        ? model->state.ui.lib_row_count - 1
                        : model->state.ui.chosen_lib_row;

                model->state.ui.check_collapse_top_level = true;
                set_dirty(DIRTY_LIBRARY);

        } else if (state->currentView == PLAYLIST_VIEW) {

                model->state.ui.chosen_row += model->state.ui.max_playlist_rows - 1;
                model->state.ui.chosen_row = (model->state.ui.chosen_row >= unshuffled_playlist->count)
                                                 ? unshuffled_playlist->count - 1
                                                 : model->state.ui.chosen_row;
                set_dirty(DIRTY_PLAYLIST);

        } else if (state->currentView == SEARCH_VIEW) {
                component_search_move_selection(model, model->state.ui.max_search_rows - 1);
        }
}

void flip_prev_page(Model *model)
{
        model->name_scroll.active = false;

        if (model->state.currentView == LIBRARY_VIEW) {

                model->state.ui.chosen_lib_row -= (model->state.ui.max_lib_rows - 1);
                model->state.ui.chosen_lib_row = (model->state.ui.chosen_lib_row > 0) ? model->state.ui.chosen_lib_row : 0;
                set_dirty(DIRTY_LIBRARY);

        } else if (model->state.currentView == PLAYLIST_VIEW) {

                model->state.ui.chosen_row -= (model->state.ui.max_playlist_rows - 1);
                model->state.ui.chosen_row = (model->state.ui.chosen_row > 0) ? model->state.ui.chosen_row : 0;

                set_dirty(DIRTY_PLAYLIST);

        } else if (model->state.currentView == SEARCH_VIEW) {
                component_search_move_selection(model, -(model->state.ui.max_search_rows - 1));
        }
}

void set_scrollbar_positions()
{
        Model *model = get_model();
        int new_pos = 0;

        if (model->state.currentView == PLAYLIST_VIEW) {
                int count = model->unshuffled_playlist ? model->unshuffled_playlist->count : 0;
                int old_pos = model->state.ui.playlist_scrollbar.position;

                if (model->state.ui.chosen_row >= 0 && count > 0) {
                        int travel = model->state.ui.playlist_region.height - 3;
                        int chosen = model->state.ui.chosen_row;
                        int offset = 0;

                        if (travel < 1)
                                travel = 1;

                        if (chosen >= count)
                                chosen = count - 1;

                        if (count > 1)
                                offset = (int)(((long long)chosen * travel + (count - 1) / 2) / (count - 1));

                        new_pos = model->state.ui.playlist_region.row + 2 + offset;

                        model->state.ui.playlist_scrollbar.position = new_pos;

                        if (new_pos != old_pos)
                                set_dirty(DIRTY_PLAYLIST);
                }
        }

        if (model->state.currentView == LIBRARY_VIEW) {
                int old_pos = model->state.ui.library_scrollbar.position;

                if (model->state.ui.chosen_lib_row >= 0 && (double)model->state.ui.lib_row_count > 0) {
                        double position =
                            (double)model->state.ui.chosen_lib_row /
                            (double)model->state.ui.lib_row_count;

                        new_pos = (int)model->state.ui.library_region.row + (int)round(position * model->state.ui.library_region.height);

                        model->state.ui.library_scrollbar.position = new_pos;

                        if (new_pos != old_pos)
                                set_dirty(DIRTY_LIBRARY);
                }
        }

        if (model->state.currentView == SEARCH_VIEW) {
                int old_pos = model->state.ui.search_scrollbar.position;

                if (model->state.ui.chosen_search_result_row >= 0 && (double)model->state.ui.search_visible_count > 0) {
                        double position =
                            (double)model->state.ui.chosen_search_result_row /
                            (double)model->state.ui.search_visible_count;

                        new_pos = (int)model->state.ui.search_region.row + (int)round(position * model->state.ui.search_region.height);

                        model->state.ui.search_scrollbar.position = new_pos;

                        if (new_pos != old_pos)
                                set_dirty(DIRTY_SEARCH);
                }
        }

        if (model->state.currentView == HELP_VIEW) {
                if (model->state.ui.chosen_help_row >= 0 && model->state.ui.help_region.height > 0) {
                        double position =
                            (double)model->state.ui.chosen_help_row /
                            (double)model->state.ui.help_region.height;

                        new_pos = (int)model->state.ui.help_region.row + (int)round(position * model->state.ui.help_region.height);

                        model->state.ui.help_scrollbar.position = new_pos;

                        if (new_pos != model->state.ui.help_scrollbar.position)
                                set_dirty(DIRTY_ALL);
                }
        }
}

void refresh_if_timeout(void)
{
        Model *model = get_model();
        time_t now = time(NULL);

        if (difftime(now, refresh_set_time) >= PERIODICAL_REFRESH_TIMEOUT_SECONDS)
        {
                if (model->state.currentView != TRACK_VIEW)
                        set_dirty(DIRTY_PROGRESS | DIRTY_LIBRARY | DIRTY_PLAYLIST | DIRTY_SEARCH | DIRTY_HELP);

                refresh_set_time = now;
        }
}

UpdateResult update(Model *model, struct Msg *msg)
{
        UpdateResult result;
        result.model = model;
        result.cmd.type = CMD_NONE;
        result.cmd.value = 0;

        AppSettings *settings = get_app_settings();

        Node *current = get_current_song();

        switch (msg->type) {

        case MSG_TICK:
                model->songdata = get_current_song_data(model->songdata);

                model->songdata_ok = (model->songdata && model->songdata->metadata &&
                                      !model->songdata->hasErrors && (model->songdata->hasErrors < 1));

                advance_title_delay_anim(model);
                advance_name_scroll_anim(model);
                advance_glimmer_anim(model);

                clear_error_message_if_timeout();
                refresh_if_timeout();

                if (model->songdata_ok)
                        model->song_duration = model->songdata->duration;
                else
                        model->song_duration = 0.0;

                if (!model->songdata_ok && model->state.currentView == TRACK_VIEW &&
                    model->state.settings.repeatState == SOUND_STATE_REPEAT_OFF) {

                        if (!(should_start_playing() &&
                              (model->playbackState.waitingForPlaylist || model->playbackState.waitingForNext) &&
                              determine_next_song(model->playlist))) {
                                // Conditions aren't met for a new song being played soon, switch to library
                                switch_view(LIBRARY_VIEW);
                        }
                }

                model->is_paused = is_paused();
                model->is_stopped = is_stopped();

                model->state.ui.resizeFlag = get_resize_flag();

                model->current_path = model->songdata ? model->songdata->cover_art_path : NULL;
                model->current_hash = model->current_path ? string_hash(model->current_path) : (size_t)-1;

                model->should_refresh = is_refresh_triggered() ||
                                        model->state.ui.isFastForwarding ||
                                        model->state.ui.isRewinding;

                if (!model->is_paused && !model->is_stopped && model->state.ui.render_often)
                        set_dirty(DIRTY_VISUALIZER);

                set_lyrics_line(model);

                if (is_refresh_triggered()) {

                        if (model->songdata_ok) {

                                if (model->songdata->red < 0)
                                        model->songdata->red = model->state.settings.defaultColorRGB.b;

                                if (model->songdata->green < 0)
                                        model->songdata->green = model->state.settings.defaultColorRGB.b;

                                if (model->songdata->blue < 0)
                                        model->songdata->blue = model->state.settings.defaultColorRGB.b;

                                model->state.settings.color.r = (char)model->songdata->red;
                                model->state.settings.color.g = (char)model->songdata->green;
                                model->state.settings.color.b = (char)model->songdata->blue;

                        } else {

                                model->state.settings.color.r = model->state.settings.defaultColorRGB.r;
                                model->state.settings.color.g = model->state.settings.defaultColorRGB.g;
                                model->state.settings.color.b = model->state.settings.defaultColorRGB.b;
                        }
                }

                // FIXME remove this, do all pallette loading in the song loader
                static size_t cached_palette_song_hash = (size_t)-1;
                if (model->current_hash != cached_palette_song_hash) {
                        cached_palette_song_hash = model->current_hash;
                        generate_all_visualizer_palettes(model, model->state.settings.visualizer_height);
                }

                if (model->state.currentView != PLAYLIST_VIEW)
                        model->state.ui.resetPlaylistDisplay = true;

                if (model->state.ui.visualizations_start_requested && !model->state.ui.visualizations_started && (visualizations_are_installed("pmstream") || visualizations_are_installed("chroma")) &&
                    model->state.currentView == TRACK_VIEW)
                        set_dirty(DIRTY_ALL);

                if (model->library_updated) {
                        set_dirty(DIRTY_ALL);
                        model->library_updated = false;
                }

                if (model->playbackState.notifySwitch)
                        model->state.ui.chosen_lyrics_row = 0;

                dispatch_msg((struct Msg){.type = MSG_PRE_RENDER});

                result.cmd.type = CMD_TICK;
                break;

        case MSG_RENDERED:
                model->last_cover_path_hash = model->current_hash;
                model->state.ui.resetPlaylistDisplay = false;
                RenderContext *ctx = get_render_context();
                model->state.ui.render_often = ctx->render_often;
                model->state.ui.render_search = ctx->render_search;
                model->state.ui.play_pause_toggled = false;

                if (model->state.ui.rendered) {
                        set_dirty(DIRTY_NONE);
                } else {
                        set_dirty(DIRTY_ALL);
                }

                result.cmd.type = CMD_RENDERED;

                break;

        case MSG_LOAD_WAITING_MUSIC:
                result.cmd.type = CMD_LOAD_WAITING_MUSIC;
                break;

        case MSG_PLAY_NUMBERED_SONG:
                result.cmd.type = CMD_PLAY_NUMBERED_SONG;
                result.cmd.value = get_number_from_string(msg->args);
                break;

        case MSG_ENQUEUE:
                result.cmd.type = CMD_VIEW_ENQUEUE;
                result.cmd.value = 0;
                break;

        case MSG_EXPAND_FOLDER:
                if (!component_expand_selected_folder(model)) {
                        result.cmd.type = CMD_VIEW_ENQUEUE;
                        result.cmd.value = 0;
                }
                break;

        case MSG_COLLAPSE_FOLDER:
                component_collapse_selected_folder(model);
                break;

        case MSG_SEARCH_FOCUS:
                set_dirty(DIRTY_SEARCH);
                break;

        case MSG_ENQUEUEANDPLAY:
                result.cmd.type = CMD_VIEW_ENQUEUE;
                result.cmd.value = 1;
                break;

        case MSG_PLAY:
                result.cmd.type = CMD_PLAY;
                break;

        case MSG_PLAY_PAUSE:
                set_dirty(DIRTY_FOOTER | DIRTY_TITLE);
                result.cmd.type = CMD_TOGGLE_PAUSE;
                break;

        case MSG_PAUSE:
                set_dirty(DIRTY_FOOTER | DIRTY_TITLE);
                result.cmd.type = CMD_PAUSE;
                break;

        case MSG_CYCLEVISUALIZERMODE:
                model->state.settings.visualizer_mode++;

                if (model->state.settings.visualizer_mode >= VIZ_OFF)
                        set_dirty(DIRTY_ALL);

                if (model->state.settings.visualizer_mode > VIZ_OFF)
                        model->state.settings.visualizer_mode = 0;

                break;

        case MSG_TOGGLEREPEAT:
                result.cmd.type = CMD_TOGGLE_REPEAT;
                break;

        case MSG_TOGGLEASCII:
                result.cmd.type = CMD_TOGGLE_ASCII;
                break;

        case MSG_TOGGLENOTIFICATIONS:
                model->state.settings.allowNotifications = !model->state.settings.allowNotifications;
                c_strcpy(settings->allowNotifications,
                         model->state.settings.allowNotifications ? "1" : "0",
                         sizeof(settings->allowNotifications));

                if (model->state.settings.allowNotifications)
                        set_error_message("Notifications On");
                else
                        set_error_message("Notifications Off");
                break;

        case MSG_SHUFFLE:
                result.cmd.type = CMD_TOGGLE_SHUFFLE;
                break;

        case MSG_SHOWLYRICSPAGE:
                model->state.ui.showLyricsPage = !model->state.ui.showLyricsPage;
                if (model->state.ui.showLyricsPage) {
                        switch_view(model->state.currentView); // show
                } else {
                        if (model->state.currentView == TRACK_VIEW) {
                                switch_view(model->state.last_view); // switch back to last view
                        } else {
                                // We are not on TRACK_VIEW, so ignore toggle state.
                                // Enable lyrics page and switch view to show it.
                                switch_view(model->state.currentView);
                                model->state.ui.showLyricsPage = true;
                        }
                }
                set_dirty(DIRTY_ALL);
                break;

        case MSG_CYCLECOLORMODE:
                result.cmd.type = CMD_CYCLE_COLOR_MODE;
                set_dirty(DIRTY_ALL);
                break;

        case MSG_CYCLETHEMES:
                result.cmd.type = CMD_CYCLE_THEMES;
                break;

        case MSG_CYCLEVISUALIZATION:
                start_or_cycle_visualization();
                result.cmd.type = CMD_CYCLE_VISUALIZATION;
                break;

        case MSG_QUIT:
                result.cmd.type = CMD_QUIT;
                break;

        case MSG_SCROLLDOWN:
                scroll_next(model);
                component_library_helper_update_view_state(model);
                component_playlist_helper_update_view_state(model, true);
                break;

        case MSG_SCROLLUP:
                scroll_prev(model);
                component_library_helper_update_view_state(model);
                component_playlist_helper_update_view_state(model, true);
                break;

        case MSG_VOLUME_UP:
                result.cmd.type = CMD_VOLUME_CHANGE;
                result.cmd.value = (msg->args[0] != '\0')
                                       ? parse_volume_arg(msg->args)
                                       : 5;
                break;

        case MSG_VOLUME_DOWN:
                result.cmd.type = CMD_VOLUME_CHANGE;
                result.cmd.value = (msg->args[0] != '\0')
                                       ? parse_volume_arg(msg->args)
                                       : -5;
                break;

        case MSG_NEXT:
                result.cmd.type = CMD_NEXT;
                break;

        case MSG_PREV:
                result.cmd.type = CMD_PREV;
                break;

        case MSG_SEEKBACK:
                result.cmd.type = CMD_SEEK_BACK;
                result.cmd.value = parse_seek_seconds(model, msg->args);
                break;

        case MSG_SEEKFORWARD:
                result.cmd.type = CMD_SEEK_FORWARD;
                result.cmd.value = parse_seek_seconds(model, msg->args);
                break;

        case MSG_SEARCH:
                set_dirty(DIRTY_SEARCH);
                result.cmd.type = CMD_SEARCH;
                break;

        case MSG_TOGGLECROSSFADE:
                model->state.settings.always_crossfade = !model->state.settings.always_crossfade;
                set_error_message(model->state.settings.always_crossfade ? "Always crossfade" : "Always Crossfade Off");
                set_dirty(DIRTY_FOOTER);
                result.cmd.type = CMD_TOGGLECROSSFADE;
                break;

        case MSG_ADDTOFAVORITESPLAYLIST:
                result.cmd.type = CMD_ADD_TO_FAVORITES;
                dispatch_msg((struct Msg){.type = MSG_UPDATELIBRARY});
                break;

        case MSG_SAVEPLAYLIST:
                result.cmd.type = CMD_SAVEPLAYLIST;
                break;

        case MSG_NAMING_PLAYLIST:
                if (!model->state.ui.naming_playlist) {
                        dispatch_msg((struct Msg){.type = MSG_UPDATELIBRARY});
                }
                break;

        case MSG_UPDATELIBRARY:
                component_library_helper_reset(model);
                search_shutdown();
                set_error_message("Updating Library...");
                result.cmd.type = CMD_UPDATE_LIBRARY;
                break;

        case MSG_NEXT_PAGE:
                flip_next_page(model);
                component_library_helper_update_view_state(model);
                component_playlist_helper_update_view_state(model, true);
                break;

        case MSG_PREV_PAGE:
                flip_prev_page(model);
                component_library_helper_update_view_state(model);
                component_playlist_helper_update_view_state(model, true);
                break;
        case MSG_REMOVE:
                result.cmd.type = CMD_REMOVE;
                break;

        case MSG_SHOWPLAYLIST:
                switch_view(PLAYLIST_VIEW);
                result.cmd.type = CMD_VIEW_CHANGED;
                break;

        case MSG_SHOWLIBRARY:
                switch_view(LIBRARY_VIEW);
                result.cmd.type = CMD_VIEW_CHANGED;
                break;

        case MSG_SHOWTRACK:
                switch_view(TRACK_VIEW);
                result.cmd.type = CMD_VIEW_CHANGED;
                break;

        case MSG_SHOWSEARCH:
                switch_view(SEARCH_VIEW);
                result.cmd.type = CMD_VIEW_CHANGED;
                break;

        case MSG_SHOWHELP:
                switch_view(HELP_VIEW);
                result.cmd.type = CMD_VIEW_CHANGED;
                break;

        case MSG_NEXTVIEW:
                switch_to_next_view(model);
                result.cmd.type = CMD_VIEW_CHANGED;
                break;

        case MSG_PREVVIEW:
                switch_to_prev_view(model);
                result.cmd.type = CMD_VIEW_CHANGED;
                break;

        case MSG_CLEARPLAYLIST:
                model->playbackState.waitingForPlaylist = true;
                if (model->state.currentView == TRACK_VIEW || model->state.currentView == PLAYLIST_VIEW)
                        switch_view(LIBRARY_VIEW);
                result.cmd.type = CMD_CLEAR_PLAYLIST;
                break;

        case MSG_CROSSFADE_QUICK:
                if (!current || !current->next)
                        break;
                result.cmd.type = CMD_CROSSFADE;
                result.cmd.value = FADE_QUICK;
                break;

        case MSG_CROSSFADE_MEDIUM:
                if (!current || !current->next)
                        break;

                result.cmd.type = CMD_CROSSFADE;
                result.cmd.value = FADE_MEDIUM;
                break;

        case MSG_CROSSFADE_SLOW:
                if (!current || !current->next)
                        break;

                result.cmd.type = CMD_CROSSFADE;
                result.cmd.value = FADE_SLOW;
                break;

        case MSG_MOVESONGUP:
                result.cmd.type = CMD_MOVE_SONG_UP;
                break;

        case MSG_MOVESONGDOWN:
                result.cmd.type = CMD_MOVE_SONG_DOWN;
                break;

        case MSG_STOP:
                set_dirty(DIRTY_FOOTER);
                result.cmd.type = CMD_STOP;
                break;

        case MSG_SORTLIBRARY:
                component_library_helper_reset(model);
                search_shutdown();
                result.cmd.type = CMD_SORT_LIBRARY;
                break;

        case MSG_PLAYLIST_ROW_SELECTED:

                if (msg->chosen_row >= 0)
                        model->state.ui.chosen_row = msg->chosen_row;

                if (msg->chosen_name_len + msg->chosen_name_col < model->state.ui.playlist_region.width)
                        model->name_scroll.active = false;

                if (msg->chosen_name_len > 0 && (model->name_scroll.frame >= msg->chosen_name_len) && model->name_scroll.active)
                {
                        model->name_scroll.active = false;
                        model->name_scroll.frame = 0;
                        set_dirty(DIRTY_PLAYLIST);
                        model->state.ui.rendered = false;
                }

                if (msg->clicked_song) {

                        if (msg->chosen_song)
                                model->state.ui.chosen_node_id = msg->chosen_song->id;

                        if (model->mouse_key == TB_KEY_MOUSE_LEFT || model->mouse_key == TB_KEY_MOUSE_MIDDLE)
                                dispatch_msg((struct Msg){.type = MSG_ENQUEUE});
                }

                model->mouse_x = -1;
                model->mouse_y = -1;
                model->mouse_key = -1;



                break;

        case MSG_LIBRARY_ROW_SELECTED:

                if (!msg->found_chosen && (model->state.ui.chosen_lib_row != msg->chosen_row || model->mouse_y >= 0)) {
                        set_dirty(DIRTY_LIBRARY);
                        model->state.ui.rendered = false; // re-render;
                }

                if (msg->current_lib_entry) {
                        model->state.ui.current_lib_entry = msg->current_lib_entry;
                        model->state.ui.chosen_lib_row = msg->chosen_row;
                }

                if (msg->chosen_name_len + msg->chosen_name_col < model->state.ui.library_region.width)
                        model->name_scroll.active = false;


                if (msg->chosen_name_len > 0 && (model->name_scroll.frame >= msg->chosen_name_len) && model->name_scroll.active)
                {
                        model->name_scroll.active = false;
                        model->name_scroll.frame = 0;
                        set_dirty(DIRTY_LIBRARY);
                        model->state.ui.rendered = false;
                }

                if (msg->clicked_song) {
                        if (model->mouse_key == TB_KEY_MOUSE_LEFT)
                                dispatch_msg((struct Msg){.type = MSG_ENQUEUE});
                        else if (model->mouse_key == TB_KEY_MOUSE_MIDDLE)
                                dispatch_msg((struct Msg){.type = MSG_ENQUEUEANDPLAY});
                }

                if (model->state.settings.autoCloseFolders &&
                    (!msg->clicked_song || (msg->current_lib_entry && msg->current_lib_entry->is_directory)))
                {
                        if (model->state.ui.check_collapse_top_level ||
                                (msg->current_lib_entry && msg->current_lib_entry->is_directory && model->state.ui.chosen_dir)) {

                                FileSystemEntry *first_parent = get_first_parent(model->state.ui.treeCtx.chosen_dir);
                                FileSystemEntry *entry_first_parent = get_first_parent(msg->current_lib_entry);

                                bool same_parent = first_parent && entry_first_parent &&
                                                   strcmp(first_parent->full_path, entry_first_parent->full_path) == 0;

                                if (!same_parent) {
                                        if (model->state.settings.collapseTopLevel)
                                                library_collapse_directory(model, 1);
                                        else
                                                library_collapse_view(model, 1);
                                }
                                 model->state.ui.check_collapse_top_level = false;
                        }
                }

                model->mouse_x = -1;
                model->mouse_y = -1;
                model->mouse_key = -1;

                model->state.ui.lib_row_count = msg->num_rows;

                break;

        case MSG_SEARCH_ROW_SELECTED:

                if (!msg->found_chosen && (model->state.ui.chosen_search_result_row != msg->chosen_row || model->mouse_y >= 0)) {
                        set_dirty(DIRTY_SEARCH);
                        model->state.ui.rendered = false; // re-render;
                }

                if (msg->current_search_entry) {
                        model->state.ui.current_search_entry = msg->current_search_entry;
                        model->state.ui.chosen_search_result_row = msg->chosen_row;
                        component_search_collapse_if_outside(model, msg->current_search_entry);
                } else if (msg->num_rows == 0) {
                        model->state.ui.current_search_entry = NULL;
                        model->state.ui.chosen_search_result_row = 0;
                }

                model->state.ui.search_visible_count = msg->num_rows;

                if (msg->chosen_name_len > 0 && (model->name_scroll.frame > msg->chosen_name_len || msg->chosen_name_len < model->state.ui.search_region.width))
                        model->name_scroll.active = false;

                if (msg->clicked_song) {
                        if (model->mouse_key == TB_KEY_MOUSE_LEFT)
                                dispatch_msg((struct Msg){.type = MSG_ENQUEUE});
                        else if (model->mouse_key == TB_KEY_MOUSE_MIDDLE)
                                dispatch_msg((struct Msg){.type = MSG_ENQUEUEANDPLAY});
                }

                model->mouse_x = -1;
                model->mouse_y = -1;
                model->mouse_key = -1;

                if (model->name_scroll.active &&
                    model->state.ui.current_search_entry &&
                    model->name_scroll.frame > (int)strnlen(model->state.ui.current_search_entry->name, 256)) {
                        model->name_scroll.active = false;
                        set_dirty(DIRTY_LIBRARY);
                }

                break;

        case MSG_PROGRESS_BAR_SET:
                model->state.ui.num_progress_bars = msg->region.width / 2;
                model->progressBar.col = msg->region.col + 1;
                model->progressBar.row = msg->region.row + 1;
                model->progressBar.length = msg->region.width;

                if (msg->footer_row != DISABLED_ROW) {
                        model->state.ui.footer_row = msg->footer_row + 1;
                        model->state.ui.footer_col = msg->region.col + 1;
                }

                break;

        case MSG_FOOTER_ROW_SET:
                if (msg->footer_row != DISABLED_ROW) {
                        model->state.ui.footer_row = msg->footer_row + 1;
                        model->state.ui.footer_col = msg->region.col + 1;
                }

                break;

        case MSG_MINICONTROLS_SET:
                if (msg->minicontrols_row != DISABLED_ROW) {
                        model->miniControls.row = msg->minicontrols_row;
                        model->miniControls.col = msg->minicontrols_col;
                        model->miniControls.width = msg->minicontrols_width;
                        msg->type = MSG_PROGRESS_BAR_SET;
                        dispatch_msg(*msg);
                }

                break;

        case MSG_START_TITLE_ANIM:
                start_title_delay(model);

                break;

        case MSG_LYRICS_UPDATED:
                model->state.ui.chosen_lyrics_row = msg->lyrics_offset;

                break;

        case MSG_PRE_RENDER:
                set_scrollbar_positions();

                if (model->is_paused != model->state.ui.last_pause_state ||
                    model->is_stopped != model->state.ui.last_stop_state)
                        model->state.ui.play_pause_toggled = true;

                model->state.ui.last_pause_state = model->is_paused;
                model->state.ui.last_stop_state = model->is_stopped;

                break;

        default:
                model->state.ui.isFastForwarding = false;
                model->state.ui.isRewinding = false;
                break;
        }

        return result;
}
