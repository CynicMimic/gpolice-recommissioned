#pragma once

#include <SDL.h>
#include <libretro.h>

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

struct Paths {
    std::filesystem::path core, cue, bios, saves, route, captures;
    bool handoff = false;
};

class Session {
public:
    explicit Session(Paths);
    ~Session();
    int run();
private:
    Paths paths;
    // The libretro ABI has one active core per process and C callbacks without a context pointer.
    static Session *active;
    void *module = nullptr;
    bool initialized = false, loaded = false, running = true, fast = false;
    unsigned long long fields = 0, audioFrames = 0, nonSilentFrames = 0;
    SDL_Window *window = nullptr;
    SDL_Renderer *renderer = nullptr;
    SDL_Texture *texture = nullptr;
    SDL_AudioDeviceID audio = 0;
    SDL_GameController *pad = nullptr;
    std::map<std::string, std::string> variables;
    retro_pixel_format format = RETRO_PIXEL_FORMAT_0RGB1555;
    unsigned width = 0, height = 0;
    std::vector<uint32_t> frame;
    uint16_t buttons = 0;
    double rate = 50.0;
    std::vector<uint8_t> lastCard;
    uint8_t *card = nullptr;
    std::filesystem::path cardfile;

    struct Core {
        decltype(&retro_api_version) api_version;
        decltype(&retro_set_environment) set_environment;
        decltype(&retro_set_video_refresh) set_video_refresh;
        decltype(&retro_set_audio_sample) set_audio_sample;
        decltype(&retro_set_audio_sample_batch) set_audio_sample_batch;
        decltype(&retro_set_input_poll) set_input_poll;
        decltype(&retro_set_input_state) set_input_state;
        decltype(&retro_init) init;
        decltype(&retro_deinit) deinit;
        decltype(&retro_load_game) load_game;
        decltype(&retro_unload_game) unload_game;
        decltype(&retro_get_system_av_info) get_system_av_info;
        decltype(&retro_set_controller_port_device) set_controller_port_device;
        decltype(&retro_get_memory_data) get_memory_data;
        decltype(&retro_get_memory_size) get_memory_size;
        decltype(&retro_run) run;
    } core{};
    void openCore();
    void openWindow();
    void openPad();
    void openAudio(double);
    void openCard();
    void flushCard();
    void poll();
    uint16_t readPad() const;
    void present();
    void replay();
    void play();
    void capture(const std::string &);
    void step();
    static bool environment(unsigned, void *);
    static void log(retro_log_level, const char *, ...);
    static void video(const void *, unsigned, unsigned, size_t);
    static size_t sound(const int16_t *, size_t);
    static int16_t input(unsigned, unsigned, unsigned, unsigned);
};
