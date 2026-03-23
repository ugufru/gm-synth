# gm-synth v1.0

A macOS terminal-based General MIDI synthesizer. It receives MIDI from virtual ports or physical devices, plays audio through Apple's built-in DLS synthesizer, and displays real-time channel status in the terminal.

## Features

- **Virtual MIDI destination** -- appears as "GM Synth" in any macOS MIDI app
- **Physical MIDI source connection** -- connect to hardware controllers or other MIDI sources by name or index
- **Real-time terminal UI** -- 16-channel display showing instrument names, volume, pan, expression, modulation, pitch bend, sustain, and active notes
- **MIDI event log** -- scrolling log with millisecond-precision timestamps
- **Full General MIDI program table** -- all 128 GM instrument names
- **Channel 10 drums** -- automatic drum channel detection and labeling
- **Audio test mode** -- verify audio output without any MIDI setup

## Requirements

- **macOS** (uses CoreMIDI, AudioToolbox, AudioUnit, CoreFoundation)
- **Xcode Command Line Tools** (`xcode-select --install`)
- No external libraries or package managers required

## Building

```
make
```

This compiles all sources with `clang -std=c11 -O2` and produces the `gm-synth` binary in the project root.

To remove the binary:

```
make clean
```

## Usage

```
gm-synth [options]
```

### Options

| Flag | Description |
|---|---|
| `-l`, `--list` | List available MIDI sources and exit |
| `-s NAME`, `--source NAME` | Connect to a physical MIDI source by name (substring match) or index |
| `--no-virtual` | Don't create a virtual MIDI destination (requires `--source`) |
| `-t`, `--test` | Play a test sequence to verify audio output, then exit |
| `-v`, `--version` | Show version and exit |
| `-h`, `--help` | Show help and exit |

### Virtual MIDI Destination

By default, gm-synth creates a virtual MIDI destination named **"GM Synth"**. Any macOS application that can send MIDI (DAWs, notation software, MIDI utilities) will see it as an available output. All MIDI sent to this destination is synthesized and displayed.

### Physical MIDI Sources

Use `--list` to see available sources, then `--source` to connect. The name argument performs a case-insensitive substring match, so you don't need to type the full device name. You can also pass the numeric index shown by `--list`.

Both a virtual destination and a physical source can be active simultaneously (this is the default when using `--source`). Use `--no-virtual` to disable the virtual port.

### Display Layout

The terminal UI refreshes at 20 fps and shows:

- **Header** -- connection status (virtual destination, source name)
- **Channel table** -- one row per MIDI channel (1--16) with columns:
  - **Ch** -- channel number
  - **Instrument** -- GM program name (or "Drums" for channel 10)
  - **Vol** -- volume (CC7, default 100)
  - **Pan** -- pan position (CC10, default 64 = center)
  - **Exp** -- expression (CC11, default 127)
  - **Mod** -- modulation wheel (CC1)
  - **Bend** -- pitch bend (-8192 to 8191)
  - **Sus** -- sustain pedal (CC64, On/Off)
  - **Notes** -- up to 12 currently sounding notes
- **MIDI Log** -- last 20 events with `[MM:SS.mmm]` timestamps

Active channels with sounding notes appear in green (yellow for drums). Channels that have received data but are idle appear in normal text. Channels never used appear dimmed.

### Quitting

Press **Ctrl+C** to quit. The terminal is restored to its original state on exit.

## Appendix: Examples

### List available MIDI sources

```
./gm-synth --list
```

Prints all MIDI sources the system knows about (hardware interfaces, virtual ports from other apps, network MIDI) with their index numbers.

### Run with the default virtual destination

```
./gm-synth
```

Creates the "GM Synth" virtual MIDI destination and waits for input. Open any MIDI app and select "GM Synth" as the output.

### Connect to a specific MIDI device

```
./gm-synth --source "USB MIDI"
```

Connects to the first source whose name contains "USB MIDI" (case-insensitive). The virtual destination is also created, so you receive MIDI from both.

### Connect by index

```
./gm-synth --source 0
```

Connects to the first source in the list (as shown by `--list`).

### Connect to a device without the virtual port

```
./gm-synth --source "Arturia" --no-virtual
```

Only listens to the physical source. No virtual destination is created.

### Test audio output

```
./gm-synth --test
```

Plays a C major chord (C4, E4, G4) for one second, then a C major scale. Useful for verifying that audio is working before connecting MIDI. Exits automatically when done.

### Use with a DAW

1. Start gm-synth: `./gm-synth`
2. In your DAW (Logic Pro, GarageBand, Ableton Live, etc.), open MIDI output preferences
3. Select **"GM Synth"** as a MIDI destination
4. Play or sequence MIDI -- audio comes from gm-synth, and the terminal shows channel activity

### Use with command-line MIDI tools

Send MIDI from the command line using tools that can target a virtual destination. For example, with `sendmidi`:

```
# In one terminal
./gm-synth

# In another terminal
sendmidi dev "GM Synth" on 60 100    # Note On C4
sendmidi dev "GM Synth" off 60       # Note Off C4
sendmidi dev "GM Synth" pc 25        # Program Change to Steel Guitar
```

### Monitor a MIDI keyboard

```
./gm-synth --source "Keystation"
```

Plug in a MIDI keyboard, connect by name, and play. The terminal shows which notes are active on each channel in real time, and the built-in DLS synth provides audio.
