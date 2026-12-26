/**
 * @file prompt.h
 * @brief Single line text input used by the first run prompts.
 */

#ifndef PROMPT_H

#define PROMPT_H

#include <stddef.h>

/**
 * @brief Reads a line of text with basic line editing.
 *
 * Printable characters are inserted at the cursor, Backspace/Delete remove
 * characters, the arrow keys, Home and End move the cursor and Ctrl+U, Ctrl+W
 * and Ctrl+K delete text. Keys that are not understood, including Tab and other
 * control characters, are ignored instead of being added to the line.
 *
 * The line is drawn starting at the column @p start_col, the prompt itself is
 * expected to have been printed already. When the input is not a terminal the
 * line is read without editing, so that piping a path into kew keeps working.
 * On Windows the line is always read without editing, because termbox input is
 * only available once the UI, and with it kew's input loop, has started.
 *
 * @param buf Buffer that receives the line, always null terminated.
 * @param buf_size Size of @p buf.
 * @param start_col Column the line is drawn at.
 *
 * @return @p buf on Enter, or NULL if the input was cancelled or closed.
 */
char *prompt_read_line(char *buf, size_t buf_size, int start_col);

#endif
