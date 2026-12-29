#define _XOPEN_SOURCE 700

/**
* @file common_ui.c
* @brief Shared UI utilities and layout helpers.
*
* Contains reusable functions for drawing text, handling resizing,
* and rendering shared UI components across multiple screens.
*/

#include "common_ui.h"
#include "common/model.h"

#include "common/appstate.h"
#include "common/events.h"

#include "data/img_func.h"
#include "data/theme.h"

#include "ui/components.h"
#include "ui/control_ui.h"

#include "ops/search_ops.h"

#include "utils/k_log.h"
#include "utils/term.h"
#include "utils/utils.h"

#include <glib.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static unsigned int update_counter = 0;

#define SCROLLBAR_HEIGHT 3

void set_RGB(PixelData p)
{
        // ANSI escape code for setting RGB foreground
        printf("\033[38;2;%d;%d;%dm", p.r, p.g, p.b);
}

void set_album_color(PixelData color)
{
        if (color.r >= 210 && color.g >= 210 && color.b >= 210) {
                AppState *state = get_app_state();
                set_RGB(state->settings.defaultColorRGB);
        } else {
                set_RGB(color);
        }
}

enum MsgType get_mouse_action(int num)
{
        enum MsgType value = MSG_NONE;

        switch (num) {
        case 0:
                value = MSG_NONE;
                break;
        case 1:
                value = MSG_ENQUEUE;
                break;
        case 2:
                value = MSG_PLAY_PAUSE;
                break;
        case 3:
                value = MSG_SCROLLUP;
                break;
        case 4:
                value = MSG_SCROLLDOWN;
                break;
        case 5:
                value = MSG_SEEKFORWARD;
                break;
        case 6:
                value = MSG_SEEKBACK;
                break;
        case 7:
                value = MSG_VOLUME_UP;
                break;
        case 8:
                value = MSG_VOLUME_DOWN;
                break;
        case 9:
                value = MSG_NEXTVIEW;
                break;
        case 10:
                value = MSG_PREVVIEW;
                break;
        default:
                value = MSG_NONE;
                break;
        }

        return value;
}

int get_bytes_in_first_char(const char *str)
{
        if (str == NULL || str[0] == '\0') {
                return 0;
        }

        mbstate_t state;
        memset(&state, 0, sizeof(state));
        wchar_t wc;
        size_t n = mbrtowc(&wc, str, MB_CUR_MAX, &state);

        if (n == (size_t)-1 || n == (size_t)-2)
                return 0;

        return (int)n;
}

void enable_mouse(UISettings *ui)
{
        if (ui->mouseEnabled)
                enable_terminal_mouse_buttons();
}

void transfer_settings_to_ui(void)
{
        AppState *state = get_app_state();
        AppSettings *settings = get_app_settings();
        UISettings *ui_settings = &(state->settings);

        ui_settings->allowNotifications = (settings->allowNotifications[0] == '1');
        ui_settings->stripTrackNumbers = (settings->stripTrackNumbers[0] == '1');
        ui_settings->coverEnabled = (settings->coverEnabled[0] == '1');
        ui_settings->coverAnsi = (settings->coverAnsi[0] == '1');
        snprintf(ui_settings->coverStyle, sizeof(ui_settings->coverStyle), "%s",
                 settings->coverStyle[0] ? settings->coverStyle : "auto");
        ui_settings->hideHelp = (settings->hideHelp[0] == '1');
        ui_settings->visualizer_mode = get_number(settings->visualizer_mode);
        ui_settings->hideTimeStatus = (settings->hideTimeStatus[0] == '1');
        ui_settings->simpleTimeStatus = (settings->simpleTimeStatus[0] == '1');
        ui_settings->discordRPCEnabled = (settings->discordRPCEnabled[0] == '1');
        ui_settings->quitAfterStopping = (settings->quitAfterStopping[0] == '1');
        ui_settings->clearListClearsAll = (settings->clearListClearsAll[0] == '1');
        ui_settings->previousRestartsTrack = (settings->previousRestartsTrack[0] == '1');
        ui_settings->hideGlimmeringText = (settings->hideGlimmeringText[0] == '1');
        ui_settings->useArtistsLink = (settings->useArtistLink[0] == '1');
        ui_settings->mouseEnabled = (settings->mouseEnabled[0] == '1');
        ui_settings->shuffle_enabled = (settings->shuffle_enabled[0] == '1');
        ui_settings->visualizerBrailleMode = (settings->visualizerBrailleMode[0] == '1');
        ui_settings->hideLogo = (settings->hideLogo[0] == '1');
        ui_settings->hideFooter = (settings->hideFooter[0] == '1');
        ui_settings->hideSideCover = (settings->hideSideCover[0] == '1');
        ui_settings->collapseTopLevel = (settings->collapseTopLevel[0] == '1');
        ui_settings->autoCloseFolders = (settings->autoCloseFolders[0] != '0');
        ui_settings->searchHierarchy = (settings->searchHierarchy[0] == '1');
        ui_settings->saveRepeatShuffleSettings = (settings->saveRepeatShuffleSettings[0] == '1');
        ui_settings->trackTitleAsWindowTitle = (settings->trackTitleAsWindowTitle[0] == '1');
        ui_settings->auto_resume = get_number(settings->auto_resume);
        ui_settings->always_crossfade = (settings->always_crossfade[0] == '1');
        ui_settings->allowNotifications = (settings->allowNotifications[0] == '1');
        snprintf(ui_settings->coverStyle, sizeof(ui_settings->coverStyle), "%s",
                 settings->coverStyle[0] ? settings->coverStyle : "auto");
        ui_settings->shuffle_enabled = (settings->shuffle_enabled[0] == '1');

        snprintf(ui_settings->chromaPath, sizeof(ui_settings->chromaPath), "%s", settings->chromaPath);
        snprintf(ui_settings->visualizationsPath, sizeof(ui_settings->visualizationsPath), "%s", settings->visualizationsPath);
        snprintf(ui_settings->visualizationsDevice, sizeof(ui_settings->visualizationsDevice), "%s", settings->visualizationsDevice);

        int tmp_num_bytes =
            get_bytes_in_first_char(settings->progressBarElapsedEvenChar);
        if (tmp_num_bytes != 0)
                settings->progressBarElapsedEvenChar[tmp_num_bytes] = '\0';

        tmp_num_bytes = get_bytes_in_first_char(settings->progressBarElapsedOddChar);
        if (tmp_num_bytes != 0)
                settings->progressBarElapsedOddChar[tmp_num_bytes] = '\0';

        tmp_num_bytes =
            get_bytes_in_first_char(settings->progressBarApproachingEvenChar);
        if (tmp_num_bytes != 0)
                settings->progressBarApproachingEvenChar[tmp_num_bytes] = '\0';

        tmp_num_bytes =
            get_bytes_in_first_char(settings->progressBarApproachingOddChar);
        if (tmp_num_bytes != 0)
                settings->progressBarApproachingOddChar[tmp_num_bytes] = '\0';

        tmp_num_bytes = get_bytes_in_first_char(settings->progressBarCurrentEvenChar);
        if (tmp_num_bytes != 0)
                settings->progressBarCurrentEvenChar[tmp_num_bytes] = '\0';

        tmp_num_bytes = get_bytes_in_first_char(settings->progressBarCurrentOddChar);
        if (tmp_num_bytes != 0)
                settings->progressBarCurrentOddChar[tmp_num_bytes] = '\0';

        int tmp = get_number(settings->repeatState);
        if (tmp >= 0)
                ui_settings->repeatState = tmp;

        tmp = get_number(settings->colorMode);
        if (tmp >= 0 && tmp <= COLOR_MODE_NEUTRAL) {
                ui_settings->colorMode = tmp;
        }

        tmp = get_number(settings->librarySortOrder);
        if (tmp >= 0) {
                ui_settings->current_library_sort = tmp;
        }

        tmp = get_number(settings->replayGainCheckFirst);
        if (tmp >= 0)
                ui_settings->replayGainCheckFirst = tmp;

        tmp = get_number(settings->mouseLeftClickAction);

        enum MsgType tmp_event = get_mouse_action(tmp);
        if (tmp >= 0)
                ui_settings->mouseLeftClickAction = tmp_event;

        tmp = get_number(settings->mouseMiddleClickAction);
        tmp_event = get_mouse_action(tmp);
        if (tmp >= 0)
                ui_settings->mouseMiddleClickAction = tmp_event;

        tmp = get_number(settings->mouseRightClickAction);
        tmp_event = get_mouse_action(tmp);
        if (tmp >= 0)
                ui_settings->mouseRightClickAction = tmp_event;

        tmp = get_number(settings->mouseScrollUpAction);
        tmp_event = get_mouse_action(tmp);
        if (tmp >= 0)
                ui_settings->mouseScrollUpAction = tmp_event;

        tmp = get_number(settings->mouseScrollDownAction);
        tmp_event = get_mouse_action(tmp);
        if (tmp >= 0)
                ui_settings->mouseScrollDownAction = tmp_event;

        tmp = get_number(settings->mouseAltScrollUpAction);
        tmp_event = get_mouse_action(tmp);
        if (tmp >= 0)
                ui_settings->mouseAltScrollUpAction = tmp_event;

        tmp = get_number(settings->mouseAltScrollDownAction);
        tmp_event = get_mouse_action(tmp);
        if (tmp >= 0)
                ui_settings->mouseAltScrollDownAction = tmp_event;

        tmp = get_number(settings->visualizer_height);
        if (tmp > 0)
                ui_settings->visualizer_height = tmp;

        tmp = get_number(settings->visualizer_bar_width);
        if (tmp >= 0)
                ui_settings->visualizer_bar_mode = tmp;

        tmp = get_number(settings->titleDelay);
        if (tmp >= 0)
                ui_settings->titleDelay = tmp;

        snprintf(ui_settings->theme_name, sizeof(ui_settings->theme_name), "%s", settings->theme);

        if (!(ui_settings->colorMode >= 0 && ui_settings->colorMode <= 4)) {
                bool useConfigColors = (settings->useConfigColors[0] == '1');

                if (useConfigColors)
                        ui_settings->colorMode = COLOR_MODE_DEFAULT;
                else
                        ui_settings->colorMode = COLOR_MODE_ALBUM;
        }
}

int get_update_counter()
{
        return update_counter;
}

void increment_update_counter()
{
        update_counter++;
}

void reset_color(void)
{
        printf("\033[0m");
}

void inverse_text(void)
{
        printf("\x1b[7m");
}

void apply_color(PixelData color)
{
        reset_color();
        set_album_color(color);
}

/*
 * Markus Kuhn -- 2007-05-26 (Unicode 5.0)
 *
 * Permission to use, copy, modify, and distribute this software
 * for any purpose and without fee is hereby granted. The author
 * disclaims all warranties with regard to this software.
 *
 * Latest version: http://www.cl.cam.ac.uk/~mgk25/ucs/wcwidth.c
 */

struct interval {
        uint32_t first;
        uint32_t last;
};

// Auxiliary function for binary search in interval table
static int bisearch(uint32_t ucs, const struct interval *table, int max)
{
        if (table == NULL || max < 0)
                return 0;

        // Range validation to avoid unsafe casts
        if (table[0].first > ucs || table[max].last < ucs)
                return 0;

        size_t min = 0;
        size_t maxIndex = (size_t)max;

        while (min <= maxIndex) {
                size_t mid = min + ((maxIndex - min) >> 1);

                if (ucs > table[mid].last) {
                        min = mid + 1;
                } else if (ucs < table[mid].first) {
                        if (mid == 0)
                                return 0;
                        maxIndex = mid - 1;
                } else {
                        return 1;
                }
        }

        return 0;
}

int mk_wcwidth(uint32_t ucs)
{
        /* sorted list of non-overlapping intervals of non-spacing characters */
        /* generated by "uniset +cat=Me +cat=Mn +cat=Cf -00AD +1160-11FF +200B
         * c" */
        static const struct interval combining[] = {
            {0x0300, 0x036F}, {0x0483, 0x0486}, {0x0488, 0x0489}, {0x0591, 0x05BD}, {0x05BF, 0x05BF}, {0x05C1, 0x05C2}, {0x05C4, 0x05C5}, {0x05C7, 0x05C7}, {0x0600, 0x0603}, {0x0610, 0x0615}, {0x064B, 0x065E}, {0x0670, 0x0670}, {0x06D6, 0x06E4}, {0x06E7, 0x06E8}, {0x06EA, 0x06ED}, {0x070F, 0x070F}, {0x0711, 0x0711}, {0x0730, 0x074A}, {0x07A6, 0x07B0}, {0x07EB, 0x07F3}, {0x0901, 0x0902}, {0x093C, 0x093C}, {0x0941, 0x0948}, {0x094D, 0x094D}, {0x0951, 0x0954}, {0x0962, 0x0963}, {0x0981, 0x0981}, {0x09BC, 0x09BC}, {0x09C1, 0x09C4}, {0x09CD, 0x09CD}, {0x09E2, 0x09E3}, {0x0A01, 0x0A02}, {0x0A3C, 0x0A3C}, {0x0A41, 0x0A42}, {0x0A47, 0x0A48}, {0x0A4B, 0x0A4D}, {0x0A70, 0x0A71}, {0x0A81, 0x0A82}, {0x0ABC, 0x0ABC}, {0x0AC1, 0x0AC5}, {0x0AC7, 0x0AC8}, {0x0ACD, 0x0ACD}, {0x0AE2, 0x0AE3}, {0x0B01, 0x0B01}, {0x0B3C, 0x0B3C}, {0x0B3F, 0x0B3F}, {0x0B41, 0x0B43}, {0x0B4D, 0x0B4D}, {0x0B56, 0x0B56}, {0x0B82, 0x0B82}, {0x0BC0, 0x0BC0}, {0x0BCD, 0x0BCD}, {0x0C3E, 0x0C40}, {0x0C46, 0x0C48}, {0x0C4A, 0x0C4D}, {0x0C55, 0x0C56}, {0x0CBC, 0x0CBC}, {0x0CBF, 0x0CBF}, {0x0CC6, 0x0CC6}, {0x0CCC, 0x0CCD}, {0x0CE2, 0x0CE3}, {0x0D41, 0x0D43}, {0x0D4D, 0x0D4D}, {0x0DCA, 0x0DCA}, {0x0DD2, 0x0DD4}, {0x0DD6, 0x0DD6}, {0x0E31, 0x0E31}, {0x0E34, 0x0E3A}, {0x0E47, 0x0E4E}, {0x0EB1, 0x0EB1}, {0x0EB4, 0x0EB9}, {0x0EBB, 0x0EBC}, {0x0EC8, 0x0ECD}, {0x0F18, 0x0F19}, {0x0F35, 0x0F35}, {0x0F37, 0x0F37}, {0x0F39, 0x0F39}, {0x0F71, 0x0F7E}, {0x0F80, 0x0F84}, {0x0F86, 0x0F87}, {0x0F90, 0x0F97}, {0x0F99, 0x0FBC}, {0x0FC6, 0x0FC6}, {0x102D, 0x1030}, {0x1032, 0x1032}, {0x1036, 0x1037}, {0x1039, 0x1039}, {0x1058, 0x1059}, {0x1160, 0x11FF}, {0x135F, 0x135F}, {0x1712, 0x1714}, {0x1732, 0x1734}, {0x1752, 0x1753}, {0x1772, 0x1773}, {0x17B4, 0x17B5}, {0x17B7, 0x17BD}, {0x17C6, 0x17C6}, {0x17C9, 0x17D3}, {0x17DD, 0x17DD}, {0x180B, 0x180D}, {0x18A9, 0x18A9}, {0x1920, 0x1922}, {0x1927, 0x1928}, {0x1932, 0x1932}, {0x1939, 0x193B}, {0x1A17, 0x1A18}, {0x1B00, 0x1B03}, {0x1B34, 0x1B34}, {0x1B36, 0x1B3A}, {0x1B3C, 0x1B3C}, {0x1B42, 0x1B42}, {0x1B6B, 0x1B73}, {0x1DC0, 0x1DCA}, {0x1DFE, 0x1DFF}, {0x200B, 0x200F}, {0x202A, 0x202E}, {0x2060, 0x2063}, {0x206A, 0x206F}, {0x20D0, 0x20EF}, {0x302A, 0x302F}, {0x3099, 0x309A}, {0xA806, 0xA806}, {0xA80B, 0xA80B}, {0xA825, 0xA826}, {0xFB1E, 0xFB1E}, {0xFE00, 0xFE0F}, {0xFE20, 0xFE23}, {0xFEFF, 0xFEFF}, {0xFFF9, 0xFFFB}, {0x10A01, 0x10A03}, {0x10A05, 0x10A06}, {0x10A0C, 0x10A0F}, {0x10A38, 0x10A3A}, {0x10A3F, 0x10A3F}, {0x1D167, 0x1D169}, {0x1D173, 0x1D182}, {0x1D185, 0x1D18B}, {0x1D1AA, 0x1D1AD}, {0x1D242, 0x1D244}, {0xE0001, 0xE0001}, {0xE0020, 0xE007F}, {0xE0100, 0xE01EF}};

        /* test for 8-bit control characters */
        if (ucs == 0)
                return 0;
        if (ucs < 32 || (ucs >= 0x7f && ucs < 0xa0))
                return -1;

        /* binary search in table of non-spacing characters */
        if (bisearch(ucs, combining,
                     sizeof(combining) / sizeof(struct interval) - 1))
                return 0;

        /* if we arrive here, ucs is not a combining or C0/C1 control character
         */

        return 1 + (ucs >= 0x1100 &&
                    (ucs <= 0x115f || /* Hangul Jamo init. consonants */
                     ucs == 0x2329 || ucs == 0x232a ||
                     (ucs >= 0x2e80 && ucs <= 0xa4cf &&
                      ucs != 0x303f) ||                  /* CJK ... Yi */
                     (ucs >= 0xac00 && ucs <= 0xd7a3) || /* Hangul Syllables */
                     (ucs >= 0xf900 &&
                      ucs <= 0xfaff) ||                  /* CJK Compatibility Ideographs */
                     (ucs >= 0xfe10 && ucs <= 0xfe19) || /* Vertical forms */
                     (ucs >= 0xfe30 &&
                      ucs <= 0xfe6f) ||                  /* CJK Compatibility Forms */
                     (ucs >= 0xff00 && ucs <= 0xff60) || /* Fullwidth Forms */
                     (ucs >= 0xffe0 && ucs <= 0xffe6) ||
                     (ucs >= 0x20000 && ucs <= 0x2fffd) ||
                     (ucs >= 0x30000 && ucs <= 0x3fffd)));
}

int mk_wcswidth(const wchar_t *pwcs, size_t n)
{
        int width = 0;

        for (; *pwcs && n-- > 0; pwcs++) {
                int w;
                if ((w = mk_wcwidth(*pwcs)) < 0)
                        return -1;
                else
                        width += w;
        }
        return width;
}

/* End Markus Kuhn code */

void process_name_strip_suffix(const char *name, char *output)
{
        const gchar *last_dot = g_utf8_strrchr(name, -1, '.');

        if (last_dot != NULL) {
                gchar *tmp = g_utf8_substring(name, 0, g_utf8_pointer_to_offset(name, last_dot));
                g_utf8_strncpy(output, tmp, g_utf8_strlen(tmp, -1));
                g_free(tmp);
        } else {
                g_utf8_strncpy(output, name, g_utf8_strlen(name, -1));
        }
}

void process_name_strip_unneeded_chars(char *str)
{
        if (get_app_state()->settings.stripTrackNumbers)
                format_filename(str);

        g_strstrip(str);
}

long process_name(const char *name, char *output, int max_width,
                  bool strip_unneeded_chars, bool strip_suffix)
{
        if (!name) {
                output[0] = '\0';
                return 0;
        }

        if (strip_suffix)
                process_name_strip_suffix(name, output);
        else
                g_utf8_strncpy(output, name, g_utf8_strlen(name, -1));

        if (strip_unneeded_chars)
                process_name_strip_unneeded_chars(output);

        g_strstrip(output);

        str_truncate_display_width(output, output, max_width);

        return (long)g_utf8_strlen(output, -1);
}

int process_name_scroll(const Model *model, const char *name, char *output, int max_width,
                        bool strip_unneeded_chars, bool strip_suffix)
{
        if (strip_suffix)
                process_name_strip_suffix(name, output);
        else
                g_utf8_strncpy(output, name, g_utf8_strlen(name, -1));

        if (strip_unneeded_chars)
                process_name_strip_unneeded_chars(output);

        int name_width = str_calculate_display_width(output);

        if (name_width < max_width - 1) {
                process_name(name, output, max_width, strip_unneeded_chars, strip_suffix);
        } else if (model->name_scroll.frame >= 0) {
                int max_start = name_width - max_width;
                int scroll_start = model->name_scroll.frame;

                if (max_start < 0)
                        max_start = 0;
                if (scroll_start > max_start)
                        scroll_start = max_start;

                gchar *tmp = g_utf8_substring(output, scroll_start, -1);
                str_truncate_display_width(tmp, output, max_width);
                g_free(tmp);
        } else {
                str_truncate_display_width(output, output, max_width);
        }

        return name_width;
}

PixelData increase_luminosity_for_height(PixelData pixel, int height, int idx, bool reversed)
{
        PixelData pixel2 = {0};

        if (height <= 0) {
                pixel.a = 255;
                return pixel;
        }

        // Calculate how much each color can be lightened, based on how far the color is from white (255)
        float lightening_factor_r = (255 - pixel.r) / 255.0f;
        float lightening_factor_g = (255 - pixel.g) / 255.0f;
        float lightening_factor_b = (255 - pixel.b) / 255.0f;

        // Use a "luminosity factor" that scales with height but prevents going too quickly to white
        float factor_r = lightening_factor_r * 0.55f; // Adjust this factor to control how much to lighten
        float factor_g = lightening_factor_g * 0.55f;
        float factor_b = lightening_factor_b * 0.55f;

        // Adjust the amount of lightening by using the height. Larger heights should light up more gradually.
        // We scale the factor based on `height` but ensure it doesn't get too small.
        float increment_r = factor_r * (255.0f / height);
        float increment_g = factor_g * (255.0f / height);
        float increment_b = factor_b * (255.0f / height);

        // Calculate the new colors based on whether we're lightening or darkening
        float current_r, current_g, current_b;

        if (!reversed) { // Lighten mode (increase luminosity)
                current_r = pixel.r + (increment_r * idx);
                current_g = pixel.g + (increment_g * idx);
                current_b = pixel.b + (increment_b * idx);
        } else { // Reversed mode (lighten from bottom to top)
                current_r = pixel.r + (increment_r * (height - idx));
                current_g = pixel.g + (increment_g * (height - idx));
                current_b = pixel.b + (increment_b * (height - idx));
        }

        // Clamp values to the valid range [0, 255]
        pixel2.r = (current_r > 255) ? 255 : (current_r < 0) ? 0
                                                             : current_r;
        pixel2.g = (current_g > 255) ? 255 : (current_g < 0) ? 0
                                                             : current_g;
        pixel2.b = (current_b > 255) ? 255 : (current_b < 0) ? 0
                                                             : current_b;

        pixel2.a = 255;

        return pixel2;
}

PixelData increase_luminosity(PixelData pixel, int amount)
{
        PixelData pixel2 = {0};
        pixel2.r = pixel.r + amount <= 255 ? pixel.r + amount : 255;
        pixel2.g = pixel.g + amount <= 255 ? pixel.g + amount : 255;
        pixel2.b = pixel.b + amount <= 255 ? pixel.b + amount : 255;
        pixel2.a = 255;

        return pixel2;
}

#define MIN_CHANNEL 50

PixelData decrease_luminosity_pct(PixelData base, float pct)
{
        PixelData c = {0};

        int r = (int)((float)base.r * pct);
        int g = (int)((float)base.g * pct);
        int b = (int)((float)base.b * pct);

        int min_r = base.r < MIN_CHANNEL ? base.r : MIN_CHANNEL;
        int min_g = base.g < MIN_CHANNEL ? base.g : MIN_CHANNEL;
        int min_b = base.b < MIN_CHANNEL ? base.b : MIN_CHANNEL;

        c.r = (r < min_r) ? min_r : r;
        c.g = (g < min_g) ? min_g : g;
        c.b = (b < min_b) ? min_b : b;

        c.a = 255;

        return c;
}

PixelData get_gradient_color(PixelData base_color, int row, int max_list_size,
                             int start_gradient, float min_pct)
{
        if (row < start_gradient)
                return base_color;

        int steps = max_list_size - start_gradient;

        float pct;

        if (steps <= 1)
                pct = min_pct;
        else
                pct = 1.0f -
                      ((row - start_gradient) * (1.0f - min_pct) / (steps - 1));

        if (pct < min_pct)
                pct = min_pct;
        if (pct > 1.0f)
                pct = 1.0f;

        return decrease_luminosity_pct(base_color, pct);
}

const char *get_lyrics_line(const Lyrics *lyrics,
                            int *lyricIndex,
                            double elapsed_seconds)
{
        if (!lyrics || lyrics->count == 0)
                return "";

        static char line[1024];
        line[0] = '\0';

        double last_timestamp = -1.0;
        size_t i = 0;
        for (; i < lyrics->count; i++) {
                double ts = lyrics->lines[i].timestamp;
                const char *text = lyrics->lines[i].text;

                if (elapsed_seconds < ts)
                        break;

                if (ts == last_timestamp) {
                        // Same timestamp → append
                        strncat(line, " | ", sizeof(line) - strlen(line) - 1);
                        strncat(line, text, sizeof(line) - strlen(line) - 1);
                } else {
                        // New timestamp → start fresh
                        snprintf(line, sizeof(line), "%s", text);
                        last_timestamp = ts;
                }
        }

        *lyricIndex = i > 0 ? i - 1 : 0;
        return line;
}

int get_word_offset(const LyricsLine lyric_line, double elapsed_seconds)
{
        if (lyric_line.numberOfTimestamps == 0)
                return 0;
        int i = 0;
        for (; i < lyric_line.numberOfTimestamps; i++) {
                double ts = lyric_line.timestampArray[i];

                if (elapsed_seconds < ts) {
                        break;
                }
        }

        if (i == 0)
                return 0;

        char *ptr = lyric_line.text;
        int countedSpaces = 0;
        while (*ptr != '\0') {
                if (countedSpaces == i - 1)
                        return ptr - lyric_line.text;
                if (*ptr == ' ')
                        countedSpaces++;
                ptr++;
        }
        return -1;
}

int get_word_length(const LyricsLine lyric_line, int offset)
{
        if (offset < 0)
                return 0;

        char *ptr = lyric_line.text + offset;
        for (; *ptr != '\0' && *ptr != ' '; ptr++)
                ;
        return ptr - (lyric_line.text + offset);
}

// Advance one UTF-8 codepoint, return it. *bytes_consumed is set to the
// number of bytes eaten. Returns 0xFFFD on invalid sequences.
uint32_t utf8_next(const char *s, int *bytes_consumed)
{
        const unsigned char *p = (const unsigned char *)s;
        unsigned char c = p[0];

        if (c == 0) {
                *bytes_consumed = 0;
                return 0;
        }

        // ASCII
        if (c < 0x80) {
                *bytes_consumed = 1;
                return c;
        }

        uint32_t cp = 0;
        int len = 0;

        // Determine sequence length
        if ((c & 0xE0) == 0xC0) {
                len = 2;
                cp = c & 0x1F;
        } else if ((c & 0xF0) == 0xE0) {
                len = 3;
                cp = c & 0x0F;
        } else if ((c & 0xF8) == 0xF0) {
                len = 4;
                cp = c & 0x07;
        } else {
                *bytes_consumed = 1;
                return 0xFFFD;
        }

        // Decode continuation bytes safely
        for (int i = 1; i < len; i++) {
                unsigned char b = p[i];

                // premature end of string
                if (b == 0) {
                        *bytes_consumed = i;
                        return 0xFFFD;
                }

                // must be continuation byte
                if ((b & 0xC0) != 0x80) {
                        *bytes_consumed = i;
                        return 0xFFFD;
                }

                cp = (cp << 6) | (b & 0x3F);
        }

        *bytes_consumed = len;

        // Reject overlong encodings
        if ((cp < 0x80 && len > 1) ||
            (cp < 0x800 && len > 2) ||
            (cp < 0x10000 && len > 3)) {
                return 0xFFFD;
        }

        // Reject UTF-16 surrogate halves
        if (cp >= 0xD800 && cp <= 0xDFFF) {
                return 0xFFFD;
        }

        // Reject invalid Unicode range
        if (cp > 0x10FFFF) {
                return 0xFFFD;
        }

        return cp;
}

int codepoint_display_width(uint32_t cp)
{
        switch (cp) {
        // Stars
        case 0x2B50:  // ⭐ White Medium Star
        case 0x1F31F: // 🌟 Glowing Star

        // Hearts
        case 0x2764:  // ❤ Heart
        case 0x1F493: // 💓 Beating Heart
        case 0x1F494: // 💔 Broken Heart
        case 0x1F495: // 💕 Two Hearts
        case 0x1F496: // 💖 Sparkling Heart
        case 0x1F497: // 💗 Growing Heart
        case 0x1F498: // 💘 Heart with Arrow
        case 0x1F499: // 💙 Blue Heart
        case 0x1F49A: // 💚 Green Heart
        case 0x1F49B: // 💛 Yellow Heart
        case 0x1F49C: // 💜 Purple Heart
        case 0x1F49D: // 💝 Heart with Ribbon
        case 0x1F49E: // 💞 Revolving Hearts
        case 0x1F49F: // 💟 Heart Decoration
        case 0x1F5A4: // 🖤 Black Heart
        case 0x1F90D: // 🤍 White Heart
        case 0x1F90E: // 🤎 Brown Heart
        case 0x1F9E1: // 🧡 Orange Heart
        case 0x1FA75: // 🩵 Light Blue Heart
        case 0x1FA76: // 🩶 Grey Heart
        case 0x1FA77: // 🩷 Pink Heart

        // Common emoji
        case 0x1F525: // 🔥
        case 0x1F44D: // 👍
        case 0x1F44E: // 👎
        case 0x1F389: // 🎉
        case 0x1F680: // 🚀
        case 0x1F4A9: // 💩
        case 0x1F600: // 😀
        case 0x1F601: // 😁
        case 0x1F602: // 😂
        case 0x1F603: // 😃
        case 0x1F604: // 😄
        case 0x1F605: // 😅
        case 0x1F606: // 😆
        case 0x1F609: // 😉
        case 0x1F60A: // 😊
        case 0x1F60D: // 😍
        case 0x1F618: // 😘
        case 0x1F622: // 😢
        case 0x1F62D: // 😭
        case 0x1F923: // 🤣
        case 0x1F914: // 🤔
        case 0x1F60E: // 😎
        case 0x1F44F: // 👏
        case 0x1F64F: // 🙏
        case 0x1F44C: // 👌
        case 0x1F44B: // 👋
        case 0x1F44A: // 👊
        case 0x1F917: // 🤗
        case 0x1F92F: // 🤯
        case 0x1F973: // 🥳
                return 2;
        }

        int w = mk_wcwidth((uint32_t)cp);

        if (w < 0)
                return 1; // Fallback only for unknowns

        return w; // Allow 0-width chars
}

void draw_buffer_set_cell(DrawBuffer *buf,
                          int row,
                          int col,
                          uint32_t cp,
                          CellStyle style)
{
        if (!buf)
                return;

        if (row < 0 || row >= buf->rows)
                return;

        if (col < 0 || col >= buf->cols)
                return;

        int w = codepoint_display_width(cp);

        if (col + w > buf->cols)
                return;

        Cell *anchor = &buf->cells[row * buf->cols + col];

        anchor->codepoint = cp;
        anchor->style.fg = style.fg;
        anchor->style.bg = style.bg;
        anchor->style.fgAnsi = style.fgAnsi;
        anchor->style.bgAnsi = style.bgAnsi;
        anchor->style.isAnsi = style.isAnsi;
        anchor->attrs = style.attrs;
        anchor->kind = CELL_NORMAL;

        if (w == 2) {
                Cell *cont =
                    &buf->cells[row * buf->cols + col + 1];

                cont->codepoint = 0;
                cont->style = anchor->style;
                cont->attrs = style.attrs;
                cont->kind = CELL_WIDE_CONT;
        }
}

// Write a UTF-8 string into the buffer at (row, col), stopping at
// max_width display columns. Remaining columns up to max_width are
// filled with spaces. Clips if row/col is outside the buffer.
void draw_buffer_set_string_truncated(
    DrawBuffer *restrict buf,
    int row,
    int col,
    const char *restrict str,
    int max_width,
    CellStyle style)
{
        if ((unsigned)row >= (unsigned)buf->rows ||
            (unsigned)col >= (unsigned)buf->cols)
                return;

        if (buf->dirty_rows)
                buf->dirty_rows[row] = true;

        int col_end = col + max_width;
        if (col_end > buf->cols)
                col_end = buf->cols;

        Cell *cell = &buf->cells[row * buf->cols + col];
        Cell *end = &buf->cells[row * buf->cols + col_end];

        const char *p = str;

        while (cell < end && *p) {
                int bytes;
                uint32_t cp = utf8_next(p, &bytes);

                if (bytes <= 0)
                        break;

                p += bytes;

                int w = codepoint_display_width(cp);

                if (w == 0)
                        continue;

                if (cell + w > end)
                        break;

                cell->codepoint = cp;
                cell->style = style;
                cell->attrs = style.attrs;
                cell->kind = CELL_NORMAL;

                if (w == 2) {
                        Cell *cont = cell + 1;

                        cont->codepoint = 0;
                        cont->style = style;
                        cont->attrs = style.attrs;
                        cont->kind = CELL_WIDE_CONT;
                }

                cell += w;
        }

        while (cell < end) {
                cell->codepoint = ' ';
                cell->style = style;
                cell->attrs = ATTR_NONE;
                cell->kind = CELL_NORMAL;
                cell++;
        }
}

void draw_buffer_set_string(DrawBuffer *buf, int row, int col,
                            const char *str, CellStyle style)
{
        int max_width = buf->cols - col;
        draw_buffer_set_string_truncated(buf, row, col, str, max_width, style);
}

void free_link_payload(LinkPayload **link)
{
        if (!*link)
                return;

        if ((*link)->title)
                free((*link)->title);

        if ((*link)->url)
                free((*link)->url);

        free(*link);
        *link = NULL;
}

void draw_link_to_buffer(DrawBuffer *buf, int row, int col, int width,
                         const char *url, char *title, CellStyle style)
{
        (void)style;

        if ((unsigned)row >= (unsigned)buf->rows ||
            (unsigned)col >= (unsigned)buf->cols)
                return;

        Cell *anchor = &buf->cells[row * buf->cols + col];

        bool draw_title = true;
        bool draw_url = true;

        if (anchor->kind == CELL_LINK && anchor->link) {
                if (anchor->link->title && strcmp(anchor->link->title, title) == 0) {
                        draw_title = false;
                } else {
                        free(anchor->link->title);
                        anchor->link->title = NULL;
                }

                if (anchor->link->url && strcmp(anchor->link->url, url) == 0) {
                        draw_url = false;
                } else {
                        free(anchor->link->url);
                        anchor->link->url = NULL;
                }
        } else {
                free_link_payload(&anchor->link);
                anchor->link = calloc(1, sizeof(LinkPayload));
                if (!anchor->link) {
                        k_log("draw_link_to_buffer: failed to allocate LinkPayload");
                        return;
                }
        }

        style.attrs |= ATTR_UNDERLINE;

        anchor->kind = CELL_LINK;
        anchor->style = style;
        anchor->attrs = style.attrs;

        if (draw_title) {
                anchor->link->title = strdup(title);
        }

        if (draw_url) {
                anchor->link->url = strdup(url);
        }

        // Mark occupied region
        int col_occupied = col + 1;
        int col_end = col_occupied + width;
        col_end = (col_end > buf->cols) ? buf->cols : col_end;

        for (int c = col_occupied; c < col_end; c++) {
                if (c == col)
                        continue;

                free_link_payload(&buf->cells[row * buf->cols + c].link);
                free_image_payload(&buf->cells[row * buf->cols + c].image);

                buf->cells[row * buf->cols + c].kind = CELL_OCCUPIED;
        }
}

CellStyle cell_style_plain(void)
{
        return (CellStyle){.fg = COLOR_DEFAULT, .bg = COLOR_DEFAULT, .isAnsi = false, .attrs = ATTR_NONE};
}

CellStyle cell_style_fg(PixelData color)
{
        return (CellStyle){
            .fg = color,
            .bg = COLOR_DEFAULT,
            .attrs = ATTR_NONE,
        };
}

CellStyle cell_style_from_theme(ColorValue theme)
{
        CellStyle style = cell_style_plain();

        if (theme.type == COLOR_TYPE_RGB) {
                style.fg = theme.rgb;
        } else {
                if (theme.ansiIndex < 100) {
                        style.fgAnsi = theme.ansiIndex;
                        style.isAnsi = true;
                } else {
                        Model *model = get_model();

                        if (!model->songdata_ok) {
                                style.fgAnsi = -1;
                                style.isAnsi = true;
                        } else {
                                SongData *songdata = model->songdata;

                                if (!songdata || !songdata->cover) {
                                        style.fgAnsi = -1;
                                        style.isAnsi = true;
                                } else {
                                        switch (theme.ansiIndex) {

                                        case 101:
                                                style.fg = model->state.settings.color;
                                                break;
                                        case 102:
                                                style.fg = songdata->kmeans_palette[0];
                                                break;
                                        case 103:
                                                style.fg = songdata->kmeans_palette[1];
                                                break;
                                        case 104:
                                                style.fg = songdata->kmeans_palette[2];
                                                break;
                                        default:
                                                style.fg = model->state.settings.color;
                                                break;
                                        }
                                }
                        }
                }
        }

        return style;
}

int utf8_display_width(const char *s)
{
        wchar_t *ws;
        int width;
        size_t len;

        len = mbstowcs(NULL, s, 0);
        if (len == (size_t)-1)
                return -1;

        ws = malloc((len + 1) * sizeof(wchar_t));
        if (!ws)
                return -1;

        mbstowcs(ws, s, len + 1);
        width = mk_wcswidth(ws, len);

        free(ws);
        return width;
}

void view_changed(Model *model)
{
        if (!model->songdata_ok && model->state.currentView == TRACK_VIEW) {
                model->state.currentView = LIBRARY_VIEW;
        }
        model->state.ui.resetPlaylistDisplay = true;
        model->name_scroll.active = false;
        model->title_delay.active = false;

        if (model->state.currentView == PLAYLIST_VIEW)
                component_playlist_helper_update_view_state(model, true);

        if (model->state.currentView == LIBRARY_VIEW)
                component_library_helper_update_view_state(model);

        if (model->state.currentView == TRACK_VIEW)
        {
                if (model->state.settings.visualizationsEnabled && !model->state.ui.visualizations_started)
                        start_or_cycle_visualization();

        }

        clear_search_query();

        set_dirty(DIRTY_ALL);
}

void switch_view(ViewState view_to_show)
{
        Model *model = get_model();

        model->state.last_view = model->state.currentView;

        if (model->state.currentView == view_to_show) {
                model->state.currentView = TRACK_VIEW;
        } else {
                model->state.currentView = view_to_show;
        }

        view_changed(model);
}

bool scrollbar_at_position(int mouse_x, int mouse_y, bool dragging)
{
        (void)mouse_y;
        
        Model *model = get_model();

        if (!dragging && mouse_x != model->term_w)
                return false;

        k_Rect region = {0};

        if (model->state.currentView == PLAYLIST_VIEW)
                region = model->state.ui.playlist_region;

        if (model->state.currentView == LIBRARY_VIEW)
                region = model->state.ui.library_region;

        if (model->state.currentView == SEARCH_VIEW)
                region = model->state.ui.search_region;

        if (model->state.currentView == HELP_VIEW)
                region = model->state.ui.help_region;

        if (region.height <= 0)
                return false;

        return true;
}

void scrollbar_scroll(int mouse_y, bool dragging)
{
        Model *model = get_model();

        k_ScrollBar *scrollbar = NULL;
        int height = 0;
        int row = 0;
        int numRows = 0;
        long long delta_row = 0;
        long long pos = mouse_y + 1;

        if (model->state.currentView == PLAYLIST_VIEW) {
                scrollbar = &model->state.ui.playlist_scrollbar;
                height = model->state.ui.playlist_region.height;
                row = model->state.ui.playlist_region.row;
                numRows = (int)model->unshuffled_playlist->count;

                if (pos < model->state.ui.playlist_region.row)
                        pos = model->state.ui.playlist_region.row;
                
                delta_row = (long long)pos - (long long)row;

                if (scrollbar->position < model->state.ui.playlist_region.row)
                        scrollbar->position = model->state.ui.playlist_region.row;                

                if (dragging || !(mouse_y >= scrollbar->position && mouse_y <= scrollbar->position + SCROLLBAR_HEIGHT)) {

                        if (delta_row < 0)
                                delta_row = 0;

                        if (height <= 0)
                                return;

                        double position = (double)delta_row / (double)height;

                        model->state.ui.chosen_row = round(numRows * position);
                        model->state.ui.chosen_row = (model->state.ui.chosen_row >= model->unshuffled_playlist->count)
                                                         ? model->unshuffled_playlist->count - 1
                                                         : model->state.ui.chosen_row;

                        model->state.ui.chosen_row = (model->state.ui.chosen_row < 0)
                                                         ? 0
                                                         : model->state.ui.chosen_row;

                        component_playlist_helper_update_view_state(model, false);
                }
                set_dirty(DIRTY_PLAYLIST);
        }

        if (model->state.currentView == LIBRARY_VIEW) {
                scrollbar = &model->state.ui.library_scrollbar;
                height = model->state.ui.library_region.height;
                row = model->state.ui.library_region.row;
                numRows = model->state.ui.lib_row_count;
                int new_lib_row = 0;

                if (pos < model->state.ui.library_region.row)
                        pos = model->state.ui.library_region.row;

                if (scrollbar->position < model->state.ui.library_region.row)
                        scrollbar->position = model->state.ui.library_region.row;

                delta_row = (long long)pos - (long long)row;

                if (dragging || !(mouse_y >= scrollbar->position && mouse_y <= scrollbar->position + SCROLLBAR_HEIGHT)) {

                        if (delta_row < 0)
                                delta_row = 0;

                        if (height <= 0)
                                return;

                        double position = (double)delta_row / (double)height;

                        new_lib_row = round(numRows * position);

                        new_lib_row =
                            (new_lib_row >= model->state.ui.lib_row_count)
                                ? model->state.ui.lib_row_count - 1
                                : new_lib_row;

                        new_lib_row = (new_lib_row < 0)
                                          ? 0
                                          : new_lib_row;

                        model->state.ui.chosen_lib_row = new_lib_row;

                        component_library_helper_update_view_state(model);
                }

                set_dirty(DIRTY_LIBRARY);
        }

        if (model->state.currentView == SEARCH_VIEW) {
                scrollbar = &model->state.ui.search_scrollbar;
                height = model->state.ui.search_region.height;
                row = model->state.ui.search_region.row;
                numRows = model->state.ui.search_visible_count;

                if (pos < model->state.ui.search_region.row)
                        pos = model->state.ui.search_region.row;

                delta_row = (long long)pos - (long long)row;

                if (scrollbar->position < model->state.ui.search_region.row)
                        scrollbar->position = model->state.ui.search_region.row;                

                if (dragging || !(mouse_y >= scrollbar->position && mouse_y <= scrollbar->position + SCROLLBAR_HEIGHT)) {

                        if (delta_row < 0)
                                delta_row = 0;

                        if (height <= 0)
                                return;

                        double position = (double)delta_row / (double)height;
                        model->state.ui.chosen_search_result_row = round(numRows * position);

                        model->state.ui.chosen_search_result_row =
                            (model->state.ui.chosen_search_result_row >= model->state.ui.search_visible_count)
                                ? model->state.ui.search_visible_count - 1
                                : model->state.ui.chosen_search_result_row;

                        model->state.ui.chosen_search_result_row = (model->state.ui.chosen_search_result_row < 0)
                                                                       ? 0
                                                                       : model->state.ui.chosen_search_result_row;
                }

                set_dirty(DIRTY_SEARCH);
        }

        if (model->state.currentView == HELP_VIEW) {
                scrollbar = &model->state.ui.help_scrollbar;
                height = model->state.ui.help_region.height;
                row = model->state.ui.help_region.row;
                numRows = model->state.ui.help_region.height;

                if (pos < model->state.ui.help_region.row)
                        pos = model->state.ui.help_region.row;                

                delta_row = (long long)pos - (long long)row;
                int new_help_row = 0;

                if (scrollbar->position < model->state.ui.help_region.row)
                        scrollbar->position = model->state.ui.help_region.row;                

                if (dragging || !(mouse_y >= scrollbar->position && mouse_y <= scrollbar->position + SCROLLBAR_HEIGHT)) {

                        if (delta_row < 0)
                                delta_row = 0;

                        if (height <= 0)
                                return;

                        double position = (double)delta_row / (double)height;

                        new_help_row = round(numRows * position);

                        new_help_row =
                            (new_help_row >= model->state.ui.help_region.height)
                                ? model->state.ui.help_region.height - 1
                                : new_help_row;

                        new_help_row = (new_help_row < 0)
                                           ? 0
                                           : new_help_row;

                        model->state.ui.chosen_help_row = new_help_row;
                }
                set_dirty(DIRTY_HELP);
        }

        if (!scrollbar)
                return;

        scrollbar->last_position = scrollbar->position;
        scrollbar->position = mouse_y;                
}

void register_click(int mouse_x, int mouse_y, int mouse_key)
{
        Model *model = get_model();

        model->mouse_x = mouse_x;
        model->mouse_y = mouse_y;
        model->mouse_key = mouse_key;

        set_dirty(DIRTY_PLAYLIST | DIRTY_LIBRARY | DIRTY_SEARCH);
}
