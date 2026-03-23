CC = clang
CFLAGS = -Wall -Wextra -O2 -std=c11
FRAMEWORKS = -framework CoreMIDI -framework AudioToolbox -framework AudioUnit -framework CoreFoundation
SRC = src/main.c src/audio.c src/midi.c src/state.c src/display.c
TARGET = gm-synth

$(TARGET): $(SRC) src/audio.h src/midi.h src/state.h src/display.h
	$(CC) $(CFLAGS) $(FRAMEWORKS) $(SRC) -o $(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: clean
