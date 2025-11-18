I'll create a comprehensive README and the missing `cpu.h` header file for your Apple-1 emulator project.

## README.md


# Apple-1 Emulator

A complete Apple-1 computer emulator written in C with SDL2 display, featuring authentic 6502 CPU emulation and retro CRT monitor effects.

![Apple-1 Emulator](https://img.shields.io/badge/Apple--1-Emulator-green)
![C Language](https://img.shields.io/badge/Language-C-blue)
![SDL2](https://img.shields.io/badge/Graphics-SDL2-orange)

## Features

### 🖥️ Authentic Apple-1 Experience
- **Full 6502 CPU Emulation**: Complete instruction set including undocumented opcodes
- **Memory-mapped I/O**: Accurate Apple-1 PIA (6520) emulation
- **Woz Monitor**: Original Apple-1 firmware compatibility
- **Apple BASIC**: Run original Apple BASIC programs

### 🎨 Retro Visual Effects
- **Multiple CRT Color Schemes**: Green, Amber, White, and Blue phosphor displays
- **Scanlines**: Authentic CRT scanline effect
- **Vignette**: CRT tube curvature simulation
- **Chromatic Aberration**: Color separation for lens distortion
- **Bloom/Glow**: Phosphor glow effect for bright pixels
- **Real-time Effect Toggles**: Enable/disable effects during runtime

### ⌨️ Input & Display
- **SDL2 Graphics**: Smooth rendering with hardware acceleration
- **Real-time Display**: 40x24 character display (original Apple-1 resolution)
- **Font Support**: Custom font ROM loading with multiple character sets
- **Interactive Keyboard**: Full keyboard input support

## Building

### Prerequisites
- GCC compiler
- SDL2 development libraries
- Make (optional)

### Linux/Unix
```bash
# Install SDL2 (Ubuntu/Debian)
sudo apt-get install libsdl2-dev

# Install SDL2 (Fedora/RHEL)
sudo dnf install SDL2-devel

# Install SDL2 (macOS with Homebrew)
brew install sdl2

# Compile
gcc main.c -o apple1_sdl -lSDL2 -lpthread -lm
```

### Windows (MinGW)
```bash
gcc main.c -o apple1_sdl.exe -lSDL2 -lpthread -lm -I/path/to/SDL2/include -L/path/to/SDL2/lib
```

## Usage

```bash
./apple1_sdl <font8x8.bin> <basic.bin> <wozmon.bin> [scale]
```

### Example
```bash
./apple1_sdl font8x8.bin basic.bin wozmon.bin 3
```

### Parameters
- `font8x8.bin`: 8x8 font ROM file
- `basic.bin`: Apple BASIC ROM
- `wozmon.bin`: Woz Monitor ROM
- `scale`: Optional display scale factor (1-8, default: 3)

## Controls

### Function Keys
- **F1-F4**: Switch color schemes (Green, Amber, White, Blue)
- **F5**: Toggle scanlines
- **F6**: Toggle vignette effect
- **F7**: Toggle chromatic aberration
- **F8**: Toggle bloom effect
- **F9**: Cycle character sets
- **ESC**: Exit emulator

### Keyboard Input
- All standard keyboard input is passed to the emulated Apple-1
- Enter key sends carriage return
- Backspace works as expected
- Tab key supported

## CPU Features

### 6502 Processor Emulation
- **Complete Instruction Set**: All 151 official 6502 opcodes
- **Undocumented Opcodes**: Full support for illegal/undocumented instructions
- **Cycle Accuracy**: Proper cycle counting for timing accuracy
- **Interrupt Support**: IRQ and NMI interrupt handling
- **Memory Management**: Full 64KB address space with bank switching support

### CPU State Display
Real-time register display:
- Program Counter (PC)
- Accumulator (A)
- X Register (X)
- Y Register (Y)
- Stack Pointer (SP)
- Status Flags (P)
- Cycle Count

## Memory Map

The emulator implements the standard Apple-1 memory layout:

| Address Range | Description                |
|---------------|----------------------------|
| `$0000-$BFFF` | RAM (48KB)                 |
| `$C000-$CFFF` | I/O Space                  |
| `$D000-$D0FF` | PIA (6520)                 |
| `$E000-$EFFF` | BASIC ROM                  |
| `$F000-$FFFF` | System ROM (Woz Monitor)   |

### I/O Mapping
- `$D010`: Data Register A
- `$D011`: Control Register A
- `$D012`: Data Register B
- `$D013`: Control Register B

## ROM Files

You'll need the following ROM files:

1. **font8x8.bin**: 8x8 character font ROM
2. **basic.bin**: Apple BASIC interpreter
3. **wozmon.bin**: Woz Monitor firmware

These can be obtained from Apple-1 reproduction projects or historical archives.

## Project Structure

```
apple1-emulator/
├── main.c          # SDL frontend and display
├── cpu.c           # 6502 CPU emulation core
├── cpu.h           # CPU definitions and API
├── loadfile.c      # ROM loading utilities
└── README.md       # This file
```

## Technical Details

### CPU Implementation
- Cycle-accurate 6502 emulation
- Support for all addressing modes
- Proper flag handling and status updates
- Stack operations and subroutine handling
- Interrupt service routine support

### Display System
- SDL2-based rendering
- Configurable display scaling
- Multiple retro CRT effects
- Real-time effect toggling
- Smooth character rendering

### I/O System
- Memory-mapped I/O emulation
- Keyboard input handling
- Character output to display
- Proper Apple-1 PIA emulation

## Compatibility

The emulator is compatible with:
- Original Apple-1 software
- Woz Monitor commands
- Apple BASIC programs
- Most 6502 assembly code

## License

This project is provided for educational and historical preservation purposes.

## Acknowledgments

- Steve Wozniak for the original Apple-1 design
- The retro computing community for preservation efforts
- SDL2 developers for the excellent graphics library

## Contributing

Contributions are welcome! Feel free to submit issues and pull requests for:
- Bug fixes
- Performance improvements
- Additional features
- Documentation improvements

---

**Enjoy reliving the dawn of personal computing!** 🍎
```

## cpu.h

```c
#ifndef CPU_H
#define CPU_H

#include <stdint.h>

// Status flag definitions
#define FLAG_C 0x01  // Carry Flag
#define FLAG_Z 0x02  // Zero Flag  
#define FLAG_I 0x04  // Interrupt Disable
#define FLAG_D 0x08  // Decimal Mode
#define FLAG_B 0x10  // Break Command
#define FLAG_U 0x20  // Unused (Always 1)
#define FLAG_V 0x40  // Overflow Flag
#define FLAG_N 0x80  // Negative Flag

// CPU state structure
typedef struct {
    uint16_t PC;     // Program Counter
    uint8_t  SP;     // Stack Pointer
    uint8_t  A;      // Accumulator
    uint8_t  X;      // X Register
    uint8_t  Y;      // Y Register
    uint8_t  P;      // Status Register
    uint64_t cycles; // Cycle counter
} CPU;

// Bus access function pointers
typedef uint8_t (*BusReadFunc)(uint16_t address);
typedef void (*BusWriteFunc)(uint16_t address, uint8_t value);

// Public API functions

/**
 * Initialize the CPU with bus access functions
 * @param read_func Function pointer for memory reads
 * @param write_func Function pointer for memory writes
 */
void cpu_init(BusReadFunc read_func, BusWriteFunc write_func);

/**
 * Reset the CPU to initial state
 */
void cpu_reset(void);

/**
 * Execute a single CPU instruction
 * @return 0 if execution should continue, 1 if BRK encountered, -1 on error
 */
int cpu_step(void);

/**
 * Run the CPU continuously
 * @param max_cycles Maximum number of cycles to run (0 for unlimited)
 */
void cpu_run(uint64_t max_cycles);

/**
 * Get the current cycle count
 * @return Number of cycles executed
 */
uint64_t cpu_get_cycles(void);

/**
 * Get a pointer to the current CPU state
 * @return Pointer to CPU state structure
 */
CPU* cpu_get_state(void);

/**
 * Print the current CPU state to stdout
 */
void cpu_print_state(void);

/**
 * Trigger an IRQ interrupt
 */
void cpu_irq(void);

/**
 * Trigger an NMI interrupt
 */
void cpu_nmi(void);

#endif // CPU_H
```

## Key Features Documented

### CPU Core Features:
- **Complete 6502 instruction set** including all official and undocumented opcodes
- **Cycle-accurate emulation** with proper timing
- **Full interrupt support** (IRQ/NMI)
- **Memory-mapped I/O** with bus function callbacks
- **Real-time state monitoring**

### Display & Effects:
- **Multiple retro CRT effects** with real-time toggling
- **Authentic Apple-1 display** (40x24 characters)
- **Configurable scaling** and color schemes
- **Multiple font character sets**

### Compatibility:
- **Woz Monitor** firmware support
- **Apple BASIC** compatibility
- **Original Apple-1 software** support

The README provides comprehensive documentation for users and developers, while the `cpu.h` header file completes the public API for the CPU emulation core.
