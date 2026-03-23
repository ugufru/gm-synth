#include "midi.h"
#include "audio.h"
#include "state.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static MIDIClientRef client;
static MIDIEndpointRef virtual_dest;
static MIDIPortRef input_port;

static void process_midi_words(const uint32_t *words, int word_count) {
    for (int i = 0; i < word_count; i++) {
        uint32_t word = words[i];
        uint8_t type = (word >> 28) & 0xF;

        if (type == 0x2) {
            // MIDI 1.0 channel voice message
            uint8_t status = (word >> 16) & 0xFF;
            uint8_t data1 = (word >> 8) & 0xFF;
            uint8_t data2 = word & 0xFF;

            // Filter Active Sensing
            if (status == 0xFE) continue;

            audio_send_midi(status, data1, data2);
            state_process_midi(status, data1, data2);
        } else if (type == 0x1) {
            // System common / realtime
            uint8_t status = (word >> 16) & 0xFF;
            if (status == 0xFE) continue; // Active Sensing
            uint8_t data1 = (word >> 8) & 0xFF;
            uint8_t data2 = word & 0xFF;
            audio_send_midi(status, data1, data2);
        }
    }
}

static void midi_read_block(const MIDIEventList *evtlist,
                            void *refCon __attribute__((unused))) {
    const MIDIEventPacket *pkt = &evtlist->packet[0];
    for (uint32_t i = 0; i < evtlist->numPackets; i++) {
        process_midi_words(pkt->words, (int)pkt->wordCount);
        pkt = MIDIEventPacketNext(pkt);
    }
}

static MIDIEndpointRef find_source_by_name_or_index(const char *name) {
    ItemCount n = MIDIGetNumberOfSources();

    // Try as index first
    char *endp;
    long idx = strtol(name, &endp, 10);
    if (*endp == '\0' && idx >= 0 && idx < (long)n) {
        return MIDIGetSource((ItemCount)idx);
    }

    // Search by name
    for (ItemCount i = 0; i < n; i++) {
        MIDIEndpointRef src = MIDIGetSource(i);
        CFStringRef cfname = NULL;
        MIDIObjectGetStringProperty(src, kMIDIPropertyDisplayName, &cfname);
        if (cfname) {
            char buf[256];
            CFStringGetCString(cfname, buf, sizeof(buf), kCFStringEncodingUTF8);
            CFRelease(cfname);
            if (strcasestr(buf, name) != NULL) {
                return src;
            }
        }
    }
    return 0;
}

void midi_list_sources(void) {
    ItemCount n = MIDIGetNumberOfSources();
    if (n == 0) {
        printf("No MIDI sources available.\n");
        return;
    }
    printf("Available MIDI sources:\n");
    for (ItemCount i = 0; i < n; i++) {
        MIDIEndpointRef src = MIDIGetSource(i);
        CFStringRef cfname = NULL;
        MIDIObjectGetStringProperty(src, kMIDIPropertyDisplayName, &cfname);
        char buf[256] = "Unknown";
        if (cfname) {
            CFStringGetCString(cfname, buf, sizeof(buf), kCFStringEncodingUTF8);
            CFRelease(cfname);
        }
        printf("  %lu: %s\n", (unsigned long)i, buf);
    }
}

bool midi_init(bool create_virtual, const char *source_name) {
    OSStatus err;

    err = MIDIClientCreate(CFSTR("GM Synth"), NULL, NULL, &client);
    if (err != noErr) {
        fprintf(stderr, "MIDIClientCreate failed: %d\n", (int)err);
        return false;
    }

    if (create_virtual) {
        err = MIDIDestinationCreateWithProtocol(
            client, CFSTR("GM Synth"), kMIDIProtocol_1_0,
            &virtual_dest, ^(const MIDIEventList *evtlist, void *refCon) {
                midi_read_block(evtlist, refCon);
            });
        if (err != noErr) {
            fprintf(stderr, "MIDIDestinationCreateWithProtocol failed: %d\n", (int)err);
            return false;
        }
    }

    if (source_name) {
        MIDIEndpointRef src = find_source_by_name_or_index(source_name);
        if (!src) {
            fprintf(stderr, "MIDI source '%s' not found.\n", source_name);
            return false;
        }

        err = MIDIInputPortCreateWithProtocol(
            client, CFSTR("GM Synth Input"), kMIDIProtocol_1_0,
            &input_port, ^(const MIDIEventList *evtlist, void *refCon) {
                midi_read_block(evtlist, refCon);
            });
        if (err != noErr) {
            fprintf(stderr, "MIDIInputPortCreateWithProtocol failed: %d\n", (int)err);
            return false;
        }

        err = MIDIPortConnectSource(input_port, src, NULL);
        if (err != noErr) {
            fprintf(stderr, "MIDIPortConnectSource failed: %d\n", (int)err);
            return false;
        }

        CFStringRef cfname = NULL;
        MIDIObjectGetStringProperty(src, kMIDIPropertyDisplayName, &cfname);
        if (cfname) {
            char buf[256];
            CFStringGetCString(cfname, buf, sizeof(buf), kCFStringEncodingUTF8);
            CFRelease(cfname);
            fprintf(stderr, "Connected to source: %s\n", buf);
        }
    }

    return true;
}

void midi_cleanup(void) {
    if (input_port) {
        MIDIPortDispose(input_port);
        input_port = 0;
    }
    if (virtual_dest) {
        MIDIEndpointDispose(virtual_dest);
        virtual_dest = 0;
    }
    if (client) {
        MIDIClientDispose(client);
        client = 0;
    }
}
