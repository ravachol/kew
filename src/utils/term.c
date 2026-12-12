/**
 * @file term.c
 * @brief Terminal manipulation utilities.
 *
 * Handles terminal capabilities (color, cursor movement, screen clearing),
 * and provides a lightweight abstraction for TUI rendering.
 */

#include "term.h"

#ifdef _WIN32
#include <winsock2.h>  // Must be before windows.h and formt document can reorder things
#endif

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <pwd.h>
#include <sys/ioctl.h> /* ioctl */
#include <sys/select.h>
#include <termios.h>

static struct termios orig_termios;
#endif

#include "common/model.h"

#include <fcntl.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>


static const int MAX_TERMINAL_ROWS = 9999;

TermSize term_size;

void set_terminal_color(int color)
{
        /*
        - 0: Black
        - 1: Red
        - 2: Green
        - 3: Yellow
        - 4: Blue
        - 5: Magenta
        - 6: Cyan
        - 7: White
        - 8: Bright Black (Gray)
        - 9: Bright Red
        - 10: Bright Green
        - 11: Bright Yellow
        - 12: Bright Blue
        - 13: Bright Magenta
        - 14: Bright Cyan
        - 15: Bright White
        */

        if (color < -1 || color > 15)
                color = 7; // default to white

        if (color == -1) {
                // Default foreground
                printf("\033[39m");
        } else if (color < 8) {
                // Normal colors (30–37)
                printf("\033[0;3%dm", color);
        } else {
                // Bright colors (90–97)
                printf("\033[0;9%dm", color - 8);
        }
}

void set_text_color_RGB(int r, int g, int b)
{
        if (r < 0 || r > 255)
                r = 255;
        if (g < 0 || g > 255)
                g = 255;
        if (b < 0 || b > 255)
                b = 255;

        printf("\033[0;38;2;%03u;%03u;%03um", (unsigned int)r, (unsigned int)g,
               (unsigned int)b);
}

void set_term_size(void)
{
#ifdef _WIN32
        HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
        CONSOLE_SCREEN_BUFFER_INFO csbi;

        term_size.rows = 24;
        term_size.cols = 80;

        if (h != INVALID_HANDLE_VALUE &&
            GetConsoleScreenBufferInfo(h, &csbi)) {

                term_size.cols = csbi.srWindow.Right - csbi.srWindow.Left + 1;
                term_size.rows = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
        }

#else
        struct winsize w;

        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == -1 ||
            w.ws_row == 0 || w.ws_col == 0) {
                w.ws_row = 24;
                w.ws_col = 80;
        }

        term_size.rows = w.ws_row;
        term_size.cols = w.ws_col;
#endif
}

void get_term_size(int *width, int *height)
{
        if (width)
                *width = term_size.cols;

        if (height)
                *height = term_size.rows;
}

#ifdef _WIN32
#include <windows.h>

static DWORD orig_mode;
static HANDLE hStdin;
static int win_saved = 0;

void save_terminal_mode(void)
{
        hStdin = GetStdHandle(STD_INPUT_HANDLE);
        if (hStdin == INVALID_HANDLE_VALUE)
                return;

        GetConsoleMode(hStdin, &orig_mode);
        win_saved = 1;
}

void set_nonblocking_mode(void)
{
        DWORD mode = orig_mode;

        // disable line buffering + echo
        mode &= ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT);

        // allow ctrl-c processing (optional)
        mode |= ENABLE_PROCESSED_INPUT;

        hStdin = GetStdHandle(STD_INPUT_HANDLE);
        if (hStdin == INVALID_HANDLE_VALUE)
                return;

        SetConsoleMode(hStdin, mode);
}

void restore_terminal_mode(void)
{
        if (win_saved)
                SetConsoleMode(hStdin, orig_mode);
}

void save_terminal_mouse_mode(void)
{
        return;
}

void restore_terminal_mouse_mode(void)
{
        return;
}

#else
#include <termios.h>
#include <unistd.h>

static struct termios orig_termios;
static int termios_saved = 0;
static int mouse_mode_saved = 0;
static int tty_fd = -1;

static int get_tty_fd(void)
{
    int fd = STDIN_FILENO;

    if (!isatty(fd)) {
        fd = open("/dev/tty", O_RDWR);
    }

    return fd;
}

void save_terminal_mode(void)
{
    tty_fd = get_tty_fd();
    if (tty_fd == -1)
        return;

    if (tcgetattr(tty_fd, &orig_termios) == 0)
        termios_saved = 1;
    else
        termios_saved = 0;
}

void set_nonblocking_mode(void)
{
        struct termios ttystate;

        ttystate = orig_termios;
        ttystate.c_lflag &= ~(ICANON | ECHO);

        ttystate.c_cc[VMIN] = 0;
        ttystate.c_cc[VTIME] = 0;

        tcsetattr(STDIN_FILENO, TCSANOW, &ttystate);
        tcflush(STDIN_FILENO, TCIFLUSH);
}

void restore_terminal_mode(void)
{
    if (!termios_saved)
        return;

    if (tty_fd == -1)
        return;

    tcsetattr(tty_fd, TCSANOW, &orig_termios);

    if (tty_fd != STDIN_FILENO)
        close(tty_fd);

    tty_fd = -1;
    termios_saved = 0;
}

void save_terminal_mouse_mode(void)
{
    int fd = get_tty_fd();
    if (fd == -1)
        return;

    /*
     * Save the current state of the mouse-related DEC private modes.
     *
     * 1000 = basic mouse reporting
     * 1002 = button + drag reporting
     * 1003 = all-motion reporting
     * 1006 = SGR mouse encoding
     *
     * The terminal emulator stores the current state internally.
     */
    static const char seq[] =
        "\033[?1000s"
        "\033[?1002s"
        "\033[?1003s"
        "\033[?1006s";

    if (write(fd, seq, sizeof(seq) - 1) == (ssize_t)(sizeof(seq) - 1))
        mouse_mode_saved = 1;
}

void restore_terminal_mouse_mode(void)
{
    if (!mouse_mode_saved)
        return;

    int fd = get_tty_fd();
    if (fd == -1)
        return;

    /*
     * Restore exactly the states that existed when
     * save_terminal_mouse_mode() was called.
     */
    static const char seq[] =
        "\033[?1000r"
        "\033[?1002r"
        "\033[?1003r"
        "\033[?1006r";

    if (write(fd, seq, sizeof(seq) - 1))
            mouse_mode_saved = 0;
}
#endif

#ifdef _WIN32
#include <conio.h>

static DWORD prompt_orig_mode;
static int prompt_mode_saved = 0;

void prompt_begin(void)
{
        HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
        if (input == INVALID_HANDLE_VALUE)
                return;

        if (!GetConsoleMode(input, &prompt_orig_mode))
                return;

        DWORD mode = prompt_orig_mode;
        mode &= ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT);
        if (SetConsoleMode(input, mode))
                prompt_mode_saved = 1;
}

void prompt_end(void)
{
        if (!prompt_mode_saved)
                return;

        SetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), prompt_orig_mode);
        prompt_mode_saved = 0;
}

int prompt_read_key(char *utf8, size_t utf8_size)
{
        int c = _getch();

        if (c == 0x00 || c == 0xe0) {
                switch (_getch()) {
                case 0x4b:
                        return PK_LEFT;
                case 0x4d:
                        return PK_RIGHT;
                case 0x47:
                        return PK_HOME;
                case 0x4f:
                        return PK_END;
                case 0x53:
                        return PK_DELETE;
                default:
                        return PK_NONE;
                }
        }

        if (c == '\r' || c == '\n')
                return PK_ENTER;
        if (c == 0x7f || c == 0x08)
                return PK_BACKSPACE;

        switch (c) {
        case 0x01:
                return PK_HOME;
        case 0x05:
                return PK_END;
        case 0x0b:
                return PK_KILL_TAIL;
        case 0x15:
                return PK_KILL_LINE;
        case 0x17:
                return PK_KILL_WORD;
        case 0x03:
                return PK_ABORT;
        case 0x04:
                return PK_EOF;
        default:
                break;
        }

        if (c < 0x20 || utf8_size < 2)
                return PK_NONE;

        utf8[0] = (char)c;
        utf8[1] = '\0';
        return PK_CHAR;
}

#else

static struct termios prompt_orig_tios;
static int prompt_mode_saved = 0;

void prompt_begin(void)
{
        if (tcgetattr(STDIN_FILENO, &prompt_orig_tios) != 0)
                return;

        struct termios raw = prompt_orig_tios;
        raw.c_lflag &= ~(ICANON | ECHO | ISIG);
        raw.c_iflag &= ~(IXON | ICRNL | INLCR);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;

        if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0)
                prompt_mode_saved = 1;
}

void prompt_end(void)
{
        if (prompt_mode_saved)
                tcsetattr(STDIN_FILENO, TCSANOW, &prompt_orig_tios);

        prompt_mode_saved = 0;
}

/**
 * @brief Byte that was read while decoding an escape sequence but belongs to the next key.
 */
static int pending_byte = -1;

/**
 * @brief Reads a single byte from stdin.
 *
 * @param timeout_ms How long to wait for a byte, negative to wait indefinitely.
 *
 * @return 1 if a byte was read, 0 on timeout or when the input is closed.
 */
static int read_prompt_byte(int timeout_ms, unsigned char *out)
{
        if (pending_byte >= 0) {
                *out = (unsigned char)pending_byte;
                pending_byte = -1;
                return 1;
        }

        if (timeout_ms >= 0) {
                fd_set fds;
                FD_ZERO(&fds);
                FD_SET(STDIN_FILENO, &fds);

                struct timeval tv;
                tv.tv_sec = timeout_ms / 1000;
                tv.tv_usec = (timeout_ms % 1000) * 1000;

                if (select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv) <= 0)
                        return 0;
        }

        return read(STDIN_FILENO, out, 1) == 1;
}

/**
 * @brief Decodes the escape sequence that follows an ESC byte.
 *
 * Only cursor movement and deletion sequences are understood, everything else
 * (function keys, pasting markers, mouse reports, ...) is reported as `PK_NONE`.
 */
static int read_prompt_escape_sequence(void)
{
        unsigned char c;

        if (!read_prompt_byte(40, &c))
                return PK_NONE;

        // Only CSI (ESC [) and SS3 (ESC O) sequences carry keys we care about,
        // for anything else the ESC was a key of its own and the byte belongs
        // to the next key press
        if (c != '[' && c != 'O') {
                pending_byte = c;
                return PK_NONE;
        }

        char params[16];
        size_t param_len = 0;
        unsigned char final = 0;

        while (read_prompt_byte(40, &c)) {
                if (c >= 0x40 && c <= 0x7e) {
                        final = c;
                        break;
                }
                if (c < 0x20 || c > 0x3f || param_len + 1 >= sizeof(params))
                        return PK_NONE;

                params[param_len++] = (char)c;
        }

        params[param_len] = '\0';

        switch (final) {
        case 'A':
        case 'B':
                // Up and down: there is nothing to do in a single line input
                return PK_NONE;
        case 'C':
                return PK_RIGHT;
        case 'D':
                return PK_LEFT;
        case 'H':
                return PK_HOME;
        case 'F':
                return PK_END;
        case '~': {
                int number = atoi(params);
                switch (number) {
                case 1:
                case 7:
                        return PK_HOME;
                case 3:
                        return PK_DELETE;
                case 4:
                case 8:
                        return PK_END;
                default:
                        // Insert, page up/down, pasting markers, ...
                        return PK_NONE;
                }
        }
        default:
                return PK_NONE;
        }
}

int prompt_read_key(char *utf8, size_t utf8_size)
{
        unsigned char c;

        if (!read_prompt_byte(-1, &c))
                return PK_EOF;

        if (c == 0x1b)
                return read_prompt_escape_sequence();

        if (c == '\r' || c == '\n')
                return PK_ENTER;
        if (c == 0x7f || c == 0x08)
                return PK_BACKSPACE;

        switch (c) {
        case 0x01:
                return PK_HOME;
        case 0x05:
                return PK_END;
        case 0x0b:
                return PK_KILL_TAIL;
        case 0x15:
                return PK_KILL_LINE;
        case 0x17:
                return PK_KILL_WORD;
        case 0x03:
                return PK_ABORT;
        case 0x04:
                return PK_EOF;
        default:
                break;
        }

        // Control characters such as Tab are never valid in a path
        if (c < 0x20)
                return PK_NONE;

        size_t continuation = 0;
        if ((c & 0xe0) == 0xc0)
                continuation = 1;
        else if ((c & 0xf0) == 0xe0)
                continuation = 2;
        else if ((c & 0xf8) == 0xf0)
                continuation = 3;
        else if (c >= 0x80)
                return PK_NONE; // A continuation byte without a lead byte

        if (continuation + 1 >= utf8_size)
                return PK_NONE;

        utf8[0] = (char)c;

        for (size_t i = 1; i <= continuation; i++) {
                unsigned char next;

                if (!read_prompt_byte(50, &next) || (next & 0xc0) != 0x80)
                        return PK_NONE;

                utf8[i] = (char)next;
        }

        utf8[continuation + 1] = '\0';
        return PK_CHAR;
}

#endif

void set_default_text_color(void)
{
        printf("\033[0m");
}

void hide_cursor(void)
{
        printf("\033[?25l");
}

void show_cursor(void)
{
        printf("\033[?25h");
        fflush(stdout);
}

void clear_rest_of_screen(void)
{
        printf("\033[J");
}

void clear_line(void)
{
        printf("\033[2K");
}

void clear_rest_of_line(void)
{
        printf("\033[K");
}

void clear_screen(void)
{
        printf("\033[3J");              // Clear scrollback buffer
        printf("\033[2J\033[3J\033[H"); // Move cursor to top-left and clear
                                        // screen and scrollback buffer
        fflush(stdout);
}

void goto_first_line_first_row(void)
{
        printf("\033[H");
}

void enable_scrolling(void)
{
        printf("\033[?7h");
}

void disable_terminal_line_input(void)
{
        setvbuf(stdout, NULL, _IOFBF, BUFSIZ);
}

void cursor_jump(int num_rows)
{
        if (num_rows < 0 || num_rows > MAX_TERMINAL_ROWS)
                return;

        printf("\033[%dA", num_rows);
        printf("\033[0m");
}

void cursor_jump_down(int num_rows)
{
        if (num_rows < 0 || num_rows > MAX_TERMINAL_ROWS)
                return;

        printf("\033[%dB", num_rows);
}

int read_input_sequence(char *seq, size_t seq_size)
{
        if (seq == NULL ||
            seq_size < 2) // Buffer needs at least 1 byte + null terminator
                return 0;

        char c;
        ssize_t bytes_read = read(STDIN_FILENO, &c, 1);
        if (bytes_read <= 0)
                return 0;

        // ASCII character (single byte, no continuation bytes)
        if ((c & 0x80) == 0) {
                if (seq_size <
                    2) // Make sure there's space for the null terminator
                        return 0;
                seq[0] = c;
                seq[1] = '\0';
                return 1;
        }

        // Determine the length of the UTF-8 sequence and validate the first
        // byte
        int additional_bytes;
        if ((c & 0xE0) == 0xC0)
                additional_bytes = 1; // 2-byte sequence
        else if ((c & 0xF0) == 0xE0)
                additional_bytes = 2; // 3-byte sequence
        else if ((c & 0xF8) == 0xF0)
                additional_bytes = 3; // 4-byte sequence
        else
                return 0; // Invalid UTF-8 start byte

        if ((size_t)(additional_bytes + 1) >= seq_size)
                return 0;

        seq[0] = c;

        // Read the continuation bytes
        bytes_read = read(STDIN_FILENO, &seq[1], additional_bytes);
        if (bytes_read != additional_bytes)
                return 0;

        // Validate continuation bytes (0x80 <= byte <= 0xBF)
        for (int i = 1; i <= additional_bytes; ++i) {
                if ((seq[i] & 0xC0) != 0x80)
                        return 0; // Invalid continuation byte
        }

        // Null terminate the string
        seq[additional_bytes + 1] = '\0';

        return additional_bytes +
               1; // Return the total length including the null terminator
}

int is_input_available(void)
{
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(STDIN_FILENO, &fds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 0;

        int ret = select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv);

        if (ret < 0) {
                return 0;
        }
        int result = (ret > 0) && (FD_ISSET(STDIN_FILENO, &fds));
        return result;
}

int get_indentation(int text_width)
{
        int term_w, term_h;
        get_term_size(&term_w, &term_h);

        if (text_width <= 0 || term_w <= 0) {
                return 0;
        }

        if (text_width >= term_w) {
                text_width = term_w;
        }

        int available_space = term_w - text_width;
        int indent = (available_space / 2) + 1;

        return indent;
}

void enter_alternate_screen_buffer(void)
{
        // Enter alternate screen buffer
        printf("\033[?1049h");
}

void exit_alternate_screen_buffer(void)
{
        // Exit alternate screen buffer
        printf("\033[?1049l");
}

void enable_terminal_mouse_buttons(void)
{
        // Enable program to accept mouse input as codes
        printf("\033[?1002h\033[?1006h");
}

void disable_terminal_mouse_buttons(void)
{
        // Disable ALL mouse modes that might have been enabled
        // Some terminals auto-enable 1004 when SGR mouse mode is on.
        // VTE (Guake) will not clear it unless explicitly disabled.
        printf("\033[?1000l"); // X10 mouse
        printf("\033[?1001l"); // Highlight tracking
        printf("\033[?1002l"); // Button tracking
        printf("\033[?1003l"); // Any-motion tracking
        printf("\033[?1004l"); // Focus events (VTE uses this!)
        printf("\033[?1006l"); // SGR mouse mode
        printf("\033[?1015l"); // urxvt mouse mode (rare but harmless)
        fflush(stdout);
}

void set_terminal_window_title(char *title)
{
        // Only change window title, no icon
        printf("\033]2;%s\007", title);
}

void save_terminal_window_title(void)
{
        // Save terminal window title on the stack
        printf("\033[22;0t");
}

void restore_terminal_window_title(void)
{
        // Restore terminal window title from the stack
        printf("\033[23;0t");
}

int str_calculate_display_width(const char *str)
{
        int width = 0;
        for (gunichar c = g_utf8_get_char(str); c; str = g_utf8_next_char(str), c = g_utf8_get_char(str)) {
                if (g_unichar_iszerowidth(c)) {
                        continue;
                } else if (g_unichar_iswide(c)) {
                        width += 2;
                } else {
                        width += 1;
                }
        }
        return width;
}

long str_truncate_display_width(const char *str, char *dst, int max_width)
{
        const char *end = str;
        int width = 0;
        for (gunichar c = g_utf8_get_char(end); c; end = g_utf8_next_char(end), c = g_utf8_get_char(end)) {
                int char_width = 0;
                if (g_unichar_iszerowidth(c)) {
                        continue;
                } else if (g_unichar_iswide(c)) {
                        char_width = 2;
                } else {
                        char_width = 1;
                }
                if (width + char_width > max_width) {
                        end = g_utf8_prev_char(end);
                        break;
                }
                width += char_width;
        }

        gchar *tmp = g_utf8_substring(str, 0, g_utf8_pointer_to_offset(str, end));
        glong len = g_utf8_strlen(tmp, -1);
        g_utf8_strncpy(dst, tmp, len);
        g_free(tmp);
        return (long)len;
}
