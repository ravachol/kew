#include "smtc.h"

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <windows.media.h>

#include <systemmediatransportcontrolsinterop.h>
#include <unknwn.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Storage.h>
#include <winrt/base.h>

#include "common/events.h"
#include "update/messages.h"
extern "C" {
#include "utils/k_log.h"
}

using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::Media;
using namespace winrt::Windows::Storage;
using namespace winrt::Windows::Storage::Streams;

static SystemMediaTransportControls g_smtc{nullptr};
static event_token g_button_token{};

static double g_duration = 0.0;
static double g_position = 0.0;

static bool g_initialized = false;

static bool g_apartment_initialized = false;

static HWND g_hwnd = nullptr;

static constexpr UINT WM_SMTC_BUTTON = WM_APP + 1;

static LRESULT CALLBACK smtc_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
        if (msg == WM_SMTC_BUTTON) {
                Msg event{};
                switch (static_cast<SystemMediaTransportControlsButton>(wp)) {
                case SystemMediaTransportControlsButton::Play:
                        event.type = MSG_PLAY;
                        break;
                case SystemMediaTransportControlsButton::Pause:
                        event.type = MSG_PAUSE;
                        break;
                case SystemMediaTransportControlsButton::Next:
                        event.type = MSG_NEXT;
                        break;
                case SystemMediaTransportControlsButton::Previous:
                        event.type = MSG_PREV;
                        break;
                default:
                        return 0;
                }
                dispatch_msg(event);
                return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
}

extern "C" void smtc_process_events(void)
{
        if (!g_hwnd)
                return;

        MSG msg;
        while (PeekMessageW(&msg, g_hwnd, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) {
                        PostQuitMessage(static_cast<int>(msg.wParam));
                        break;
                }
                DispatchMessageW(&msg);
        }
}

static HWND create_hidden_window(void)
{
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = smtc_wndproc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"kew_smtc_hidden_window";

        // OK if already registered from a previous init/shutdown cycle.
        if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
                return nullptr;

        return CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            wc.lpszClassName,
            L"kew",
            WS_POPUP,
            0, 0, 0, 0,
            nullptr, // GetForWindow needs a process-owned top-level window.
            nullptr,
            wc.hInstance,
            nullptr);
}

/*
 * Convert seconds to a Windows TimeSpan.
 *
 * Windows TimeSpan uses 100-nanosecond units.
 */
static TimeSpan seconds_to_timespan(double seconds)
{
        if (seconds < 0.0)
                seconds = 0.0;

        return TimeSpan{
            static_cast<int64_t>(seconds * 10000000.0)};
}

/*
 * Update the SMTC timeline.
 *
 * StartTime    = beginning of track
 * Position     = current playback position
 * MinSeekTime  = earliest seek position
 * MaxSeekTime  = latest seek position
 * EndTime      = end of track
 */
static void update_timeline(void)
{
        if (!g_smtc)
                return;

        double position = g_position;

        if (position < 0.0)
                position = 0.0;

        if (g_duration > 0.0 && position > g_duration)
                position = g_duration;

        auto timeline = SystemMediaTransportControlsTimelineProperties{};

        timeline.StartTime(seconds_to_timespan(0.0));
        timeline.MinSeekTime(seconds_to_timespan(0.0));
        timeline.Position(seconds_to_timespan(position));
        timeline.MaxSeekTime(seconds_to_timespan(g_duration));
        timeline.EndTime(seconds_to_timespan(g_duration));

        g_smtc.UpdateTimelineProperties(timeline);
}

extern "C" void smtc_init(void)
{
        if (g_initialized)
                return;

        try {
                init_apartment();
                g_apartment_initialized = true;
        } catch (const hresult_error &e) {
                k_log("SMTC: init_apartment failed (0x%08X)", static_cast<unsigned>(e.code().value));
                return;
        }

        g_hwnd = create_hidden_window();

        if (!g_hwnd) {
                k_log("SMTC: window creation failed (Win32 %lu)", GetLastError());
                uninit_apartment();
                g_apartment_initialized = false;
                return;
        }

        const char *stage = "activation";
        try {
                auto factory = get_activation_factory<SystemMediaTransportControls>();
                auto interop = factory.as<ISystemMediaTransportControlsInterop>();

                stage = "GetForWindow";
                SystemMediaTransportControls smtc{nullptr};
                check_hresult(
                    interop->GetForWindow(g_hwnd, guid_of<SystemMediaTransportControls>(), put_abi(smtc)));

                g_smtc = smtc;

                stage = "control setup";
                g_smtc.IsEnabled(true);
                g_smtc.IsPlayEnabled(true);
                g_smtc.IsPauseEnabled(true);
                g_smtc.IsNextEnabled(true);
                g_smtc.IsPreviousEnabled(true);

                g_smtc.DisplayUpdater().Type(MediaPlaybackType::Music);

                // Only the main thread may write to kew's message queue.
                stage = "ButtonPressed registration";
                g_button_token = g_smtc.ButtonPressed(
                    [hwnd = g_hwnd](SystemMediaTransportControls const &,
                                    SystemMediaTransportControlsButtonPressedEventArgs const &args) {
                            PostMessageW(hwnd, WM_SMTC_BUTTON, static_cast<WPARAM>(args.Button()), 0);
                    });

                g_position = 0.0;
                g_duration = 0.0;
                g_initialized = true;
                k_log("SMTC: initialized");
        } catch (const hresult_error &e) {
                k_log("SMTC: %s failed (0x%08X)", stage, static_cast<unsigned>(e.code().value));
                g_smtc = nullptr;

                DestroyWindow(g_hwnd);
                g_hwnd = nullptr;

                uninit_apartment();
                g_apartment_initialized = false;
                return;
        }
}

extern "C" void smtc_update_metadata(const char *title,
                                     const char *artist,
                                     const char *album,
                                     const char *cover_art_path,
                                     double duration)
{
        if (!g_smtc || !g_initialized)
                return;

        if (duration < 0.0)
                duration = 0.0;

        g_duration = duration;

        try {
                auto updater = g_smtc.DisplayUpdater();
                updater.Type(MediaPlaybackType::Music);

                auto properties = updater.MusicProperties();

                properties.Title(
                    title ? winrt::to_hstring(title) : L"");

                properties.Artist(
                    artist ? winrt::to_hstring(artist) : L"");

                properties.AlbumTitle(
                    album ? winrt::to_hstring(album) : L"");

                // Artwork is optional. Failure to load it should
                // not prevent metadata from being published.
                try {
                        if (cover_art_path && cover_art_path[0] != '\0') {
                                auto path = winrt::to_hstring(cover_art_path);
                                auto file =
                                    winrt::Windows::Storage::StorageFile::
                                        GetFileFromPathAsync(path)
                                            .get();

                                auto thumbnail =
                                    winrt::Windows::Storage::Streams::
                                        RandomAccessStreamReference::
                                            CreateFromFile(file);

                                updater.Thumbnail(thumbnail);
                        } else {
                                updater.Thumbnail(nullptr);
                        }
                } catch (const winrt::hresult_error &) {
                        try {
                                updater.Thumbnail(nullptr);
                        } catch (const winrt::hresult_error &) {
                                // Artwork is optional.
                        }
                }

                updater.Update();
                update_timeline();
        } catch (const winrt::hresult_error &e) {
                k_log("SMTC: metadata update failed (0x%08X)", static_cast<unsigned>(e.code().value));
        }
}

static void set_playback_status(MediaPlaybackStatus status)
{
        if (!g_initialized)
                return;

        try {
                g_smtc.PlaybackStatus(status);
                update_timeline();
        } catch (const hresult_error &e) {
                k_log("SMTC: status update failed (0x%08X)", static_cast<unsigned>(e.code().value));
        }
}

extern "C" void smtc_set_playback_playing(void)
{
        set_playback_status(MediaPlaybackStatus::Playing);
}

extern "C" void smtc_set_playback_paused(void)
{
        set_playback_status(MediaPlaybackStatus::Paused);
}

extern "C" void smtc_set_playback_stopped(void)
{
        g_position = 0.0;
        set_playback_status(MediaPlaybackStatus::Stopped);
}

extern "C" void smtc_set_playback_position(double position)
{
        if (!g_smtc)
                return;

        if (!g_initialized)
                return;

        if (position < 0.0)
                position = 0.0;

        if (g_duration > 0.0 && position > g_duration)
                position = g_duration;

        g_position = position;
        try {
                update_timeline();
        } catch (const hresult_error &e) {
                k_log("SMTC: timeline update failed (0x%08X)", static_cast<unsigned>(e.code().value));
        }
}

extern "C" void smtc_shutdown(void)
{
        if (g_smtc) {
                if (g_button_token.value != 0) {
                        g_smtc.ButtonPressed(g_button_token);
                        g_button_token = {};
                }
                try {
                        g_smtc.IsEnabled(false);
                } catch (const hresult_error &e) {
                        k_log("SMTC: disabling controls failed (0x%08X)", static_cast<unsigned>(e.code().value));
                }
                g_smtc = nullptr;
        }

        if (g_hwnd) {
                DestroyWindow(g_hwnd);
                g_hwnd = nullptr;
        }

        g_position = 0.0;
        g_duration = 0.0;
        g_initialized = false;

        if (g_apartment_initialized) {
                uninit_apartment();
                g_apartment_initialized = false;
        }
}

#else

extern "C" void smtc_process_events(void)
{
}

extern "C" void smtc_init(void)
{
}

extern "C" void smtc_shutdown(void)
{
}

extern "C" void smtc_set_playback_playing(void)
{
}

extern "C" void smtc_set_playback_paused(void)
{
}

extern "C" void smtc_set_playback_stopped(void)
{
}

extern "C" void smtc_set_playback_position(double position)
{
        (void)position;
}

extern "C" void smtc_update_metadata(const char *title,
                                     const char *artist,
                                     const char *album,
                                     const char *cover_art_path,
                                     double duration)
{
        (void)title;
        (void)artist;
        (void)album;
        (void)cover_art_path;
        (void)duration;
}

#endif
