#pragma once
#include <SDL.h>
#include <cstdint>
#include <iterator>

inline uint16_t readDigitalPad(SDL_GameController* pad) {
    // Ordered by the stable libretro digital joypad IDs, from B/Cross through R2.
    constexpr SDL_Scancode keys[]{SDL_SCANCODE_X, SDL_SCANCODE_Z, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_RETURN,
        SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_C,
        SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_Q, SDL_SCANCODE_E};
    constexpr SDL_GameControllerButton gamepad[]{SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_X,
        SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_DPAD_UP,
        SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
        SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
        SDL_CONTROLLER_BUTTON_RIGHTSHOULDER};
    const Uint8 *keyboard = SDL_GetKeyboardState(nullptr);
    uint16_t mask = 0;
    for (size_t i = 0; i < std::size(keys); ++i) if (keyboard[keys[i]]) mask |= 1U << i;
    if (!pad) return mask;
    for (size_t i = 0; i < std::size(gamepad); ++i)
        if (SDL_GameControllerGetButton(pad, gamepad[i])) mask |= 1U << i;
    if (SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 10000) mask |= 1U << 12;
    if (SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 10000) mask |= 1U << 13;
    const int x = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
    const int y = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
    if (x < -16000) mask |= 1U << 6;
    if (x > 16000) mask |= 1U << 7;
    if (y < -16000) mask |= 1U << 4;
    if (y > 16000) mask |= 1U << 5;
    return mask;
}
