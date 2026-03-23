#include "audio.h"
#include <AudioToolbox/AudioToolbox.h>
#include <AudioUnit/AudioUnit.h>
#include <stdio.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static AUGraph graph;
static AudioUnit synth_unit;

bool audio_init(void) {
    OSStatus err;

    err = NewAUGraph(&graph);
    if (err != noErr) {
        fprintf(stderr, "NewAUGraph failed: %d\n", (int)err);
        return false;
    }

    AudioComponentDescription synth_desc = {
        .componentType = kAudioUnitType_MusicDevice,
        .componentSubType = kAudioUnitSubType_DLSSynth,
        .componentManufacturer = kAudioUnitManufacturer_Apple,
    };

    AudioComponentDescription output_desc = {
        .componentType = kAudioUnitType_Output,
        .componentSubType = kAudioUnitSubType_DefaultOutput,
        .componentManufacturer = kAudioUnitManufacturer_Apple,
    };

    AUNode synth_node, output_node;

    err = AUGraphAddNode(graph, &synth_desc, &synth_node);
    if (err != noErr) {
        fprintf(stderr, "AUGraphAddNode (synth) failed: %d\n", (int)err);
        return false;
    }

    err = AUGraphAddNode(graph, &output_desc, &output_node);
    if (err != noErr) {
        fprintf(stderr, "AUGraphAddNode (output) failed: %d\n", (int)err);
        return false;
    }

    err = AUGraphConnectNodeInput(graph, synth_node, 0, output_node, 0);
    if (err != noErr) {
        fprintf(stderr, "AUGraphConnectNodeInput failed: %d\n", (int)err);
        return false;
    }

    err = AUGraphOpen(graph);
    if (err != noErr) {
        fprintf(stderr, "AUGraphOpen failed: %d\n", (int)err);
        return false;
    }

    err = AUGraphNodeInfo(graph, synth_node, NULL, &synth_unit);
    if (err != noErr) {
        fprintf(stderr, "AUGraphNodeInfo failed: %d\n", (int)err);
        return false;
    }

    err = AUGraphInitialize(graph);
    if (err != noErr) {
        fprintf(stderr, "AUGraphInitialize failed: %d\n", (int)err);
        return false;
    }

    err = AUGraphStart(graph);
    if (err != noErr) {
        fprintf(stderr, "AUGraphStart failed: %d\n", (int)err);
        return false;
    }

    return true;
}

void audio_cleanup(void) {
    if (graph) {
        AUGraphStop(graph);
        AUGraphUninitialize(graph);
        AUGraphClose(graph);
        DisposeAUGraph(graph);
        graph = NULL;
    }
}

void audio_send_midi(uint32_t status, uint32_t data1, uint32_t data2) {
    if (synth_unit) {
        MusicDeviceMIDIEvent(synth_unit, status, data1, data2, 0);
    }
}

#pragma clang diagnostic pop
