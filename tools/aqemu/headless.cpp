// The Aquarius+ emulator without a window: runs a script as fast as it can.
//   aqemu SDCARD_FOLDER PROFILE_FOLDER SCRIPT
// Each line of the script is a frame (60 a second, from 0) and what to do then, in order:
//   100 key 40          a key (USB scan code: 4 is A, 40 Enter ...) goes down, and up 4 frames later
//   100 down 225        a key goes down; `up 225`: and up
//   100 type RUN "X"    types a line, and Enter
//   100 mouse 160 100 1 the mouse at (160, 100) with the buttons 1
//   100 shot a.png      the screen
//   100 peek 32 0 16    16 bytes of page 32 (32-63 RAM, 20 video, 21 characters; and for us 22 the text, 23 its colours) from offset 0, to the output
//   100 poke 32 0 1 2 3 and bytes into it
//   100 trace a.txt   from now on what the DAC and the AYs are given goes to a file: the time in lines (262 a frame), the port, the value
//   100 exit
#define private public
#define protected public
#include "fpga_cores/aqplus/AqpEmuState.cpp"
#undef private
#undef protected
#include "Config.h"
#include "FPGA.h"
#include "VFS.h"
#include "FpgaCore.h"
#include "FreeRtosMock.h"
#include "Keyboard.h"
#include "lodepng.h"
#include <sstream>

extern "C" void app_main(void);

struct Event {
    long        frame;
    std::string what, rest;
};

static uint8_t *at(AqpEmuState *s, int page, int offset) {
    offset &= 0x3FFF;
    if (page == 20) return s->video.videoRam + offset;
    if (page == 21) return s->video.charRam + (offset & 0x7FF);
    if (page == 22) return s->video.screenRam + (offset & 0x7FF);
    if (page == 23) return s->video.colorRam + (offset & 0x7FF);
    return page >= 32 && page < 64 ? s->mainRam + (page - 32) * 0x4000 + offset : nullptr;
}

int main(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "usage: aqemu SDCARD_FOLDER PROFILE_FOLDER SCRIPT\n");
        return 2;
    }
    std::multimap<long, Event> events;
    std::ifstream              in(argv[3]);
    if (!in.good()) {
        fprintf(stderr, "no script %s\n", argv[3]);
        return 2;
    }
    for (std::string line; std::getline(in, line);) {
        std::istringstream s(line);
        Event              e;
        if (!(s >> e.frame >> e.what)) continue;
        std::getline(s >> std::ws, e.rest);
        events.emplace(e.frame, e);
        if (e.what == "key") events.emplace(e.frame + 4, Event{e.frame + 4, "up", e.rest});
    }
    srand(1);                                   // (what is in the RAM at the start)
    auto config = Config::instance();
    config->init(argv[2]);
    config->sdCardPath = argv[1];
    setSDCardPath(argv[1]);
    FPGA::instance()->init();
    FreeRtosMock_init();
    app_main();

    for (long frame = 0; !events.empty(); frame++) {
        auto state = std::dynamic_pointer_cast<AqpEmuState>(EmuState::get());
        if (!state) {
            fprintf(stderr, "frame %ld: the Aquarius+ core is not running\n", frame);
            _exit(1);
        }
        while (!events.empty() && events.begin()->first <= frame) {
            Event e = events.begin()->second;
            events.erase(events.begin());
            std::istringstream a(e.rest);
            if (e.what == "key" || e.what == "down" || e.what == "up") {
                int code = 0;
                a >> code;
                Keyboard::instance()->handleScancode(code, e.what != "up");
            } else if (e.what == "type") {
                state->pasteText(e.rest + "\n");
            } else if (e.what == "mouse") {
                int x = 0, y = 0, b = 0;
                a >> x >> y >> b;
                FpgaCore::get()->mouseReport(x * 2 + 32, y * 2 + 32, b, 0, true);
            } else if (e.what == "shot") {
                int w, h;
                state->getVideoSize(w, h);
                std::vector<uint8_t> px(w * h * 4);
                state->getPixels(px.data(), w * 4);
                if (lodepng::encode(e.rest, px, w, h)) {
                    fprintf(stderr, "cannot write %s\n", e.rest.c_str());
                    _exit(1);
                }
            } else if (e.what == "peek") {
                int page = 0, offset = 0, n = 0;
                a >> page >> offset >> n;
                printf("%ld %d:%04X", frame, page, offset);
                for (int i = 0; i < n; i++)
                    if (auto p = at(state.get(), page, offset + i)) printf(" %02X", *p);
                printf("\n");
            } else if (e.what == "poke") {
                int page = 0, offset = 0, v;
                a >> page >> offset;
                while (a >> v)
                    if (auto p = at(state.get(), page, offset++)) *p = v;
            } else if (e.what == "profile") {           // where the program spends its time from now on; or, the second time, until now: each 16 bytes, with the page, by memory reads
                static std::map<int, long> spent;
                static bool on;
                auto *st = state.get();
                if (!on) {
                    auto was = st->z80Core.memRead;
                    st->z80Core.memRead = [st, was](uint16_t a) { int pc = st->z80Core.z80ctx.PC; if (on) spent[(st->bankRegs[pc >> 14] & 63) << 16 | (pc & 0xFFF0)]++; return was(a); };
                } else
                    for (auto &[at, n] : spent) fprintf(stderr, "spent %02X %04X %ld\n", at >> 16, at & 0xFFFF, n);
                on = !on;
            } else if (e.what == "regs") {              // where the program is: PC, SP, the four pages, and what is on the stack
                auto &z = state->z80Core.z80ctx;
                auto *b = state->bankRegs;
                fprintf(stderr, "%ld PC %04X SP %04X pages %d %d %d %d BC %04X DE %04X HL %04X stack", frame, z.PC, z.R1.wr.SP, b[0] & 63, b[1] & 63, b[2] & 63, b[3] & 63, z.R1.wr.BC, z.R1.wr.DE, z.R1.wr.HL);
                for (int i = 0; i < 24; i += 2)
                    if (auto p = at(state.get(), b[(z.R1.wr.SP + i & 0xFFFF) >> 14] & 63, z.R1.wr.SP + i & 0x3FFF)) fprintf(stderr, " %04X", p[0] | p[1] << 8);
                fprintf(stderr, "\n");
            } else if (e.what == "trace") {
                FILE *f   = fopen(e.rest.c_str(), "w");
                auto  s   = state.get();
                auto  old = s->z80Core.ioWrite;
                s->z80Core.ioWrite = [f, s, old, &frame](uint16_t addr, uint8_t data) {
                    int port = addr & 0xFF;
                    if (port == 0xEC || (port >= 0xF6 && port <= 0xF9)) fprintf(f, "%ld %X %d\n", frame * 262 + s->video.videoLine, port, data), fflush(f);
                    old(addr, data);
                };
            } else if (e.what == "exit") {
                fflush(stdout);
                _exit(0);
            } else {
                fprintf(stderr, "what is \"%s\"?\n", e.what.c_str());
                _exit(2);
            }
        }
        state->emulateFrame(nullptr, 735);
    }
    fflush(stdout);
    _exit(0);                                   // (the mock tasks are still running)
}
