/**
 * @file sys_integration.c
 * @brief System-level integrations and OS interop.
 *
 * Provides hooks for platform-specific features such as
 * power management, clipboard access, or system event handling.
 */

#include "sys_integration.h"

#include "common/appstate.h"
#include "common/common.h"
#include "common/model.h"

#include "data/directorytree.h"
#include "discord_rpc.h"
#include "mpris.h"
#include <stddef.h>
#include <stdint.h>

#ifdef USE_MACOS_MEDIA
#include "macos_nowplaying.h"
#endif
#include "notifications.h"

#include "utils/file.h"
#include "utils/k_log.h"
#include "utils/term.h"
#include "utils/utils.h"

#include "gio/gio.h"
#include "math.h"
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include "smtc.h"
#include <windows.h>
#else
#include <unistd.h>
#endif

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

static GDBusConnection *connection = NULL;
static GMainContext *global_main_context = NULL;

volatile sig_atomic_t resizeFlag;

void set_g_main_context(GMainContext *val)
{
        global_main_context = val;
}

void *get_g_main_context(void)
{
        return global_main_context;
}

GDBusConnection *get_gd_bus_connection(void)
{
        return connection;
}

void set_gd_bus_connection(GDBusConnection *val)
{
        connection = val;
}

void process_d_bus_events(void)
{
#ifdef USE_MACOS_MEDIA
        macos_process_events();
#elif defined(USE_SMTC)
        smtc_process_events();
#endif

        GMainContext *ctx = get_g_main_context();

        // Process one batch of pending events
        g_main_context_iteration(ctx, FALSE);
}

void resize(UIState *uis)
{
        int timeout = 10; // ~1 second total (10 * 100ms)

        while (uis->resizeFlag && timeout-- > 0) {
                uis->resizeFlag = 0;
                c_sleep(100);
        }

        set_term_size();
}

void emit_string_property_changed(const gchar *property_name, const gchar *new_value)
{
#ifdef USE_DBUS
        if (connection == NULL)
                return;

        GVariantBuilder changed_properties_builder;
        g_variant_builder_init(&changed_properties_builder, G_VARIANT_TYPE("a{sv}"));

        GVariant *value_variant = g_variant_new_string(new_value);
        g_variant_builder_add(&changed_properties_builder, "{sv}", property_name, value_variant);

        GVariant *signal_variant =
            g_variant_new("(sa{sv}as)", "org.mpris.MediaPlayer2.Player", &changed_properties_builder, NULL);

        g_variant_ref_sink(signal_variant);

        g_dbus_connection_emit_signal(
            connection, NULL, "/org/mpris/MediaPlayer2",
            "org.freedesktop.DBus.Properties", "PropertiesChanged",
            signal_variant, NULL);

        g_variant_builder_clear(&changed_properties_builder);
        g_variant_unref(signal_variant);
#elif defined(USE_MACOS_MEDIA)
        if (strcmp(property_name, "PlaybackStatus") == 0) {
                if (strcmp(new_value, "Playing") == 0)
                        macos_set_playback_state_playing();
                else if (strcmp(new_value, "Paused") == 0)
                        macos_set_playback_state_paused();
                else if (strcmp(new_value, "Stopped") == 0)
                        macos_set_playback_state_stopped();
        }
#elif defined(USE_SMTC)
        if (strcmp(property_name, "PlaybackStatus") == 0) {
                if (strcmp(new_value, "Playing") == 0)
                        smtc_set_playback_playing();
                else if (strcmp(new_value, "Paused") == 0)
                        smtc_set_playback_paused();
                else if (strcmp(new_value, "Stopped") == 0)
                        smtc_set_playback_stopped();
        }
#else
        (void)property_name;
        (void)new_value;
#endif
}

void update_playback_position(double elapsed_seconds)
{
#ifdef USE_DBUS
        if (connection == NULL)
                return;

        if (elapsed_seconds < 0.0)
                elapsed_seconds = 0.0;

        // Max safe seconds to avoid overflow when multiplied by 1,000,000
        const double max_seconds = (double)(LLONG_MAX / G_USEC_PER_SEC);

        if (elapsed_seconds > max_seconds)
                elapsed_seconds = max_seconds;

        GVariantBuilder changedPropertiesBuilder;
        g_variant_builder_init(&changedPropertiesBuilder,
                               G_VARIANT_TYPE_DICTIONARY);
        g_variant_builder_add(
            &changedPropertiesBuilder, "{sv}", "Position",
            g_variant_new_int64(llround(elapsed_seconds * G_USEC_PER_SEC)));

        GVariant *parameters =
            g_variant_new("(sa{sv}as)", "org.mpris.MediaPlayer2.Player",
                          &changedPropertiesBuilder, NULL);

        g_dbus_connection_emit_signal(connection, NULL,
                                      "/org/mpris/MediaPlayer2",
                                      "org.freedesktop.DBus.Properties",
                                      "PropertiesChanged", parameters, NULL);
#elif defined(USE_MACOS_MEDIA)
        if (elapsed_seconds < 0.0)
                elapsed_seconds = 0.0;
        macos_update_playback_position(elapsed_seconds);
#elif defined(USE_SMTC)
        if (elapsed_seconds < 0.0)
                elapsed_seconds = 0.0;
        smtc_set_playback_position(elapsed_seconds);
#else
        (void)elapsed_seconds;
#endif
}

void emit_seeked_signal(double new_position_seconds)
{
#ifdef USE_DBUS
        if (connection == NULL)
                return;

        if (new_position_seconds < 0.0)
                new_position_seconds = 0.0;

        const double max_seconds = (double)(LLONG_MAX / G_USEC_PER_SEC);
        if (new_position_seconds > max_seconds)
                new_position_seconds = max_seconds;

        gint64 newPositionMicroseconds =
            llround(new_position_seconds * G_USEC_PER_SEC);

        GVariant *parameters = g_variant_new("(x)", newPositionMicroseconds);

        g_dbus_connection_emit_signal(
            connection, NULL, "/org/mpris/MediaPlayer2",
            "org.mpris.MediaPlayer2.Player", "Seeked", parameters, NULL);
#elif defined(USE_MACOS_MEDIA)
        macos_update_playback_position(new_position_seconds);
#elif defined(USE_SMTC)
        smtc_set_playback_position(new_position_seconds);

#else
        (void)new_position_seconds;
#endif
}

void emit_boolean_property_changed(const gchar *property_name, gboolean new_value)
{
#ifdef USE_DBUS
        if (connection == NULL)
                return;

        GVariantBuilder builder;
        g_variant_builder_init(&builder, G_VARIANT_TYPE("a{sv}"));

        g_variant_builder_add(&builder,
                              "{sv}",
                              property_name,
                              g_variant_new_boolean(new_value));

        GVariant *signal_variant = g_variant_new("(sa{sv}as)",
                                                 "org.mpris.MediaPlayer2.Player",
                                                 &builder,
                                                 NULL);

        // The only way to prevent leak or double free is to explicitly take ownership
        g_variant_ref_sink(signal_variant);

        g_dbus_connection_emit_signal(
            connection,
            NULL,
            "/org/mpris/MediaPlayer2",
            "org.freedesktop.DBus.Properties",
            "PropertiesChanged",
            signal_variant,
            NULL);

        g_variant_unref(signal_variant);

#else
        (void)property_name;
        (void)new_value;
#endif
}

void notify_mpris_switch(SongData *current_song_data)
{
        if (current_song_data == NULL)
                return;

        gint64 length = get_length_in_micro_sec(current_song_data->duration);

        // Update mpris
        emit_metadata_changed(
            current_song_data->metadata->title, current_song_data->metadata->artist,
            current_song_data->metadata->album, current_song_data->cover_art_path,
            current_song_data->track_id != NULL ? current_song_data->track_id : "",
            get_current_song(), length);
}

void notify_song_switch(SongData *current_song_data)
{
        Model *model = get_model();
        AppState *state = &model->state;
        UISettings *ui = &(state->settings);
        if (current_song_data != NULL && current_song_data->hasErrors == 0 &&
            current_song_data->metadata &&
            strnlen(current_song_data->metadata->title, 10) > 0) {
#ifdef USE_DBUS
                display_song_notification(current_song_data->metadata->artist,
                                          current_song_data->metadata->title,
                                          current_song_data->cover_art_path, ui);
#else
                (void)ui;
#endif

                notify_mpris_switch(current_song_data);

                if (ui->discordRPCEnabled)
                        notify_discord_update(current_song_data, model->elapsed_seconds, current_song_data->duration);

                Node *current = get_current_song();

                if (current != NULL)
                        state->ui.lastNotifiedId = current->id;
        }
}

int is_process_running(pid_t pid)
{
#ifdef _WIN32
        (void)pid;
        return 0;
#else
        if (pid <= 0) {
                return 0; // Invalid PID
        }

        // Send signal 0 to check if the process exists
        if (kill(pid, 0) == 0) {
                return 1; // Process exists
        }

        // Check errno for detailed status
        if (errno == ESRCH) {
                return 0; // No such process
        } else if (errno == EPERM) {
                return 1; // Process exists but we don't have permission
        }

        return 0; // Other errors
#endif
}

int is_kew_process(pid_t pid)
{
        char comm_path[64];
        char process_name[256];
        FILE *file;

        // First check /proc/[pid]/comm for the process name
        snprintf(comm_path, sizeof(comm_path), "/proc/%d/comm", pid);
        file = fopen(comm_path, "r");
        if (file != NULL) {
                if (fgets(process_name, sizeof(process_name), file)) {
                        fclose(file);
                        // Remove trailing newline
                        process_name[strcspn(process_name, "\n")] = 0;

                        // Check if it's kew (process name might be truncated to
                        // 15 chars)
                        if (strcmp(process_name, "kew") == 0) {
                                return 1; // It's likely kew
                        }
                } else {
                        fclose(file);
                }
        }

        return 0; // Not kew or couldn't determine
}

void delete_pid_file()
{
#ifdef _WIN32
        return;
#else
        char pidfile_path[KEW_PATH_MAX];
        const char *temp_dir = get_temp_dir();

        snprintf(pidfile_path, sizeof(pidfile_path), "%s/kew_%d.pid", temp_dir,
                 getuid());

        FILE *pidfile;

        pidfile = fopen(pidfile_path, "r");

        if (pidfile != NULL) {
                fclose(pidfile);
                unlink(pidfile_path);
        }
#endif
}

pid_t read_pid_file()
{
#ifdef _WIN32
        return 0;
#else
        char pidfile_path[KEW_PATH_MAX];
        const char *temp_dir = get_temp_dir();

        snprintf(pidfile_path, sizeof(pidfile_path), "%s/kew_%d.pid", temp_dir,
                 getuid());

        pid_t pid = -1;
        FILE *pidfile = fopen(pidfile_path, "r");

        if (pidfile == NULL)
                return -1;

        int value = 0;
        if (fscanf(pidfile, "%d", &value) == 1 && value > 0)
                pid = (pid_t)value;

        fclose(pidfile);

        if (pid == -1)
                unlink(pidfile_path); // corrupt file, remove it

        return pid;
#endif
}

void create_pid_file()
{
#ifdef _WIN32
        return;
#else
        char pidfile_path[KEW_PATH_MAX];
        const char *temp_dir = get_temp_dir();

        snprintf(pidfile_path, sizeof(pidfile_path), "%s/kew_%u.pid", temp_dir,
                 (unsigned)getuid());

        int fd = open(pidfile_path,
                      O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC,
                      0600);
        if (fd == -1) {
                perror("Unable to create PID file");
                exit(1);
        }

        FILE *pidfile = fdopen(fd, "w");
        if (pidfile == NULL) {
                k_log("unable to create pidfile");
        }

        fprintf(pidfile, "%u\n", (int)getpid());
        fclose(pidfile); // also closes fd
#endif
}

void get_kew_executable_path(char *executable, size_t size)
{
#if defined(__linux__)
        const ssize_t rsize = readlink("/proc/self/exe", executable, size - 1);
        if (rsize == -1) {
                k_log("Error getting executable path of kew itself");
                c_strcpy(executable, "kew", size); // fallback
        } else {
                executable[rsize] = '\0';
        }
#elif defined(__APPLE__)
        int err = _NSGetExecutablePath(executable, &(uint32_t){size});
        if (err != 0) {
                k_log("Error getting executable path of kew itself: %d", err);
                c_strcpy(executable, "kew", size);
        }
#else
        // Fallback to use default executable name as path.
        c_strcpy(executable, "kew", size);
#endif
}

void restart_kew(char *argv[])
{
#ifdef _WIN32
        (void)argv;
        return;
#else
        pid_t oldpid = read_pid_file();

        if (oldpid > 0) {
                // Check if process exists
                if (kill(oldpid, 0) == 0) {

                        // Ask old instance to shut down cleanly
                        if (kill(oldpid, SIGUSR1) != 0) {
                                k_log("Failed to signal old kew (pid %d): %s\n",
                                      oldpid, strerror(errno));
                        } else {
                                // Wait up to 5 seconds for it to exit
                                int retries = 50; // 50 × 100ms = 5s

                                while (retries-- > 0) {
                                        if (kill(oldpid, 0) == -1 && errno == ESRCH) {
                                                break; // Process is gone
                                        }
                                        usleep(100000); // 100ms
                                }

                                // If still running, force kill
                                if (kill(oldpid, 0) == 0) {
                                        k_log("Old kew (pid %d) did not exit in time. Forcing termination.\n",
                                              oldpid);

                                        kill(oldpid, SIGKILL);

                                        // Give it a moment to die
                                        usleep(200000);
                                }
                        }
                } else if (errno == ESRCH) {
                        k_log("No running kew process found.\n");
                } else {
                        k_log("Error checking old kew (pid %d): %s\n",
                              oldpid, strerror(errno));
                }

                delete_pid_file();
        }

        char kew_path[KEW_PATH_MAX];
        get_kew_executable_path(kew_path, KEW_PATH_MAX);
        k_log("Restarting executable: %s", kew_path);

        // Replace current process with new kew instance
        execvp(kew_path, argv);

        // Only reached if exec fails
        k_log("Failed to restart kew via execvp: %s\n",
              strerror(errno));
        _exit(1);
#endif
}

#ifndef _WIN32
// Install a signal handler with well-defined semantics on all POSIX systems.
static void install_signal_handler(int signo, void (*handler)(int), int flags)
{
        struct sigaction sa;
        memset(&sa, 0, sizeof(sa));
        sa.sa_handler = handler;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = flags;

        if (sigaction(signo, &sa, NULL) == -1)
                k_log("sigaction(%d) failed: %s\n", signo, strerror(errno));
}
#endif

// Ensures only a single instance of kew can run at a time for the current user.
void restart_if_already_running(char *argv[])
{
#ifdef DEBUG // Only prevent multiple instances if not debugging.
        (void)argv;
        return;
#else

#ifdef _WIN32
        (void)argv;
#else
        install_signal_handler(SIGUSR1, handle_exit_signal, SA_RESTART);

        pid_t pid = read_pid_file();

#if defined(__linux__)
        (void)argv;
        if (is_process_running(pid) && is_kew_process(pid))
#else
        if (is_process_running(pid))
#endif
        {
                restart_kew(argv);
        } else {
                delete_pid_file();
        }

        create_pid_file();
#endif
#endif
}

void poll_resize_event(void)
{
#ifdef _WIN32
        static int last_cols = 0;
        static int last_rows = 0;

        CONSOLE_SCREEN_BUFFER_INFO csbi;
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);

        if (!GetConsoleScreenBufferInfo(h, &csbi))
                return;

        int cols = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        int rows = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;

        if (cols != last_cols || rows != last_rows) {
                last_cols = cols;
                last_rows = rows;
                resizeFlag = 1;
        }
#endif
}

#ifndef _WIN32

void handle_resize(int sig)
{
        (void)sig;
        resizeFlag = 1;
}

void reset_resize_flag(int sig)
{
        (void)sig;
        resizeFlag = 0;
}

#endif

sig_atomic_t get_resize_flag()
{
        return resizeFlag;
}

void resize_init(void)
{
#ifndef _WIN32
        install_signal_handler(SIGWINCH, handle_resize, SA_RESTART);
        install_signal_handler(SIGALRM, reset_resize_flag, 0);
#endif
}
