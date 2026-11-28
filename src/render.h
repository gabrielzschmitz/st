/**
 * @file render.h
 * @brief Renderer boundary for terminal drawing.
 */

/* See LICENSE for license details. */

#ifndef ST_RENDER_H
#define ST_RENDER_H

#include "st.h"

typedef struct RendererOps RendererOps;

/**
 * Backend drawing operations. Implementations own pixel-level work while
 * st.c and x.c keep terminal state and cell layout decisions.
 */
struct RendererOps {
  const char* name;

  /* Frame lifecycle. frame_pending reports whether a presented frame has not
   * completed yet. The draw loop must avoid starting a new frame then. */
  int (*frame_begin)(void);
  int (*frame_pending)(void);
  void (*frame_end)(void);
  void (*resize)(int width, int height);

  /* Primitives. RenderColor mirrors XftColor's storage so backends can read
   * channels without exposing a particular drawing library. */
  void (*clear_rect)(int x, int y, int width, int height,
                     const RenderColor* color);
  void (*draw_line)(Line line, int x1, int y1, int x2);
  void (*draw_cursor)(int cx, int cy, Glyph g, int ox, int oy, Glyph og,
                      Line line, int len);
  void (*draw_underline)(const RenderColor* color, int x, int y, int width,
                         uint32_t style, int thick, float fthick,
                         int cell_width, int cell_top, int cell_bottom);
  void (*draw_strike)(const RenderColor* color, int x, int y, int width,
                      int thick);

  /* Text drawing from the shared glyph spec buffer. */
  void (*draw_glyphs)(const RenderGlyphSpec* specs, int len,
                      const RenderColor* color);

  /* Kitty image drawing. */
  void (*draw_images)(Glyph base, Line line, int x1, int y1, int x2);
  void (*draw_image_cell)(Glyph g, int x, int y);
  void (*images_begin)(int* dirty, int rows);
  void (*images_end)(void);

  /* Image resource management. frame <= 0 means all frames, placement_id == 0
   * means all placements, and image_id == 0 means all images. */
  int (*image_upload)(uint32_t image_id, uint32_t placement_id, int frame,
                      int width, int height, const void* rgba);
  int (*image_ready)(uint32_t image_id, uint32_t placement_id, int frame);
  void (*image_free)(uint32_t image_id, uint32_t placement_id, int frame);
  void (*resources_reset)(void);

  /** Optional backend debug hook. Returns 0 on success, -1 on failure. */
  int (*debug_glyph_ppm)(uint32_t codepoint, const char* path);
};

/** Xft renderer implementation. */
extern const RendererOps render_xft_ops;

/** Install Xft callbacks used outside the RendererOps table. */
void render_xft_init(void);

/** Return the active renderer. */
const RendererOps* renderer_current(void);

/** Select a renderer by name. An unknown name is fatal. */
void renderer_select(const char* name);

/** Release renderer-owned resources before exit. */
void renderer_deinit(void);

#endif
