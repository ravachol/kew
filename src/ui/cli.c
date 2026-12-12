/**
 * @file cli.c
 * @brief Handles command-line related functions
 *
 * Contains the function that shows the welcome screen and sets the path for the first time.
 */

#include "cli.h"

#include "common/appstate.h"

#include "ui/common_ui.h"
#include "ui/render_ui.h"
#include "ui/settings.h"
#include "ui/input.h"

#include "utils/file.h"
#include "utils/term.h"
#include "utils/utils.h"

#include <glib.h>
#include <string.h>

void remove_arg_element(char *argv[], int index, int *argc)
{
        if (index < 0 || index >= *argc) {
                // Invalid index
                return;
        }

        // Shift elements after the index
        for (int i = index; i < *argc - 1; i++) {
                argv[i] = argv[i + 1];
        }

        // Update the argument count
        (*argc)--;
}

void transfer_args_to_settings(int *argc, char *argv[], bool *exact_search)
{
        AppState *state = get_app_state();
        UISettings *ui = &(state->settings);
        const char *no_ui_option = "--noui";
        const char *no_cover_option = "--nocover";
        const char *quit_on_stop = "--quitonstop";
        const char *quit_on_stop2 = "-q";
        const char *exact_option = "--exact";
        const char *exact_option2 = "-e";
        const char *verbose_option = "--verbose";

        int max_len = 1000;

        int idx = -1;
        for (int i = 0; i < *argc; i++) {
                if (c_strcasestr(argv[i], no_ui_option, max_len)) {
                        ui->uiEnabled = false;
                        idx = i;
                }
        }
        if (idx >= 0)
                remove_arg_element(argv, idx, argc);

        idx = -1;
        for (int i = 0; i < *argc; i++) {
                if (c_strcasestr(argv[i], no_cover_option, max_len)) {
                        ui->coverEnabled = false;
                        idx = i;
                }
        }
        if (idx >= 0)
                remove_arg_element(argv, idx, argc);

        idx = -1;
        for (int i = 0; i < *argc; i++) {
                if (c_strcasestr(argv[i], quit_on_stop, max_len) ||
                    c_strcasestr(argv[i], quit_on_stop2, max_len)) {
                        ui->quitAfterStopping = true;
                        idx = i;
                }
        }
        if (idx >= 0)
                remove_arg_element(argv, idx, argc);

        idx = -1;
        for (int i = 0; i < *argc; i++) {
                if (c_strcasestr(argv[i], exact_option, max_len) ||
                    c_strcasestr(argv[i], exact_option2, max_len)) {
                        *exact_search = true;
                        idx = i;
                }
        }
        if (idx >= 0)
                remove_arg_element(argv, idx, argc);

        idx = -1;
        for (int i = 0; i < *argc; i++) {
                if (c_strcasestr(argv[i], verbose_option, max_len)) {
                        ui->verbose_mode = true;
                        idx = i;
                }
        }
        if (idx >= 0)
                remove_arg_element(argv, idx, argc);

        if (*argc >= 2 && strcmp(argv[1], "shuffle") == 0)
                ui->shuffle_enabled = true;
}

/**
 * @brief Display width of the characters of @p str between @p from and @p to.
 *
 * @p from and @p to must be byte offsets of UTF-8 character boundaries.
 */
static int line_width(const char *str, size_t from, size_t to)
{
        int width = 0;
        const char *p = str + from;

        while (p < str + to) {
                gunichar c = g_utf8_get_char(p);
                p = g_utf8_next_char(p);

                if (g_unichar_iszerowidth(c))
                        continue;

                width += g_unichar_iswide(c) ? 2 : 1;
        }

        return width;
}

/**
 * @brief Redraws the line being edited, starting at the column @p start_col.
 *
 * The buffer is scrolled horizontally so that the cursor stays visible inside
 * @p width columns, which keeps long paths on a single line.
 */
static void render_line(const char *buf, size_t len, size_t pos, int start_col,
                        int width)
{
        size_t first = 0;
        int cursor_width = line_width(buf, 0, pos);

        while (cursor_width > width - 1 && first < pos) {
                first = g_utf8_next_char(buf + first) - buf;
                cursor_width = line_width(buf, first, pos);
        }

        size_t last = pos;
        int last_width = cursor_width;

        while (last < len) {
                size_t next = g_utf8_next_char(buf + last) - buf;
                int char_width = line_width(buf, last, next);

                if (last_width + char_width > width)
                        break;

                last_width += char_width;
                last = next;
        }

        printf("\033[%dG", start_col);
        fwrite(buf + first, 1, last - first, stdout);
        printf("\033[K");
        printf("\033[%dG", start_col + cursor_width);
        fflush(stdout);
}

/**
 * @brief Reads a line of text with basic line editing.
 *
 * Printable characters are inserted at the cursor, Backspace/Delete remove
 * characters, the arrow keys, Home and End move the cursor and Ctrl+U, Ctrl+W
 * and Ctrl+K delete text. Keys that are not understood, including Tab and other
 * control characters, are ignored instead of being added to the line.
 *
 * @param buf Buffer that receives the line, always null terminated.
 * @param buf_size Size of @p buf.
 * @param start_col Column the line is drawn at, the prompt itself is expected
 *                  to have been printed already.
 *
 * @return @p buf on Enter, or NULL if the input was cancelled or closed.
 */
static char *read_line(char *buf, size_t buf_size, int start_col)
{
        if (buf == NULL || buf_size < 2)
                return NULL;

        int term_width, term_height;
        set_term_size();
        get_term_size(&term_width, &term_height);

        int width = term_width - start_col - 1;
        if (width < 8)
                width = 8;

        size_t len = 0;
        size_t pos = 0;
        buf[0] = '\0';

        prompt_begin();
        render_line(buf, len, pos, start_col, width);

        for (;;) {
                char ch[8] = {0};
                int key = prompt_read_key(ch, sizeof(ch));

                if (key == PK_ABORT || key == PK_EOF) {
                        prompt_end();
                        printf("\n");
                        fflush(stdout);
                        return NULL;
                }

                if (key == PK_ENTER) {
                        break;
                } else if (key == PK_CHAR) {
                        size_t ch_len = strlen(ch);

                        if (len + ch_len + 1 > buf_size)
                                continue;

                        memmove(buf + pos + ch_len, buf + pos,
                                len - pos + 1);
                        memcpy(buf + pos, ch, ch_len);

                        pos += ch_len;
                        len += ch_len;
                } else if (key == PK_BACKSPACE && pos > 0) {
                        size_t first = g_utf8_prev_char(buf + pos) - buf;
                        size_t count = pos - first;

                        memmove(buf + first, buf + pos, len - pos + 1);
                        pos -= count;
                        len -= count;
                } else if (key == PK_DELETE && pos < len) {
                        size_t next = g_utf8_next_char(buf + pos) - buf;
                        size_t count = next - pos;

                        memmove(buf + pos, buf + next, len - next + 1);
                        len -= count;
                } else if (key == PK_LEFT && pos > 0) {
                        pos = g_utf8_prev_char(buf + pos) - buf;
                } else if (key == PK_RIGHT && pos < len) {
                        pos = g_utf8_next_char(buf + pos) - buf;
                } else if (key == PK_HOME) {
                        pos = 0;
                } else if (key == PK_END) {
                        pos = len;
                } else if (key == PK_KILL_LINE) {
                        memmove(buf, buf + pos, len - pos + 1);
                        len -= pos;
                        pos = 0;
                } else if (key == PK_KILL_TAIL) {
                        len = pos;
                        buf[len] = '\0';
                } else if (key == PK_KILL_WORD) {
                        size_t first = pos;

                        while (first > 0 && g_ascii_isspace(buf[first - 1]))
                                first--;
                        while (first > 0 && !g_ascii_isspace(buf[first - 1]))
                                first--;

                        memmove(buf + first, buf + pos, len - pos + 1);
                        len -= pos - first;
                        pos = first;
                }

                render_line(buf, len, pos, start_col, width);
        }

        prompt_end();
        printf("\n");
        fflush(stdout);

        return buf;
}

void set_music_path(void)
{
        Model *model = get_model();
        if (model->settings.path[0] != '\0')
                return;

        AppSettings *settings = &(model->settings);
        UISettings *ui_settings = &(model->state.settings);

        clear_screen();
        set_term_size();

        ui_settings->color.r = ui_settings->kewColorRGB.r;
        ui_settings->color.g = ui_settings->kewColorRGB.g;
        ui_settings->color.b = ui_settings->kewColorRGB.b;

        int row = 4;
        int col = 1;

        print_logo_art(row, col, ui_settings, true, true, false);

        printf("\033[%d;%dH", row + 4, col);

        apply_color(ui_settings->defaultColorRGB);

        int indent = calc_indent_normal() + 1;

        // Music folder names in different languages
        const char *music_folder_names[] = {
            "Music", "storage/music", "storage/shared/music", "Música", "Musique", "Musik", "Musica", "Muziek",
            "Музыка", "音乐", "音楽", "음악", "موسيقى", "संगीत",
            "Müzik", "Musikk", "Μουσική", "Muzyka", "Hudba", "Musiikki",
            "Zene", "Muzică", "เพลง", "מוזיקה"};

        char path[KEW_PATH_MAX];
        int found = -1;
        char choice[KEW_PATH_MAX];

        for (size_t i = 0;
             i < sizeof(music_folder_names) / sizeof(music_folder_names[0]); i++) {
                snprintf(path, sizeof(path), "~/%s",
                         music_folder_names[i]);

                if (directory_exists(path)) {
                        found = 1;

                        printf("\n\n");

                        print_blank_spaces(indent);
                        printf(_("Music Library: "));
                        apply_color(ui_settings->kewColorRGB);
                        printf("%s\n\n", path);
                        apply_color(ui_settings->defaultColorRGB);
                        print_blank_spaces(indent);
                        printf(_("Is this correct? Press Enter.\n\n"));
                        print_blank_spaces(indent);
                        printf(_("Or type a path:\n\n"));
                        print_blank_spaces(indent);

                        apply_color(ui_settings->kewColorRGB);

                        if (read_line(choice, sizeof(choice), indent + 1) == NULL) {
                                print_blank_spaces(indent);
                                printf(_("Error reading input.\n"));
                                exit(1);
                        }

                        if (choice[0] == '\0') {
                                c_strcpy(settings->path, path, sizeof(settings->path));
                                set_path(settings->path);
                                return;
                        } else {
                                break;
                        }
                }
        }

        printf("\n\n");

        print_blank_spaces(indent);

        // No standard music folder was found
        if (found < 1) {
                printf(_("Music Library: "));
                apply_color(ui_settings->kewColorRGB);
                printf("Default path not found\n\n");
                apply_color(ui_settings->defaultColorRGB);
                print_blank_spaces(indent);
                printf(_("Type a path to your music folder:\n\n"));
                print_blank_spaces(indent);

                if (read_line(choice, sizeof(choice), indent + 1) == NULL) {
                        print_blank_spaces(indent);
                        printf(_("Error reading input.\n"));
                        exit(1);
                }
        }

        print_blank_spaces(indent);

        size_t len = strlen(choice);
        if (len > 1 && choice[0] == '"' && choice[len - 1] == '"') {
                memmove(choice, choice + 1, len - 2);
                choice[len - 2] = '\0';
        }

        // Set the path if the chosen directory exists
        if (directory_exists(choice)) {
                c_strcpy(settings->path, choice, sizeof(settings->path));
                set_path(settings->path);

                found = 1;
        } else {
                found = -1;
        }

        if (found == -1)
        {
                apply_color(ui_settings->defaultColorRGB);
                clear_screen();
                printf(_("Music Library not found.\n"));
                exit(1);
        }
}
