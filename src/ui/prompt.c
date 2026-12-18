/**
 * @file prompt.c
 * @brief Single line text input used by the first run prompts.
 *
 * The keys are read through termbox2, which knows the escape sequences of the
 * different terminals, so that only the editing itself is implemented here.
 */

#include "prompt.h"

#include "ui/termbox2_input.h"
#include "utils/term.h"

#include <glib.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

/** Minimum number of columns the line uses, even on very narrow terminals. */
#define MIN_LINE_WIDTH 8

/**
 * @brief Keys reported by the prompt on top of printable characters.
 */
enum PromptKey {
        PROMPT_KEY_CHAR = 0,   /**< A printable character, stored in the output buffer. */
        PROMPT_KEY_ENTER,      /**< Enter was pressed. */
        PROMPT_KEY_BACKSPACE,  /**< Delete the character before the cursor. */
        PROMPT_KEY_DELETE,     /**< Delete the character at the cursor. */
        PROMPT_KEY_LEFT,       /**< Move the cursor one character to the left. */
        PROMPT_KEY_RIGHT,      /**< Move the cursor one character to the right. */
        PROMPT_KEY_HOME,       /**< Move the cursor to the beginning of the line. */
        PROMPT_KEY_END,        /**< Move the cursor to the end of the line. */
        PROMPT_KEY_KILL_LINE,  /**< Delete everything before the cursor (Ctrl+U). */
        PROMPT_KEY_KILL_WORD,  /**< Delete the word before the cursor (Ctrl+W). */
        PROMPT_KEY_KILL_TAIL,  /**< Delete everything after the cursor (Ctrl+K). */
        PROMPT_KEY_ABORT,      /**< The user cancelled the input (Ctrl+C). */
        PROMPT_KEY_EOF,        /**< End of input (Ctrl+D or closed stdin). */
        PROMPT_KEY_NONE        /**< A key without a meaning here, ignore it. */
};

#ifdef _WIN32
static DWORD prompt_orig_mode;
#else
static struct termios prompt_orig_tios;
#endif

static bool prompt_mode_saved = false;
static bool prompt_termbox_initialized = false;

/**
 * @brief Switches the terminal to unbuffered input with a blocking read.
 */
static void prompt_raw_mode_on(void)
{
#ifdef _WIN32
        HANDLE input = GetStdHandle(STD_INPUT_HANDLE);

        if (input == INVALID_HANDLE_VALUE ||
            !GetConsoleMode(input, &prompt_orig_mode))
                return;

        DWORD mode = prompt_orig_mode;
        mode &= ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT);

        prompt_mode_saved = SetConsoleMode(input, mode) != 0;
#else
        if (tcgetattr(STDIN_FILENO, &prompt_orig_tios) != 0)
                return;

        struct termios raw = prompt_orig_tios;
        raw.c_lflag &= ~(ICANON | ECHO | ISIG);
        raw.c_iflag &= ~(IXON | ICRNL | INLCR);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;

        prompt_mode_saved = tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0;
#endif
}

/**
 * @brief Restores the terminal state saved by prompt_raw_mode_on().
 */
static void prompt_raw_mode_off(void)
{
        if (!prompt_mode_saved)
                return;

#ifdef _WIN32
        SetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), prompt_orig_mode);
#else
        tcsetattr(STDIN_FILENO, TCSANOW, &prompt_orig_tios);
#endif

        prompt_mode_saved = false;
}

/**
 * @brief Checks if the input comes from a terminal, so that it can be edited.
 */
static bool prompt_is_interactive(void)
{
#ifdef _WIN32
        return _isatty(_fileno(stdin)) != 0;
#else
        return isatty(STDIN_FILENO) != 0;
#endif
}

static bool prompt_keyboard_init(void)
{
#ifdef _WIN32
        prompt_termbox_initialized = tb_init() == TB_OK;
#else
        prompt_termbox_initialized = tb_init_fd(STDIN_FILENO) == TB_OK;
#endif

        if (prompt_termbox_initialized) {
                // So that a lone ESC is reported instead of waiting for the
                // rest of an escape sequence that never comes
                tb_set_input_mode(TB_INPUT_ESC);
        }

        return prompt_termbox_initialized;
}

static void prompt_keyboard_shutdown(void)
{
        if (prompt_termbox_initialized) {
                tb_shutdown();
        }

        prompt_termbox_initialized = false;
}

/**
 * @brief Reads a single key press through termbox.
 *
 * @param utf8 Buffer that receives the character when PROMPT_KEY_CHAR is returned.
 * @param utf8_size Size of @p utf8.
 */
static int prompt_read_key(char *utf8, size_t utf8_size)
{
        struct tb_event ev;

        if (tb_poll_event(&ev) != TB_OK)
                return PROMPT_KEY_EOF;

        if (ev.type != TB_EVENT_KEY)
                return PROMPT_KEY_NONE;

        if (ev.key == TB_KEY_SPACE) {
                if (utf8_size < 2)
                        return PROMPT_KEY_NONE;

                utf8[0] = ' ';
                utf8[1] = '\0';

                return PROMPT_KEY_CHAR;
        }

        switch (ev.key) {
        case TB_KEY_ENTER:
                return PROMPT_KEY_ENTER;
        case TB_KEY_BACKSPACE:
                return PROMPT_KEY_BACKSPACE;
        case TB_KEY_DELETE:
                return PROMPT_KEY_DELETE;
        case TB_KEY_ARROW_LEFT:
                return PROMPT_KEY_LEFT;
        case TB_KEY_ARROW_RIGHT:
                return PROMPT_KEY_RIGHT;
        case TB_KEY_HOME:
        case TB_KEY_CTRL_A:
                return PROMPT_KEY_HOME;
        case TB_KEY_END:
        case TB_KEY_CTRL_E:
                return PROMPT_KEY_END;
        case TB_KEY_CTRL_U:
                return PROMPT_KEY_KILL_LINE;
        case TB_KEY_CTRL_W:
                return PROMPT_KEY_KILL_WORD;
        case TB_KEY_CTRL_K:
                return PROMPT_KEY_KILL_TAIL;
        case TB_KEY_CTRL_C:
                return PROMPT_KEY_ABORT;
        case TB_KEY_CTRL_D:
                return PROMPT_KEY_EOF;
        default:
                break;
        }

        // Tab, the remaining control keys, function keys and so on
        if (ev.ch == 0 || utf8_size < 2)
                return PROMPT_KEY_NONE;

        char encoded[5] = {0};
        int length = tb_utf8_unicode_to_char(encoded, ev.ch);

        if (length <= 0 || (size_t)length + 1 > utf8_size)
                return PROMPT_KEY_NONE;

        memcpy(utf8, encoded, (size_t)length);
        utf8[length] = '\0';

        return PROMPT_KEY_CHAR;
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

char *prompt_read_line(char *buf, size_t buf_size, int start_col)
{
        if (buf == NULL || buf_size < 2)
                return NULL;

        if (!prompt_is_interactive()) {
                if (fgets(buf, (int)buf_size, stdin) == NULL)
                        return NULL;

                buf[strcspn(buf, "\n")] = '\0';

                return buf;
        }

        prompt_raw_mode_on();

        if (!prompt_keyboard_init()) {
                prompt_raw_mode_off();

                if (fgets(buf, (int)buf_size, stdin) == NULL)
                        return NULL;

                buf[strcspn(buf, "\n")] = '\0';

                return buf;
        }

        int term_width, term_height;
        set_term_size();
        get_term_size(&term_width, &term_height);

        int width = term_width - start_col - 1;
        if (width < MIN_LINE_WIDTH)
                width = MIN_LINE_WIDTH;

        size_t len = 0;
        size_t pos = 0;
        buf[0] = '\0';

        render_line(buf, len, pos, start_col, width);

        for (;;) {
                char ch[8] = {0};
                int key;
                size_t ch_len;

                key = prompt_read_key(ch, sizeof(ch));

                if (key == PROMPT_KEY_ABORT || key == PROMPT_KEY_EOF) {
                        prompt_keyboard_shutdown();
                        prompt_raw_mode_off();

                        printf("\n");
                        fflush(stdout);

                        return NULL;
                }

                if (key == PROMPT_KEY_ENTER)
                        break;

                ch_len = strlen(ch);

                if (key == PROMPT_KEY_CHAR) {
                        if (len + ch_len + 1 > buf_size)
                                continue;

                        memmove(buf + pos + ch_len, buf + pos, len - pos + 1);
                        memcpy(buf + pos, ch, ch_len);

                        pos += ch_len;
                        len += ch_len;
                } else if (key == PROMPT_KEY_BACKSPACE && pos > 0) {
                        size_t first = g_utf8_prev_char(buf + pos) - buf;
                        size_t count = pos - first;

                        memmove(buf + first, buf + pos, len - pos + 1);
                        pos -= count;
                        len -= count;
                } else if (key == PROMPT_KEY_DELETE && pos < len) {
                        size_t next = g_utf8_next_char(buf + pos) - buf;
                        size_t count = next - pos;

                        memmove(buf + pos, buf + next, len - next + 1);
                        len -= count;
                } else if (key == PROMPT_KEY_LEFT && pos > 0) {
                        pos = g_utf8_prev_char(buf + pos) - buf;
                } else if (key == PROMPT_KEY_RIGHT && pos < len) {
                        pos = g_utf8_next_char(buf + pos) - buf;
                } else if (key == PROMPT_KEY_HOME) {
                        pos = 0;
                } else if (key == PROMPT_KEY_END) {
                        pos = len;
                } else if (key == PROMPT_KEY_KILL_LINE) {
                        memmove(buf, buf + pos, len - pos + 1);
                        len -= pos;
                        pos = 0;
                } else if (key == PROMPT_KEY_KILL_TAIL) {
                        len = pos;
                        buf[len] = '\0';
                } else if (key == PROMPT_KEY_KILL_WORD) {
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

        prompt_keyboard_shutdown();
        prompt_raw_mode_off();

        printf("\n");
        fflush(stdout);

        return buf;
}
