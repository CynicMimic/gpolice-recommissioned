#pragma once
/* Fixed fullscreen is a picture inside a desktop-sized drawable. SDL keeps
 * the windowed dimensions for F11. The owner keeps the SDL_Point alive for
 * the window's lifetime, including a preview and its possible rollback. */
#include <SDL2/SDL.h>

static inline void gp_set_fullscreen_size(SDL_Window *window, SDL_Point *size) {
    SDL_SetWindowData(window, "gp.fullscreen.size", size);
}

static inline void gp_picture_size(SDL_Window *window, int *w, int *h) {
    SDL_GL_GetDrawableSize(window, w, h);
    if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN)) return;
    const SDL_Point *size = (const SDL_Point *)SDL_GetWindowData(window, "gp.fullscreen.size");
    /* Direct backbuffer renderers need the entire source rectangle to fit.
     * Also handles a move to a smaller monitor or a transient resize. */
    if (size && size->x > 0 && size->y > 0 && size->x <= *w && size->y <= *h) {
        *w = size->x;
        *h = size->y;
    }
}

/* Bottom-left origin, as used by both OpenGL presenters. */
static inline SDL_Rect gp_picture_rect(int w, int h, int dw, int dh) {
    SDL_Rect r = {0, 0, dw, dh};
    if (w <= 0 || h <= 0 || dw <= 0 || dh <= 0) return r;
    if ((Sint64)dw * h > (Sint64)dh * w)
        r.w = (int)(((Sint64)dh * w + h / 2) / h);
    else
        r.h = (int)(((Sint64)dw * h + w / 2) / w);
    r.x = (dw - r.w) / 2;
    r.y = (dh - r.h) / 2;
    return r;
}

/* Invert the presentation for top-down drawable coordinates. */
static inline int gp_picture_point(int w, int h, int dw, int dh, double *x, double *y) {
    SDL_Rect r = gp_picture_rect(w, h, dw, dh);
    *x -= r.x;
    *y -= dh - r.y - r.h;
    if (*x < 0 || *y < 0 || *x >= r.w || *y >= r.h) return 0;
    *x *= (double)w / r.w;
    *y *= (double)h / r.h;
    return 1;
}
