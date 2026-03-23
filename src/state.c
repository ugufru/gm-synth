#include "state.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <mach/mach_time.h>

SynthState g_state;
pthread_mutex_t g_state_mutex = PTHREAD_MUTEX_INITIALIZER;

static const char *gm_programs[128] = {
    // Piano
    "Acoustic Grand Piano", "Bright Acoustic Piano", "Electric Grand Piano",
    "Honky-tonk Piano", "Electric Piano 1", "Electric Piano 2", "Harpsichord", "Clavi",
    // Chromatic Percussion
    "Celesta", "Glockenspiel", "Music Box", "Vibraphone",
    "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
    // Organ
    "Drawbar Organ", "Percussive Organ", "Rock Organ", "Church Organ",
    "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
    // Guitar
    "Acoustic Guitar (nylon)", "Acoustic Guitar (steel)", "Electric Guitar (jazz)",
    "Electric Guitar (clean)", "Electric Guitar (muted)", "Overdriven Guitar",
    "Distortion Guitar", "Guitar Harmonics",
    // Bass
    "Acoustic Bass", "Electric Bass (finger)", "Electric Bass (pick)", "Fretless Bass",
    "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
    // Strings
    "Violin", "Viola", "Cello", "Contrabass",
    "Tremolo Strings", "Pizzicato Strings", "Orchestral Harp", "Timpani",
    // Ensemble
    "String Ensemble 1", "String Ensemble 2", "Synth Strings 1", "Synth Strings 2",
    "Choir Aahs", "Voice Oohs", "Synth Voice", "Orchestra Hit",
    // Brass
    "Trumpet", "Trombone", "Tuba", "Muted Trumpet",
    "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2",
    // Reed
    "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax",
    "Oboe", "English Horn", "Bassoon", "Clarinet",
    // Pipe
    "Piccolo", "Flute", "Recorder", "Pan Flute",
    "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
    // Synth Lead
    "Lead 1 (square)", "Lead 2 (sawtooth)", "Lead 3 (calliope)", "Lead 4 (chiff)",
    "Lead 5 (charang)", "Lead 6 (voice)", "Lead 7 (fifths)", "Lead 8 (bass+lead)",
    // Synth Pad
    "Pad 1 (new age)", "Pad 2 (warm)", "Pad 3 (polysynth)", "Pad 4 (choir)",
    "Pad 5 (bowed)", "Pad 6 (metallic)", "Pad 7 (halo)", "Pad 8 (sweep)",
    // Synth Effects
    "FX 1 (rain)", "FX 2 (soundtrack)", "FX 3 (crystal)", "FX 4 (atmosphere)",
    "FX 5 (brightness)", "FX 6 (goblins)", "FX 7 (echoes)", "FX 8 (sci-fi)",
    // Ethnic
    "Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bag pipe", "Fiddle", "Shanai",
    // Percussive
    "Tinkle Bell", "Agogo", "Steel Drums", "Woodblock",
    "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
    // Sound Effects
    "Guitar Fret Noise", "Breath Noise", "Seashore", "Bird Tweet",
    "Telephone Ring", "Helicopter", "Applause", "Gunshot",
};

static const char *note_names[12] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

static char note_name_buf[8];

void state_init(void) {
    memset(&g_state, 0, sizeof(g_state));
    for (int ch = 0; ch < 16; ch++) {
        g_state.channels[ch].volume = 100;
        g_state.channels[ch].pan = 64;
        g_state.channels[ch].expression = 127;
    }
    g_state.start_time = mach_absolute_time();
}

static double elapsed_seconds(void) {
    static mach_timebase_info_data_t tbi = {0};
    if (tbi.denom == 0) mach_timebase_info(&tbi);
    uint64_t elapsed = mach_absolute_time() - g_state.start_time;
    return (double)elapsed * tbi.numer / tbi.denom / 1e9;
}

static void log_event(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void log_event(const char *fmt, ...) {
    double t = elapsed_seconds();
    int mins = (int)(t / 60.0);
    double secs = t - mins * 60.0;

    char line[LOG_WIDTH];
    int off = snprintf(line, sizeof(line), "  [%02d:%06.3f] ", mins, secs);

    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line + off, sizeof(line) - (size_t)off, fmt, ap);
    va_end(ap);

    int idx = (g_state.log_head + g_state.log_count) % LOG_LINES;
    if (g_state.log_count < LOG_LINES) {
        g_state.log_count++;
    } else {
        g_state.log_head = (g_state.log_head + 1) % LOG_LINES;
    }
    strncpy(g_state.log[idx], line, LOG_WIDTH - 1);
    g_state.log[idx][LOG_WIDTH - 1] = '\0';
}

const char *state_gm_program_name(uint8_t program) {
    return gm_programs[program & 0x7F];
}

const char *state_note_name(uint8_t note) {
    int octave = (int)note / 12 - 1;
    snprintf(note_name_buf, sizeof(note_name_buf), "%s%d", note_names[note % 12], octave);
    return note_name_buf;
}

void state_process_midi(uint8_t status, uint8_t data1, uint8_t data2) {
    pthread_mutex_lock(&g_state_mutex);

    uint8_t type = status & 0xF0;
    uint8_t ch = status & 0x0F;
    ChannelState *cs = &g_state.channels[ch];

    switch (type) {
    case 0x90: // Note On
        if (data2 > 0) {
            if (cs->notes[data1] == 0) cs->note_count++;
            cs->notes[data1] = data2;
            cs->ever_active = true;
            log_event("Ch %-2d NoteOn  %-4s vel=%d", ch + 1, state_note_name(data1), data2);
        } else {
            // Note On with vel 0 = Note Off
            if (cs->notes[data1] > 0) cs->note_count--;
            cs->notes[data1] = 0;
            log_event("Ch %-2d NoteOff %-4s", ch + 1, state_note_name(data1));
        }
        break;

    case 0x80: // Note Off
        if (cs->notes[data1] > 0) cs->note_count--;
        cs->notes[data1] = 0;
        log_event("Ch %-2d NoteOff %-4s", ch + 1, state_note_name(data1));
        break;

    case 0xB0: // Control Change
        switch (data1) {
        case 1:   cs->modulation = data2;
                  log_event("Ch %-2d CC1     mod=%d", ch + 1, data2); break;
        case 7:   cs->volume = data2;
                  log_event("Ch %-2d CC7     vol=%d", ch + 1, data2); break;
        case 10:  cs->pan = data2;
                  log_event("Ch %-2d CC10    pan=%d", ch + 1, data2); break;
        case 11:  cs->expression = data2;
                  log_event("Ch %-2d CC11    exp=%d", ch + 1, data2); break;
        case 64:  cs->sustain = data2;
                  log_event("Ch %-2d CC64    sus=%s", ch + 1, data2 >= 64 ? "On" : "Off"); break;
        case 121: // Reset All Controllers
            cs->modulation = 0;
            cs->expression = 127;
            cs->sustain = 0;
            cs->pitch_bend = 0;
            log_event("Ch %-2d ResetAllControllers", ch + 1);
            break;
        case 123: // All Notes Off
            for (int n = 0; n < 128; n++) cs->notes[n] = 0;
            cs->note_count = 0;
            log_event("Ch %-2d AllNotesOff", ch + 1);
            break;
        default:
            log_event("Ch %-2d CC%-3d   val=%d", ch + 1, data1, data2);
            break;
        }
        break;

    case 0xC0: // Program Change
        cs->program = data1;
        cs->ever_active = true;
        log_event("Ch %-2d PgmChg  %d (%s)", ch + 1, data1,
                  ch == 9 ? "Drums" : state_gm_program_name(data1));
        break;

    case 0xE0: { // Pitch Bend
        int bend = ((int)data2 << 7 | data1) - 8192;
        cs->pitch_bend = (int16_t)bend;
        log_event("Ch %-2d Bend    %d", ch + 1, bend);
        break;
    }

    case 0xD0: // Channel Pressure
        log_event("Ch %-2d ChanPressure %d", ch + 1, data1);
        break;

    case 0xA0: // Poly Pressure
        log_event("Ch %-2d PolyPressure %s %d", ch + 1, state_note_name(data1), data2);
        break;

    default:
        break;
    }

    g_state.dirty = true;
    pthread_mutex_unlock(&g_state_mutex);
}
