// Called once per completed guest field, before the normal SIO pad sampler.
// The optional replay feeds the original game's pad port and releases it at EOF.
static int woj_route_input(int normal)
{
    static const char* route = std::getenv("WOJ_PSX_ROUTE");
    if (!route) return normal;
    static FILE* input = std::fopen(route, "r");
    if (!input) {
        std::perror("Weapons of Justice input route");
        std::exit(2);
    }
    static int left = 0;
    static unsigned mask = 0;
    static unsigned field = 0;
    static const bool checking = std::getenv("WOJ_PSX_CHECK") != nullptr;
    if (checking && field >= 7795 && (field - 7795) % 5 == 0) {
        const uint32_t actor = psx_read_word(0x800b2ef0);
        if (actor < 0x80000000u || actor > 0x801ffd00u) {
            std::fprintf(stderr, "Invalid actor at verification field %u\n", field);
            std::exit(3);
        }
        const uint32_t motion = psx_read_word(actor + 0x2c);
        if (motion < 0x80000000u || motion > 0x801fff00u) std::exit(3);
        std::printf("WOJ flight %u %08x %d %d %d %d %d\n", field, actor,
                    (int32_t)psx_read_word(motion + 0x4c), (int32_t)psx_read_word(motion + 0x54),
                    (int32_t)psx_read_word(actor + 0x254), (int16_t)psx_read_half(0x801173cc),
                    (int32_t)psx_read_word(motion + 0x88));
        if (field == 7795 || field == 7855 || field == 7915) {
            GpuDisplayInfo display{};
            gpu_get_display_info(&display);
            char path[32];
            std::snprintf(path, sizeof(path), "flight-%u.ppm", field);
            FILE* frame = std::fopen(path, "wb");
            if (!frame || !display.width || !display.height) std::exit(3);
            std::fprintf(frame, "P6\n%u %u\n255\n", display.width, display.height);
            for (unsigned y = 0; y < display.height; ++y) {
                for (unsigned x = 0; x < display.width; ++x) {
                    uint8_t rgb[3];
                    gpu_display_pixel_rgb(&display, x, y, &rgb[0], &rgb[1], &rgb[2]);
                    if (std::fwrite(rgb, 1, 3, frame) != 3) std::exit(3);
                }
            }
            if (std::fclose(frame)) std::exit(3);
        }
    }
    if (!left) {
        if (std::fscanf(input, "%d %x", &left, &mask) != 2) {
            std::fclose(input);
            route = nullptr;
            if (checking) std::exit(0);
            std::fprintf(stderr, "Weapons of Justice: original controls released to player\n");
            return normal;
        }
        if (left < 1 || mask > 0xffffu) std::exit(2);
    }
    --left;
    ++field;
    return (uint16_t)~mask;
}
