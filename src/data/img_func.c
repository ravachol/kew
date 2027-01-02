/**
 * @file img_func.c
 * @brief Image rendering and conversion helpers using Chafa.
 *
 * Handles loading and displaying album art or other images in the terminal
 * using the Chafa library. Supports scaling, aspect-ratio preservation,
 * and different rendering modes (truecolor, ASCII, etc.).
 */

#include "common/appstate.h"
#include "common/model.h"

#include "ui/common_ui.h"

#include "utils/k_log.h"

#include "img_func.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Include after chafa.h for G_OS_WIN32 */
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <sys/ioctl.h> /* ioctl */
#endif

#if CHAFA_VERSION_CUR_STABLE >= G_ENCODE_VERSION(1, 16)

static gchar *tmux_allow_passthrough_original;
static gboolean tmux_allow_passthrough_is_changed;

static gboolean
apply_passthrough_workarounds_tmux(void)
{
        gboolean result = FALSE;
        gchar *standard_output = NULL;
        gchar *standard_error = NULL;
        gchar **argv = NULL;
        gint wait_status = -1;
        gchar *mode = NULL;

        /* Use g_spawn_sync with explicit argv to avoid shell injection */
        argv = g_new0(gchar *, 4);
        argv[0] = g_strdup("tmux");
        argv[1] = g_strdup("show");
        argv[2] = g_strdup("allow-passthrough");
        argv[3] = NULL;

        if (!g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
                          NULL, NULL, &standard_output, &standard_error,
                          &wait_status, NULL)) {
                g_strfreev(argv);
                goto out;
        }
        g_strfreev(argv);

        /* Parse output safely */
        if (standard_output && *standard_output) {
                gchar **lines = g_strsplit(standard_output, "\n", 2);
                if (lines[0]) {
                        gchar **parts = g_strsplit(lines[0], " ", 3);
                        if (parts[0] && parts[1]) {
                                mode = g_ascii_strdown(parts[1], -1);
                                g_strstrip(mode);
                        }
                        g_strfreev(parts);
                }
                g_strfreev(lines);
        }

        if (!mode || (strcmp(mode, "on") && strcmp(mode, "all"))) {
                argv = g_new0(gchar *, 5);
                argv[0] = g_strdup("tmux");
                argv[1] = g_strdup("set-option");
                argv[2] = g_strdup("allow-passthrough");
                argv[3] = g_strdup("on");
                argv[4] = NULL;

                result = g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
                                      NULL, NULL, &standard_output, &standard_error,
                                      &wait_status, NULL);
                g_strfreev(argv);

                if (result) {
                        tmux_allow_passthrough_original = mode;
                        tmux_allow_passthrough_is_changed = TRUE;
                }
        }

out:
        g_free(standard_output);
        g_free(standard_error);
        g_free(mode);
        return result;
}

gboolean
retirePassthroughWorkarounds_tmux(void)
{
        gboolean result = FALSE;
        gchar *standard_output = NULL;
        gchar *standard_error = NULL;
        gint wait_status = -1;
        gchar **argv = NULL;

        if (!tmux_allow_passthrough_is_changed)
                return TRUE;

        if (tmux_allow_passthrough_original) {
                // Use argument array to avoid shell injection
                argv = g_new0(gchar *, 5);
                argv[0] = g_strdup("tmux");
                argv[1] = g_strdup("set-option");
                argv[2] = g_strdup("allow-passthrough");
                argv[3] = g_strdup(tmux_allow_passthrough_original);
                argv[4] = NULL;
        } else {
                // Use argument array for unsetting the option
                argv = g_new0(gchar *, 4);
                argv[0] = g_strdup("tmux");
                argv[1] = g_strdup("set-option");
                argv[2] = g_strdup("-u");
                argv[3] = g_strdup("allow-passthrough");
        }

        result = g_spawn_sync(
            NULL, argv, NULL,
            G_SPAWN_SEARCH_PATH,
            NULL, NULL,
            &standard_output, &standard_error,
            &wait_status, NULL);

        // Free the argument array
        for (int i = 0; argv[i] != NULL; i++)
                g_free(argv[i]);
        g_free(argv);

        if (result) {
                g_free(tmux_allow_passthrough_original);
                tmux_allow_passthrough_original = NULL;
                tmux_allow_passthrough_is_changed = FALSE;
        }

        g_free(standard_output);
        g_free(standard_error);
        return result;
}

static void detect_terminal(ChafaTermInfo **term_info_out, ChafaCanvasMode *mode_out, ChafaPixelMode *pixel_mode_out,
                            ChafaPassthrough *passthrough_out, ChafaSymbolMap **symbol_map_out)
{
        ChafaCanvasMode mode;
        ChafaPixelMode pixel_mode;
        ChafaPassthrough passthrough;
        ChafaTermInfo *term_info;
        gchar **envp;

        /* Examine the environment variables and guess what the terminal can do */

        envp = g_get_environ();
        term_info = chafa_term_db_detect(chafa_term_db_get_default(), envp);

        /* Pick the most high-quality rendering possible */

        mode = chafa_term_info_get_best_canvas_mode(term_info);
        pixel_mode = chafa_term_info_get_best_pixel_mode(term_info);
        passthrough = chafa_term_info_get_is_pixel_passthrough_needed(term_info, pixel_mode)
                          ? chafa_term_info_get_passthrough_type(term_info)
                          : CHAFA_PASSTHROUGH_NONE;

        const gchar *term_name = chafa_term_info_get_name(term_info);

        if (strstr(term_name, "tmux") != NULL && pixel_mode != CHAFA_PIXEL_MODE_KITTY) {
                /* Always use sixels in tmux */
                pixel_mode = CHAFA_PIXEL_MODE_SIXELS;
                mode = CHAFA_CANVAS_MODE_TRUECOLOR;
        }

        *symbol_map_out = chafa_symbol_map_new();
        chafa_symbol_map_add_by_tags(*symbol_map_out,
                                     chafa_term_info_get_safe_symbol_tags(term_info));

        /* Hand over the information to caller */

        *term_info_out = term_info;
        *mode_out = mode;
        *pixel_mode_out = pixel_mode;
        *passthrough_out = passthrough;

        /* Cleanup */

        g_strfreev(envp);
}

#else

static void detect_terminal(ChafaTermInfo **term_info_out, ChafaCanvasMode *mode_out, ChafaPixelMode *pixel_mode_out)
{
        ChafaCanvasMode mode;
        ChafaPixelMode pixel_mode;
        ChafaTermInfo *term_info;
        gchar **envp;

        /* Examine the environment variables and guess what the terminal can do */

        envp = g_get_environ();
        term_info = chafa_term_db_detect(chafa_term_db_get_default(), envp);

        /* See which control sequences were defined, and use that to pick the most
         * high-quality rendering possible */

        if (chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_BEGIN_KITTY_IMMEDIATE_IMAGE_V1)) {
                pixel_mode = CHAFA_PIXEL_MODE_KITTY;
                mode = CHAFA_CANVAS_MODE_TRUECOLOR;
        } else if (chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_BEGIN_SIXELS)) {
                pixel_mode = CHAFA_PIXEL_MODE_SIXELS;
                mode = CHAFA_CANVAS_MODE_TRUECOLOR;
        } else {
                pixel_mode = CHAFA_PIXEL_MODE_SYMBOLS;

                if (chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_SET_COLOR_FGBG_DIRECT) && chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_SET_COLOR_FG_DIRECT) && chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_SET_COLOR_BG_DIRECT))
                        mode = CHAFA_CANVAS_MODE_TRUECOLOR;
                else if (chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_SET_COLOR_FGBG_256) && chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_SET_COLOR_FG_256) && chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_SET_COLOR_BG_256))
                        mode = CHAFA_CANVAS_MODE_INDEXED_240;
                else if (chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_SET_COLOR_FGBG_16) && chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_SET_COLOR_FG_16) && chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_SET_COLOR_BG_16))
                        mode = CHAFA_CANVAS_MODE_INDEXED_16;
                else if (chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_INVERT_COLORS) && chafa_term_info_have_seq(term_info, CHAFA_TERM_SEQ_RESET_ATTRIBUTES))
                        mode = CHAFA_CANVAS_MODE_FGBG_BGFG;
                else
                        mode = CHAFA_CANVAS_MODE_FGBG;
        }

        /* Hand over the information to caller */

        *term_info_out = term_info;
        *mode_out = mode;
        *pixel_mode_out = pixel_mode;

        /* Cleanup */

        g_strfreev(envp);
}
#endif

static ChafaPixelMode style_to_pixel_mode(const char *style)
{
        if (strcmp(style, "kitty") == 0)
                return CHAFA_PIXEL_MODE_KITTY;
        if (strcmp(style, "sixels") == 0)
                return CHAFA_PIXEL_MODE_SIXELS;
        if (strcmp(style, "block") == 0 ||
            strcmp(style, "braille") == 0 ||
            strcmp(style, "ascii") == 0 ||
            strcmp(style, "dot") == 0 ||
            strcmp(style, "vhalf") == 0 ||
            strcmp(style, "quad") == 0)
                return CHAFA_PIXEL_MODE_SYMBOLS;
        return (ChafaPixelMode)-1;
}

static ChafaSymbolTags style_to_symbol_tag(const char *style)
{
        if (strcmp(style, "braille") == 0)
                return CHAFA_SYMBOL_TAG_BRAILLE;
        if (strcmp(style, "ascii") == 0)
                return CHAFA_SYMBOL_TAG_ASCII;
        if (strcmp(style, "dot") == 0)
                return CHAFA_SYMBOL_TAG_DOT;
        if (strcmp(style, "vhalf") == 0)
                return CHAFA_SYMBOL_TAG_VHALF;
        if (strcmp(style, "quad") == 0)
                return CHAFA_SYMBOL_TAG_QUAD;
        return CHAFA_SYMBOL_TAG_BLOCK;
}

static GString *
convert_image(const void *pixels, gint pix_width, gint pix_height,
              gint pix_rowstride, ChafaPixelType pixel_type,
              gint width_cells, gint height_cells,
              gint cell_width, gint cell_height, const char *cover_style)
{
        ChafaTermInfo *term_info;
        ChafaCanvasMode mode;
        ChafaPixelMode pixel_mode;
        ChafaSymbolMap *symbol_map;
        ChafaCanvasConfig *config;
        ChafaCanvas *canvas;
        GString *printable;

        Model *model = get_model();

        if (model->state.settings.verbose_mode)
                k_log("convert_image() entered");

#if CHAFA_VERSION_CUR_STABLE >= G_ENCODE_VERSION(1, 16)

        ChafaPassthrough passthrough;
        ChafaFrame *frame;
        ChafaImage *image;
        ChafaPlacement *placement;

        detect_terminal(&term_info, &mode, &pixel_mode,
                        &passthrough, &symbol_map);

        k_log("convert_image: chafa version: %d.%d.%d",
              CHAFA_MAJOR_VERSION,
              CHAFA_MINOR_VERSION,
              CHAFA_MICRO_VERSION);

        k_log("convert_image: mode=%d pixel_mode=%d passthrough=%d",
              mode, pixel_mode, passthrough);

        k_log("TERM=%s", g_getenv("TERM"));
        k_log("COLORTERM=%s", g_getenv("COLORTERM"));
        k_log("KONSOLE_VERSION=%s", g_getenv("KONSOLE_VERSION"));
        k_log("TERM_PROGRAM=%s", g_getenv("TERM_PROGRAM"));
        k_log("TERMINAL_NAME=%s", g_getenv("TERMINAL_NAME"));
        k_log("TMUX=%s", g_getenv("TMUX"));

#ifdef _WIN32

        pixel_mode = CHAFA_PIXEL_MODE_SIXELS;
        passthrough = CHAFA_PASSTHROUGH_NONE;

#endif

        if (pixels == NULL || pix_width <= 0 || pix_height <= 0 || pix_rowstride <= 0) {
                k_log("convert_image: no valid image data, skipping");
                return NULL;
        }

        ChafaPixelMode forced_mode = style_to_pixel_mode(cover_style);
        if (forced_mode != (ChafaPixelMode)-1) {
                pixel_mode = forced_mode;
                /* detect_terminal() chose passthrough for the mode it detected;
                 * the forced mode may need it where that one did not (kitty
                 * inside tmux, where tmux would otherwise read the raw APC as a
                 * pane title). */
                passthrough = chafa_term_info_get_is_pixel_passthrough_needed(term_info, pixel_mode)
                                  ? chafa_term_info_get_passthrough_type(term_info)
                                  : CHAFA_PASSTHROUGH_NONE;
                if (forced_mode == CHAFA_PIXEL_MODE_SYMBOLS)
                        passthrough = CHAFA_PASSTHROUGH_NONE;
                chafa_symbol_map_unref(symbol_map);
                symbol_map = chafa_symbol_map_new();
                chafa_symbol_map_add_by_tags(symbol_map, style_to_symbol_tag(cover_style));
        }

        if (model->state.settings.verbose_mode)
                k_log("convert_image() ENCODE_VERSION(1, 16) mode set ");

        if (passthrough == CHAFA_PASSTHROUGH_TMUX)
                apply_passthrough_workarounds_tmux();

        config = chafa_canvas_config_new();
        chafa_canvas_config_set_canvas_mode(config, mode);
        chafa_canvas_config_set_pixel_mode(config, pixel_mode);
        chafa_canvas_config_set_geometry(config, width_cells, height_cells);

        if (cell_width > 0 && cell_height > 0) {
                /* We know the pixel dimensions of each cell. Store it in the config. */

                chafa_canvas_config_set_cell_geometry(config, cell_width, cell_height);
        }

        if (model->state.settings.verbose_mode)
                k_log("convert_image() ENCODE_VERSION(1, 16) geometry set ");

        chafa_canvas_config_set_passthrough(config, passthrough);
        chafa_canvas_config_set_symbol_map(config, symbol_map);

        if (model->state.settings.verbose_mode)
                k_log("convert_image() ENCODE_VERSION(1, 16) symbol map set ");

        canvas = chafa_canvas_new(config);
        frame = chafa_frame_new_borrow(pixels, pixel_type,
                                pix_width, pix_height, pix_rowstride);
        image = chafa_image_new();
        chafa_image_set_frame(image, frame);

        if (model->state.settings.verbose_mode)
                k_log("convert_image() ENCODE_VERSION(1, 16) set frame done ");

        placement = chafa_placement_new(image, 1);
        chafa_placement_set_tuck(placement, CHAFA_TUCK_FIT);
        chafa_placement_set_halign(placement, CHAFA_ALIGN_CENTER);
        chafa_placement_set_valign(placement, CHAFA_ALIGN_CENTER);
        chafa_canvas_set_placement(canvas, placement);

        if (model->state.settings.verbose_mode)
                k_log("convert_image() ENCODE_VERSION(1, 16) placement set ");

        printable = chafa_canvas_print(canvas, NULL);

        /* Clean up and return */

        chafa_placement_unref(placement);
        chafa_image_unref(image);
        chafa_frame_unref(frame);
        chafa_canvas_unref(canvas);
        chafa_canvas_config_unref(config);
        chafa_symbol_map_unref(symbol_map);
        chafa_term_info_unref(term_info);
        canvas = NULL;
        config = NULL;
        symbol_map = NULL;
        term_info = NULL;

        if (model->state.settings.verbose_mode)
                k_log("convert_image() ENCODE_VERSION(1, 16) path done ");

        return printable;

#elif CHAFA_VERSION_CUR_STABLE >= G_ENCODE_VERSION(1, 14)

        ChafaFrame *frame;
        ChafaImage *image;
        ChafaPlacement *placement;

        detect_terminal(&term_info, &mode, &pixel_mode);

        ChafaPixelMode forced_mode_14 = style_to_pixel_mode(cover_style);
        if (forced_mode_14 != (ChafaPixelMode)-1)
                pixel_mode = forced_mode_14;

        symbol_map = chafa_symbol_map_new();
        chafa_symbol_map_add_by_tags(symbol_map, style_to_symbol_tag(cover_style));

        config = chafa_canvas_config_new();
        chafa_canvas_config_set_canvas_mode(config, mode);
        chafa_canvas_config_set_pixel_mode(config, pixel_mode);
        chafa_canvas_config_set_geometry(config, width_cells, height_cells);
        chafa_canvas_config_set_symbol_map(config, symbol_map);

        if (cell_width > 0 && cell_height > 0)
                chafa_canvas_config_set_cell_geometry(config, cell_width, cell_height);

        canvas = chafa_canvas_new(config);
        frame = chafa_frame_new_borrow((gpointer)pixels, pixel_type, pix_width,
                                       pix_height, pix_rowstride);
        image = chafa_image_new();
        chafa_image_set_frame(image, frame);

        placement = chafa_placement_new(image, 1);
        chafa_placement_set_tuck(placement, CHAFA_TUCK_FIT);
        chafa_placement_set_halign(placement, CHAFA_ALIGN_CENTER);
        chafa_placement_set_valign(placement, CHAFA_ALIGN_CENTER);
        chafa_canvas_set_placement(canvas, placement);

        printable = chafa_canvas_print(canvas, term_info);

        chafa_placement_unref(placement);
        chafa_image_unref(image);
        chafa_frame_unref(frame);
        chafa_canvas_unref(canvas);
        chafa_canvas_config_unref(config);
        chafa_symbol_map_unref(symbol_map);
        chafa_term_info_unref(term_info);
        canvas = NULL;
        config = NULL;
        symbol_map = NULL;
        term_info = NULL;

        if (model->state.settings.verbose_mode)
                k_log("convert_image() ENCODE_VERSION(1, 14) path done ");

        return printable;
#else
        detect_terminal(&term_info, &mode, &pixel_mode);

        ChafaPixelMode forced_mode_old = style_to_pixel_mode(cover_style);
        if (forced_mode_old != (ChafaPixelMode)-1)
                pixel_mode = forced_mode_old;

        symbol_map = chafa_symbol_map_new();
        chafa_symbol_map_add_by_tags(symbol_map, style_to_symbol_tag(cover_style));

        /* Set up a configuration with the symbols and the canvas size in characters */

        config = chafa_canvas_config_new();
        chafa_canvas_config_set_canvas_mode(config, mode);
        chafa_canvas_config_set_pixel_mode(config, pixel_mode);
        chafa_canvas_config_set_geometry(config, width_cells, height_cells);
        chafa_canvas_config_set_symbol_map(config, symbol_map);

        if (cell_width > 0 && cell_height > 0) {
                /* We know the pixel dimensions of each cell. Store it in the config. */

                chafa_canvas_config_set_cell_geometry(config, cell_width, cell_height);
        }

        /* Create canvas */

        canvas = chafa_canvas_new(config);

        /* Draw pixels to the canvas */

        chafa_canvas_draw_all_pixels(canvas,
                                     pixel_type,
                                     pixels,
                                     pix_width,
                                     pix_height,
                                     pix_rowstride);

        /* Build printable string */
        printable = chafa_canvas_print(canvas, term_info);

        /* Clean up and return */

        chafa_canvas_unref(canvas);
        chafa_canvas_config_unref(config);
        chafa_symbol_map_unref(symbol_map);
        chafa_term_info_unref(term_info);
        canvas = NULL;
        config = NULL;
        symbol_map = NULL;
        term_info = NULL;

        model = get_model();

        if (model->state.settings.verbose_mode)
                k_log("convert_image() default path done ");

        return printable;
#endif
}

float calc_aspect_ratio(void)
{
        Model *model = get_model();
        gint cell_width = -1, cell_height = -1;
        TermSize term_size = model->term_size;

        if (term_size.cols > 0 && term_size.rows > 0 && term_size.width_pixels > 0 && term_size.height_pixels > 0) {
                cell_width = term_size.width_pixels / term_size.cols;
                cell_height = term_size.height_pixels / term_size.rows;
        }

        // Set default for some terminals
        if (cell_width == -1 && cell_height == -1) {
                cell_width = 8;
                cell_height = 16;
        }

        return (float)cell_height / (float)cell_width;
}

float get_aspect_ratio()
{
        gint cell_width = -1, cell_height = -1;

        Model *model = get_model();

        TermSize term_size = model->term_size;

        if (term_size.cols > 0 && term_size.rows > 0 &&
            term_size.width_pixels > 0 && term_size.height_pixels > 0) {
                cell_width = term_size.width_pixels / term_size.cols;
                cell_height = term_size.height_pixels / term_size.rows;
        }

        // Set default cell size for some terminals
        if (cell_width == -1 || cell_height == -1) {
                cell_width = 8;
                cell_height = 16;
        }

        if (cell_width < 4 || cell_width > 100)
                cell_width = 8;

        if (cell_height < 8 || cell_height > 100)
                cell_height = 16;

        // Calculate corrected width based on aspect ratio correction
        return (float)cell_height / (float)cell_width;
}

void free_image_payload(ImagePayload **img)
{
        if (!*img)
                return;

        if ((*img)->data)
                free((*img)->data);

        free(*img);
        *img = NULL;
}

int draw_bitmap_to_buf(DrawBuffer *buf, int row, int col,
                              const unsigned char *pixels, int width, int height, int max_width,
                              int base_height, const TermSize *term_size, bool centered, size_t img_hash,
                              const char *cover_style, int just_mark_cover, bool draw_occupied_markers, bool draw_wide)
{
        int cell_width = 8;
        int cell_height = 16;

        Model *model = get_model();

        if (model->state.settings.verbose_mode)
                k_log("draw_bitmap_to_buf() entered");

        // Validate arguments.
        if (!just_mark_cover && (!buf || !buf->cells || !term_size || !pixels)) {
                k_log("Invalid draw arguments.");
                return 0;
        }

        if (buf->rows <= 0 || buf->cols <= 0) {
                k_log("Invalid draw buffer dimensions.");
                return 0;
        }

        if (!just_mark_cover && (width <= 0 || height <= 0)) {
                k_log("Invalid image dimensions.");
                return 0;
        }

        if (max_width <= 0 || base_height <= 0) {
                k_log("Invalid requested image dimensions.");
                return 0;
        }

        // Validate RGBA8 buffer size.
        if (!draw_occupied_markers && !just_mark_cover && ((size_t)width > SIZE_MAX / 4)) {
                k_log("Image width overflow.");
                return 0;
        }

        size_t stride = (size_t)width * 4;

        if (!draw_occupied_markers && !just_mark_cover && ((size_t)height > SIZE_MAX / stride)) {
                k_log("Image size overflow.");
                return 0;
        }

#ifdef _WIN32
        // Use the default monospace cell ratio.
        if ((term_size->cols > 0 && term_size->rows > 0) && (term_size->cell_width <= 0 || term_size->cell_height <= 0)) {
                cell_width = 10;
                cell_height = 20;
        } else {
                cell_width = term_size->cell_width;
                cell_height = term_size->cell_height;
        }
#else
        if (term_size->cols > 0 && term_size->rows > 0 &&
            term_size->width_pixels > 0 &&
            term_size->height_pixels > 0) {

                cell_width = term_size->width_pixels / term_size->cols;
                cell_height = term_size->height_pixels / term_size->rows;
        }
#endif

#ifdef DEBUG
        k_log("img_func entered: pixels=%p width=%d height=%d",
              (const void *)pixels, width, height);
#endif

        if (cell_width <= 0 || cell_height <= 0) {
                k_log("Invalid cell dimensions.");
                return 0;
        }

        // Terminal cell aspect ratio.
        float cell_ratio = (float)cell_height / (float)cell_width;

        // Source image aspect.
        float image_ratio = (float)width / (float)height;

        if (isnan(image_ratio)) {
                image_ratio = 1.0;
        }

        // Keep requested height.
        int corrected_height = base_height;

        // Calculate width in terminal cells.
        int corrected_width = (int)(corrected_height *
                                    image_ratio *
                                    cell_ratio);

        if (draw_wide)
        {
                corrected_width = max_width - 2;
        }

        // If too wide, limit width and reduce height.
        if (corrected_width > max_width) {

                corrected_width = max_width;

                corrected_height = (int)(corrected_width /
                                         (image_ratio * cell_ratio));
        }

        // Minimum size.
        if (corrected_width < 1)
                corrected_width = 1;

        if (corrected_height < 1)
                corrected_height = 1;

        if (term_size->cols > 0 && corrected_width > term_size->cols) {
                k_log("Invalid terminal dimensions.");
                return 0;
        }

        if (term_size->rows > 0 && corrected_height > term_size->rows) {
                k_log("Invalid terminal dimensions.");
                return 0;
        }

        if (centered && term_size->cols > 0)
                col = ((term_size->cols - corrected_width) / 2) + 1;

        // Bounds check.
        if (row < 0 || row >= buf->rows || col < 0 || col >= buf->cols) {
                k_log("Bounds check failed.");
                return 0;
        }

        // Store the encoded blob in an ImagePayload and place it in the buffer.
        ImagePayload *img = calloc(1, sizeof(ImagePayload));
        if (!img) {
                return 0;
        }

        img->protocol = IMAGE_SIXEL;
        img->pixel_w = corrected_width * cell_width;
        img->pixel_h = corrected_height * cell_height;
        img->id = img_hash;
        img->screen_h = corrected_height;
        img->screen_w = corrected_width;

        if (!just_mark_cover) {
                GString *printable = convert_image(
                    pixels, width, height,
                    stride,
                    CHAFA_PIXEL_RGBA8_UNASSOCIATED,
                    corrected_width, corrected_height,
                    cell_width, cell_height, cover_style);

                if (!printable) {
                        free(img);
                        return 0;
                }

                img->data_len = printable->len;
                img->data = (uint8_t *)g_string_free(printable, FALSE);

                if (!img->data && img->data_len > 0) {
                        free(img);
                        return 0;
                }
        }

        printf("\033[%d;%dH", row, col);

        pthread_mutex_lock(&(model->state.drawbuffer_mutex));

        Cell *anchor = &buf->cells[row * buf->cols + col];

        if (!anchor)
                return 0;

        if (model->state.settings.verbose_mode)
                k_log("draw_bitmap_to_buf() freeing payloads");

        anchor->kind = CELL_NORMAL;

        if (anchor->image)
                free_image_payload(&anchor->image);

        if (anchor->link)
                free_link_payload(&anchor->link);

        if (model->state.settings.verbose_mode)
                k_log("draw_bitmap_to_buf() freed payloads");

        anchor->kind = CELL_IMAGE_ANCHOR;
        anchor->image = img;
        anchor->link = NULL;

        if (draw_occupied_markers) {
                int rows = MIN(row + corrected_height, buf->rows);
                int cols = MIN(col + corrected_width, buf->cols);

                for (int r = row; r < rows; r++) {
                        for (int c = col; c < cols; c++) {
                                if (r == row && c == col)
                                        continue;

                                Cell *cell = &buf->cells[r * buf->cols + c];

                                free_link_payload(&cell->link);
                                free_image_payload(&cell->image);

                                cell->kind = CELL_OCCUPIED;
                                cell->image = NULL;
                                cell->link = NULL;
                        }
                }
        }

        pthread_mutex_unlock(&(model->state.drawbuffer_mutex));

        if (model->state.settings.verbose_mode)
                k_log("draw_bitmap_to_buf() done");

        return corrected_height;
}

void chafa_shutdown(void)
{
#ifdef CHAFA_VERSION_1_16
        retirePassthroughWorkarounds_tmux();
#endif
}
