// Boots a generated Game Boy program through TGB Dual's libretro API, as
// Provenance's bridge does, and checks video, audio and save states.
#include <libtgbdual/libtgbdual.h>

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static void fail(int code, const char *what) {
    std::fprintf(stderr, "smoke: %s\n", what);
    std::exit(code);
}

static const size_t ROM_SIZE = 0x8000;
static uint8_t rom[ROM_SIZE];

// The program starts a 440 Hz square wave on sound channel 2, sets the
// background palette so colour 0 is the darkest shade, then counts at $C000
// forever.
static void build_rom() {
    static const uint8_t entry[] = {0x00, 0xC3, 0x50, 0x01};  // nop; jp $0150
    std::memcpy(&rom[0x100], entry, sizeof entry);
    std::memcpy(&rom[0x134], "CORESMOKE", 9);
    rom[0x147] = 0x00;  // ROM only
    rom[0x148] = 0x00;  // 32 KiB
    rom[0x149] = 0x00;  // no cartridge RAM
    static const uint8_t program[] = {
        0xF3,                    // di
        0x3E, 0x80, 0xE0, 0x26,  // NR52: sound on
        0x3E, 0x77, 0xE0, 0x24,  // NR50: full volume both sides
        0x3E, 0xFF, 0xE0, 0x25,  // NR51: every channel to both sides
        0x3E, 0x80, 0xE0, 0x16,  // NR21: 50% duty
        0x3E, 0xF0, 0xE0, 0x17,  // NR22: volume 15, no envelope
        0x3E, 0xD6, 0xE0, 0x18,  // NR23: frequency 1750 (440 Hz), low bits
        0x3E, 0x86, 0xE0, 0x19,  // NR24: trigger, high bits
        0x3E, 0x03, 0xE0, 0x47,  // BGP: colour 0 = shade 3
        0x3E, 0x91, 0xE0, 0x40,  // LCDC: display and background on
        0x21, 0x00, 0xC0,        // ld hl,$C000
        0x34,                    // loop: inc (hl)
        0x18, 0xFD,              // jr loop
    };
    std::memcpy(&rom[0x150], program, sizeof program);
    uint8_t header = 0;
    for (size_t i = 0x134; i <= 0x14C; i++) header = header - rom[i] - 1;
    rom[0x14D] = header;
    uint16_t global = 0;
    for (size_t i = 0; i < ROM_SIZE; i++)
        if (i != 0x14E && i != 0x14F) global += rom[i];
    rom[0x14E] = global >> 8;
    rom[0x14F] = global & 0xFF;
}

static std::vector<uint16_t> frame_pixels;
static unsigned frame_width, frame_height;
static size_t frame_samples;
static int16_t sample_min, sample_max, right_min, right_max;
static bool frame_delivered;

static void video(const void *data, unsigned width, unsigned height, size_t pitch) {
    if (!data) fail(5, "the engine sent a duplicate frame it was not offered");
    if (width != 160 || height != 144 || pitch < width * 2) fail(5, "the frame is not 160x144");
    frame_width = width;
    frame_height = height;
    frame_pixels.resize(size_t(width) * height);
    for (unsigned y = 0; y < height; y++)
        std::memcpy(&frame_pixels[y * width], static_cast<const uint8_t *>(data) + y * pitch, width * 2);
    frame_delivered = true;
}

static size_t audio_batch(const int16_t *data, size_t frames) {
    for (size_t i = 0; i < frames; i++) {
        const int16_t left = data[2 * i], right = data[2 * i + 1];
        if (left < sample_min) sample_min = left;
        if (left > sample_max) sample_max = left;
        if (right < right_min) right_min = right;
        if (right > right_max) right_max = right;
    }
    frame_samples += frames;
    return frames;
}

static void input_poll() {}
static int16_t input_state(unsigned, unsigned, unsigned, unsigned) { return 0; }

static void log_printf(enum retro_log_level level, const char *format, ...) {
    if (level < RETRO_LOG_WARN) return;
    va_list args;
    va_start(args, format);
    std::vfprintf(stderr, format, args);
    va_end(args);
}

static bool environment(unsigned command, void *data) {
    switch (command) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        return *static_cast<const enum retro_pixel_format *>(data) == RETRO_PIXEL_FORMAT_RGB565;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        static_cast<struct retro_log_callback *>(data)->log = log_printf;
        return true;
    default:
        return false;
    }
}

static void run_frame() {
    frame_samples = 0;
    sample_min = sample_max = right_min = right_max = 0;
    frame_delivered = false;
    retro_run();
    if (!frame_delivered) fail(5, "retro_run sent no frame");
}

struct Snapshot {
    std::vector<uint16_t> pixels;
    std::vector<uint8_t> ram;
};

int main() {
    build_rom();
    retro_set_environment(environment);
    retro_set_video_refresh(video);
    retro_set_audio_sample_batch_tgbdual(audio_batch);
    retro_set_input_poll(input_poll);
    retro_set_input_state(input_state);
    retro_init();

    struct retro_game_info game = {"smoke.gb", rom, ROM_SIZE, nullptr};
    if (!retro_load_game(&game)) fail(3, "retro_load_game failed");
    struct retro_system_av_info av;
    retro_get_system_av_info(&av);
    const double rate = av.timing.sample_rate;
    if (!std::isfinite(rate) || rate < 8000 || rate > 192000) fail(3, "invalid sample rate");
    if (!std::isfinite(av.timing.fps) || av.timing.fps < 59 || av.timing.fps > 61) fail(3, "invalid frame rate");

    size_t total = 0;
    for (int i = 0; i < 60; i++) {
        run_frame();
        total += frame_samples;
    }
    // Every tile is colour 0, which the palette maps to the darkest shade.
    const uint16_t backdrop = frame_pixels[0];
    for (uint16_t p : frame_pixels)
        if (p != backdrop) fail(5, "the picture is not one colour");
    if ((backdrop >> 11) > 8 || ((backdrop >> 5) & 0x3F) > 16 || (backdrop & 0x1F) > 8) fail(5, "the backdrop is not dark");
    const double seconds = 60.0 / av.timing.fps;
    if (total < rate * seconds * 0.97 || total > rate * seconds * 1.03) fail(6, "60 frames do not match the sample rate");
    if (sample_max - sample_min < 1000 || right_max - right_min < 1000) fail(7, "sound channel 2 is silent");

    uint8_t *ram = static_cast<uint8_t *>(retro_get_memory_data_tgbdual(RETRO_MEMORY_SYSTEM_RAM));
    const size_t ram_size = retro_get_memory_size_tgbdual(RETRO_MEMORY_SYSTEM_RAM);
    if (!ram || ram_size < 0x2000) fail(8, "no work RAM");

    // A state saved now must replay the next frames' video and RAM exactly.
    const size_t state_size = retro_serialize_size();
    std::vector<uint8_t> state(state_size);
    if (!state_size || !retro_serialize(state.data(), state_size)) fail(8, "retro_serialize failed");
    const std::vector<uint8_t> saved_ram(ram, ram + ram_size);
    Snapshot expected[10];
    bool counted = false;
    for (auto &snapshot : expected) {
        run_frame();
        snapshot.pixels = frame_pixels;
        snapshot.ram.assign(ram, ram + ram_size);
        counted |= snapshot.ram[0] != saved_ram[0];
    }
    if (!counted) fail(14, "the program's counter at $C000 never changed");
    for (size_t i = 0x100; i < 0x200; i++) ram[i] = ~saved_ram[i];
    if (!retro_unserialize(state.data(), state_size)) fail(9, "retro_unserialize failed");
    if (std::memcmp(ram, saved_ram.data(), ram_size) != 0) fail(11, "loading the state did not restore RAM");
    for (const auto &snapshot : expected) {
        run_frame();
        if (frame_pixels != snapshot.pixels) fail(12, "replayed video differs");
        if (std::memcmp(ram, snapshot.ram.data(), ram_size) != 0) fail(13, "replayed RAM differs");
    }

    retro_unload_game();
    // A frontend may load another game in the same process; the second load
    // must work and must not touch state the first unload freed.
    if (!retro_load_game(&game)) fail(3, "retro_load_game failed after an unload");
    run_frame();
    retro_unload_game();
    retro_deinit();
    std::puts("smoke: ok");
    return 0;
}
