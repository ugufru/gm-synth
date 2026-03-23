#ifndef MIDI_H
#define MIDI_H

#include <stdbool.h>
#include <CoreMIDI/CoreMIDI.h>

bool midi_init(bool create_virtual, const char *source_name);
void midi_cleanup(void);
void midi_list_sources(void);

#endif
