#ifndef CPU_H
#define CPU_H

#include <stdint.h>
#include <stdio.h>

// Status flag bits
#define FLAG_C 0x01  // Carry
#define FLAG_Z 0x02  // Zero
#define FLAG_I 0x04  // Interrupt Disable
#define FLAG_D 0x08  // Decimal Mode
#define FLAG_B 0x10  // Break Command
#define FLAG_U 0x20  // Unused (always 1)
#define FLAG_V 0x40  // Overflow
#define FLAG_N 0x80  // Negative

// 6502 CPU registers
typedef struct {
    uint8_t A, X, Y;      // Accumulator and index registers
    uint8_t SP;           // Stack Pointer
    uint16_t PC;          // Program Counter
    uint8_t P;            // Status Flags
    uint64_t cycles;      // Cycle counter
} CPU;

// Function pointer types for bus access
typedef uint8_t (*BusReadFunc)(uint16_t address);
typedef void (*BusWriteFunc)(uint16_t address, uint8_t data);

// CPU initialization and control
void cpu_init(BusReadFunc read_func, BusWriteFunc write_func);
void cpu_reset(void);
int cpu_step(void);
void cpu_run(uint64_t max_cycles);
uint64_t cpu_get_cycles(void);
CPU* cpu_get_state(void);

// Debug functions
void cpu_print_state(void);

// Interrupt handling
void cpu_irq(void);
void cpu_nmi(void);

#endif