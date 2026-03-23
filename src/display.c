#include "display.h"
#include "state.h"
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include <sys/ioctl.h>

static struct termios orig_termios;
static bool terminal_setup = false;
static bool has_virtual_dest;
static const char *connected_source;

// ANSI color codes
#define RST    "\033[0m"
#define DIM    "\033[2m"
#define GREEN  "\033[32m"
#define YELLOW "\033[33m"
#define BOLD   "\033[1m"
#define CYAN   "\033[36m"

void display_init(bool has_virtual, const char *source_name) {
    has_virtual_dest = has_virtual;
    connected_source = source_name;

    // Save terminal state and switch to raw-ish mode
    tcgetattr(STDIN_FILENO, &orig_termios);
    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ECHO | ICANON);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    terminal_setup = true;

    // Enter alternate screen buffer, hide cursor
    printf("\033[?1049h\033[?25l");
    fflush(stdout);
}

void display_cleanup(void) {
    // Show cursor, leave alternate screen
    printf("\033[?25h\033[?1049l");
    fflush(stdout);

    if (terminal_setup) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
        terminal_setup = false;
    }
}

static void render_to_buffer(char *buf, size_t bufsz) {
    int pos = 0;

    #define BPRINTF(...) pos += snprintf(buf + pos, bufsz - (size_t)pos, __VA_ARGS__)

    // Header
    BPRINTF("\033[H"); // Move cursor to top-left
    BPRINTF(BOLD "GM Synth" RST " — ");
    if (has_virtual_dest) {
        BPRINTF(GREEN "Virtual MIDI Destination Active" RST);
    }
    if (connected_source) {
        if (has_virtual_dest) BPRINTF("  |  ");
        BPRINTF(CYAN "Source: %s" RST, connected_source);
    }
    BPRINTF("%40s", "[Ctrl+C to quit]");
    BPRINTF("\n");

    // Separator
    BPRINTF("──────────────────────────────────────────────────────────────────────────────\n");

    // Column headers
    BPRINTF(BOLD "Ch  Instrument              Vol Pan Exp Mod  Bend  Sus  Notes" RST "\n");

    // Channel rows
    for (int ch = 0; ch < 16; ch++) {
        ChannelState cs;
        // Copy under lock
        pthread_mutex_lock(&g_state_mutex);
        cs = g_state.channels[ch];
        pthread_mutex_unlock(&g_state_mutex);

        bool is_drums = (ch == 9);
        bool active = cs.note_count > 0;
        const char *color = active ? (is_drums ? YELLOW : GREEN) :
                            cs.ever_active ? RST : DIM;

        const char *name;
        if (is_drums) {
            name = "Drums";
        } else if (cs.ever_active) {
            name = state_gm_program_name(cs.program);
        } else {
            name = "\xC2\xB7"; // middle dot (UTF-8)
        }

        BPRINTF("%s%2d  %-24.24s", color, ch + 1, name);

        if (cs.ever_active) {
            BPRINTF("%3d %3d %3d %3d %5d  %s",
                    cs.volume, cs.pan, cs.expression, cs.modulation,
                    cs.pitch_bend, cs.sustain >= 64 ? " On" : " --");
        } else {
            BPRINTF("  --  --  --  --     0   --");
        }

        // Active notes (show up to 12)
        if (cs.note_count > 0) {
            BPRINTF("  ");
            int shown = 0;
            // Temporary buffer for note name since state_note_name uses static buf
            for (int n = 0; n < 128 && shown < 12; n++) {
                if (cs.notes[n] > 0) {
                    int oct = n / 12 - 1;
                    const char *nn[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
                    BPRINTF("%s%d ", nn[n % 12], oct);
                    shown++;
                }
            }
            if (cs.note_count > 12) BPRINTF("...");
        }

        BPRINTF(RST "\n");
    }

    // Separator
    BPRINTF("──────────────────────────────────────────────────────────────────────────────\n");

    // MIDI Log header
    BPRINTF(BOLD "MIDI Log:" RST "\n");

    // Log entries
    pthread_mutex_lock(&g_state_mutex);
    int log_lines_to_show = g_state.log_count < 20 ? g_state.log_count : 20;
    int start = (g_state.log_head + g_state.log_count - log_lines_to_show) % LOG_LINES;
    for (int i = 0; i < log_lines_to_show; i++) {
        int idx = (start + i) % LOG_LINES;
        BPRINTF("%s\n", g_state.log[idx]);
    }
    pthread_mutex_unlock(&g_state_mutex);

    // Clear to end of screen
    BPRINTF("\033[J");

    #undef BPRINTF
}

void display_render(void) {
    // Use a large buffer for fully buffered output
    static char buf[16384];
    render_to_buffer(buf, sizeof(buf));
    fputs(buf, stdout);
    fflush(stdout);
}
