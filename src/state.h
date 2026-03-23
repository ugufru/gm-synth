#ifndef STATE_H
#define STATE_H

#include <stdint.h>
#include <stdbool.h>
#include <pthread.h>

#define LOG_LINES 64
#define LOG_WIDTH 120

typedef struct {
    uint8_t  program;
    uint8_t  volume;
    uint8_t  pan;
    uint8_t  expression;
    uint8_t  modulation;
    uint8_t  sustain;
    int16_t  pitch_bend;
    uint8_t  notes[128];
    int      note_count;
    bool     ever_active;
} ChannelState;

typedef struct {
    ChannelState channels[16];
    char         log[LOG_LINES][LOG_WIDTH];
    int          log_head;
    int          log_count;
    bool         dirty;
    uint64_t     start_time;
} SynthState;

extern SynthState g_state;
extern pthread_mutex_t g_state_mutex;

void state_init(void);
void state_process_midi(uint8_t status, uint8_t data1, uint8_t data2);
const char *state_gm_program_name(uint8_t program);
const char *state_note_name(uint8_t note);

#endif
