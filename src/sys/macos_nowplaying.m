/**
 * @file macos_nowplaying.m
 * @brief macOS Now Playing integration via MediaPlayer framework.
 *
 * Implements the C-callable bridge to macOS Objective-C APIs for
 * MPNowPlayingInfoCenter and MPRemoteCommandCenter. This enables
 * media key support, Control Center metadata display, AirPods
 * controls, and Touch Bar integration.
 */

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <MediaPlayer/MediaPlayer.h>
#import <dispatch/dispatch.h>

#include "macos_nowplaying.h"

#include "ops/playback_clock.h"
#include "ops/playback_ops.h"
#include "ops/playback_state.h"
#include "ops/playlist_ops.h"

#include "common/events.h"
#include "update/messages.h"

void macos_process_events(void)
{
        @autoreleasepool {
                NSEvent *event;
                while ((event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                                   untilDate:nil
                                                      inMode:NSDefaultRunLoopMode
                                                     dequeue:YES])) {
                        [NSApp sendEvent:event];
                }
        }
}

// The player state and message queue belong to the main thread.
static MPRemoteCommandHandlerStatus run_remote_command(MPRemoteCommandHandlerStatus (^command)(void))
{
        if ([NSThread isMainThread])
                return command();

        __block MPRemoteCommandHandlerStatus status = MPRemoteCommandHandlerStatusCommandFailed;
        dispatch_block_t work = dispatch_block_create(0, ^{
                status = command();
        });
        dispatch_async(dispatch_get_main_queue(), work);

        // Kew polls AppKit. Avoid waiting indefinitely if the player loop stops.
        if (dispatch_block_wait(work, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC)) != 0) {
                dispatch_block_cancel(work);
                return MPRemoteCommandHandlerStatusCommandFailed;
        }
        return status;
}

static void register_message_command(MPRemoteCommand *command, enum MsgType type)
{
        [command addTargetWithHandler:^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *event) {
                (void)event;
                return run_remote_command(^MPRemoteCommandHandlerStatus {
                        enum MsgType message = type;
                        if (type == MSG_PLAY && get_current_song() == NULL)
                                message = MSG_ENQUEUEANDPLAY;
                        dispatch_msg((struct Msg){.type = message});
                        return MPRemoteCommandHandlerStatusSuccess;
                });
        }];
}

void init_macos_nowplaying(void)
{
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];

        MPRemoteCommandCenter *commandCenter =
            [MPRemoteCommandCenter sharedCommandCenter];

        register_message_command(commandCenter.playCommand, MSG_PLAY);
        register_message_command(commandCenter.pauseCommand, MSG_PAUSE);
        register_message_command(commandCenter.togglePlayPauseCommand, MSG_PLAY_PAUSE);
        register_message_command(commandCenter.stopCommand, MSG_STOP);
        register_message_command(commandCenter.nextTrackCommand, MSG_NEXT);
        register_message_command(commandCenter.previousTrackCommand, MSG_PREV);

        [commandCenter.changePlaybackPositionCommand addTargetWithHandler:
            ^MPRemoteCommandHandlerStatus(MPRemoteCommandEvent *event) {
                MPChangePlaybackPositionCommandEvent *positionEvent =
                    (MPChangePlaybackPositionCommandEvent *)event;
                gint64 position_usec = (gint64)(positionEvent.positionTime * G_USEC_PER_SEC);

                return run_remote_command(^MPRemoteCommandHandlerStatus {
                        return set_position(position_usec)
                                   ? MPRemoteCommandHandlerStatusSuccess
                                   : MPRemoteCommandHandlerStatusCommandFailed;
                });
            }];
}

void cleanup_macos_nowplaying(void)
{
        MPRemoteCommandCenter *commandCenter =
            [MPRemoteCommandCenter sharedCommandCenter];

        [commandCenter.playCommand removeTarget:nil];
        [commandCenter.pauseCommand removeTarget:nil];
        [commandCenter.togglePlayPauseCommand removeTarget:nil];
        [commandCenter.stopCommand removeTarget:nil];
        [commandCenter.nextTrackCommand removeTarget:nil];
        [commandCenter.previousTrackCommand removeTarget:nil];
        [commandCenter.changePlaybackPositionCommand removeTarget:nil];

        [MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo = nil;
}

void macos_set_now_playing_info(const char *title, const char *artist,
                                const char *album, const char *cover_art_path,
                                double duration)
{
        @autoreleasepool {
                if (get_current_song() == NULL &&
                    (!title || !title[0]) &&
                    (!artist || !artist[0]) &&
                    (!album || !album[0])) {
                        [MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo = nil;
                        return;
                }
                NSMutableDictionary *nowPlayingInfo =
                    [NSMutableDictionary dictionary];

                if (title)
                        nowPlayingInfo[MPMediaItemPropertyTitle] =
                            [NSString stringWithUTF8String:title];

                if (artist)
                        nowPlayingInfo[MPMediaItemPropertyArtist] =
                            [NSString stringWithUTF8String:artist];

                if (album)
                        nowPlayingInfo[MPMediaItemPropertyAlbumTitle] =
                            [NSString stringWithUTF8String:album];

                nowPlayingInfo[MPMediaItemPropertyPlaybackDuration] =
                    @(duration);
                nowPlayingInfo[MPNowPlayingInfoPropertyElapsedPlaybackTime] =
                    @(get_elapsed_seconds());
                nowPlayingInfo[MPNowPlayingInfoPropertyPlaybackRate] =
                    @((is_paused() || is_stopped()) ? 0.0 : 1.0);

                if (cover_art_path && cover_art_path[0] != '\0') {
                        NSString *path =
                            [NSString stringWithUTF8String:cover_art_path];
                        NSImage *image =
                            [[NSImage alloc] initWithContentsOfFile:path];
                        if (image) {
                                MPMediaItemArtwork *artwork =
                                    [[MPMediaItemArtwork alloc]
                                        initWithBoundsSize:image.size
                                            requestHandler:^NSImage *(CGSize size) {
                                              (void)size;
                                              return image;
                                            }];
                                nowPlayingInfo[MPMediaItemPropertyArtwork] =
                                    artwork;
                        }
                }

                [MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo =
                    nowPlayingInfo;
        }
}

void macos_update_playback_position(double position_seconds)
{
        @autoreleasepool {
                NSMutableDictionary *nowPlayingInfo =
                    [[MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo
                            mutableCopy];
                if (nowPlayingInfo) {
                        nowPlayingInfo
                            [MPNowPlayingInfoPropertyElapsedPlaybackTime] =
                                @(position_seconds);
                        [MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo =
                            nowPlayingInfo;
                }
        }
}

void macos_set_playback_state_playing(void)
{
        @autoreleasepool {
                [MPNowPlayingInfoCenter defaultCenter].playbackState =
                    MPNowPlayingPlaybackStatePlaying;
                NSMutableDictionary *nowPlayingInfo =
                    [[MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo
                            mutableCopy];
                if (nowPlayingInfo) {
                        nowPlayingInfo
                            [MPNowPlayingInfoPropertyPlaybackRate] =
                                @(1.0);
                        nowPlayingInfo
                            [MPNowPlayingInfoPropertyElapsedPlaybackTime] =
                                @(get_elapsed_seconds());
                        [MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo =
                            nowPlayingInfo;
                }
        }
}

void macos_set_playback_state_paused(void)
{
        @autoreleasepool {
                [MPNowPlayingInfoCenter defaultCenter].playbackState =
                    MPNowPlayingPlaybackStatePaused;
                NSMutableDictionary *nowPlayingInfo =
                    [[MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo
                            mutableCopy];
                if (nowPlayingInfo) {
                        nowPlayingInfo
                            [MPNowPlayingInfoPropertyPlaybackRate] =
                                @(0.0);
                        nowPlayingInfo
                            [MPNowPlayingInfoPropertyElapsedPlaybackTime] =
                                @(get_elapsed_seconds());
                        [MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo =
                            nowPlayingInfo;
                }
        }
}

void macos_set_playback_state_stopped(void)
{
        @autoreleasepool {
                [MPNowPlayingInfoCenter defaultCenter].playbackState =
                    MPNowPlayingPlaybackStateStopped;
                NSMutableDictionary *nowPlayingInfo =
                    [[MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo
                            mutableCopy];
                if (nowPlayingInfo) {
                        nowPlayingInfo
                            [MPNowPlayingInfoPropertyPlaybackRate] =
                                @(0.0);
                        nowPlayingInfo
                            [MPNowPlayingInfoPropertyElapsedPlaybackTime] =
                                @(0.0);
                        [MPNowPlayingInfoCenter defaultCenter].nowPlayingInfo =
                            nowPlayingInfo;
                }
        }
}
