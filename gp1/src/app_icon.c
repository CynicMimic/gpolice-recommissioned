#include "app_icon.h"
#include <stdio.h>

void gp_app_icon_prepare(void) {
    /* Match the retained desktop ID, including when launched directly. */
    SDL_setenv("SDL_VIDEO_X11_WMCLASS", "gpolice-recomp", 1);
    SDL_SetHint(SDL_HINT_APP_NAME, "G-Police: Recommissioned");
}

void gp_app_icon_apply(SDL_Window *window) {
    if (!window) return; /* Headless mode has no host window. */
    char *base = SDL_GetBasePath();
    if (!base) {
        fprintf(stderr, "[app-icon] executable directory: %s\n", SDL_GetError());
        return;
    }
    /* Beside the program in a Windows build (docs/WINDOWS.md#hd-files). */
    const char suffix[] = "../assets/icons/gpolice-recomp.bmp";
    size_t size = SDL_strlen(base) + sizeof suffix;
    char *path = SDL_malloc(size);
    if (!path) {
        SDL_free(base);
        fprintf(stderr, "[app-icon] cannot allocate asset path\n");
        return;
    }
    SDL_Surface *icon = NULL;
#ifdef _WIN32
    SDL_snprintf(path, size, "%s%s", base, suffix + 3);
    icon = SDL_LoadBMP(path);
#endif
    if (!icon) {
        SDL_snprintf(path, size, "%s%s", base, suffix);
        icon = SDL_LoadBMP(path);
    }
    if (icon) {
        SDL_SetWindowIcon(window, icon);
        fprintf(stderr, "[app-icon] installed %dx%d RGBA window icon\n", icon->w, icon->h);
        SDL_FreeSurface(icon); /* SDL copies the icon. */
    } else {
        /* Cosmetic failure must not prevent a game from starting. */
        fprintf(stderr, "[app-icon] %s: %s\n", path, SDL_GetError());
    }
    SDL_free(path);
    SDL_free(base);
}
