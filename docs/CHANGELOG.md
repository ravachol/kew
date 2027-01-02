# CHANGELOG

## kew 4.4.7

### Enhancements

- Improved support for remote disks. Avoid per-file stat() calls during library directory scans. By @vefose.

- Added Dracula theme. By @furansa.

- Adds a previousRestartsTrack option to kewrc. When it's on, previous goes back to the start of the current song if more than 3 seconds have played, otherwise to the previous song, like many other players do. By @toezcan.

- Add option to auto-resume paused. By @toezcan.

Reduce memory usage through a few optimizations:
  - Free the songdata->cover variable when it's no longer needed to reduce memory consumption. A few megabytes depending on the cover size.
  - Resize the cover to max 1024 pixels. A few megabytes saved depending on the cover size.
  - Don't re-read the cover from file when drawing the ascii cover, since it's already in memory.
  - Allocate layout panes dynamically instead of using an array. <10MB
  - Reduce external visualization buffers. Mainly reduces unnecessary heap reservations.

#### Bug fixes

- Fix crash on playlist end. By @ravachol.

- Fix M3U shuffle could corrupt the playlist. By @ravachol.

- Fix visualizer audiobuffer bounds on sample rate changes and ring wrap. Several issues fixed. By @vefose.

- Improved search. Fix ordered token matching and hierarchy fallback in search_match. By @vefose.

- Do "kew all" function only when no more args are provided. By @Erwin-Iosef.

- Fix first run path prompt inserting control characters such as Tab, Home and Ctrl+Backspace into the path, the prompt now supports line editing. By @ArrBrants. Reported by @roverton.

- Fix immediate play always starting on the first song when shuffle is enabled. By @toezcan.

- Fix scrolling in lists not always keeping up and executing just the last scrolldown event. By @ravachol.

- Fix crash in "kew albums" command with more than 2000 albums. By xenogamer0. Reported by @ddarnell.

- Remove the missing screenshot from the Chinese README. By @luxiaoyu070.

- Fixed minor issues in macos nowplaying functions. By @ravachol.

- Fix playing a numbered song could enqueue a song. By @ravachol.

- Fix enqueue / dequeue m3u was considered done even if it had failed. By @ravachol.

- Fix bug in is_relative_depth(). By @ravachol.

- Fix CanGoNext incorrectly written as can_go_next. By @ravachol.

- Fix buffer increment bug in parse_field(). By @ravachol.

- Fix when kewrc was newer than kewstaterc settings in kewstaterc fould be overwritten. By @ravachol.

- Incorrect mapping of g key. By @ravachol.

- Fix 256 used as max for line in rc files, although KEW_PATH_MAX are used for some settings. By @ravachol.

- Fix editing kewrc m could change the library change detection timestamp. By @ravachol.

- Fix configuration values containing # are corrupted, because it was treated as a comment line. By @ravachol.

- Detect and prevent circular layout references. By @ravachol.

## kew 4.4.6

#### Enhancements

- keybindings: accept arrow aliases and reject unknown bindings. By @Arrbrants.

#### Bug fixes

- Fix kew could be started by Linux and run a hot loop, due to a problem with the desktop shortcut where it was advertised as a directory handler, which depending on the setup could lead to this. By @ravachol. Reported by @ochamekan.

- Fix Failed to restart kew via execvp: No such file or directory on macos. By @petoem.

- Fix kew still doesn't clear the terminal state when exited with Ctrl-C. By @ravachol. Reported by @yurivict.

- Fix trim buffer overflow and extract_extension UTF-8 bounds check. By @vefose.


## kew 4.4.5

- Fix windows build error in 4.4.4. 

## kew 4.4.4

#### Enhancement

- kew shuffle list \<.m3u list name\> and kew shuffle play \<path\> are now possible. By @roverton.

- kew \<search term\> command now takes you to search view if there are multiple hits. By @ravachol and @petoem.

- Add support for fixed-distance seeking alongside the existing progress-bar-based seeking. By @kann4n.

#### Bug fixes

- Fix SMTC support on Windows. By @ravachol.

- Fix kew.desktop shortcut so it only uses kew play if there are files selected. By @ArrBrants and @petoem, suggested by Xeniume.

- Fix race condition that messed with playlist/album order. By @ravachol. Reported by @imjrj.

- Fix a slight distortion at the beginning of a song after a switch sometimes. By @ravachol.

- Fix first run path prompt inserting control characters such as Tab, Home and Ctrl+Backspace into the path, the prompt now supports line editing. By @ArrBrants, reported by @roverton.

- Fix many minor issues in the sys module (mpris, notifications, etc). By @ravachol.

- Fix cover being printed on the third columen instead of the second in landscape mode. By @ravachol.

- Fix first ascii cover character being black. By @ravachol.

- Fix mpris / playerctl not setting repeat state until the next song. By @ravachol. Found by @roadbloack.

Thanks to new sponsor @zuusuuz!

## kew 4.4.3

This release fixes kew sometimes hanging at the end of a song, the scrollbar not scrolling all the way to the top and a few other things.

Special thanks to @Erwin-Iosef for making many PRs!

/Ravachol

#### Enhancements

- Added error message if kew fails to play song because it's missing or corrupt. By @Erwin-Iosef.

- Erase whole words from search query with Ctrl+Backspace. By @Erwin-Iosef. Suggested by @yeka1063.

- Add build option DEBUG=3 mode which has fsanitize=thread enabled. By @ravachol.

#### Bug fixes

- Fix kew sometimes hanging at the end of a song. By @ravachol.

- Fix scrollbar not scrolling all the way. By @ravachol.

- Bumped miniaudio to v0.11.26. By @ravachol.

- Fix error message in some cases disappearing before the 3 second timeout. By @Erwin-Iosef.

- Revert change that made some options stop working. By @Erwin-Iosef. Reported by @washingmachine55.

- Fix use after return in visualization build cmd functions. By @ravachol.

- Fix data race related to seek_elapsed. By @ravachol.

- Fix data race related to visualizations running variable. By @ravachol.

- Fix data race related to visualizations mode variable. By @ravachol.

- Fix passthrough for forced coverStyle inside tmux. By @rdocksey.

## kew 4.4.2

#### Notice To Package Maintainers:

Some very large animated gif histories and the website were removed from git history using git-filter-repo. There's a script attached to the v4.4.1 release that verifies that nothing else was touched. See here:
https://codeberg.org/ravachol/kew/releases/tag/v4.4.1

#### Enhancements:

- Winamp-style (projectm/milkdrop) visualizations on linux through a new plugin, pmstream. By @ravachol.
  How to install: https://codeberg.org/ravachol/pmstream

- Fuzzy search. By @superb-striker.

- Track if visualizations are enabled. By @ravachol.

- Improved search result hierarchy and folder navigation. By @superb-striker.

- Remembers your library sort order. By @ravachol. Suggested by @kase.

- New settings visualizationsFps, visualizationsShowPresetInfo. By @ravachol.

#### Bug fixes:

- Fixed many minor issues in the UI layer. By @ravachol.

- Bumped miniaudio to v0.11.25. By @ravachol. Suggested by @Surneval.

- In playlist the 100th song was off by a column. By @ehatch.

- Fix scrolling glitch in playlist view. By @arrbrants.

- Re-enable name scrolling in playlist view. By @ravachol and @arrbrants.

## kew 4.4.1

- Fixes termux package not running. By @ravachol.

## kew 4.4.0 "PUNK TACTICS" EDITION

This version fixes 22 bugs and leaves the repo without any open bugs!

We also now finally have fragmented mp4 support, which means we can add mp4 as a supported type, thanks to the great work of @superb-striker.

It has been a bit of a bumpy ride since we rewrote the UI more properly from scratch. Now it seems we are out of the woods and kew is stable again.

Special thanks to @superb-striker, @arrbrants  (@Cai-kunkun), @nhuvaynhe, @jsteitz and @LeahTheSlug who helped out a lot.

Thank you to new sponsor @Demorome.

Punk Tactics video: https://www.youtube.com/watch?v=OklSZmIx9-o

/Ravachol

#### Enhancements:

- MP4 support, including fragmented mp4's. By @superb-striker.

- Spanish translation. By @victorhck.

- Russian translation. By @adem4ik.

- Add xesam:url to MPRIS metadata. Suggested by @keratomalaciant.

- Add trackslist support to MPRIS. By @superb-striker.

- Flatpak package. By @superb-striker. Suggested by @mendhak.

- Add ability to seek while playback is paused. By @superb-striker. Suggested by @eilvelia.

- Don't re-create device on song switching when the format is the same. By @Cai-kunkun.

- Prettier landscape mode when there's no cover (cover area disappears). By @ravachol after issue by @lianchu114514.

#### Bug Fixes:

- Fix when clicking in the playlist view, the selection bar can go to the bottom of the playlist. By @nhuvaynhe. Reported by @jsteitz.

- Fix scrollbar unresponsive on very large terminal sizes. By @ravachol. Found by @LeahTheSlug.

- Fix library view position jumping, when expanding a folder, then scrolling down with the scrollbar, then expanding another one. By @ravachol.

- Fixes several smaller issues with MPRIS implementation. By @ravachol.

- Fixes issue with unicode string length of folders in library. By @ravachol.

- Fixes stale .m3u playlist causing a crash. By @ravachol. Reported by @Needlide.

- Fix raw AAC ADTS support. By @superb-striker.

- Fix Help view doesn't clear bottom lines cleanly when scrolling, showing duplicate lines. By @ravachol.

- Prevent open_url from firing twice. By @ravachol.

- Fix resources not being freed correctly in get_dbus_connection_with_timeout(). By @ravachol.

- Fix stalling of audio on 192khz songs on Pipewire. By @ravachol. Found by @Cai-kunkun.

- Allow seeking back on small sound files. By @superb-strike.

- Fix crash because of NULL in scroll_next() by @ravachol.

- Fix landscape mode info message is very brief. Found by @LeahTheSlug. By @ArrBrants.

- Fix use-after-free error when song was loading during the cleanup of decoders. By @ravachol.

- Fix sometimes the selected song in the library moves up until it disappears. By @ravachol.

- Fix kb/s on songs of different kHz not displayed back to back. By @ravachol. Found by @LeahTheSlug.

- Fix windows build issue. By @AcidRain.

- Fix off-by-one in length check. By @dirkmueller.

- Fix issue where collapse library to top level led to enqueueing requireing several key presses sometimes. By @ravachol.

- Fix hide mini-controls below the side cover if mouseEnabled=0. By @ravachol.

- Fix check for artists db returning a false positive. By @ravachol.

## kew 4.3.8

- Fix windows installer error. By @ravachol.

## kew 4.3.7

#### Enhancements:

- Added ALAC support again. Different lib this time: https://github.com/mikebrady/shairport-sync/blob/master/alac.h. By @ravachol.

- Added man pages for kewrc and kewstaterc. By @ravachol. Suggested by @jsteitz.

#### Bug Fixes:

- Respect mouseEnabled=0 and hideTimeStatus=1 again. These settings were lost during the UI rewrite. By @ravachol. Reported by @jsteitz.

- Fix keybindings with Ctrl+a..z being ignored. By @ravachol. Reported by @jsteitz.

- Windows: Fix crash when running kew not as a shortcut but from within a terminal. This was caused by adding SMTC windows media key integration and ISystemMediaTransportControlsInterop::GetForWindow checking window ownership internally and throwing E_ACCESSDENIED because the HWND is owned by the terminal. By @ravachol. Reported by @battlelitany.

- Fix Chroma printed in the wrong position for songs with non-square album covers. By @nhuvaynhe.

- Fix crash sometimes when there was no song cover. By @ravachol. Found by @SoupKitten.

## kew 4.3.6

Pushing this one out because the screen flickers every 3 seconds on ghostty in 4.3.5.

This also adds kew to the apps that can open with.. in Linux and Windows file explorers.

- Ravachol

#### Enhancements:

- Added Open With kew so you can select files or folders and launch kew from there. Requested by @theDyze. By @ravachol.

- By default, Chroma will cycle through presets every 30 seconds. If you press next preset then it changes to a fixed preset. By @yuri-xyz (Chroma) and @ravachol.

#### Bug Fixes:

- Fixes bug with vertically centering non-square album covers. By @ravachol.

- Fix flicker on tty and ghostty. By @ravachol. Reported by @Erwin-Iosef.

- Improve click detection in minicontrols. By @ravachol.

- Set shuffle mode on when user runs kew shuffle <music>. By @ravachol.

## kew 4.3.5

The first month of "Project Joy", where we are trying to get people to post about the little annoyances and glitches in kew, went very well. We got a lot of suggestions and I have been implementing those. Just keep going, post more issues. We want to fix the tiny little details.

There's a bug on CachyOS that we believe is related to chafa crashing on Zen 5 CPUs. There will be a new version of Chafa soon.

/Ravachol

#### Enhancements:

-  Smooth looping, ie gapless playback on repeated tracks. By @ravachol. Requested by @AnotherPlayer8.

- Added info message for common toggles and cycles like theme notifications, shuffle, repeat. These has been a 'Project Joy' request by several people. By @ravachol.

- Error messages time out after 3 seconds. By @ravachol.

- Check m3u playlists for relative paths not only for the location of the .m3u but also against the music library. By @ravachol. Suggested by @partisani.

- Added verbose mode, to help with debuggging. Run with --verbose. By @ravachol.

#### Bug fixes:

- Fixes issue where scrolling in help view leaves the bottom part cut off. By @ravachol.

- Fixes when a song is enqueued in library and album colors is the color mode, a song further down gets colored. By @ravachol.

- Fixes when a mini control is clicked, the song in the library on the same row disappears. By @ravachol.

- Fix bug in progress bar below side cover. By ®ravachol.

- Fixes several bugs in choose_album_song. By @ravachol.

- Fixes wide covers in landscape mode being vertically centerded. By @nhuvaynhe.

- Fix undefined behavior in help view. Reported by @petoem. By ®ravachol.

- Fix shuffle bug where the first enqueued song is played second in the shufle list. Found by @Oyouu. By @ravachol.

## kew 4.3.4

#### Bug fixes:

- Fix clicking links affecting rendering. By @ravachol.

## kew 4.3.3

#### Enhancements:

- Add Scrollable text on help view. By @ravachol. Suggested by @hashfoeW.

- Add progress bar below mini-controls. By @ravachol.

- Moved the website source out of kew repository, it will now be on https://codeberg.org/ravachol/kew-website.git. This makes the zip and git clone as lightweight as before the website. By @ravachol.

- Volume now can go to 12, or 120%. So when you're at 11, and you need a little bit more... By @ravachol. Suggested by @GTAGCT.

- Added kew to winget (windows package manager).

- Added ability to read lyrics from TXXX (description: USLT) tags, which is how ffmpeg defaults to encode lyrics.

- Auto-resume is now off by default in a fresh install. Sorry, auto-resumers, but it can be very annoying. We want to avoid annoying things. It can be changed in kewrc to `autoResume=1`.

#### Bug fixes:

- Fix: vulnerability in kew. Maintainers of downstream packages can contact kew-player@proton.me for coordinated disclosure and additional technical information. By @ravachol. Reported by @eilvelia (https://github.com/eilvelia).

- Fix Updating library sets sort to date bug. By @ravachol. Reported by @Narwha1.

- Fixes so albums that are at the top-level aren't shuffled (only if they have sub-folders with songs, ie it's an artist or genre folder, not an album folder). By @ravachol. Reported by @Narwha1.

- Fixes several issues with chroma and enables it on windows. However due to changes to chroma, it doesn't have audio reactivity unless you install the develop branch of chroma:

```
git clone https://github.com/yuri-xyz/chroma.git

cd chroma

git checkout branch develop

cargo install --path .
```

By @ravachol.

- Fixes issue with karaoke lyrics. By @Moksh-Parikh.

- Fix music auto-plays when merely expanding a directory where the songs are enqueued. By @ravachol.

- When enqueueing in shuffle mode and I enqueue an album, the first song should also be shuffled. By @ravachol. Suggested by @Oyouu.


## kew 4.3.2

#### Enhancements:

- Default replay gain is now track if shuffle is enabled, otherwise album. By @yamhab.

#### Bug fixes:

- Fix crash when enqueuing files that don't have file numbers in the title. By @ravachol. Found by @LeahTheSlug.

- Fix playlist corruption when enqueueing from the library root. By @omardev29. Found by @LeahTheSlug.

## kew 4.3.0

#### Enhancements:

- Have track title as the title of the notification and not artist. By @Lemon-mon-254.

## kew 4.2.9

#### Bug Fixes:

- Fixes Windows installer issue.

## kew 4.2.8

This version brings karaoke lyrics support, and band names will link to their bandcamp page on track view.

It's mostly a bug fix release. We are far from the mess directly after the UI rewrite, most issues fixed here only affected certain users.

We want people to report subtle issues, minor annoyances and so on. We are going to focus on this the next 6 months - we call it "Project Joy".

/Ravachol

#### Enhancements:

- Bandcamp links! Uses bandcamp.com links as fallback for the homepage url if the artist db isn't installed.

This is awesome because it doesn't require the database and a lot of bandcamp artists have their bandcamp homepage in the comment tag. Links can still be disabled by settings useArtistsDb=0 in kewrc. Suggested by @sparrowd_P.

- Karaoke lyrics support (very cool). By @Moksh-Parikh.

- Make ascii covers look better on light themes. Requested by @baranelitez.

- Use text emoji characters for mini player controls, for those macs that support it. By @petoem.

- Load lyrics from similarly named files, not just exact ones. By @toasteeeer.

- Show mini-controls also on songs with no cover.

- Clear search query when switching views (but search results stay).

- Add webp cover support. Uses tinywebp (BSD-3 License). Suggested by @hashfoeW.

- A better way to get real-time priority, using RTKIT. By @metanoia.

#### Bug fixes:

- Fixed crash when starting to play a song. Don't set real-time process status (setcap) if it's not allowed by the system. By @ravachol. Reported by @prostitutionofthesoul.

- Fixed crash when starting to play a song II, because of interaction with dbus/mpris. By @ravachol. Reported by @@aaruni96.

- Cover not displayed on tmux (we've been trying to fix this for years). By @nhuvaynhe.

- When pressing on a top level (artist) or - music library - , you are supposed to get a shuffled list, reenabled now.

- Fixed use after free if DBUS connection fails. By @daeho-ro.

- Properly escape cover art paths for mpris. By @not-nef.

- Library View: Fixed jump in library position after opening two directories and then scrolling.

- Library View: Prevent double-scrolling.

- When middle-clicking (immediate play) on an enqueued album, it now plays. By @nhuvaynhe.

- Null check preventing segfault. By @Moksh-Parikh.

- Fixed Null pointer dereference in set_prefs when playing file outside library. By @lhs-12.

- Don't bail if Mpris is unavailable. Suggested by @lhs-12.

- Properly extract year from dates in the format YYYYMMDD, instead of showing the full date. By @Exberg. Reported by @ILikePapyrus.

- Fixed uninitialized album line causing random garbled text in track view. By @lhs-12.

- Fixed CTRL+g (immediate play) doesnt play an unselected song. By @ravachol. Found by @LeahTheSlug.

- Fix page up/down off by one on library, playlist and search view. By @petoem. Found by @LeahTheSlug.

## kew 4.2.7 "CRIMINAL WORLD" EDITION

#### Enhancements:

- Added mini-controls. The idea here is that you will be able to do all the basic operations and will be able to sit a whole session of listening to music, without ever using a keyboard.

- Added a new visualizer mode with a two color gradient.

- The visualizer and footer are now under the cover in track view and don't move around depending on metadata position.

- Removed mp4 support, since it's not fully supported. Fragmented mp4s that are used in streaming are not supported.

#### Bug Fixes:

- Fix freeze if the first played song was in an unsupported format. By @ravachol. Found by @Erwin-Iosef. @Crimson72. Thank you also to @petoem for helping identifying what caused the bug.

- Fix set path leading to errors if the music library path's last character is a '/'. Found by @Erwin-Iosef.

- Re-enable desktop notifications.

- Fixed an issue on Nix and with the flake.nix. By: @manuwul.

- Don't search for covers in sub-folders if the song is in the root library path.

- Fixed bug where the root library path was used as artist and album fallback if it didn't contain a '/' at the end.

- Fixed crash on loading Enhanced AC3 files and added proper handling of unsupported files in general.

- Implemented mpris/dbus get_loop_status. Reported by: @eidola-clone


## kew 4.2.6

#### Enhancements:

- Use a logger instead of fprintf(stderr,... statements and make sure it flushes to stderr every time.

#### Bug fixes:

- Fix issue with resize.

- Fix a case where if current song was null, the current songdata clone didn't get unloaded.

- Fixed issue with kew play <path> command, where it wouldn't return from the function when it should.

## kew 4.2.5

- Revert PR "Improve LRC file lookup with fallback substring matching" #198 which caused a memory leak when switching songs.

## kew 4.2.4

- Better fix of freeze issue. From orbit. By @ravachol.

## kew 4.2.3

- Add polish to scrollbar and mouse navigation, because it was just too crude in the first version. By @ravachol.

- Fix freeze issue, regression due to gapless playback fix in 4.2.2.

## kew 4.2.2

- Add polish to scrollbar and mouse navigation, because it was just too crude in the first version. By @ravachol.

## kew 4.2.2

The big changes this release are:

- A new repo [kew-data](https://codeberg.org/ravachol/kew-data) with a database which, if installed, makes artists names clickable. Click on an artist in track view to go to their homepage. Why? We are trying to find ways to support artists and bought music better. It's recommended that this becomes an optional dependency for kew packages. The data is sourced from Wikidata and is 9MB with 162 000 homepages.
- Clickable songs/folders.
- Scrollbar on lists.
- Faster seek on long files.
- Switched mp4 lib from minimp4 to libmp4 because Fedora doesn't accept the minimp4 license.
- .Mp4 file support.
- Always logs errors to ~/.local/state/kew/logs/error.log.
- Fixed two bugs on windows, small images and resize crash.
- Non-square covers are now correctly displayed.
- Fixed regression bug that affected gapless playback introduced in 4.1.8.
- Starts playing directories faster for people with big folders with unsorted files.
Thank you to new sponsors @mattfoo, @ddogfoodd @Rick and @rei for their support!

\- Ravachol

#### Enhancements

- (Optional) Click on an artist name in track view to open their homepage . By @ravachol. Repo: https://codeberg.org/ravachol/kew-data.


- Clickable songs/folders. By @ravachol.

- Scrollbar on lists. By @ravachol.

- Always logs errors. Linux/FreeBSD: $HOME/.local/state/kew/logs. macOs: /Library/Logs/kew. Windows: LOCALAPPDATA/kew/logs. By @ravachol.

- Replace minimp4 with libmp4, because minimp4 has the wrong license for Fedora. libmp4 is vendored and under BSD-3-Clause license: https://github.com/Parrot-Developers/libmp4. By @ravachol. Suggested by @bkmgit.

- .Mp4 file support. A side effect of switching lib. By @ravachol.

- Add ability to name playlist. By @ravachol.

- Add support for parsing embedded lyrics from M4A files, By @Quillenar-dev.

- When album and artist is missing, use folder names as fallback. By @ravachol. Suggested by @theDyze.

- Remove number + g / number + ENTER for playing a numbered song on the playlist. It's just complicated to implement with termbox2.

- Faster seek on very long files. By @ravachol. Reported by @theDyze.

- Set save repeat/shuffle settings default to off. By @ravachol. Suggested by @werdahias.

- Reduced the max limit of files to sort when there's no song number, from 256 to 40. This should make playing directories faster for people with vig folders of unsorted files. By @ravachol. Reported by @Senal-D-A-Gunaratna.

#### Bug fixes

- Windows resize crash. By @ravachol.

- Windows: small cover images. By @ravachol. Reported by @theDyze.

- Displays non-square covers correctly, not small. By @ravachol.

- Fixes error.log produced in the wrong directory. By @ravachol. Found by @C0LD-96.

- Better fix for end of list crash on Ubuntu/Wezterm 4.1.7, the previous one could break gapless playback. By @ravachol.

## kew 4.1.8

- Fixes end of list crash on Ubuntu/Wezterm. By @ravachol. Reported by @gedankenstuecke. Thanks also to @petoem.

## kew 4.1.7

- Fixes image rendering error on gnome terminal. By @ravachol. Reported by @Erwin-Iosef.

## kew 4.1.6

- Look for themes/layouts in fallback /usr/share/kew  if they are not found using PREFIX. Fixes problem with packaging kew.  By @ravachol. Reported by @Erwin-Iosef.

- Use exec 'cp' command for copying instead of a copy function. By @ravachol.

- Fix resize crash. By @ravachol. Found by @thedyze.

- Don't re-render all the time while resizing. By @ravachol.

- Lyrics page now returns you to previous view not track view. By @petoem.

#### Sponsors

Thanks to new sponsor rei for their support!

## kew 4.1.4

- Added proper installer for Windows.

## kew 4.1.3

- Change discord integration to opt-in/off by default, byt popular request.

## kew 4.1.2

- Fixes issue with installing on FreeBSD.

## kew 4.1.1

- Fixes issue that affected homebrew tests.

## kew 4.1.0

kew 4.1 adds custom layouts, auto-resume, crossfade, an improved visualizer.

kew is also available on Windows now.

The sound system was rewritten in v4.0 and in this version the UI system has been rewritten using the MVU pattern. There are still smaller areas that need improvement, but most of the app is now in a much better shape.

### Enhancements

### Layouts

It's now possible to change how kew looks. It's as minimal as possible, the syntax for layouts is very simple and the files are small. More info in [LAYOUTS-HOWTO.md](https://codeberg.org/ravachol/kew/src/branch/main/layouts/LAYOUTS-HOWTO.md).

By @ravachol.

### Crossfade (experimental)

  Crossfade can be toggled on or off and affects the end of the song, or initiated on demand.

  Four new commands:

  z = Toggle crossfade on

  shift+d = Quick crossfade

  shift+f = Medium crossfade

  shift+g = Slow crossfade

  New settings:

  alwaysCrossfade

  fadeEnterSongMs // Tells kew to start fading x milliseconds into the next song.

  fadeQuickMs

  fadeMediumMs

  fadeSlowMs

  By @ravachol.

### AutoResume.

Persists playback state between sessions, on by default.

autoResume=1

By @ravachol. Suggested by @thbemme.

### New colorful spectrum visualizer modes.

"Party Mode" is the default option. Cycle by pressing 'v'.

  Visualizer modes: 0=lighten, 1=flat, 2=reversed lighten, 3=party, 4=vibrant, 5=lum vibrant, 6=binning, 7=off.

By @emptyhead41.

### New album color mode that uses up to 4 album colors

It's all defined in themes that you can edit. Also these 4 album colors can be used in any theme. Mix and match!

By @ravachol, building on @emptyhead41's palettes.

### New theme pack and Improved Themes.

Nord and Nanagawa themes have been added, plus both the new album colors themes.

Also all existing themes have been worked on and make a bit more sense now, and use colors more sparsely.

By @ravachol.

### Scrolling lyrics on the lyrics page

By @petoem. Suggested by @kewIT.

### Other enhancements

- Albums get sorted by metadata tracknumber, if the files aren't numbered. By @Moksh-Parikh.

- New setting coverstyle, which let's you decide how Chafa should render the covers. By @netodosrjoao.

- New setting collapseTopLevel. Hides albums (sub-directories) in library view. By @ravachol. Suggested by @souljedi.

- New settings simpleTimeStatus. Hides kHz and bitrate from the time line in track view. By @ravachol.

- New color mode Neutral. Loads the neutral theme.

- Optimized sorting. Should be a big improvement on slow disks. By @ravachol. Reported by @greguti.

- Better handling of repeat states and song switching if there's only one song. By @ravachol and @LeahTheSlug.

- New visualizer color mode, flat colors. By @ravachol.

- New time line on track view that uses less info is now default. To enable the one with bitrate and kHz numbers, set simpleTimeStatus=0. By @ravachol.

- New desktop shortcut and icon, that installs with kew. By @ravachol.

- You can now access the lyrics page (press 'm') from any view. By @ravachol.

- Lrc files don't need to be named exactly as the song file anymore. By @toasteeeer.

- Playlist position and total songs now appear on the time line in track view. By @ravachol. Suggested by @thedyze.

#### Bug fixes

- Regression bug: Songs that can't be decoded are now cleanly skipped again. By @ravachol. Reported by @emptyhead41.

- Fix new settings in kewrc not being respected if they also appear in kewstaterc. By @ravachol.

- AAUDIO wasn't being used by miniaudio on Android/Termux. This is now fixed, and gives higher quality sound on Android. By @ravachol. Reported by @TNT4ME.

- Prevent slight glitch when pausing and switching tracks. When unpausing a bit of the old song played. By @ravachol. Reported by @LeahTheSlug. Thanks to @petoem for helping.

- Fix issue with wrong nesting in search in some situations. By @ravachol. Reported by @Moksh-Parikh.

- Fix issues with repeat list and track management. By @ravachol. Found by @LeahTheSlug.

- There were some issues with Chroma that emerged with as the launch of kew 4.0 which means you have to install a specific commit of Chroma recommended in the readme for it to work. And on top of that, the first commit that was recommended there wasn't reacting to audio. Now fixed and the commit in the readme should work.

- Exiting kew is no longer slow when you have a lot of music in the playlist. By @ravachol. Found by @Kuuube.

- Make sure CTRL+Z, fg and bg commands are handled properly. By @ravachol. Reported by @that_owl.

- Provide an error message with instructions when D-BUS is not available and kew is compiled with USE_DBUS=1. By @ravachol. Suggested by @ktnb-netbsd.
- Fix bug realted to immediate play from search view when playlist is shuffled. By @ravachol

#### Refactor

- Centralize PATH_MAX into common/path_max.h. By @hartalex.

#### Sponsors

Thank you to new sponsors @LTEder, @Lee, @rick, @Supporter, @tezoatlipoca and @enzawin for their generous contributions!

You can sponsor kew here:

Github Sponsors: https://github.com/sponsors/ravachol
Ko-Fi: https://ko-fi.com/ravachol

## 4.0.0 LOVE IS GONNA SAVE US EDITION

kew 4.0 brings ASCII visualizations and a redesigned audio module. There's also a discord integration, kew play \<path\> command, support for macOS media keys, AIFF support and more.

kew now has an official Arch Linux package and will soon also be on Android (Termux).

I want to take this opportunity to thank the package managers who showed up out of nowhere and were brave enough to support this project very, very early on, when it was just a piece of shit with some cool ideas. People like Matthias Geiger who maintains the packages for Debian, Ubuntu, Raspberry Pi, Kali and others. Agustin Ballesteros and Matteo Giordano for the two AUR packages. Yuri Victorovich for FreeBSD. Brett Carlock for Alpine Linux and all the others.

Now we also have Robin Candau on Arch Linux helping us. Thank you to you all and thank you also to all the others that I haven't had much contact with but we are very thankful to you as well.

Check out the Chroma Demo here: https://www.youtube.com/watch?v=Ql5ZKeaX2MQ. Benny Benassi is not affiliated with us.

- Ravachol

#### Enhancements

- The audio subsystem has been reworked and improved structurally, which among other things should make the audio smooth when the computer is under heavy load.  Lots of functions were removed/unified, and some issues fixed. This should make the flow of the program easier to understand for other coders as well. Please help us by reporting any issues with audio.

Everything to do with playing audio is now behind a facade: https://codeberg.org/ravachol/kew/src/branch/main/images/kew_architecture.png.

These changes were made to reduce the occurence of stuttering:
- kew now runs as a realtime scheduled app (SCHED_RR), but at a low priority.
- miniaudio period size increased to 200ms and number of periods to 4.
- much cleaner decode and audio callback logic with no locks.


- Chroma ASCII Visualizations.

This adds cool new ASCII visualizations to kew. It is not baked into kew and doesn't add bloat, but runs alongside it. So it requires that you install chroma separately if you want this. Chroma can be found here:
https://github.com/yuri-xyz/chroma.

Chroma is started from within kew. Just switch to track view and press c to cycle through visualizations. Press b to disable.

Thank you @yuri-xyz for helping out with this.

- Discord RPC integration. by @ravachol and @chrontax. Suggested by @Chmosha.

- kew play \<path\> \<path2\> command. by @Overionised. Suggested by @amigthea.

- Support for macOS media keys. By @Rohyme and @petoem.

- You can now dequeue m3u playlists and they are sorted first. By @feng1st.

- Lyrics page now centers the current lyric once it reaches the center of the screen. Suggested by @flashfire1001. Implemented by @Moksh-Parikh.

- Smoother gradient for non default sized spectrum visualizers. By @ravachol. Suggested by @Saijin_Naib.

- Added a Nix Flake. By @Kolby11. Suggested by @Ultrasquid9.

- Expandable directories in search view. By @ravachol. Suggested by @BIZZARE6.

- miniaudio bumped to version 0.11.24.

- Hide footer option, hideFooter=1. By @ravachol. Suggested by @gizzmoguy.

- Hide time status (elapsed seconds, song length and so on) option, hideTimeStatus=1. By @ravachol. Suggested By: Found a guy on reddit (u/haikuosextremist) who had this hidden in his kew.

- Add option to disable the stripping of track numbers from file names in the library: stripTrackNumbers=0. By @episvr.

- Add AIFF support. Suggested by @brikk42. By @ravachol.

- ClearListClearsAll option, which makes backspace clear the whole playlist including the playing song. By @feng1st.

- Non-square cover art is no longer stretched. Suggested by @that_owl. By @rudra-dhamecha.

#### Bug Fixes

- Do not strip the number from a song title if it's connected to an alphanumeric character, like '10th song.flac'. Suggested by @bholroyd.

- Fixed switching view via mouse leads to wrong view or no view is changed on macOS. By @petoem.

- Fixed finishing a repeated playlist while in track view puts you back in library view. By @petoem.

- Last line of lyrics duplicated in landscape mode. By @petoem. Reported by @LeahTheSlug.

- Fixed lyrics page not staying at the last line but jumping to the top. By @petoem. Reported by @LeahTheSlug.

- Fixed trim() segfaults on NetBSD 11 (sometimes). By @ravachol. Reported by @ktnb-netbsd.

- Fixed side cover on library view sometimes appearing at the bottom and not centered. Reported by @LeahTheSlug. By @petoem.

- Fixed cover not being fetched from files with uppercase extension (.MP3). By @ravachol.

- Fixed crash when pressing enter on a different song while audio is playing on Termux. Found by @robertkirkman. By @ravachol.

- Fixed crash on exit in Termux/Android. Found by @welpyes. By @ravachol.

- Improved and more efficient stripping of numbers on filenames. By @petoem.

- Fixed segfault sometimes when pressing u for update. Found by @petoem. By @petoem.

- Fix timestamp calculation in embedded lyrics. Found by @LeahTheSlug. By @ravachol.

- Fix playlist not loading in correct order on startup. By @ravachol

- Fix chinese lyrics characters not printed correctly. Found by @2863189117. By @ravachol.

#### Special Thanks

Special thanks to @LeahTheSlug and @petoem who have helped a great deal, and are now advisor and technical advisor respectively.

## 3.7.3

#### New Features

- Added support for USLT lyrics tag including USLT with embedded synchronized lrc content. Suggested by @gzemlevskiy17.

#### Bugfixes

- Change makefile and kew.c so that locale install dir derives from PREFIX. Found by @yurivict.

## 3.7.2

#### New Features

- kew play \<filepath\> , plays a file or a the contents of a directory. By @Overionised.

#### Bug Fixes

- Fix bug with running 'kew song' on macOS. Reported by @spacetime-labs.

## 3.7.1

#### Bug Fixes

- Fix screen was not getting cleared when switching views if hidesidecover was set to 1. Found by @bholroyd.

### 3.7.0

Biggest news in this release: Optimisations for large music collections/slow disks and a key binding/input handling overhaul.

- Optimisations: Faster loading of previous playlist. So if you are used to running kew all for instance this will be significantly faster, especially for people with large collections. The new method should be up to 20 times faster for loading a big last used playlist.

- The library is now always cached. It scans the library only if the files have changed, which it checks at the top level. This will be much faster if you have music on a slow disk. But it's all still very simple, no database dependencies or anything, just a flat binary file with the bare essentials. It's not a lot of data: 1k songs = 60KiB on disk.

- Key binding overhaul: This allows for more advanced key bindings. You can now bind more keys and key combinations. The new format was suggested by @jaoh.

Som examples:

bind = +, volUp, +5%
bind = Shift+s, stop
bind = mouseMiddle, enqueueAndPlay

The old format config files will still work for the most part, but to see examples of the new style, delete your kewrc file.

- The help page will now fully reflect the keys you have bound.

- Handle both synchronized and unsynchronized vorbis lyrics. Suggested by @hiruocha.

- Auto-scrolling lyrics in the lyrics page for synced lyrics. Also added the ability to scroll lyrics manually. By @noiamnote.

- The app and readme has been translated into japanese and chinese. Thank you for help with the chinese translation @hiruocha.

- New theme: catpuccin mocha by @pixel-peeper.

- New theme: neutral, uses only the default foreground color.

- The cover is now visible on the left side on most views. Can be disabled by setting hideSideCover=1 in the config file.

- Reverted to being neutral in album color mode when no music is playing.

#### Bug Fixes

- Don't enqueue the .m3u files themselves when mass enqueueing.

- Fixes a bug related to certain types of mp3 files, where the song metadata wasn't switching in the UI. Found by: @Chromium-3-Oxide.

- Fixes a bug in library view where under some conditions, the position of the selected row could jump upwards.

- Made the path validation function less strict to avoid false positives. Reported by: DimaFyodorov.

- Removed hardcoded paths in Makefile to avoid conflicting paths. Found by @hpjansson.

- Fixed a few minor bugs with the library UI. Found by @bholroyd.

- Fixed full width characters not displayed in notifications. Found by @Chromium-3-Oxide.

#### Contributors

Thank you also especially to contributors @jaoh, @bholroyd, @LeahTheSlug, @Chromium-3-Oxide and @hpjansson, @Vafone for reporting many issues and helping out.

Thank you to @bholroyd for making the kew theme editor: https://bholroyd.github.io/Kew-tip/

Thank you to all the beta testers!

#### Sponsors

Thank you to Christian Mummelthey, imalee.sk and @sandrock. for their donations.

### 3.6.4

- Fixed 'kew theme' command.

- Add support for vorbis lyrics for FLAC/Ogg/Opus files. We now have .lrc file support, SYLT mp3 lyrics support and now these. Should cover most cases.

### 3.6.3

- Fixed issue on termux for people who don't have faad installed.

- If run with song arguments starts in track view like it's supposed to.

- Fixed song loading instability with flac and mp3.

### 3.6.2

- Fix kew not exiting cleanly on android.

- Fix update library from cache resulting in error.

### 3.6.1

- Fixed build issue on termux.

### 3.6.0

![kew logo](https://codeberg.org/ravachol/kew/media/branch/main/images/logo.png)

- kew now has a real logo and a tagline: "MUSIC FOR THE SHELL".

- We now also have a color associated with kew, which is red: #de2b4d.

- This color is now the default if you are not playing anything and are using album colors.

- The welcome screen that appears when the path is not set has been given much love.

- Song lyrics support through .lrc files. These need to already be on your computer. By @Rioprastyo17

- Song lyrics support through SYLT id3 tags. By @dandelion-75.

- Watch timestamped lyrics in track view or press 'm' in the same view for full page lyrics. By @ravachol.

- Bumped miniaudio to version v0.11.23 which among other things fixes a bug with some versions of mp3. By @hypercunx.

- Code cleanup, improved internal structure by A LOT and removed all globals among other things. There are still a bunch of little inconsistencies to work on, naming conventions and so on, but for the most part, I'm very pleased with the progress.

- There's now a diagram of kew's architecture included for devs who want to know how the internals are laid out.

- You can now finally set collaped paths such as ~/Music and they will be set that way in config. Suggested by @danielwerg.

- The config file is now respected and no longer changed by kew, only if you run kew path \<path\>. Instead there is a kewstaterc file in ~/.local/state that keeps the variables that can change in-app, these override what's in kewrc. Suggested by @danielwerg.

- Dropped Nerd Fonts in favor of ⇉,⇇,↻,⇄ which are all unicode symbols. While Nerdfonts is neat it's too much trouble for users to install things and troubleshoot for just 4 slightly better symbols.

- kew now restarts if it's already running in a different window. This replaces the ugly message that instructs the user to run 'kill'. Suggested by @amigthea.

- Gradients are now enabled when using themes, not just when using album colors. It's the little things that count.

- Playlist max files limit raised to 50k songs. Suggested by: @Saijin_Naib.

#### Bug Fixes

- Path is expanded correctly when providing it through the first screen that let's you choose a path.

- Don't create ~/.config/kew/themes dir if there are no themes to be copied (user hasn't done sudo make install).

- Fixed a bug with the library cache ids that was introduced in the last version.

- Fixed a build issue on some versions of macOS.

- Fixed an issue with replay gain being calculated in the wrong place.

### Sponsors

Thank you to for the generous donation @LTeder!

### 3.5.3

- Fixes a bug that affects the library cache. This bug has the effect of making startup times for kew be slower on already slow HDDs.


### 3.5.2

- Fixed line in cover being erased in landscape mode on some terminals. By @hartalex.

- Fixed long names no longer scrolling.

- Fixed cover in landscape mode jumping from line 1 to line 2 and back when resizing window.

### 3.5.1

- Fix issue/test on homebrew.

### 3.5.0

Now with themes and Android support

New in this release:

- Fully customizable colors

- Themes supporting both TrueColor RGB and the terminal 16-color palette

- Theme pack with 16 included themes

- Android support

- Fixed TTY flickering

- Improved search

#### Themes

Press t to cycle available themes.

To set a theme from the command-line, run:

kew theme themename (ie 'kew theme midnight')

Put themes in \~/.config/kew/themes (\~/Library/Preferences/kew/themes on macOS).

#### Android

I haven't looked at battery life aspects yet, but staying in library view will be easier on the battery than using track view with the visualizer. You can also press v to toggle the visualizer on or off.

#### TTY problems resolved

The flickering in TTY has been fixed. Btw, if you are on tty or have limited colors and font on your terminal, try pressing i (for other color modes), v (for visualizer off) and b (for ascii cover). That should make it look much more easy on the eye!

#### Move to Codeberg

We now have a repo on Codeberg and that will be the preferred repo going forward. But people will be welcome to contribute in whichever place they prefer. Except for PRs, PRs need to go to codeberg, develop branch.

#### OpenSuse

We are now back on openSuse, our package there hadn't been updated in a long time, due to openSuse not having faad lib.

We still need a Fedora package. We already have a RPM spec that @kazeevn added and everything.

Thank you to @welpyes for bringing up Termux and helping out with that, and @arcathrax for fixing the ultrawide monitor bug. Thank you to mantarimay for updating the openSuse library.

#### Sponsors and Donations Wanted

Thank you to a new sponsor, @BasedScience!

Please support this effort:
https://ko-fi.com/ravachol
https://github.com/sponsors/ravachol.

- Ravachol

#### New Features / Improvements

- Theme colors, both TrueColor and 16-color palette theming. Cycle by pressing 't'.


- Android compatibility! Please see ANDROID-INSTRUCTIONS.md for how to get kew on your phone. (@welpyes)

- Improved the search function so that albums are shown below an artist hit.

- Improved installation instructions for Fedora and openSuse in the README.

- Enabled the detection of FAAD2 (which handles m4a) on Fedora properly in the makefile.

- Made makefile compatible with openSuse Tumbleweed. The kew package has been updated on openSuse for the first time in a long time, thank you mantarimay (maintainer on openSuse).

- Added an icon indicating if the song is playing or paused before the title at the top when the logo is hidden.

- Shows the playlist from the first song (if it's in view), instead of always starting from the playing song. Suggested by @affhp.

- Improved the safety of various functions and addressed potential vulnerabilities.

- Don't make a space for the cover if there is none on landscape view.

- Improved the instructions in the help view.

#### Bug Fixes

- Fixed visualizer crashing the app on ultrawide monitors.

- Added null check for when exporting an empty playlist to .m3u.

- Prevent flickering when scrolling on TTY and likely on some other terminals as well.

- Search: fixed files being reordered when scrolling on macOS/kitty.

### 3.4.1

Adds a few minor bug fixes and you can now use playlists from the library view.

- Added ability to see and enqueue playlists (m3u and m3u8) from library view. By Ravachol. Suggested by Kansei994.

- Removed -flto from the makefile since it was causing compatibility problems, for instance Ubuntu 25.04.

- Removed ALAC file support due to CVEs in the Apple ALAC decoder: https://github.com/macosforge/alac/issues/22. By Ravachol. Reported by @werdahias.

#### Bug Fixes

- Fixed G key not bound for new config files. By @Chromium-3-Oxide.

- Fixed restarting from stop by pressing space bar only working once. By @ravachol. Found by @Chromium-3-Oxide.

- Fixed status/error message sometimes not being cleared. By @SynthSlayer. Found by @SynthSlayer.

- Fixed playlist sometimes starting from last song when enqueueing all by pressing "MUSIC LIBRARY". By @ravachol. Found by j-lakeman.

- Fixed fullwidth characters not being truncated correctly. By @ravachol. Found by Kuuuube.

- Fixed running kew --version to show the version screen along with the logo makes the logo have a really dark gradient that is barely readable on some terminals. By @ravachol. Found by @Chromium-3-Oxide.

### 3.4.0

- Landscape View (horizontal layout). Something that was long overdue. Widen the window and it automatically goes into landscape mode. By @Ravachol. Suggested by @Saijin-Naib.

- Added ability to switch views by using the mouse. By @Chromium-3-Oxide.

- Added ability to drag the progress bar using the mouse. Suggested by @icejix.

- Faster loading of library cache from file, for people with very large music collections.

- Show the actual keys bound to different views on the last row on macOS and show Shift+key instead of Sh+key for clarity. By @arcathrax.

- Added an indicator when the library is being updated. Suggested by @Saijin-Naib.

- Now (optionally) sets the currently playing track as the window title. By @Chromium-3-Oxide. Suggested by @Saijin-Naib.

- Added back the special playlist, but renamed as the kew favorites playlist. This is a playlist you can add songs to by pressing "."." while the song is playing. Requested by @nikolasdmtr.

#### Bug Fixes

- Don't strip numbers from titles when presenting the actual title taken from metadata. We still strip numbers like 01-01 from the beginning of filenames before presenting them though.

- Reset clock when resuming playback when stopped. Found by @Knusper.

- Better way of checking for embedded opus covers, some covers weren't detected. Reported by @LeahTheSlug.

- Better way of extracting ogg vorbis covers. Reported by @musselmandev.

- Fixed 'kew all' not being shuffled if 'save repeat and shuffle settings' was turned on. By @j-lakeman.

### 3.3.3

- Don't show zero's for hours unless the duration is more than an hour long.

- Show shuffle, repeat settings even if last row not visible.

- Better handling of comments in config file.

- Volume settings now follow a more conventional pattern where it increases or decreases based directly on the system output, instead of being relative to maximum output. Was able to remove a lot of code related to getting system volume on linux and macOS. Suggested by @arcathrax.

- Escape for quit is no longer hard coded and can be disabled or changed in the settings file. Suggested by @0023-119.

- Page Up and Page Down for scrolling are no longer hard coded and can be changed in the settings file. Suggested by The Linux Cast.

- Remove special playlist function. It's kew's most odd feature and confuses people because they think it's related to the normal saving playlist function. Plus nobody has ever mentioned using it.

- Tmux + kitty and Tmux + foot now displays images correctly. Reported by @amigthea and @acdcbyl.

#### Bug Fixes

- Fixed "ghost" visualizer bars showing up at higher frequencies in a zoomed out terminal window. Reported by @Chromium-3-Oxide.

- Fixed bug in library related to handling of sub-directories several levels deep.

- Fixed volume up/down not working when audio interface plugged in on macOS. Reported by @arcathrax.

- Fixed bug with library cache setting not being remembered. Reported by @Saijin-Naib.

### 3.3.2

- Remove -lcurl from makefile.

### 3.3.1

Removal of Internet Radio Feature:
We have decided to remove the internet radio feature from this release. This decision was made after careful consideration of stability and security concerns.

Why This Change:
To focus on core functionality. By removing the internet radio feature, we can concentrate on making the core music player really high quality, and making kew a more enjoyable experience.

Security and Stability:
It has been challenging addressing issues related to the internet radio feature. Removing it allows us to focus on other aspects of the application without compromising its stability and security.

To summarize: By removing internet access completely from kew, we can make it a simple, secure and robust tool much more easily.

- Also Fixes an issue with visualizer height on macOS.

### 3.3.0

- Reworked the visualizer to make it have more punch and to make higher frequency value changes more visible. The visualizer now also runs at 30fps instead of 60fps. 60 fps was just at odds with kew's very low system requirements profile, and we want kew to consume very little resources. The lower framerate cuts the cpu utilization in half when in track view with no big noticeable differences.

- Added webm support. Suggested by @Kuuuube.

- kew now remembers the playlist between sessions, unless you tell it to load something else.

- Added a new setting, visualizerBarWidth. 0=Thin,1=Fat (twice as wide bars) or 2=Auto (depends on the window size. the default). Also line progressbar is now the default, mainly because it looks better with fat bars.

- The appearance of the progress bar can now be configured in detail. There's even a pill muncher mode, where this round guy eats everything in his path. There are commented out examples in the kewrc so you can go back to the old look, if you don't like the new. By @Chromium-3-Oxide.

- Gradient in library and playlist that makes the bottom rows a bit darker when using album colors.

- Replay gain source can now be set in the config file. 0 = track, 1 = album or 2 = disabled. Suggested by @ksushagryaznaya.

- Logging to error.log is now enabled if you run make DEBUG=1.

- Prevent Z,X,C,V,B,N to trigger view changes in search or radio search if not on macOS. These are the shortcuts that are used instead of the F1-F7 keys on macOS, because there F-keys don't always mean F-functions. Delete the config file kewrc if you want to type uppercase letters in search.

- Now saves repeat and shuffle settings betweens sessions. This can be turned off in the settings file.

#### Bug Fixes

- Fixed a format conversion issue with the visualizer.

- The clock wasn't getting reset completely when restarting songs after seeking or when using alt+s to stop. Found by @Chromium-3-Oxide and @Kuuuube.

- Fixed ascii cover image being too narrow on gnome terminal.

- Fixed error (invalid read 8 bytes) when using backspace to clear a stopped playlist.

- Gave the last row more minimum space.

- Fixed bug where on some terminals when in a small window and visualizer disabled, the time progress row would get repeated.

- Removed a use-after-unlock race in radio search.

- Eliminated memory leak on radio search cancel by switching to cooperative thread cancellation (stop flag) instead of pthread_cancel.

### 3.2.0

Now with a mini-player mode, a braille visualizer mode, a favorites list for radio stations, scrolling names that don't fit, the visualizer running at 60 fps, and much more!

- New mini-player mode. Make the window small and it goes into this mode. Suggested by @HAPPIOcrz007.

- The visualizer now runs at 60 fps instead of 10, making it much smoother. The rest of the ui runs slower much like before to save on system resources.

- The visualizer can now be shown in braille mode (visualizerBrailleMode option in kewrc config file).

- Track progress can now be shown as a thin line instead of dots.

- Now shows sample rate and if relevant, bitrate, in track view.

- A favorites list for radio stations. It's visible when the radio search field is empty.

- Audio normalization for flac and mp3 files using replay gain metatags. Suggested by @endless-stupidity.

- Long song names now scroll in the library and playlist. Suggested by @HAPPIOcrz007.

- Press o to sort the library, either showing latest first or alphabetically. Suggested by @j-lakeman.

- Radio search now refreshes the list as radio stations are found, making it less "laggy".

- Track view works with radio now.

- Added a stop command (shift+s). Space bar is play as before.

- Removed the playback of tiny left overs of the previous song, when pausing and then switching song.

- Added bitrate field to radio station list.

- Added support for fullwidth characters.

- Added repeat playlist option. Suggested by @HAPPIOcrz007.

- Added option to set the visualizer so that the brightness of it depends on the height of the bar. By @Chromium-3-Oxide.

- Added config option to disable mouse (in kewrc file). By @Chromium-3-Oxide.

- Previous on first track now resets the track instead of stopping.

- Code cleanup. By @Chromium-3-Oxide.

#### Bug Fixes

- Fixed deadlock when quickly and repeatedly starting a radio station.

- Fixed bug with previous track with shuffle enabled. Found by @GuyInAShack.

- Fixed bug with moving songs around, there was a case where it wasn't rebuilding the chain and the wrong song would get played.

- Fixed bug with alt + mouse commands not working.  By @Chromium-3-Oxide.

### 3.1.2

- Fix radio search sometimes freezing because of an invalid radio station URL. Found by joel. by @ravachol.

- Added ability to play a song directly from the library (instead of just adding it to the playlist) by pressing Alt+Enter. Suggested by @PrivacyFriendlyMuffins. By @ravachol.

- Added ability to disable the glimmering (flashing) last row. By @Chromium-3-Oxide.

### 3.1.1

- Reverts the command `kew path` to its previous behavior (exit on completion), which enables some automated tests to function again. By @ravachol.

### 3.1.0

Now with internet radio, mouse support and ability to move songs around in the playlist.

#### Dependencies:

- New dependency on libcurl.

#### Changes:

- Added Internet radio support.
  MP3 streams only so far, but the vast majority of streams are MP3 streams in the database we are using, others are excluded.
  Press F6 for radio search or Shift+B on macOS. By @ravachol.

- Added mouse support.
  Use the middle button for playing or enqueueing a song. Right button to pause. This is configurable with plenty of options. By @Chromium-3-Oxide.

- Move songs up and down the playlist with t and g. By @ravachol. Suggested By @HAPPIOcrz007.

- Added support for m4a files using ALAC decoder. By @ravachol.

- When the program exits previous commands and outputs are restored. By @DNEGEL3125.

- Clear the entire playlist by pressing backspace. By @mechatour.

- Added support for wav file covers. By @DNEGEL3125.

- Made the app do less work when idle. By @ravachol.

- The currently playing track is now underlined as well as bolded, because bold weight wasn't working with some fonts. Found By @yurivict. By @ravachol.

- Added logic that enables running raw AAC files (but not HE-AAC). By @ravachol.

- Added debugging flag to the makefile. Now to run make with debug symbols, run:
  make DEBUG=1 -ij4.

- It's now possible to remove or alter the delay when printing the song title, in settings. By @Chromium-3-Oxide.

- Added the config option of quitting after playing the playlist, same as --quitonstop flag. By @Chromium-3-Oxide.

- Improved error message system. By @ravachol.

- Reenabled seeking in ogg files. By @ravachol.

#### Bug Fixes:

- Fixed cover sometimes not centered in wezterm terminal. By @ravachol.

- Fixed setting path on some machines doesn't work, returns 'path not found'. Found by @illnesse.

- Fixed crash when in shuffle mode and choosing previous song on empty playlist. Found by @DNEGEL3125.

- Fixed crash sometimes when pressing enter in track view. By @ravachol.

- Fixed ogg vorbis playback sometimes leading to crash because there was no reliable way to tell if the song had ended. By @ravachol.

- Fixed opus playback sometimes leading to crash because of a mixup with decoders. By @ravachol.

- Uses a different method for detecting if kew is already running since the previous method didn't work on macOS. By @DNEGEL3125.

- Prevent the cover from scrolling up on tmux+konsole. Found by @acdcbyl. By @ravachol.

- Fix cursor sometimes not being in the right place when switching m4a files. Found by @LeahTheSlug. By @ravachol. Thanks to @rudra-dhamecha for help.

- Fix holding enter on track view causes skipping. Found by @LeahTheSlug. By @ravachol.

#### Special Thanks To These Sponsors:

- @SpaceCheeseWizard
- @nikolasdmtr
- *one private sponsor*

### 3.0.3

- Fixed buffer redraw issue with cover images on ghostty.

- Last Row is shown in the same place across all views.

- The library text no longer shifts one char to the left sometimes when starting songs.

- Fixed minor bug related to scrolling in library.

- Fixed bug related to covers in ascii, on narrow terminal sizes it wouldn't print correctly. Found by @Hostuu.

- Minor UI improvements, style adjustments and cleaning up.

- Added play and stop icon, and replaced some nerdfont characters with unicode equivalents.

- Disabled desktop notifications on macOS. The macOS desktop notifications didn't really gel well with the app, and the method used was unsafe in the long run. A better way to do it is by using objective-c, which I want to avoid using.

### 3.0.2

- You can now enqueue and play all your music (shuffled) in library view, by pressing MUSIC LIBRARY at the top.

- Removed dependency on Libnotify because its' blocking in nature, and some users were experiencing freezes. Instead dbus is used directly if available and used with timeouts. Reported by @sina-salahshour.

- Fixed bug introduced in 3.0.1 where songs whose titles start with a number would be sorted wrong.

- Fixed music library folders containing spaces weren't being accepted. Found by @PoutineSyropErable.

- Fixed bug where after finishing playing a playlist and then choosing a song in it, the next song would play twice.

- Fixed kew all not being randomized properly. Found by @j-lakeman.

- Fixed useConfigColors setting not being remembered. Found by @j-lakeman.

- Added AUTHORS.md, DEVELOPERS.md and CHANGELOG.md files.

- Dependencies Removed: Libnotify.

### 3.0.1

- Uses safer string functions.

- Fixed bug where scrolling in the library would overshoot its place when it was scrolling through directories with lots of files.

- Fixed mpris/dbus bug where some widgets weren't able to pause/play.

- Fixed crash when playing very short samples in sequence. Found by @hampa.

- Fixed order of songs in library was wrong in some cases. Found by @vincentcomfy.

- Fixed bug related to switching songs while paused.

- Fixed bug with being unable to rewind tracks to the start. Found by @INIROBO.

- Seek while paused is now disabled. Problems found by @INIROBO.

### 3.0.0

This release comes with bigger changes than usual. If you have installed kew manually, you need to now install taglib, ogglib and, if you want, faad2 (for aac/m4a support) for this version (see the readme for instructions for your OS).

- kew now works on macOS. The default terminal doesn't support colors and sixels fully, so installing a more modern terminal like kitty or wezterm is recommended.

- Removed dependencies: FFmpeg, FreeImage.

- Added Dependencies: Faad2, TagLib, Libogg.

- These changes make kew lighter weight and makes it faster to install on macOS through brew.

- Faad2 (which provides AAC decoding) is optional. By default, the build system will automatically detect if faad2 is available and include it if found.

- More optimized and faster binary. Thank you @zamazan4ik for ideas.

- Better support of Unicode strings.

- Case-insensitive search for unicode strings. Thank you @valesnikov.

- Fixed makefile and other things for building on all arches in Debian. Thank you so much @werdahias.

- More efficient handling of input.

- Added support for .m3u8 files. Thank you @mendhak for the suggestion.

- Fixed bug where switching songs quickly, the cover in the desktop notification would remain the same.

- Fixed issue with searching for nothing being broken. Thank you @Markmark1!

Thank you so much @xplshn, @Vafone and @Markmark1 for help with testing.

### 3.0.0-rc1

This release comes with bigger changes than usual. If you have installed kew manually, you need to now install taglib, ogglib and, if you want, faad2 (for aac/m4a support) for this version (see the readme for instructions for your OS).

- kew now works on macOS. The default terminal doesn't support colors and sixels fully, so installing a more modern terminal like kitty or wezterm is recommended.

- Removed dependencies: FFmpeg, FreeImage

- Added Dependencies: Faad2, TagLib, Ogglib

- These changes makes kew lighter weight and makes it faster to install on macOS through brew.

- Faad2 (which provides AAC decoding) is optional! By default, the build system will automatically detect if faad2 is available and include it if found. Disable with make USE_FAAD=0.

- More optimized and faster binary. Thank you @zamazan4ik for ideas.

- Better support of Unicode strings.

- Fixed makefile and other things for building on all arches in Debian. Thank you @werdahias.

- More efficient handling of input.

- Added support for .m3u8 files. Thank you @mendhak for the suggestion.

- Fixed bug where switching songs quickly, the cover in the desktop notification would remain the same.

Thank you @xplshn and @Markmark1 for help with testing.

Big thanks to everyone who helps report bugs!

### 2.8.2


- Fixed issue with building when libnotify is not installed.

- Fixed build issue on FreeBSD.


### 2.8.1

New in this version:

- Much nicer way to set the music library path on first use.

- Checks at startup if the music library's modified time has changed when using cached library. If it has, update the library. Thanks @yurivict for the suggestion.

- Improved search: kew now also shows the album name (directory name) of search results, for clarity.

- You can now use TAB to cycle through the different views.

- There's now a standalone executable AppImage for musl x86_64 systems. Thank you to @xplshn and @Samueru-sama for help with this.

Bugfixes and other:

- Added missing include file. Thank you @yurivict.

- Don't repeat the song notification when enqueuing songs. A small but annoying bug that slipped into the last release.

- Fixed issue where kew sometimes couldn't find the cover image in the folder.

- Better handling of songs that cannot be initialized.

- Removed support for .mp4 files so as to not add a bunch of video folders to the music library. Thanks @yurivict for the suggestion.

- Made the makefile compatible with Void Linux. Thank you @itsdeadguy.

- Cursor was not reappearing in some cases on FreeBSD after program exited. Thank you @yurivict.

- Fixed slow loading UI on some machines, because of blocking desktop notification. Thanks @vdawg-git for reporting this.

Thank you to @vdawg-git for helping me test and debug!

Thank you also to @ZhongRuoyu!

### 2.8

New Features:

- Much nicer way to set the music library path on first use.

- Checks at startup if the music library's modified time has changed when using cached library. If it has, update the library. Thanks @yurivict for the suggestion.

- Improved search: kew now also shows the album name (directory name) of search results, for clarity.

- You can now use TAB to cycle through the different views.

- There's now a standalone executable AppImage for musl x86_64 systems. Thank you to @xplshn and @Samueru-sama for help with this.

Bugfixes and other:

- Don't repeat the song notification when enqueuing songs. A small but annoying bug that slipped into the last release.

- Fixed issue where kew sometimes couldn't find the cover image in the folder.

- Better handling of songs that cannot be initialized.

- Removed support for .mp4 files so as to not add a bunch of video folders to the music library. Thanks @yurivict for the suggestion.

- Made the makefile compatible with Void Linux. Thank you @itsdeadguy.

- Cursor was not reappearing in some cases on FreeBSD after program exited. Thank you @yurivict.

- Fixed slow loading UI on some machines, because of blocking desktop notification. Thanks @vdawg-git for reporting this.

Thank you to @vdawg-git for helping me test and debug!

### 2.7.2

- You can now remove the currently playing song from the playlist. Thank you @yurivict for the suggestion. You can then press space bar to play the next song in the list.

- Scrolling now stops immediately after the key is released.

- Better reset of the terminal at program exit.

- MPRIS widgets are now updated when switching songs while paused.

- When pressing update library ("u"), it now remembers which files are enqueued.

- No more ugly scroll back buffer in the terminal.

Btw, there is a bug in the KDE Media Player Widget which locks up plasmashell when certain songs   play (in any music player). If you are having that problem, I suggest not using that widget until you have plasmashell version 6.20 or later. Bug description: https://bugs.kde.org/show_bug.cgi?id=491946.

### 2.7.1

- Added missing #ifdef for libnotify. This fixes #157.

### 2.7

This release adds:
	- Complete and corrected MPRIS implementation and support of playerCtl, except for opening Uris through mpris.
	- Libnotify as a new optional dependency.
	- Fixes to many minor issues that have cropped up.

- Proper MPRIS and PlayerCtl support. Set volume, stop, seek and others now work as expected. You can also switch tracks while stopped or paused now. Everything should work except openUri and repeat playlist which are not available for now.

- New (optional) dependency: Libnotify. In practice, adding libnotify as a dependency means browsing through music will no longer make desktop notifications pile up, instead the one visible will update itself. Thank you, @kazemaksOG, this looks much better. kew uses libnotify only if you have it installed, so it should if possible be an optional thing during installation.

- Allows binding of other keys for the different ui views that you get with F2-F6.

- Removed the option to toggle covers on and off by pressing 'c'. This led to confusion.

- Removed build warning on systems with ffmpeg 4.4 installed.

- Only run one instance of kew at a time, thanks @werdahias for the suggestion.

- If you exit the kew with 0% volume, when you open it next time, volume will be at 10%. To avoid confusion.

- Handle SIGHUP not only SIGINT.

- Prints error message instead of crashing on Fedora (thanks @spambroo) when playing unsupported .m4a files. This problem is related to ffmpeg free/non-free versions. You need the non-free version.

- Fixed issue where special characters in the song title could cause mpris widgets to not work correctly.

### 2.6

- New command: "kew albums", similar to "kew all" but it queues one album randomly after the other. Thank you @the-boar for the suggestion.

- Fixed bug where sometimes kew couldn't find a suitable name for a playlist file (created by pressing x).

- Made it so that seeking jumps in more reasonable smaller increments when not in song view. Previously it could jump 30 seconds at a time.

- Rolled back code related to symlinked directories, it didn't work with freebsd, possibly others.

### 2.5.1

- Fixed bug where desktop notifications could stall the app if notify-send wasn't installed. Thank you @Visual-Dawg for reporting this and all the help testing!

- Search: Removed duplicate search result name variable. This means search results will now have a very low memory footprint.

- Symlinked directories should work better now. Works best if the symlink and the destination directory has the same name.

### 2.5

- Fuzzy search! Press F5 to search your library.

- You can now quit with Esc. Handy when you are in search view, because pressing 'q' will just add that letter to the search string.

- Fixed issue where after completing a playthrough of a playlist and then starting over, only the first song would be played.

- Fine tuning of the spectrum visualizer. Still not perfect but I think this one is better. I might be wrong though.

- Fixed issue where debian package tracker wasn't detecting LDFLAGS in the makefile.

- Made scrolling quicker.

### 2.4.4

- Fixed no sound playing when playing a flac or mp3 song twice, then enqueuing another.

- Don't save every change to the playlist when running the special playlist with 'kew .', only add the songs added by pressing '.'.

- Removed compiler warning and a few other minor fixes.

### 2.4.3

- Fixed covers not being perfectly square on some terminals.

- Fixed playlist selector could get 'stuck' after playing a long list.

- Code refactoring and minor improvements to playlist view.

- Moved the files kewrc and kewlibrary config files from XDG_CONFIG_HOME into XDG_CONFIG_HOME/kew/, typically ~/.config/kew.

### 2.4.2

- Fixed a few issues related to reading and writing the library.

### 2.4.1

- Improved album cover color mode. Press 'i' to try this.

- To accelerate startup times, there is now a library cache. This feature is optional and can be enabled in the settings file (kewrc). If the library loading process is slow, you'll be prompted to consider using the cache.

- You can now press 'u' to update the library in case you've added or removed songs.

- Faster "kew all". It now bases its playlist on the library instead of scanning everything a second time.

- Fixed when running the special playlist with "kew .", the app sometimes became unresponsive when adding / deleting.

- Code refactoring and cleanup.

### 2.4

- Much faster song loading/skipping.

- New settings: configurable colors. These are configured in the kewrc file (in ~/.config/ or wherever your config files are) with instructions there.

- New setting: hidehelp. Hides the help text on library view and playlist view.

- New setting: hidelogo. Prints the artist name as well as the song title at the top instead of a logo.

- Fixed an issue with shuffle that could lead to a crash.

- Fixed an issue where it could crash at the end of the playlist.

- Fixed an issue where in some types of music libraries you couldn't scroll all the way to the bottom.

- Fixed notifications not notifying on songs with spaces in cover art url.

- Fixed sometimes not being able to switch song.

- Further adjustments to the visualizer.

- .aac and .mp4 file support.

- New option: -q. Quits right after playing the playlist (same as --quitonstop).

- Improved help text.

### 2.3.1

- The visualizer now (finally!) works like it's supposed to for all formats.

- Proper clean up and restore cursor when using CTRL-C to quit the app.

- Don't refresh track view twice when skipping to the previous song.

### 2.3

- Notifications of currently playing song through notify-send. New setting: allowNotifications. Set to 0 to disable notifications.

- Fixed an issue that could lead to a crash when switching songs.

- Fixed an issue with switching opus songs that could lead to a crash.

- Plus other bug fixes.

### 2.2.1

- Fixed issue related to enqueuing/dequeuing the next song.

- Some adapting for FreeBSD.

### 2.2.1

- Fixed issue related to enqueuing/dequeuing the next song.

- Some adapting for FreeBSD.

### 2.2

- This update mostly contains improvements to stability.

- M4a file decoding is no longer done by calling ffmpeg externally, it's (finally) done like the other file formats. This should make kew more stable, responsive and it should consume less memory when playing m4a files.

- kew now starts the first time with your system volume as the volume, after that it remembers the last volume it exited with and uses that.

- kew now picks up and starts using the cover color without the user having to first go to track view.

### 2.1.1

- Fixed a few issues related to passing cover art url and length to mpris. Should now display cover and progress correctly in widgets on gnome/wayland.

### 2.0.4

- You can now add "-e" or "--exact" in your searches to return an exact (not case sensitive) match. This can be helpful when two albums have a similar name, and you want to specify you want one or the other.

  Example: kew -e basement popstar.

- Fixed issue where pressing del on the playlist changed view to track view.

### 2.0.3

- Fixed issue where sometimes the last of enqueued songs where being played instead of the first,

- F4 is bound to show track view, and shown on the last row, so that the track view isn't hidden from new users.

### 2.0.1

- New view: Library. Shows the contents of the music library. From there you can add songs to the playlist.

- Delete items from the playlist by pressing Del.

- You can flip through pages of the library or playlist by pressing Page Up and Page Down.

- Starting kew with no arguments now takes you to the library.

- After the playlist finishes playing, the library is shown, instead of the app exiting.

- To run kew with all songs shuffled like you could before, just type "kew all" in the terminal.

- Running kew  with the argument --quitonstop, enables the old behavior of exiting when finished.

- Removed the playlist duration counter. It caused problems when coupled with the new features of being able to remove and add songs while audio is playing.

- New ascii logo! This one takes up much less space.

- kew now shows which song is playing on top of the library and playlist views.

- Volume is now set at 50% at the start.

- Also many bug fixes.

### 1.11

- Now shows volume percentage.

- Fixed bug where on a small window size, the nerdfonts for seeking, repeat and shuffle when all three enabled could mess up the visualizer.

### 1.10

- Improved config file, with more information on how to make key bindings with special keys for instance.

- Changing the volume is now for just kew, not the master volume of your system.

- Switching songs now unpauses the player.

- Fixed issue of potential crash when uninitializing decoders.

### 1.9

- Fixed a potential dead-lock situation.

- Fixed one instance of wrong metadata/cover being displayed for a song on rare occasions.

- Fixed an issue that could lead to a crash when switching songs.

- Fixed issue of potential crash when closing audio file.

- Fixed playlist showing the previous track as the current one.

- Much improved memory allocation handling in visualizer.

- Playlist builder now ignores hidden directories.

### 1.8.1

- Fixed bugs relating to showing the playlist and seeking.

- Fixed bug where trying to seek on ogg files led to strange behavior. Now seeking in ogg is entirely disabled.

- Fixed bug where kew for no reason stopped playing audio but kept counting elapsed seconds.

- More colorful visualizer bars when using album cover colors.

### 1.8

- Visualizer bars now grow and decrease smoothly (if your terminal supports unicode).

### 1.7.4

- Kew is now interactive when paused.

- Fixed issue with crashing after a few plays with repeat enabled.

- Deletes cover images from cache after playing the file.

### 1.7.3

- Fixed issue with crash after seeking to the end of songs a few times. A lot was changed in 1.6.0 and 1.7.0 which led to some instability.

### 1.7.2

- Introduced Nerd Font glyphs for things like pause, repeat, fast forward and so on.

- More fixes.

### 1.7.1

- Fixes a few issues in 1.7.0

### 1.7.0

- Added decoders for ogg vorbis and opus. Seeking on ogg files doesn't yet work however.

### 1.6.0

- Now uses miniaudio's built-in decoders for mp3, flac and wav.

### 1.5.2

- Fix for unplayable songs.

### 1.5.1

- Misc issues with input handling resolved.

- Faster seeking.

### 1.5

- Name changed to kew to resolve a name conflict.

- Fixed bug with elapsed seconds being counted wrong if pausing multiple times.

- Fixed bug with segfault on exit.

### 1.4

- Seeking is now possible, with A and D.

- Config file now resides in your XDG_CONFIG_HOME, possibly ~/.config/kewrc. You can delete the one in your home folder after starting this version of cue once.

- Most key bindings are now configurable.

- Singing more visible in the visualizer.

- Better looking visualizer with smoother gradient.

- Misc fixes.

- You can no longer press A to add to kew.m3u. instead use period.

### 1.3

- Now skips drm'd files more gracefully.

- Improvements to thread safety and background process handling.

- Misc bug fixes.

- Using album colors is now the default again.

### 1.2

- It's now possible to scroll through the songs in the playlist menu.

- Unfortunately this means a few key binding changes. Adjusting volume has been changed to +, -, instead up and down arrow is used for scrolling in the playlist menu.

- h,l is now prev and next track (previously j and k). Now j,k is used for scrolling in the playlist menu.

- Added a better check that metadata is correct before printing it, hopefully this fixes an occasional but annoying bug where the wrong metadata was sometimes displayed.

- Using profile/theme colors is now the default choice for colors.

### 1.1

- Everything is now centered around the cover and left-aligned within that space.

- Better visibility for text on white backgrounds. If colors are still too bright you can always press "i" and use the terminal colors, for now.

- Playlist is now F2 and key bindings is F3 to help users who are using the terminator terminal and other terminals who might have help on the F1 key.

- Now looks better in cases where there is no metadata and/or when there is no cover.

- The window refreshes faster after resize.

### 1.0.9

- More colorful. It should be rarer for the color derived from the album cover to be gray/white

- Press I to toggle using colors from the album cover or using colors from your terminal color scheme.

- Smoother color transition on visualizer.

### 1.0.8

#### Features:

- New Setting: useProfileColors. If set to 1 will match cue with your terminal profile colors instead of the album cover which remains the default.

- It is now possible to switch songs a little quicker.

- It's now faster (instant) to switch to playlist and key bindings views.

#### Bug Fixes:

- Skip to numbered song wasn't clearing the number array correctly.

- Rapid typing of a song number wasn't being read correctly..
### 1.0.7

- Fixed a bug where mpris stuff wasn't being cleaned up correctly.

- More efficient printing to screen.

- Better (refactored) cleanup.

### 1.0.6

- Fixed a bug where mpris stuff wasn't being cleaned up correctly

### 1.0.5

- Added a slow decay to the bars and made some other changes that should make the visualizer appear better, but this is all still experimental.

- Some more VIM key bindings:
	 100G or 100g or 100+ENTER -> go to song 100
	 gg -> go to first song
	 G -> go to last song

### 1.0.4

- Added man pages.

- Added a few VIM key bindings (h,j,k,l) to use instead of arrow keys.

- Shuffle now behaves like in other players, and works with MPRIS. Previously the list would be reordered, instead of the song just jumping from place to place, in the same list. Starting cue with 'cue shuffle \<text\>' still works the old way.

- Now prints a R or S on the last line when repeat or shuffle is enabled.

### 1.0.3

- cue should now cleanly skip files it cannot play. Previously this caused instability to the app and made it become unresponsive.

- Fixed a bug where the app sometimes became unresponsive, in relation to pausing/unpausing and pressing buttons while paused.

### 1.0.2:

- Added support for MPRIS, which is the protocol used on Linux systems for controlling media players.

- Added --nocover option.

- Added --noui option. When it's used cue doesn't print anything to screen.

- Now you can press K to see key bindings.

- Fixed issue with long files being cut off.

- Hiding cover and changing other settings, now clears the screen first.

- Fixed installscript for opensuse.

- Feature or bug? You can no longer raise the volume above 100%

- New dependency: glib2. this was already required because chafa requires it, but it is now a direct dependency of cue.
