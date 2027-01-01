/**
 * @file queue_ui.c
 * @brief Handles high level enqueue
 *
 */

#include "queue_ui.h"

#include "common/appstate.h"

#include "data/directorytree.h"

#include "ops/library_ops.h"
#include "ops/playback_state.h"
#include "ops/playback_system.h"
#include "ops/playlist_ops.h"
#include "ops/track_manager.h"

#include "sound/audiotypes.h"
#include "sound/sound_facade.h"
#include "sys/mpris.h"
#include "sys/sys_integration.h"

#include "utils/k_log.h"
#include "utils/utils.h"
#include <ctype.h>
#include <stdbool.h>

atomic_bool enqueueing = false;

void reset_list_after_dequeuing_playing_song(void)
{
        Model *model = get_model();
        AppState *state = &model->state;
        PlaybackState *ps = &model->playbackState;

        state->ui.startFromTop = true;

        if (ps->lastPlayedId < 0)
                return;

        Node *node = find_selected_entry_by_id(get_playlist(), ps->lastPlayedId);

        if (get_current_song() == NULL && node == NULL) {
                ps->loadedNextSong = false;
                sound_system_set_end_of_list_reached(sound_sys, true);

                emit_metadata_changed("", "", "", "",
                                      "/org/mpris/MediaPlayer2/TrackList/NoTrack",
                                      NULL, 0);
                emit_playback_stopped();

                sound_system_uninit_device(sound_sys);

                set_dirty(DIRTY_ALL);

                switch_decoder();

                start_playing(true);

                state->ui.songWasRemoved = true;
                ps->waitingForNext = true;

                if (get_playlist()->count == 0)
                        set_song_to_start_from(NULL);
        }
}

bool starts_with_track_number(const char *name)
{
        if (!isdigit((unsigned char)*name))
                return false;

        while (isdigit((unsigned char)*name))
                name++;

        // Accept common separators
        switch (*name) {
        case ' ':
        case '.':
        case '-':
        case '_':
                return true;
        }

        return false;
}

bool check_songs_for_track_number(FileSystemEntry *entry)
{
        if (entry == NULL)
                return false;
        if (entry->is_directory) {
                if (entry->children == NULL)
                        return false;
                return check_songs_for_track_number(entry->children);
        } else if (entry->next == NULL) {
                return false;
        }
        return (starts_with_track_number(entry->name) && starts_with_track_number(entry->next->name));
}

static bool is_path_separator(char c)
{
        return c == '/' || c == '\\';
}

static const char *skip_path_separators(const char *path)
{
        while (is_path_separator(*path))
                path++;
        return path;
}

// Match whole library path components, then count the remaining components.
int get_relative_depth(const char *base, const char *path)
{
        if (!base || !*base || !path || !*path ||
            is_path_separator(*base) != is_path_separator(*path))
                return -1;

        base = skip_path_separators(base);
        path = skip_path_separators(path);
        while (*base) {
                while (*base && !is_path_separator(*base)) {
                        if (*base != *path)
                                return -1;
                        base++;
                        path++;
                }
                if (*path && !is_path_separator(*path))
                        return -1;

                base = skip_path_separators(base);
                path = skip_path_separators(path);
        }

        int depth = 0;
        while (*path) {
                depth++;
                while (*path && !is_path_separator(*path))
                        path++;
                path = skip_path_separators(path);
        }
        return depth;
}

bool should_shuffle_enqueued_songs(FileSystemEntry *first_enqueued_entry, FileSystemEntry *entry)
{
        Model *model = get_model();

        // for a layout of type: root-> artist(s) -> album(s) -> song(s).
        // artist level is shuffled, IF
        // 1) it contains albums
        // 2) first_enqueued_entry is from an album not the artist level itself

        bool shuffle = false;
        if (first_enqueued_entry && entry->is_directory) {
                int depth = get_relative_depth(model->library->full_path, entry->full_path);

                if (depth == 0 || depth == 1) // this is artist level
                {
                        depth = get_relative_depth(model->library->full_path, first_enqueued_entry->full_path);
                        if (depth > 2)
                                shuffle = true;
                }
        }

        return shuffle;
}

Node *enqueue_songs(FileSystemEntry *entry, FileSystemEntry **chosen_dir, bool dont_dequeue)
{
        Model *model = get_model();
        AppState *state = &model->state;
        FileSystemEntry *first_enqueued_entry = NULL;
        UIState *uis = &(state->ui);
        PlaybackState *ps = get_playback_state();
        Node *first_enqueued_node = NULL;
        int num_enqueued = false;
        bool is_root = false;

        if (model->state.settings.verbose_mode)
                k_log("enqueue_songs() entered");

        if (entry != NULL) {
                if (entry->is_directory) {
                        if (!model->state.settings.autoCloseFolders ||
                            (!has_song_children(entry) && !(model->state.settings.collapseTopLevel && model->state.currentView != SEARCH_VIEW)) ||
                            entry->parent == NULL ||
                            ((*chosen_dir) != NULL &&
                             (entry == *chosen_dir || is_contained_within(*chosen_dir, entry)))) {
                                if (has_dequeued_children(entry) || dont_dequeue) {
                                        if (entry->parent == NULL) // Shuffle playlist if it's
                                                                   // the root
                                                is_root = true;
                                        bool sort = !(count_music_files_in_directory(entry) > MAX_SORT_SIZE ||
                                                      check_songs_for_track_number(entry) // songs are already ordered if track number is in name
                                        );
                                        num_enqueued = enqueue_children(entry->children, &first_enqueued_entry, sort);

                                        ps->nextSongNeedsRebuilding = true;
                                } else if (!dont_dequeue) {

                                        dequeue_children(entry);

                                        ps->nextSongNeedsRebuilding = true;
                                }
                        }

                        if (state->currentView == LIBRARY_VIEW && state->ui.current_lib_entry && state->ui.current_lib_entry->is_directory)
                                *chosen_dir = state->ui.current_lib_entry;

                        if (state->currentView == SEARCH_VIEW && state->ui.current_search_entry && state->ui.current_search_entry->is_directory)
                                *chosen_dir = state->ui.current_search_entry;

                        if (state->currentView == LIBRARY_VIEW && entry->parent != NULL)
                                uis->allowChooseSongs = true;

                } else {
                        if (!entry->is_enqueued) {
                                set_next_song(NULL);
                                ps->nextSongNeedsRebuilding = true;
                                first_enqueued_entry = entry;

                                enqueue_song(entry);
                                set_childrens_queued_status_on_parents(entry->parent, true);

                                num_enqueued = 1;
                        } else {
                                set_next_song(NULL);
                                ps->nextSongNeedsRebuilding = true;

                                if (!dont_dequeue) {
                                        dequeue_song(entry);
                                } else {
                                        first_enqueued_entry = entry;
                                }
                                set_childrens_queued_status_on_parents(entry->parent, false);
                        }
                }
        }

        bool shuffle = should_shuffle_enqueued_songs(first_enqueued_entry, entry);

        if (first_enqueued_entry) {
                autostart_if_stopped(first_enqueued_entry->full_path);
                first_enqueued_node = find_path_in_playlist(first_enqueued_entry->full_path, model->playlist);
        }

        if ((is_shuffle_enabled() && !is_root && num_enqueued) || shuffle) {

                if (first_enqueued_node) {
                        first_enqueued_node = shuffle_playlist_from_node(model->playlist, first_enqueued_node, true);
                } else
                        shuffle_playlist(model->playlist);
        }

        if (is_root && num_enqueued) {
                shuffle_playlist(model->playlist);
                set_song_to_start_from(NULL);
                first_enqueued_node = NULL;
        }

        return first_enqueued_node;
}

Node *enqueue_playlist(FileSystemEntry *entry, bool dont_dequeue)
{
        Model *model = get_model();
        AppState *state = &model->state;
        PlaybackState *ps = &model->playbackState;
        PlayList *playlist = model->playlist;
        Node *first_enqueued_node = NULL;

        if (should_start_playing()) {
                Node *last_song = find_selected_entry_by_id(playlist, ps->lastPlayedId);
                state->ui.startFromTop = false;

                if (last_song == NULL) {
                        if (playlist->tail != NULL)
                                ps->lastPlayedId = playlist->tail->id;
                        else {
                                ps->lastPlayedId = -1;
                                state->ui.startFromTop = true;
                        }
                }
        }

        pthread_mutex_lock(&(playlist->mutex));

        bool adding = !entry->is_enqueued || dont_dequeue;
        bool success = adding
                           ? enqueue_m3u(entry->full_path, get_library(), &first_enqueued_node, dont_dequeue)
                           : dequeue_m3u(entry->full_path, get_library());
        if (!success) {
                pthread_mutex_unlock(&(playlist->mutex));
                return NULL;
        }

        entry->is_enqueued = adding;
        set_next_song(NULL);
        ps->nextSongNeedsRebuilding = true;

        if (state->settings.shuffle_enabled) {
                if (first_enqueued_node)
                        first_enqueued_node = shuffle_playlist_from_node(model->playlist, first_enqueued_node, true);
                else
                        reshuffle_playlist();
        }

        reset_list_after_dequeuing_playing_song();

        pthread_mutex_unlock(&(playlist->mutex));

        set_dirty(DIRTY_ALL);

        return first_enqueued_node;
}

FileSystemEntry *get_chosen_dir(void)
{
        Model *model = get_model();
        return model->state.ui.chosen_dir;
}

void set_chosen_dir(FileSystemEntry *entry)
{
        Model *model = get_model();

        if (entry == NULL) {
                return;
        }

        if (entry->is_directory) {
                model->state.ui.current_lib_entry = model->state.ui.chosen_dir = entry;
        }
}

Node *enqueue(FileSystemEntry *entry, bool dont_dequeue)
{
        Model *model = get_model();
        AppState *state = &model->state;
        Node *first_enqueued_node = NULL;
        PlaybackState *ps = &model->playbackState;

        if (model->state.settings.verbose_mode)
                k_log("enqueue() entered");

        if (should_start_playing()) {
                Node *last_song = find_selected_entry_by_id(get_playlist(), ps->lastPlayedId);
                state->ui.startFromTop = false;

                if (last_song == NULL) {
                        if (get_playlist()->tail != NULL)
                                ps->lastPlayedId = get_playlist()->tail->id;
                        else {
                                ps->lastPlayedId = -1;
                                state->ui.startFromTop = true;
                        }
                }
        }

        pthread_mutex_lock(&(get_playlist()->mutex));

        FileSystemEntry *chosen_dir = NULL;

        if (state->currentView == LIBRARY_VIEW)
                chosen_dir = model->state.ui.chosen_dir;

        if (state->currentView == SEARCH_VIEW)
                chosen_dir = model->state.ui.chosen_search_dir;

        first_enqueued_node = enqueue_songs(entry, &chosen_dir, dont_dequeue);

        if (state->currentView == LIBRARY_VIEW)
                model->state.ui.treeCtx.chosen_dir = model->state.ui.chosen_dir = chosen_dir;

        if (state->currentView == SEARCH_VIEW)
                model->state.ui.chosen_search_dir = chosen_dir;

        reset_list_after_dequeuing_playing_song();

        pthread_mutex_unlock(&(get_playlist()->mutex));

        return first_enqueued_node;
}

static bool is_path_in_directory(const char *path, const char *directory)
{
        size_t len = strlen(directory);

        while (len > 0 && is_path_separator(directory[len - 1]))
                len--;

        return strncmp(path, directory, len) == 0 && is_path_separator(path[len]);
}

static Node *pick_random_node_in_directory(const PlayList *playlist, const FileSystemEntry *directory)
{
        Node *picked = NULL;
        int count = 0;

        for (Node *node = playlist->head; node != NULL; node = node->next) {
                if (is_path_in_directory(node->song.file_path, directory->full_path) && rand() % ++count == 0)
                        picked = node;
        }

        return picked;
}

void view_enqueue(bool play_immediately)
{
        if (atomic_exchange(&enqueueing, true)) {
                return; // already true → bail
        }

        Model *model = get_model();
        AppState *state = &model->state;
        PlayList *playlist = get_playlist();
        FileSystemEntry *entry = NULL;
        Node *current_song = get_current_song();
        Node *first_enqueued_node = NULL;
        bool start_playing = true;
        bool canGoNext =
            (current_song != NULL && current_song->next != NULL) ||
            (is_repeat_list_enabled() && playlist->head != NULL);

        if (model->state.settings.verbose_mode)
                k_log("view_enqueue() entered");

        if (state->currentView == TRACK_VIEW || state->currentView == HELP_VIEW) {
                Node *song = current_song;
                if (current_song == NULL && (model->state.settings.repeatState == SOUND_STATE_REPEAT_LIST || state->currentView == HELP_VIEW))
                        song = playlist->head;

                if (song != NULL) {
                        clear_and_play(song);
                }
        } else if (state->currentView == PLAYLIST_VIEW) {
                playlist_play(playlist);
                set_dirty(DIRTY_PLAYLIST);
        } else if (state->currentView == LIBRARY_VIEW || state->currentView == SEARCH_VIEW) {
                if (state->currentView == LIBRARY_VIEW)
                        entry = state->ui.current_lib_entry;
                else {
                        entry = state->ui.current_search_entry;
                }

                if (entry == NULL) {
                        atomic_store(&enqueueing, false);
                        return;
                }

                if (!model->state.ui.treeCtx.chosen_dir)
                        start_playing = false;

                // Enqueue / dequeue playlist file (toggle, mirroring directory behaviour)
                if (is_m3u_file(entry)) {
                        first_enqueued_node = enqueue_playlist(entry, play_immediately);
                } else {
                        first_enqueued_node = enqueue(entry, play_immediately); // Enqueue song
                }

                set_dirty(DIRTY_LIBRARY | DIRTY_SEARCH);
        }

        if (start_playing && !first_enqueued_node && entry && entry->is_enqueued) {
                if (entry->is_directory && entry->children) {
                        (void)find_node_in_list(playlist, entry->children->id, &first_enqueued_node);
                } else {
                        first_enqueued_node = find_path_in_playlist(entry->full_path, model->playlist);
                }
        }

        if (first_enqueued_node && play_immediately && is_shuffle_enabled() && entry && entry->is_directory) {
                Node *random_node = pick_random_node_in_directory(playlist, entry);
                if (random_node)
                        first_enqueued_node = random_node;
        }

        if (first_enqueued_node && (play_immediately || is_stopped()) && playlist->count != 0) {
                clear_and_play(first_enqueued_node);
        }

        // Handle MPRIS can_go_next
        current_song = get_current_song();
        bool couldGoNext =
            (current_song != NULL && current_song->next != NULL) ||
            (is_repeat_list_enabled() && playlist->head != NULL);

        if (canGoNext != couldGoNext) {
                emit_boolean_property_changed("CanGoNext", couldGoNext);
        }

        model->songdata = get_current_song_data(model->songdata);

        atomic_store(&enqueueing, false);
}
