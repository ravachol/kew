#include "ops/playback_clock.h"
#define MA_EXPERIMENTAL__DATA_LOOPING_AND_CHAINING
#define MA_NO_ENGINE
#define MA_ENABLE_PIPEWIRE
#define MINIAUDIO_IMPLEMENTATION

/**
 * @file sound.c
 * @brief High-level audio playback interface.
 *
 * Provides a unified API for creating an audio device
 * and switching decoders.
 */

#include "sound.h"

#include "common/appstate.h"
#include "common/model.h"

#include "playback.h"
#include "sound_facade.h"
#ifdef USE_FAAD
#include "m4a.h"
#endif
#include "audio_file_info.h"
#include "audiobuffer.h"
#include "audiotypes.h"
#include "decoders.h"
#include "volume.h"

#include "loader/song_loader.h"

#include "utils/file.h"
#include "utils/k_log.h"
#include "utils/utils.h"

#include <miniaudio.h>

#include <fcntl.h>
#include <inttypes.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#if defined(__linux__) || defined(__FreeBSD__) || defined(__ANDROID__)
#include <sys/resource.h>
#endif
#include <sys/types.h>
#include <unistd.h>

static ma_context context;
static bool context_initialized = false;
long long lastCursor = 0;

sound_system_t *sound_s = NULL;

sound_playback_repeat_state_t repeat_state = SOUND_STATE_REPEAT_OFF;

ma_pcm_rb pcm_rb;

sound_result_t create_audio_device(
    void *user_data,
    sound_system_t *sound,
    ma_device *device,
    ma_context *context,
    decoder_getter_func get_decoder,
    ma_data_callback_proc callback);

bool valid_file_path(char *file_path)
{
        if (file_path == NULL || file_path[0] == '\0' || file_path[0] == '\r')
                return false;

        if (exists_file(file_path) < 0)
                return false;

        return true;
}

static bool should_switch(ma_uint64 frames_to_read,
                          ma_result result, ma_uint64 cursor)
{
        bool at_end = (((cursor != 0ULL && cursor == (ma_uint64)lastCursor) ||
                        frames_to_read == 0 || is_skip_to_next() ||
                        result != MA_SUCCESS) &&
                       !pb_is_EOF_reached());

        return at_end;
}

static bool execute_seek(sound_system_t *sound, ma_data_source *decoder,
                         ma_uint64 targetFrame, const CodecOps *ops)
{
        bool was_paused = pb_is_paused();
        stop_playback();

        ma_result result = ops->seek_to_pcm_frame(decoder, targetFrame, 0);

        if (result == MA_SUCCESS) {
                atomic_store(&sound->buffer_ready, 0);
                ma_pcm_rb_reset(&pcm_rb);
                atomic_store(&sound->decode_finished, false);
                sound->current_frame = targetFrame;

                uint64_t played = atomic_load_explicit(&sound_s->track_frames_sent, memory_order_relaxed);
                sound->total_frames = played;
        }

        if (!was_paused)
                sound_system_play(sound);

        return (result == MA_SUCCESS);
}

static bool perform_seek_if_requested(sound_system_t *sound,
                                      ma_data_source *decoder)
{
        if (!is_seek_requested())
                return false;

        set_seek_requested(false);

        ma_uint64 totalFrames = 0;

        ma_result length_result =
            ma_data_source_get_length_in_pcm_frames(decoder, &totalFrames);
        if (length_result != MA_SUCCESS || totalFrames == 0)
                return false;

        double seek_percent = get_seek_percentage();
        if (seek_percent < 0.0)
                seek_percent = 0.0;
        if (seek_percent > 100.0)
                seek_percent = 100.0;

        if (isnan(seek_percent))
                seek_percent = 0.0;

        ma_uint64 targetFrame =
            (ma_uint64)((totalFrames - 1) * seek_percent / 100.0);
        if (targetFrame >= totalFrames)
                targetFrame = totalFrames - 1;

        const CodecOps *ops = get_codec_ops(get_current_decoder_decoder_type());
        if (ops == NULL || ops->seek_to_pcm_frame == NULL)
                return false;

        return execute_seek(sound, decoder, targetFrame, ops);
}

double db_to_linear(double db)
{
        return pow(10.0, db / 20.0);
}

bool is_valid_gain(double gain)
{
        return gain > -50.0 && gain < 50.0 && !isnan(gain) && isfinite(gain) && gain != 0;
}

static bool compute_replay_gain(SongData *song, double *out_gain_db)
{
        bool result = false;
        double gain_db = 0.0f;

        if (song != NULL && song->magic == SONG_MAGIC && song->metadata != NULL) {
                double track_gain = song->metadata->replaygainTrack;
                double album_gain = song->metadata->replaygainAlbum;

                int checkFirst = sound_s->replay_gain_check_first;

                if (checkFirst == 0 && is_valid_gain(track_gain)) {
                        gain_db = track_gain;
                        result = true;
                } else if (checkFirst == 1 && is_valid_gain(album_gain)) {
                        gain_db = album_gain;
                        result = true;
                } else if (checkFirst == 1 && is_valid_gain(track_gain)) {
                        gain_db = track_gain;
                        result = true;
                } else if (checkFirst == 0 && is_valid_gain(album_gain)) {
                        gain_db = album_gain;
                        result = true;
                }
        }

        if (result) {
                *out_gain_db = gain_db;
        }

        return result;
}

static inline void
apply_gain_f32(float *restrict samples,
               ma_uint64 total_samples,
               float gain)
{
        for (ma_uint64 i = 0; i < total_samples; i++) {
                samples[i] *= gain;
        }
}

void reset_ring_buffer(sound_system_t *sound)
{
        bool resume = (sound->state == SOUND_STATE_PLAYING);
        stop_playback();

        ma_pcm_rb_reset(&pcm_rb);
        sound->total_frames = atomic_load(&sound->track_frames_sent);

        if (resume)
                sound_system_play(sound);
}

void set_switch_decoder(bool value)
{
        atomic_store(&sound_s->request_switch_decoder, value);
}

static float song_gain(SongData *song)
{
        double gain_db = 0.0;
        if (compute_replay_gain(song, &gain_db)) {
                float g = (float)db_to_linear(gain_db);

                if (g < 0.0001f)
                        g = 0.0001f;
                if (g > 10.0f)
                        g = 10.0f;

                return g;
        }
        return 1.0f;
}

void switch_metadata(sound_system_t *sound)
{
        atomic_store_explicit(&sound_s->clock_reset_done, true, memory_order_relaxed);

        set_skip_to_next(false);

        if (atomic_load(&sound->request_pause) && !pb_is_paused()) {
                pause_playback();
                atomic_store(&sound->request_pause, false);
                atomic_store(&sound->drain_callbacks_remaining, 0);
        }

        bool using_slot_A = atomic_load(&sound->using_song_slot_A); // fetch

        using_slot_A = !using_slot_A; // invert

        atomic_store(&sound->using_song_slot_A, using_slot_A); // store

        long long fade_boundary = atomic_load_explicit(&sound->fade_boundary, memory_order_acquire);

        if (fade_boundary < 0) // if there's no fade going on we want to switch decoder after this
                set_switch_decoder(true);

        atomic_store_explicit(&sound->fade_boundary, -1, memory_order_release);
        atomic_store_explicit(&sound_s->clock_reset_ms, sound_s->fade_enter_song_ms, memory_order_relaxed);

        set_seek_elapsed(0.0);
        set_metadata_switch_reached(true);
}

void switch_current_decoder(sound_system_t *sound)
{
        PlaybackState *ps = get_playback_state();

        while (pthread_mutex_trylock(&ps->switch_mutex) != 0) {
                if (!atomic_load(&sound->decode_thread_running))
                        return; // shutting down. bail.
                usleep(1000);
        }

        atomic_store(&sound->drain_callbacks_remaining, 0);

        lastCursor = 0;

        // What we have already read from the next song in cross fade, becomes the current song frame
        sound->current_frame = sound->fade_current_frame;

        sound->fade_enter_frame = 0;
        sound->fade_current_frame = 0;
        sound->total_song_frames = 0;
        sound->fade_frames = (sound->always_fade_ms * sound->sample_rate) / 1000;

        set_switch_decoder(false);

        LoaderData *loader = get_loader_data();
        loader->dirty = true;

        switch_decoder_index();

        sound->gain_linear = song_gain(sound_get_current_song_data());
        set_EOF_reached(true);

        long long fade_boundary = atomic_load_explicit(&sound->fade_boundary, memory_order_acquire);
        bool fade_boundary_reached = atomic_load_explicit(&sound->fade_boundary_reached, memory_order_acquire);

        if (fade_boundary < 0) {
                atomic_store_explicit(&sound->clock_reset_ms, sound->fade_enter_song_ms, memory_order_release);
        }

        if (fade_boundary < 0 || fade_boundary_reached) {
                atomic_store_explicit(&sound_s->clock_reset_done, false, memory_order_relaxed);
        }

        pthread_mutex_unlock(&ps->switch_mutex);
}

#if defined(__linux__) && !defined(__ANDROID__) && defined(USE_DBUS)

#include <errno.h>
#include <gio/gio.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

#define RTKIT_CALL_TIMEOUT_MS 2000
#define RTKIT_RTTIME_USEC_DEFAULT 200000

static gint64 rtkit_rttime_usec_max(GDBusConnection *bus)
{
        GVariant *reply = g_dbus_connection_call_sync(
            bus,
            "org.freedesktop.RealtimeKit1",
            "/org/freedesktop/RealtimeKit1",
            "org.freedesktop.DBus.Properties",
            "Get",
            g_variant_new("(ss)", "org.freedesktop.RealtimeKit1",
                          "RTTimeUSecMax"),
            NULL,
            G_DBUS_CALL_FLAGS_NONE,
            RTKIT_CALL_TIMEOUT_MS,
            NULL,
            NULL);

        if (reply == NULL)
                return RTKIT_RTTIME_USEC_DEFAULT;

        gint64 usec = RTKIT_RTTIME_USEC_DEFAULT;
        GVariant *value = NULL;

        g_variant_get(reply, "(v)", &value);

        if (value != NULL) {
                if (g_variant_is_of_type(value, G_VARIANT_TYPE_INT64))
                        usec = g_variant_get_int64(value);
                g_variant_unref(value);
        }

        g_variant_unref(reply);

        return usec > 0 ? usec : RTKIT_RTTIME_USEC_DEFAULT;
}

// RTKit refuses to grant realtime unless our RLIMIT_RTTIME hard limit is finite
// and no larger than the RTTimeUSecMax it advertises. Lowering our own limit
// needs no privileges, so there is nothing for the user to configure.

static bool lower_rttime_limit_for_rtkit(GDBusConnection *bus)
{
        struct rlimit limit;

        if (getrlimit(RLIMIT_RTTIME, &limit) != 0)
                return false;

        rlim_t allowed = (rlim_t)rtkit_rttime_usec_max(bus);

        if (limit.rlim_max != RLIM_INFINITY && limit.rlim_max <= allowed)
                return true;

        limit.rlim_max = allowed;

        if (limit.rlim_cur == RLIM_INFINITY || limit.rlim_cur > allowed)
                limit.rlim_cur = allowed;

        if (setrlimit(RLIMIT_RTTIME, &limit) != 0) {
                k_log("RTKit: could not lower RLIMIT_RTTIME: %s",
                      strerror(errno));
                return false;
        }

        return true;
}

static bool set_decode_thread_priority_rtkit(void)
{
        pid_t tid = (pid_t)syscall(SYS_gettid);

        GError *error = NULL;
        GDBusConnection *bus =
            g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, &error);

        if (bus == NULL) {
                k_log("RTKit: failed to connect to system bus: %s",
                      error ? error->message : "unknown error");
                g_clear_error(&error);
                return false;
        }

        lower_rttime_limit_for_rtkit(bus);

        /* First try realtime scheduling. */
        GVariant *result = g_dbus_connection_call_sync(
            bus,
            "org.freedesktop.RealtimeKit1",
            "/org/freedesktop/RealtimeKit1",
            "org.freedesktop.RealtimeKit1",
            "MakeThreadRealtime",
            g_variant_new("(tu)", (guint64)tid, (guint32)1),
            NULL,
            G_DBUS_CALL_FLAGS_NONE,
            RTKIT_CALL_TIMEOUT_MS,
            NULL,
            &error);

        if (result != NULL) {
                g_variant_unref(result);
                g_object_unref(bus);

                k_log("RTKit: MakeThreadRealtime succeeded for TID %d", tid);
                return true;
        }

        k_log("RTKit: MakeThreadRealtime failed: %s",
              error ? error->message : "unknown error");
        g_clear_error(&error);

        /* Realtime wasn't available, so try nice -5 through RTKit. */
        gint32 nice_level = -5;

        result = g_dbus_connection_call_sync(
            bus,
            "org.freedesktop.RealtimeKit1",
            "/org/freedesktop/RealtimeKit1",
            "org.freedesktop.RealtimeKit1",
            "MakeThreadHighPriority",
            g_variant_new("(ti)", (guint64)tid, nice_level),
            NULL,
            G_DBUS_CALL_FLAGS_NONE,
            RTKIT_CALL_TIMEOUT_MS,
            NULL,
            &error);

        g_object_unref(bus);

        if (result != NULL) {
                g_variant_unref(result);

                k_log("RTKit: MakeThreadHighPriority succeeded for TID %d",
                      tid);
                return true;
        }

        k_log("RTKit: MakeThreadHighPriority failed: %s",
              error ? error->message : "unknown error");
        g_clear_error(&error);

        return false;
}

#endif

void set_decode_thread_priority(pthread_t thread)
{
        // Android defines __linux__, so it has to be handled before the generic
        // Linux branch or it never gets its own priority.
#if defined(__ANDROID__)
        (void)thread;
        setpriority(PRIO_PROCESS, 0, -8);
#elif defined(__linux__)

        struct sched_param param = {.sched_priority = 1};
        int ret = pthread_setschedparam(thread, SCHED_RR, &param);

        if (ret != 0) {

                // Direct SCHED_RR may fail because the process doesn't have CAP_SYS_NICE or an appropriate RLIMIT_RTPRIO.

#if defined(USE_DBUS)
                // Ask RTKit to grant realtime priority to this thread.
                // If that isn't available, fall back to nice(-5).

                if (!set_decode_thread_priority_rtkit()) {
                        setpriority(PRIO_PROCESS, 0, -5);
                        k_log("decode_loop: thread priority, nice -5 used");
                } else {
                        k_log("decode_loop: thread priority, rtkit used");
                }
#else
                setpriority(PRIO_PROCESS, 0, -5);
                k_log("decode_loop: thread priority, nice -5 used");
#endif
        } else {
                k_log("decode_loop: thread priority, SCHED_RR used directly");
        }

#elif defined(__FreeBSD__)

        struct sched_param param = {.sched_priority = 1};
        int ret = pthread_setschedparam(thread, SCHED_RR, &param);

        if (ret != 0) {
                setpriority(PRIO_PROCESS, 0, -5);
        }
#elif defined(__APPLE__)
        (void)thread;
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#elif defined(_WIN32)

#include <windows.h>

        (void)thread;

        HANDLE hThread = GetCurrentThread();

        // Similar to "above normal" / responsive decoding thread
        if (!SetThreadPriority(hThread, THREAD_PRIORITY_ABOVE_NORMAL)) {
                // fallback: try normal priority
                SetThreadPriority(hThread, THREAD_PRIORITY_NORMAL);
        }
#endif
}

void drain_audio_and_pause(sound_system_t *sound)
{
        atomic_store(&sound->drain_callbacks_remaining, 10);

        // Prevent decoding while draining
        while (atomic_load(&sound->drain_callbacks_remaining) > 0 && atomic_load(&sound->decode_thread_running)) {
                struct timespec ts = {0, 10000000}; // 10ms
                nanosleep(&ts, NULL);

                // Break out if someone unpaused
                if (!atomic_load(&sound->request_pause)) {
                        // Tell callback to stop draining
                        atomic_store(&sound_s->drain_callbacks_remaining, 0);
                        break;
                }
        }

        // If we still are supposed to pause
        if (atomic_load(&sound->request_pause)) {

                // Pause
                pause_playback();

                // Clear the flag
                atomic_store(&sound->request_pause, false);
        }
}

void perform_crossfade(sound_system_t *sound, void *decoder, void *next_decoder, float *current_buf, float *next_buf, float *out_buf, ma_uint32 frames_to_decode, ma_uint64 *frames_to_read)
{
        if (!sound->fade_seek_performed) {

                clear_decoder_chain(); // Prevents a read at the end of decoder from spilling
                                       // over into the next decoder and resetting the position

                atomic_store(&sound->clock_reset_done, false);
                atomic_store_explicit(&sound_s->fade_boundary, -1, memory_order_release);

                if (sound->fade_enter_song_ms > 0) {

                        sound->fade_enter_frame =
                            ((ma_uint64)sound->fade_enter_song_ms *
                             sound->sample_rate) /
                            1000;

                        ma_data_source_seek_to_pcm_frame(
                            next_decoder,
                            sound->fade_enter_frame);
                }

                sound->fade_current_frame = 0;
                sound->fade_seek_performed = true;
                atomic_store_explicit(&sound_s->fade_boundary, sound->total_frames, memory_order_release);
        }

        ma_uint64 current_read = 0;
        ma_uint64 next_read = 0;

        ma_data_source_read_pcm_frames(
            decoder,
            current_buf,
            (ma_uint64)frames_to_decode,
            &current_read);

        ma_data_source_read_pcm_frames(
            next_decoder,
            next_buf,
            current_read,
            &next_read);

        ma_uint64 frames_read =
            current_read < next_read
                ? current_read
                : next_read;

        if (frames_read > 0) {

                float *mixed = out_buf;

                for (ma_uint64 i = 0; i < frames_read; i++) {

                        float t = (float)(sound->fade_current_frame + i) /
                                  (float)sound->fade_total_frames;

                        t = powf(t, 0.7f);

                        if (t > 1.0f)
                                t = 1.0f;

                        // Equal-power fade
                        float fadeOut = cosf(t * MA_PI * 0.5f);
                        float fadeIn = sinf(t * MA_PI * 0.5f);

                        for (ma_uint32 ch = 0;
                             ch < sound->channels;
                             ch++) {

                                ma_uint64 idx =
                                    i * sound->channels + ch;

                                mixed[idx] =
                                    current_buf[idx] * fadeOut +
                                    next_buf[idx] * fadeIn;
                        }
                }

                *frames_to_read = frames_read;

                sound->current_frame += frames_read;
                sound->fade_current_frame += frames_read;
                sound->total_frames += frames_read;
        }
}

void write_to_ring_buffer(sound_system_t *sound, ma_uint64 frames_to_read, float *out_buf)
{
        ma_uint32 framesRemaining = (ma_uint32)frames_to_read;
        ma_uint32 framesWritten = 0;

        Model *model = get_model();

        if (model->state.settings.verbose_mode && atomic_load(&sound->first_song_log))
                k_log("write_to_ring_buffer() entered");

        while (framesRemaining > 0 && atomic_load(&sound->decode_thread_running)) {

                ma_uint32 framesToWrite = framesRemaining;
                void *pWriteBuffer = NULL;
                ma_result wr = ma_pcm_rb_acquire_write(&pcm_rb, &framesToWrite, &pWriteBuffer);

                if (wr != MA_SUCCESS || framesToWrite == 0 || pWriteBuffer == NULL)
                        break;

                MA_COPY_MEMORY(
                    pWriteBuffer,
                    (float *)out_buf + framesWritten * sound->channels,
                    framesToWrite * sound->channels * sizeof(float));

                ma_pcm_rb_commit_write(&pcm_rb, framesToWrite);

                framesWritten += framesToWrite;
                framesRemaining -= framesToWrite;

                if (!atomic_load(&sound->buffer_ready))
                        atomic_store(&sound->buffer_ready, 1);
        }

        if (model->state.settings.verbose_mode)
                k_log("write_to_ring_buffer() done");
}

static inline void *aligned64_alloc(size_t size)
{
#if defined(_WIN32)
        return _aligned_malloc(size, 64);
#else
        void *ptr = NULL;
        if (posix_memalign(&ptr, 64, size) != 0)
                return NULL;
        return ptr;
#endif
}

static inline void aligned64_free(void *ptr)
{
#if defined(_WIN32)
        _aligned_free(ptr);
#else
        free(ptr);
#endif
}

bool memalign_buffers(float **current_buf, float **next_buf, float **mixed_buf, int buf_size)
{
        *current_buf = aligned64_alloc(buf_size);
        if (!*current_buf)
                return false;

        *next_buf = aligned64_alloc(buf_size);
        if (!*next_buf) {
                aligned64_free(*current_buf);
                return false;
        }

        *mixed_buf = aligned64_alloc(buf_size);
        if (!*mixed_buf) {
                aligned64_free(*next_buf);
                aligned64_free(*current_buf);
                return false;
        }

        return true;
}

// Main decoding loop, produces data to the miniaudio ringbuffer
void *decode_loop(void *arg)
{
        sound_system_t *sound = (sound_system_t *)arg;

        size_t buf_size = sound->chunk_frames * sound->channels * sizeof(float);
        float *mixed_buf = NULL;

        // cross-fade buffers
        float *current_buf = NULL;
        float *next_buf = NULL;

        if (!memalign_buffers(&current_buf, &next_buf, &mixed_buf, buf_size)) {
                atomic_store(&sound->decode_thread_running, false);
                return NULL;
        }

        ma_uint64 read_ahead = 0;
        bool unpaused = false;
        lastCursor = 0;
        set_decode_thread_priority(pthread_self());

        void *decoder = NULL;

        sound->fade_frames = (sound->always_fade_ms * sound->sample_rate) / 1000;
        sound->fade_current_frame = 0;
        sound->fade_enter_song_ms = 0;
        atomic_store_explicit(&sound->fade_boundary, -1, memory_order_release);
        atomic_store_explicit(&sound->clock_reset_ms, 0, memory_order_relaxed);

        while (atomic_load(&sound->decode_thread_running)) {

                // Handle pending switch
                if (atomic_load_explicit(&sound->request_switch_metadata, memory_order_acquire)) {
                        atomic_store_explicit(&sound->request_switch_metadata, false, memory_order_release);
                        atomic_store_explicit(&sound->decode_finished, false, memory_order_release);

                        // Don't activate the other slot at playlist end.
                        if (atomic_load(&sound->last_track)) {
                                set_skip_to_next(false);
                                set_metadata_switch_reached(true);
                                break;
                        }

                        switch_metadata(sound);
                }

                // Handle file switch
                if (atomic_load_explicit(&sound->request_switch_decoder, memory_order_acquire)) {
                        atomic_store_explicit(&sound->decode_finished, false, memory_order_release);

                        if (!pb_is_paused()) {

                                switch_current_decoder(sound);
                                if (read_ahead > 0) {
                                        sound->current_frame = read_ahead;
                                        read_ahead = 0;
                                }
                                continue;
                        }
                }

                // Decoder type switch reached
                if (get_current_decoder_type() != get_current_decoder_decoder_type() ||
                    is_decoder_type_switch_reached()) {
                        break;
                }

                ma_uint32 writable = 0;

                while (atomic_load(&sound->decode_thread_running)) {

                        atomic_thread_fence(memory_order_seq_cst);
                        writable = ma_pcm_rb_available_write(&pcm_rb);

                        if (writable > 0) {
                                break;
                        }

                        atomic_store(&sound->buffer_ready, 1);

                        struct timespec ts = {0, 1000000}; // 1ms
                        nanosleep(&ts, NULL);
                }

                if (atomic_load(&sound->request_pause)) {

                        if (!atomic_load_explicit(&sound->request_switch_decoder, memory_order_acquire)) {
                                drain_audio_and_pause(sound);
                                continue;
                        } else {
                                pause_playback();
                        }
                }

                // Handle pause
                unpaused = false;
                while (atomic_load(&sound->decode_thread_running)) {

                        if (pb_is_paused()) {
                                c_sleep(10);
                                unpaused = true;

                                if (is_seek_requested()) {
                                        void *paused_decoder = get_current_decoder();
                                        if (paused_decoder != NULL)
                                                perform_seek_if_requested(sound, paused_decoder);
                                        break;
                                }
                        } else {
                                break;
                        }
                }

                if (unpaused)
                        continue;

                if (writable > 0) {
                        atomic_store(&sound->buffer_ready, 1);
                }

                ma_uint32 frames_to_decode = (writable > sound->chunk_frames) ? sound->chunk_frames : writable;

                const CodecOps *ops = get_codec_ops(get_current_decoder_decoder_type());

                decoder = get_current_decoder();
                if (!decoder || !atomic_load(&sound->decode_thread_running)) {
                        c_sleep(4);
                        continue;
                }

                if (perform_seek_if_requested(sound, decoder)) {
                        read_ahead = 0;
                        continue;
                }

                ma_result result = MA_SUCCESS;
                ma_uint64 frames_to_read = 0;
                LoaderData *loader = get_loader_data();
                void *next_decoder = get_other_decoder();

                if (sound->total_song_frames == 0) {
                        ma_data_source_get_length_in_pcm_frames(decoder, &sound->total_song_frames);
#ifdef DEBUG
                        k_log("Frame count: %" PRIu64, sound->total_song_frames);
#endif
                }

                ma_uint64 frames_remaining = sound->total_song_frames - sound->current_frame;

                if (sound->always_fade && !sound->fade_requested && frames_remaining > 0 &&
                    frames_remaining <= sound->fade_frames && next_decoder && !loader->dirty) {
                        sound->fade_frames -= (long long)(sound->fade_frames - frames_remaining);

                        if (frames_remaining > 100) {
                                if (request_crossfade(sound->always_fade_ms, 0))
                                        sound->fade_frames = frames_remaining;
                        }
                }

                // Handle crossfade
                if (sound->fade_requested && !loader->loadingFirstDecoder && next_decoder && !loader->dirty) {

                        perform_crossfade(sound, decoder, next_decoder, current_buf, next_buf, mixed_buf, frames_to_decode, &frames_to_read);

                } else {
                        bool finished = atomic_load_explicit(&sound->decode_finished, memory_order_relaxed);

                        if (finished) {
                                pthread_mutex_lock(&sound->decoder_mutex);

                                struct timespec ts;
                                clock_gettime(CLOCK_REALTIME, &ts);
                                ts.tv_sec += 10;

                                while (atomic_load_explicit(&sound->decode_finished, memory_order_acquire) &&
                                       atomic_load_explicit(&sound->decode_thread_running, memory_order_acquire) &&
                                       !atomic_load_explicit(&sound->request_switch_metadata, memory_order_acquire)) {

                                        int rc = pthread_cond_timedwait(&sound->decoder_cond,
                                                                        &sound->decoder_mutex,
                                                                        &ts);

                                        if (rc == ETIMEDOUT) {
                                                k_log("Decoder thread timed out waiting for condition.");
                                                atomic_store_explicit(&sound->decode_thread_running,
                                                                      false,
                                                                      memory_order_release);

#ifdef DEBUG
                                                uint64_t played = atomic_load_explicit(&sound_s->track_frames_sent, memory_order_relaxed);
                                                uint64_t boundary = atomic_load_explicit(&sound_s->track_end_frame, memory_order_relaxed);
                                                k_log("Played: %" PRIu64 "Boundary: %" PRIu64, played, boundary);
#endif
                                                break;
                                        }
                                }

                                pthread_mutex_unlock(&sound->decoder_mutex);

                                continue;
                        } else {
                                result = ma_data_source_read_pcm_frames(decoder,
                                                                        mixed_buf,
                                                                        frames_to_decode,
                                                                        &frames_to_read);

                                sound->current_frame += frames_to_read;
                                sound->total_frames += frames_to_read;
                        }
                }

                // Miniaudio can fill from a chained track. 
                // The cursor counts frames already decoded beyond the boundary.
                ma_uint64 next_frames = 0;
                if (next_decoder && ma_data_source_get_current(decoder) == next_decoder) {
                        long long position = 0;
                        if (ops->get_cursor(next_decoder, &position) == MA_SUCCESS &&
                            position >= 0 && (ma_uint64)position <= read_ahead + frames_to_read) {
                                read_ahead = (ma_uint64)position;
                                next_frames = read_ahead < frames_to_read ? read_ahead : frames_to_read;
                        }
                }

                // Apply gain before queuing, so gain is applied correctly on the chained track
                ma_uint64 current_samples = (frames_to_read - next_frames) * sound->channels;
                if (sound->gain_linear != 1.0f)
                        apply_gain_f32(mixed_buf, current_samples, sound->gain_linear);
                if (next_frames > 0) {
                        SongData *next = atomic_load(&sound->using_song_slot_A) ? sound->songdataB : sound->songdataA;
                        float gain = song_gain(next);
                        if (gain != 1.0f)
                                apply_gain_f32(mixed_buf + current_samples, next_frames * sound->channels, gain);
                }

                long long cursor = 0;
                ops->get_cursor(decoder, &cursor);

                // Handle end-of-track switching
                if (!atomic_load(&sound->request_switch_metadata) &&
                    !atomic_load(&sound->decode_finished) &&

                    should_switch(frames_to_read, result, (ma_uint64)cursor)) {

                        if (cursor != lastCursor) { // mid-song switch, clear buffer
                                atomic_store(&sound->request_switch_metadata, true);
                                atomic_store_explicit(&sound->fade_boundary, -1, memory_order_release);
                                atomic_store_explicit(&sound->clock_reset_ms, 0, memory_order_relaxed);
                                sound->fade_requested = false;
                                sound->fade_current_frame = 0;
                                sound->fade_enter_song_ms = 1;
                                sound->fade_requested = false;
                                sound->fade_seek_performed = false;

                                read_ahead = 0;
                                reset_ring_buffer(sound);
                                continue;

                        } else { // end song, but play the remaining buffer

                                if (frames_to_read > 0)
                                        write_to_ring_buffer(sound, frames_to_read, mixed_buf);

                                // Use the producer's frame count. Sampling the consumer
                                // counter and ring occupancy separately races with reads.
                                atomic_store_explicit(&sound->track_end_frame, sound->total_frames - read_ahead, memory_order_release);
                                atomic_store_explicit(&sound->decode_finished, true, memory_order_release);
                                atomic_store_explicit(&sound->fade_boundary, -1, memory_order_release);
                                atomic_store_explicit(&sound->clock_reset_ms, 0, memory_order_relaxed);

                                continue;
                        }
                }

                lastCursor = cursor;

                // Write decoded frames to ring buffer
                if (frames_to_read > 0) {

                        write_to_ring_buffer(sound, frames_to_read, mixed_buf);
                }

                if (sound->fade_requested && (sound->fade_current_frame >=
                                                  sound->fade_frames ||
                                              frames_to_read == 0)) {

                        sound->fade_requested = false;
                        sound->fade_seek_performed = false;

                        set_switch_decoder(true);
                }
        }

        aligned64_free(mixed_buf);
        aligned64_free(current_buf);
        aligned64_free(next_buf);

        pthread_mutex_lock(&sound_s->decoder_mutex);
        atomic_store(&sound->decode_thread_running, false);
        pthread_cond_signal(&sound_s->decoder_cond);
        pthread_mutex_unlock(&sound_s->decoder_mutex);

        atomic_store(&sound->decode_thread_running, false);
        atomic_store(&sound->drain_callbacks_remaining, 0);
        atomic_store(&sound->request_pause, false);

        return NULL;
}

// Audio callback, consumes data from the miniaudio ringbuffer, and feeds the output device
void on_audio_frames(ma_device *device, void *pOutput, const void *input, ma_uint32 frameCount)
{
        (void)device;
        (void)input;

        // Prefill / early callbacks: output silence, don't consume the ring buffer
        if (ma_device_get_state(device) != ma_device_state_started) {
                memset(pOutput, 0, frameCount * sound_s->channels * sizeof(float));
                return;
        }
        atomic_store_explicit(&sound_s->streaming_confirmed, true, memory_order_release);

        Model *model = get_model();

        if (model->state.settings.verbose_mode && atomic_load(&sound_s->first_song_log))
                k_log("on_audio_frames() entered");

        if (!atomic_load(&sound_s->buffer_ready)) {
                memset(pOutput, 0, frameCount * sound_s->channels * sizeof(float));
                return;
        }

        // Handle audio drainage
        int remaining = atomic_load(&sound_s->drain_callbacks_remaining);
        if (remaining > 0) {
                memset(pOutput, 0, frameCount * sound_s->channels * sizeof(float));
                remaining--;
                atomic_store(&sound_s->drain_callbacks_remaining, remaining);
                return;
        }

        if (!sound_s->audio_thread_priority_set) {
                set_decode_thread_priority(pthread_self());
                sound_s->audio_thread_priority_set = MA_TRUE;
        }

        const ma_uint32 frameSize = sound_s->channels * sizeof(float);
        ma_uint32 framesRemaining = frameCount;
        ma_uint32 totalFramesRead = 0;
        uint8_t *writePtr = (uint8_t *)pOutput;
        bool boundary_handled = false;

        while (framesRemaining > 0) {

                ma_uint32 framesToRead = framesRemaining;
                void *pReadBuffer = NULL;

                ma_result result = ma_pcm_rb_acquire_read(&pcm_rb, &framesToRead, &pReadBuffer);

                if (result != MA_SUCCESS || framesToRead == 0 || pReadBuffer == NULL) {

                        memset((uint8_t *)pOutput + totalFramesRead * frameSize,
                               0,
                               framesRemaining * frameSize);

                        totalFramesRead += framesRemaining;
                        break;
                }

                // Determine how many frames to copy this iteration
                ma_uint32 framesToCopy = framesToRead;

                // Load current played and boundary
                uint64_t played = atomic_load_explicit(&sound_s->track_frames_sent, memory_order_relaxed);
                bool finished = atomic_load_explicit(&sound_s->decode_finished, memory_order_acquire);
                uint64_t boundary = atomic_load_explicit(&sound_s->track_end_frame, memory_order_relaxed);

                atomic_load_explicit(&sound_s->fade_boundary, memory_order_acquire);
                atomic_load_explicit(&sound_s->clock_reset_done, memory_order_acquire);
                if (sound_s->fade_boundary >= 0 &&
                    sound_s->fade_boundary <= (long long)played + framesToCopy &&
                    !sound_s->clock_reset_done) {

                        pthread_mutex_lock(&sound_s->decoder_mutex);

                        atomic_store_explicit(&sound_s->fade_boundary_reached, true, memory_order_relaxed);
                        atomic_store_explicit(&sound_s->request_switch_metadata, true, memory_order_relaxed);

                        pthread_cond_signal(&sound_s->decoder_cond);
                        pthread_mutex_unlock(&sound_s->decoder_mutex);
                }

                if (!boundary_handled && finished && played + framesToCopy >= boundary) {

                        pthread_mutex_lock(&sound_s->decoder_mutex);

                        // Only copy up to the track boundary
                        if (boundary > played)
                                framesToCopy = (ma_uint32)(boundary - played);
                        // The callback may run again before the decoder wakes.
                        atomic_store(&sound_s->track_end_frame, INT64_MAX);
                        atomic_store_explicit(&sound_s->request_switch_metadata, true, memory_order_relaxed);
                        boundary_handled = true;

                        pthread_cond_signal(&sound_s->decoder_cond);
                        pthread_mutex_unlock(&sound_s->decoder_mutex);
                }

                // Copy frames
                size_t bytesToCopy = framesToCopy * frameSize;
                MA_COPY_MEMORY(writePtr, pReadBuffer, bytesToCopy);

                if (model->state.settings.verbose_mode && atomic_load(&sound_s->first_song_log))
                        k_log("on_audio_frames() committing read to ringbuffer");

                ma_pcm_rb_commit_read(&pcm_rb, framesToCopy);

                if (model->state.settings.verbose_mode && atomic_load(&sound_s->first_song_log))
                        k_log("on_audio_frames() committed read to ringbuffer");

                writePtr += bytesToCopy;
                totalFramesRead += framesToCopy;
                framesRemaining -= framesToCopy;

                atomic_fetch_add_explicit(&sound_s->track_frames_sent, framesToCopy, memory_order_relaxed);
        }

        if (model->state.settings.verbose_mode && atomic_load(&sound_s->first_song_log))
                k_log("on_audio_frames() pushing to visualizer");

        visualizer_ringbuffer_push(pOutput, frameCount, sound_s->channels);

        if (model->state.settings.verbose_mode && atomic_load(&sound_s->first_song_log)) {
                k_log("on_audio_frames() pushed to visualizer");
                atomic_store(&sound_s->first_song_log, false);
        }
}

static bool wait_for_streaming(int timeout_ms)
{
        struct timespec ts = {0, 1000000}; // 1 ms
        for (int i = 0; i < timeout_ms; i++) {
                if (atomic_load_explicit(&sound_s->streaming_confirmed, memory_order_acquire))
                        return true;
                nanosleep(&ts, NULL);
        }
        return false;
}

static ma_result start_device_verified(ma_device *dev)
{
        for (int attempt = 0; attempt < 10; attempt++) {
                atomic_store(&sound_s->streaming_confirmed, false);

                ma_result res = ma_device_start(dev);
                if (res != MA_SUCCESS)
                        return res;

                if (wait_for_streaming(200))
                        return MA_SUCCESS;

                k_log("Audio stalled after start, retry %d", attempt + 1);
                ma_device_stop(dev);
        }
        return MA_ERROR;
}

sound_result_t handle_codec(
    const char *file_path,
    CodecOps ops,
    sound_system_t *sound,
    ma_context *context)
{
        sound_result_t result = SOUND_OK;

        ma_uint32 sample_rate, channels, nSampleRate, nChannels;
        ma_format format, nFormat;
        ma_channel channel_map[MA_MAX_CHANNELS], nChannelMap[MA_MAX_CHANNELS];
        enum decoder_type_t current_implementation = get_current_decoder_type();

#ifdef USE_FAAD
        int avg_bit_rate = 0;
        k_m4adec_filetype file_type = 0;

        if (ops.decoder_type == M4A) {
                get_m4a_file_info_full(file_path, &format, &channels, &sample_rate, channel_map, &avg_bit_rate, &file_type);
                sound_s->avg_bit_rate = avg_bit_rate;
        } else {
                ops.get_file_info(file_path, &format, &channels, &sample_rate, channel_map);
        }
#else
        ops.get_file_info(file_path, &format, &channels, &sample_rate, channel_map);
#endif

        format = ma_format_f32; // Hardcoded, float is used throughout

        void *decoder = get_current_decoder();
        if (decoder != NULL && ops.get_decoder_format)
                ops.get_decoder_format(decoder, &nFormat, &nChannels, &nSampleRate,
                                       nChannelMap, MA_MAX_CHANNELS);

        // sameFormat computation
        bool sameFormat = false;
        if (ops.supportsGapless && decoder != NULL) {
                sameFormat = (ops.decoder_type == get_current_decoder_decoder_type() && format == nFormat && channels == nChannels &&
                              sample_rate == nSampleRate);
#ifdef USE_FAAD
                if (ops.decoder_type == M4A && decoder != NULL) {
                        sameFormat = sameFormat &&
                                     (((ma_m4a *)decoder)->file_type == file_type) &&
                                     (((ma_m4a *)decoder)->file_type != k_rawAAC);
                }
#endif
        }

        if (repeat_state == SOUND_STATE_REPEAT ||
            !(sameFormat && current_implementation == ops.decoder_type)) {
                set_decoder_type_switch_reached(true);

                set_current_decoder_type(ops.decoder_type);

                cleanup_playback_device();

                LoaderData *loader = get_loader_data();

                pthread_mutex_lock(&loader->mutex);
                reset_decoders();
                pthread_mutex_unlock(&loader->mutex);

                reset_audio_buffer();

                sound->sample_rate = sample_rate;

                result = create_audio_device(
                    NULL,
                    sound,
                    get_device(),
                    context,
                    get_current_decoder,
                    on_audio_frames);

                if (result < 0) {
                        set_current_decoder_type(NONE);
                        set_decoder_type_switch_reached(false);
                        set_EOF_reached(true);
                        return result;
                }

                set_decoder_type_switch_reached(false);

                atomic_store(&sound_s->decode_thread_running, true);

                reset_clock();

                pthread_create(&sound_s->decode_thread,
                               NULL,
                               decode_loop,
                               sound_s);

                ma_result res = start_device_verified(get_device());

                if (res != MA_SUCCESS) {
                        k_log("Failed to start miniaudio device.");
                        return -1;
                }
        }

        return result;
}

static int init_audio_data_from_codec_decoder(const CodecOps *ops, void *decoder, sound_system_t *sound)
{
        if (!ops || !decoder || !sound_s)
                return -1;

        ma_channel channel_map[MA_MAX_CHANNELS];

        switch (ops->decoder_type) {
        case BUILTIN: {
                ma_decoder *d = (ma_decoder *)decoder;
                sound->format = ma_format_f32;
                sound->channels = d->outputChannels;
                sound->sample_rate = d->outputSampleRate;
                break;
        }

        case OPUS: {
                ma_libopus *d = (ma_libopus *)decoder;
                ma_libopus_ds_get_data_format(d, &sound->format, &sound->channels,
                                              &sound->sample_rate, channel_map, MA_MAX_CHANNELS);

                ((ma_data_source_base *)d)->pCurrent = d;
                d->pReadSeekTellUserData = sound;
                break;
        }

        case VORBIS: {
                ma_libvorbis *d = (ma_libvorbis *)decoder;
                ma_libvorbis_ds_get_data_format(d, &sound->format, &sound->channels,
                                                &sound->sample_rate, channel_map, MA_MAX_CHANNELS);

                ((ma_data_source_base *)d)->pCurrent = d;
                d->pReadSeekTellUserData = sound;
                break;
        }

        case WEBM: {
                ma_webm *d = (ma_webm *)decoder;
                ma_webm_ds_get_data_format(d, &sound->format, &sound->channels,
                                           &sound->sample_rate, channel_map, MA_MAX_CHANNELS);

                ((ma_data_source_base *)d)->pCurrent = d;
                d->pReadSeekTellUserData = sound;
                break;
        }

#ifdef USE_FAAD
        case M4A: {
                ma_m4a *d = (ma_m4a *)decoder;
                m4a_decoder_ds_get_data_format(d, &sound->format, &sound->channels,
                                               &sound->sample_rate, channel_map, MA_MAX_CHANNELS);

                ((ma_data_source_base *)d)->pCurrent = d;
                d->pReadSeekTellUserData = sound;
                break;
        }
#endif

        default:
                return -1;
        }

        sound->format = ma_format_f32; // hard-coded. float is used throughout

        return 0;
}

int init_first_datasource(sound_system_t *sound)
{
        if (!sound)
                return MA_ERROR;

        SongData *song_data = (sound->using_song_slot_A) ? sound->songdataA : sound->songdataB;

        if (!song_data)
                return MA_ERROR;

        const char *file_path = song_data->file_path;
        if (!file_path)
                return MA_ERROR;

        const CodecOps *ops = find_codec_ops(file_path);
        if (!ops)
                return MA_ERROR;

        int result = prepare_next_decoder(file_path, song_data, ops);
        if (result == -1)
                return -1;

        void *decoder = get_first_decoder();
        if (!decoder)
                return -1;

        result = init_audio_data_from_codec_decoder(ops, decoder, sound);
        if (result < 0)
                return -1;

        sound->current_frame = 0;
        sound->fade_current_frame = 0;
        sound->total_song_frames = 0;

        sound->audio_thread_priority_set = MA_FALSE;

        sound->gain_linear = song_gain(sound_get_current_song_data());

        return MA_SUCCESS;
}

void safe_ringbuffer_reset(ma_pcm_rb *pcm_rb)
{
        if (pcm_rb->rb.ownsBuffer) {
                ma_pcm_rb_uninit(pcm_rb);
        }
        memset(pcm_rb, 0, sizeof(*pcm_rb)); // reset the entire struct safely
}

int init_ring_buffer(sound_system_t *sound)
{
        // 3 seconds of buffer regardless of sample rate
        ma_uint32 rbFrames = sound->sample_rate * sound->ring_buffer_secs;

        atomic_store(&sound->decode_finished, false);
        atomic_store(&sound->request_switch_metadata, false);

        safe_ringbuffer_reset(&pcm_rb);

        pcm_rb.rb.pBuffer = NULL;
        pcm_rb.rb.ownsBuffer = false;

        ma_result rbResult = ma_pcm_rb_init(sound->format,
                                            sound->channels,
                                            rbFrames,
                                            NULL,
                                            NULL,
                                            &pcm_rb);
        if (rbResult != MA_SUCCESS) {
                k_log("Failed to initialize PCM ring buffer: %d\n", rbResult);
                return -1;
        }

        return 0;
}

sound_result_t create_audio_device(
    void *user_data,
    sound_system_t *sound,
    ma_device *device,
    ma_context *context,
    decoder_getter_func get_decoder,
    ma_data_callback_proc callback)
{
        ma_result result = init_first_datasource(sound_s);

        sound_s->chunk_frames = sound_s->sample_rate / 10;
        sound_s->ring_buffer_secs = 3;

        if (result != MA_SUCCESS)
                return SOUND_ERROR;

        void *decoder = get_decoder();
        if (!decoder)
                return SOUND_ERROR;

        init_ring_buffer(sound_s);

        atomic_store(&sound_sys->track_frames_sent, 0);
        sound_sys->total_frames = 0;

        sound_result_t sound_result = init_playback_device(
            context,
            sound,
            device,
            callback,
            user_data);
        set_current_volume(get_current_volume());

        sound_result = SOUND_NOTIFY_SWITCH;

        return sound_result;
}

sound_result_t sound_switch_decoder_type(char *file_path)
{
        if (sound_system_is_end_of_list_reached(sound_s)) {
                pb_set_EOF_handled();
                set_current_decoder_type(NONE);
                return 0;
        }

        if (!file_path) {
                pb_set_EOF_handled();
                return 0;
        }

        if (!valid_file_path(file_path)) {
                free(file_path);
                set_EOF_reached(true);
                return -1;
        }

        const CodecOps *ops = find_codec_ops(file_path);
        if (!ops) {
                free(file_path);
                return -1;
        }

        sound_result_t sound_result = handle_codec(file_path, *ops, sound_s, &context);

        if (sound_result < 0) {
                set_current_decoder_type(NONE);
                set_decoder_type_switch_reached(false);
                set_EOF_reached(true);
                return sound_result;
        }

        pb_set_EOF_handled();
        return sound_result;
}

bool is_context_initialized(void)
{
        return context_initialized;
}

void cleanup_audio_context(void)
{
        if (context_initialized) {
                ma_context_uninit(&context);
                context_initialized = false;
        }
}

sound_result_t sound_create_audio_device(void)
{
        cleanup_playback_device();

        if (!is_context_initialized()) {
                ma_context_init(NULL, 0, NULL, &context);
                context_initialized = true;
        }

        SongData *current_song = sound_get_current_song_data();

        if (!current_song)
                return sound_switch_decoder_type(NULL);
        else
                return sound_switch_decoder_type(current_song->file_path);
}

SongData *sound_get_current_song_data(void)
{
        return (atomic_load(&sound_s->using_song_slot_A)) ? sound_s->songdataA : sound_s->songdataB;
}

int load_decoder(SongData *song_data, bool *song_data_deleted)
{
        LoaderData *loader_data = get_loader_data();
        Model *model = get_model();

        if (model->state.settings.verbose_mode) {
                k_log("load_decoder() entered");
        }

        int result = 0;

        if (song_data != NULL) {
                *song_data_deleted = false;

                // This should only be done for the second song, as
                // switch_audio_implementation() handles the first one
                const CodecOps *ops = find_codec_ops(song_data->file_path);

                if (!ops) {
                        k_log("load_decoder: no codec ops found for file: '%s'\n", song_data->file_path);
                        result = -1;
                } else if (!loader_data->loadingFirstDecoder) {

                        result = prepare_next_decoder(song_data->file_path, song_data, ops);
                        sound_s->fade_allowed = (result != -2);
                } else {
                        result = is_decoding_possible(song_data->file_path, ops);
                }
        }
        return result;
}

void set_song_data(bool slotA, SongData *songdata)
{
        if (!sound_s)
                return;

        if (slotA)
                sound_s->songdataA = songdata;
        else
                sound_s->songdataB = songdata;
}

int assign_loaded_data(void)
{
        LoaderData *loader_data = get_loader_data();
        Model *model = get_model();

        if (model->state.settings.verbose_mode) {
                k_log("assign_loaded_data() entered");
        }

        int result = 0;

        if (loader_data->loadInSlotA) {

                set_song_data(loader_data->loadInSlotA, loader_data->songdataA);

                result = load_decoder(loader_data->songdataA,
                                      &(loader_data->songdataADeleted));
        } else {
                set_song_data(loader_data->loadInSlotA, loader_data->songdataB);

                result = load_decoder(loader_data->songdataB,
                                      &(loader_data->songdataBDeleted));
        }

        return result;
}

bool sound_is_using_slot_A()
{
        if (!sound_s)
                return true;

        return atomic_load(&sound_s->using_song_slot_A);
}

void sound_set_using_slot_A(bool value)
{
        if (!sound_s)
                return;

        atomic_store(&sound_s->using_song_slot_A, value);
}

int sound_get_bit_depth(ma_format format)
{

        if (format == ma_format_unknown)
                return -1;

        int bit_depth = 32;

        switch (format) {
        case ma_format_u8:
                bit_depth = 8;
                break;

        case ma_format_s16:
                bit_depth = 16;
                break;

        case ma_format_s24:
                bit_depth = 24;
                break;

        case ma_format_f32:
        case ma_format_s32:
                bit_depth = 32;
                break;
        default:
                break;
        }

        return bit_depth;
}

void *songdata_reader_thread(void *arg)
{
        PlaybackState *ps = (PlaybackState *)arg;
        LoaderData *loader_data = get_loader_data();

        Model *model = get_model();
        if (model->state.settings.verbose_mode) {
                k_log("song_data_reader_thread() entered");
        }

        pthread_mutex_lock(&(loader_data->mutex));

        char filepath[KEW_PATH_MAX];
        c_strcpy(filepath, loader_data->file_path, sizeof(filepath));

        SongData *songdata = exists_file(filepath) >= 0 ? load_song_data(filepath) : NULL;

        if (loader_data->replaceNextSong) {
                loader_data->loadInSlotA = !sound_is_using_slot_A();
        }

        if (loader_data->loadingFirstDecoder) {
                loader_data->loadInSlotA = true;
                sound_set_using_slot_A(true);
        }

        if (loader_data->loadInSlotA) {

                song_loader_assign_slot_A(songdata);

        } else {

                song_loader_assign_slot_B(songdata);
        }

        loader_data->dirty = false; // The loader no longer contains unused data in the slot

        int result = assign_loaded_data();

        if (result == -1)
                songdata->hasErrors = true;

        pthread_mutex_unlock(&(loader_data->mutex));

        if (songdata == NULL || songdata->hasErrors) {

                if (loader_data->loadInSlotA) {

                        song_loader_unload_song_A();

                } else {

                        song_loader_unload_song_B();
                }

                ps->songHasErrors = true;
                ps->clearingErrors = true;
                set_next_song(NULL);
        } else {
                loader_data->loadInSlotA = !loader_data->loadInSlotA;
                ps->songHasErrors = false;
                ps->clearingErrors = false;
                set_next_song(get_try_next_song());
                set_try_next_song(NULL);
        }

        ps->loadedNextSong = true;
        ps->skipping = false;
        ps->songLoading = false;

        if (model->state.settings.verbose_mode) {
                k_log("song_data_reader_thread() done");
        }

        return NULL;
}

sound_result_t sound_load_song(const char *file_path, int is_first_decoder, int replace_next_song)
{
        LoaderData *loader_data = get_loader_data();
        PlaybackState *ps = get_playback_state();
        Model *model = get_model();

        if (model->state.settings.verbose_mode)
                k_log("sound_load_song() entered");

        if (find_codec_ops(file_path) == NULL)
                return SOUND_ERROR_SONG;

        song_loader_wait();
        atomic_store(&sound_s->last_track, false);
        c_strcpy(loader_data->file_path, file_path,
                 sizeof(loader_data->file_path));

        loader_data->loadingFirstDecoder = is_first_decoder;
        loader_data->replaceNextSong = replace_next_song;

        // Preloaded track before the audio thread can flip the active slot.
        if (replace_next_song && ps->skipping && ps->skipOutOfOrder) {
                songdata_reader_thread(ps);
                return SOUND_OK;
        }

        int err = pthread_create(&loader_data->reader, NULL, songdata_reader_thread, ps);
        if (err == 0) {
                loader_data->reader_joinable = true;
        } else {
                k_log("Could not start song reader (%d), loading synchronously", err);
                songdata_reader_thread(ps);
        }

        return SOUND_OK;
}

void sound_switch_track_immediate(void)
{
        switch_metadata(sound_s);
}

void sound_shutdown(void)
{
        song_loader_wait();
        if (is_context_initialized()) {
                cleanup_playback_device();
                cleanup_audio_context();
        }

        pthread_mutex_destroy(&sound_s->decoder_mutex);
        pthread_cond_destroy(&sound_s->decoder_cond);
}

void sound_ringbuffer_cleanup(void)
{
        if (pcm_rb.rb.ownsBuffer) {
                ma_pcm_rb_uninit(&pcm_rb);
        }
        memset(&pcm_rb, 0, sizeof(pcm_rb));
}
