#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <getopt.h>
#include <unistd.h>
#include <CoreFoundation/CoreFoundation.h>

#include "audio.h"
#include "midi.h"
#include "state.h"
#include "display.h"

#define VERSION "1.0"

static volatile sig_atomic_t g_quit = 0;

static void signal_handler(int sig) {
    (void)sig;
    g_quit = 1;
    CFRunLoopStop(CFRunLoopGetMain());
}

static void display_timer_callback(CFRunLoopTimerRef timer __attribute__((unused)),
                                   void *info __attribute__((unused))) {
    if (g_quit) {
        CFRunLoopStop(CFRunLoopGetMain());
        return;
    }
    display_render();
}

static void usage(void) {
    fprintf(stderr,
        "gm-synth v" VERSION "\n"
        "\n"
        "Usage: gm-synth [options]\n"
        "\n"
        "Options:\n"
        "  -l, --list        List available MIDI sources\n"
        "  -s, --source NAME Connect to a physical MIDI source (name or index)\n"
        "  --no-virtual      Don't create a virtual MIDI destination\n"
        "  -t, --test        Play a test sequence (audio only, no MIDI/display)\n"
        "  -v, --version     Show version\n"
        "  -h, --help        Show this help\n"
    );
}

static void run_test_sequence(void) {
    printf("GM Synth audio test\n");
    printf("Playing C major chord (C4 E4 G4)...\n");

    // Note On: channel 1, velocity 100
    audio_send_midi(0x90, 60, 100); // C4
    audio_send_midi(0x90, 64, 100); // E4
    audio_send_midi(0x90, 67, 100); // G4
    usleep(1000000); // 1 second

    // Note Off chord
    audio_send_midi(0x80, 60, 0);
    audio_send_midi(0x80, 64, 0);
    audio_send_midi(0x80, 67, 0);
    usleep(200000); // 200ms pause

    printf("Playing C major scale...\n");
    const uint8_t scale[] = {60, 62, 64, 65, 67, 69, 71, 72};
    for (int i = 0; i < 8; i++) {
        audio_send_midi(0x90, scale[i], 100);
        usleep(250000); // 250ms per note
        audio_send_midi(0x80, scale[i], 0);
        usleep(50000);  // 50ms gap
    }

    usleep(200000); // let last note ring out
    printf("Test complete.\n");
}

int main(int argc, char *argv[]) {
    bool create_virtual = true;
    bool list_sources = false;
    bool test_mode = false;
    const char *source_name = NULL;

    static struct option long_opts[] = {
        {"list",       no_argument,       NULL, 'l'},
        {"source",     required_argument, NULL, 's'},
        {"no-virtual", no_argument,       NULL, 'n'},
        {"test",       no_argument,       NULL, 't'},
        {"version",    no_argument,       NULL, 'v'},
        {"help",       no_argument,       NULL, 'h'},
        {NULL, 0, NULL, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "ls:tvh", long_opts, NULL)) != -1) {
        switch (opt) {
        case 'l': list_sources = true; break;
        case 's': source_name = optarg; break;
        case 'n': create_virtual = false; break;
        case 't': test_mode = true; break;
        case 'v': printf("gm-synth v" VERSION "\n"); return 0;
        case 'h': usage(); return 0;
        default:  usage(); return 1;
        }
    }

    if (list_sources) {
        // Need a temporary MIDI client to enumerate
        MIDIClientRef tmp;
        MIDIClientCreate(CFSTR("GM Synth List"), NULL, NULL, &tmp);
        midi_list_sources();
        MIDIClientDispose(tmp);
        return 0;
    }

    if (!create_virtual && !source_name) {
        fprintf(stderr, "Error: --no-virtual requires --source\n");
        return 1;
    }

    // Initialize subsystems
    state_init();

    if (!audio_init()) {
        fprintf(stderr, "Failed to initialize audio engine.\n");
        return 1;
    }

    if (test_mode) {
        run_test_sequence();
        audio_cleanup();
        return 0;
    }

    if (!midi_init(create_virtual, source_name)) {
        fprintf(stderr, "Failed to initialize MIDI.\n");
        audio_cleanup();
        return 1;
    }

    // Set up display
    display_init(create_virtual, source_name);

    // Signal handling
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Create display refresh timer (~20 fps = 50ms)
    CFRunLoopTimerRef timer = CFRunLoopTimerCreate(
        kCFAllocatorDefault,
        CFAbsoluteTimeGetCurrent(),
        0.05, // 50ms interval
        0, 0,
        display_timer_callback,
        NULL
    );
    CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopDefaultMode);

    // Run
    CFRunLoopRun();

    // Cleanup
    CFRunLoopRemoveTimer(CFRunLoopGetMain(), timer, kCFRunLoopDefaultMode);
    CFRelease(timer);
    display_cleanup();
    midi_cleanup();
    audio_cleanup();

    return 0;
}
