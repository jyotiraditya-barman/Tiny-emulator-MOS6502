#include "cpu.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

static CPU cpu;
static BusReadFunc bus_read = NULL;
static BusWriteFunc bus_write = NULL;

// Internal helper functions
static uint8_t read8(uint16_t addr) {
    if (bus_read) return bus_read(addr);
    return 0;
}

static void write8(uint16_t addr, uint8_t val) {
    if (bus_write) bus_write(addr, val);
}

static void push8(uint8_t val) {
    write8(0x0100 + cpu.SP, val);
    cpu.SP--;
}

static uint8_t pull8(void) {
    cpu.SP++;
    return read8(0x0100 + cpu.SP);
}

static void push16(uint16_t val) {
    push8(val >> 8);
    push8(val & 0xFF);
}

static uint16_t pull16(void) {
    uint8_t low = pull8();
    uint8_t high = pull8();
    return (high << 8) | low;
}

static void set_flag(uint8_t flag, int condition) {
    if (condition) cpu.P |= flag;
    else cpu.P &= ~flag;
}

static int get_flag(uint8_t flag) {
    return (cpu.P & flag) != 0;
}

static void update_zn_flags(uint8_t value) {
    set_flag(FLAG_Z, value == 0);
    set_flag(FLAG_N, value & 0x80);
}

static uint16_t read16_vector(uint16_t addr_lo) {
    uint16_t lo = read8(addr_lo);
    uint16_t hi = read8((addr_lo + 1) & 0xFFFF);
    return (hi << 8) | lo;
}
/*
// Addressing mode decoder
static uint16_t get_operand_address(uint8_t opcode) {
    uint8_t base;
    uint16_t addr;
    
    switch (opcode) {
        // Immediate
        case 0x09: case 0x0A: case 0x29: case 0x49: case 0x69: 
        case 0xA0: case 0xA2: case 0xA9: case 0xC0: case 0xC9: 
        case 0xE0: case 0xE9:
            return cpu.PC++;
       
        // Zero Page
        case 0x05: case 0x06: case 0x24: case 0x25: case 0x26: 
        case 0x45: case 0x65: case 0x84: case 0x85: case 0x86: 
        case 0xA4: case 0xA5: case 0xA6: case 0xC4: case 0xC5: 
        case 0xE4: case 0xE5:
            return read8(cpu.PC++);
       
        // Zero Page,X
        case 0x15: case 0x16: case 0x35: case 0x36: case 0x55: 
        case 0x56: case 0x75: case 0x76: case 0x94: case 0x95: 
        case 0xB4: case 0xB5: case 0xD5: case 0xD6: case 0xF5: 
        case 0xF6:
            return (read8(cpu.PC++) + cpu.X) & 0xFF;
       
        // Zero Page,Y
        case 0x96: case 0xB6:
            return (read8(cpu.PC++) + cpu.Y) & 0xFF;
       
        // Absolute
        case 0x0C: case 0x0D: case 0x0E: case 0x20: case 0x2C: 
        case 0x2D: case 0x2E: case 0x4C: case 0x4D: case 0x4E: 
        case 0x6D: case 0x6E: case 0x8C: case 0x8D: case 0x8E: 
        case 0xAC: case 0xAD: case 0xAE: case 0xCC: case 0xCD: 
        case 0xCE: case 0xEC: case 0xED: case 0xEE:
            cpu.PC += 2;
            return read8(cpu.PC - 2) | (read8(cpu.PC - 1) << 8);
       
        // Absolute,X
        case 0x1D: case 0x1E: case 0x3C: case 0x3D: case 0x3E: 
        case 0x5D: case 0x5E: case 0x7D: case 0x7E: case 0x9D: 
        case 0xBC: case 0xBD: case 0xDD: case 0xDE: case 0xFD: 
        case 0xFE:
            cpu.PC += 2;
            return (read8(cpu.PC - 2) | (read8(cpu.PC - 1) << 8)) + cpu.X;
       
        // Absolute,Y
        case 0x19: case 0x39: case 0x59: case 0x79: case 0x99: 
        case 0xB9: case 0xBE: case 0xD9: case 0xF9:
            cpu.PC += 2;
            return (read8(cpu.PC - 2) | (read8(cpu.PC - 1) << 8)) + cpu.Y;
       
        // Indirect
        case 0x6C:
            addr = read8(cpu.PC) | (read8(cpu.PC + 1) << 8);
            cpu.PC += 2;
            return read8(addr) | (read8((addr & 0xFF00) | ((addr + 1) & 0xFF)) << 8);
       
        // Indexed Indirect (X)
        case 0x01: case 0x21: case 0x41: case 0x61: case 0x81: 
        case 0xA1: case 0xC1: case 0xE1:
            base = read8(cpu.PC++);
            addr = read8((base + cpu.X) & 0xFF) | (read8((base + cpu.X + 1) & 0xFF) << 8);
            return addr;
       
        // Indirect Indexed (Y)
        case 0x11: case 0x31: case 0x51: case 0x71: case 0x91: 
        case 0xB1: case 0xD1: case 0xF1:
            base = read8(cpu.PC++);
            addr = read8(base) | (read8((base + 1) & 0xFF) << 8);
            return addr + cpu.Y;
       
        default:
            return cpu.PC++;
    }
}
*/
void cpu_init(BusReadFunc read_func, BusWriteFunc write_func) {
    bus_read = read_func;
    bus_write = write_func;
    cpu_reset();
}

void cpu_reset(void) {
    cpu.A = 0;
    cpu.X = 0;
    cpu.Y = 0;
    cpu.SP = 0xFD;
    cpu.P = FLAG_U | FLAG_I;
    cpu.PC = read8(0xFFFC) | (read8(0xFFFD) << 8);
    cpu.cycles = 0;
}
/*
int cpu_step(void) {
    uint8_t opcode = read8(cpu.PC++);
    uint16_t addr;
    uint8_t value;
    uint16_t temp;

    switch (opcode) {
        // LDA - Load Accumulator
        case 0xA9: case 0xA5: case 0xB5: case 0xAD: case 0xBD: case 0xB9: case 0xA1: case 0xB1:
            addr = get_operand_address(opcode);
            cpu.A = read8(addr);
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // LDX - Load X Register
        case 0xA2: case 0xA6: case 0xB6: case 0xAE: case 0xBE:
            addr = get_operand_address(opcode);
            cpu.X = read8(addr);
            update_zn_flags(cpu.X);
            cpu.cycles += 2;
            break;

        // LDY - Load Y Register
        case 0xA0: case 0xA4: case 0xB4: case 0xAC: case 0xBC:
            addr = get_operand_address(opcode);
            cpu.Y = read8(addr);
            update_zn_flags(cpu.Y);
            cpu.cycles += 2;
            break;

        // STA - Store Accumulator
        case 0x85: case 0x95: case 0x8D: case 0x9D: case 0x99: case 0x81: case 0x91:
            addr = get_operand_address(opcode);
            write8(addr, cpu.A);
            cpu.cycles += 3;
            break;

        // STX - Store X Register
        case 0x86: case 0x96: case 0x8E:
            addr = get_operand_address(opcode);
            write8(addr, cpu.X);
            cpu.cycles += 3;
            break;

        // STY - Store Y Register
        case 0x84: case 0x94: case 0x8C:
            addr = get_operand_address(opcode);
            write8(addr, cpu.Y);
            cpu.cycles += 3;
            break;

        // TAX, TAY, TXA, TYA - Transfer registers
        case 0xAA: cpu.X = cpu.A; update_zn_flags(cpu.X); cpu.cycles += 2; break;
        case 0xA8: cpu.Y = cpu.A; update_zn_flags(cpu.Y); cpu.cycles += 2; break;
        case 0x8A: cpu.A = cpu.X; update_zn_flags(cpu.A); cpu.cycles += 2; break;
        case 0x98: cpu.A = cpu.Y; update_zn_flags(cpu.A); cpu.cycles += 2; break;

        // TSX, TXS - Stack transfers
        case 0xBA: cpu.X = cpu.SP; update_zn_flags(cpu.X); cpu.cycles += 2; break;
        case 0x9A: cpu.SP = cpu.X; cpu.cycles += 2; break;

        // PHA, PHP, PLA, PLP - Stack operations
        case 0x48: push8(cpu.A); cpu.cycles += 3; break;
        case 0x08: push8(cpu.P | FLAG_B | FLAG_U); cpu.cycles += 3; break;
        case 0x68: cpu.A = pull8(); update_zn_flags(cpu.A); cpu.cycles += 4; break;
        case 0x28: cpu.P = pull8(); cpu.P |= FLAG_U; cpu.cycles += 4; break;

        // AND - Logical AND
        case 0x29: case 0x25: case 0x35: case 0x2D: case 0x3D: case 0x39: case 0x21: case 0x31:
            addr = get_operand_address(opcode);
            cpu.A &= read8(addr);
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // ORA - Logical OR
        case 0x09: case 0x05: case 0x15: case 0x0D: case 0x1D: case 0x19: case 0x01: case 0x11:
            addr = get_operand_address(opcode);
            cpu.A |= read8(addr);
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // EOR - Exclusive OR
        case 0x49: case 0x45: case 0x55: case 0x4D: case 0x5D: case 0x59: case 0x41: case 0x51:
            addr = get_operand_address(opcode);
            cpu.A ^= read8(addr);
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // ADC - Add with Carry
        case 0x69: case 0x65: case 0x75: case 0x6D: case 0x7D: case 0x79: case 0x61: case 0x71:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = cpu.A + value + get_flag(FLAG_C);
            set_flag(FLAG_C, temp > 0xFF);
            set_flag(FLAG_V, (~(cpu.A ^ value) & (cpu.A ^ temp)) & 0x80);
            cpu.A = temp & 0xFF;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // SBC - Subtract with Carry
        case 0xE9: case 0xE5: case 0xF5: case 0xED: case 0xFD: case 0xF9: case 0xE1: case 0xF1:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = cpu.A - value - (1 - get_flag(FLAG_C));
            set_flag(FLAG_C, temp < 0x100);
            set_flag(FLAG_V, ((cpu.A ^ value) & (cpu.A ^ temp)) & 0x80);
            cpu.A = temp & 0xFF;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // INC, DEC - Increment/Decrement memory
        case 0xE6: case 0xF6: case 0xEE: case 0xFE: // INC
            addr = get_operand_address(opcode);
            value = read8(addr) + 1;
            write8(addr, value);
            update_zn_flags(value);
            cpu.cycles += 5;
            break;
        case 0xC6: case 0xD6: case 0xCE: case 0xDE: // DEC
            addr = get_operand_address(opcode);
            value = read8(addr) - 1;
            write8(addr, value);
            update_zn_flags(value);
            cpu.cycles += 5;
            break;

        // INX, DEX, INY, DEY - Increment/Decrement registers
        case 0xE8: cpu.X++; update_zn_flags(cpu.X); cpu.cycles += 2; break;
        case 0xCA: cpu.X--; update_zn_flags(cpu.X); cpu.cycles += 2; break;
        case 0xC8: cpu.Y++; update_zn_flags(cpu.Y); cpu.cycles += 2; break;
        case 0x88: cpu.Y--; update_zn_flags(cpu.Y); cpu.cycles += 2; break;

        // ASL - Arithmetic Shift Left
        case 0x0A:
            set_flag(FLAG_C, cpu.A & 0x80);
            cpu.A <<= 1;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;
        case 0x06: case 0x16: case 0x0E: case 0x1E: // ASL memory
            addr = get_operand_address(opcode);
            value = read8(addr);
            set_flag(FLAG_C, value & 0x80);
            value <<= 1;
            write8(addr, value);
            update_zn_flags(value);
            cpu.cycles += 5;
            break;

        // LSR - Logical Shift Right
        case 0x4A:
            set_flag(FLAG_C, cpu.A & 0x01);
            cpu.A >>= 1;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;
        case 0x46: case 0x56: case 0x4E: case 0x5E: // LSR memory
            addr = get_operand_address(opcode);
            value = read8(addr);
            set_flag(FLAG_C, value & 0x01);
            value >>= 1;
            write8(addr, value);
            update_zn_flags(value);
            cpu.cycles += 5;
            break;

        // ROL - Rotate Left
        case 0x2A:
            temp = (cpu.A << 1) | get_flag(FLAG_C);
            set_flag(FLAG_C, temp & 0x100);
            cpu.A = temp & 0xff;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // CMP - Compare Accumulator
        case 0xC9: case 0xC5: case 0xD5: case 0xCD: case 0xDD: case 0xD9: case 0xC1: case 0xD1:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = cpu.A - value;
            set_flag(FLAG_C, cpu.A >= value);
            update_zn_flags(temp & 0xFF);
            cpu.cycles += 2;
            break;

        // CPX - Compare X Register
        case 0xE0: case 0xE4: case 0xEC:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = cpu.X - value;
            set_flag(FLAG_C, cpu.X >= value);
            update_zn_flags(temp & 0xFF);
            cpu.cycles += 2;
            break;

        // CPY - Compare Y Register
        case 0xC0: case 0xC4: case 0xCC:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = cpu.Y - value;
            set_flag(FLAG_C, cpu.Y >= value);
            update_zn_flags(temp & 0xFF);
            cpu.cycles += 2;
            break;

        // JMP - Jump
        case 0x4C: // Absolute
            cpu.PC = read8(cpu.PC) | (read8(cpu.PC + 1) << 8);
            cpu.cycles += 3;
            break;
        case 0x6C: // Indirect
            addr = read8(cpu.PC) | (read8(cpu.PC + 1) << 8);
            cpu.PC += 2;
            cpu.PC = read8(addr) | (read8((addr & 0xFF00) | ((addr + 1) & 0xFF)) << 8);
            cpu.cycles += 5;
            break;

        // JSR - Jump to Subroutine
        case 0x20:
            addr = read8(cpu.PC) | (read8(cpu.PC + 1) << 8);
            cpu.PC += 2;
            push16(cpu.PC - 1);
            cpu.PC = addr;
            cpu.cycles += 6;
            break;

        // RTS - Return from Subroutine
        case 0x60:
            addr = pull16();
            cpu.PC = addr + 1;
            cpu.cycles += 6;
            break;

        // Branch instructions
        case 0x90: // BCC
            if (!get_flag(FLAG_C)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0xB0: // BCS
            if (get_flag(FLAG_C)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0xF0: // BEQ
            if (get_flag(FLAG_Z)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0x30: // BMI
            if (get_flag(FLAG_N)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0xD0: // BNE
            if (!get_flag(FLAG_Z)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;

        // Flag instructions
        case 0x18: set_flag(FLAG_C, 0); cpu.cycles += 2; break;
        case 0xD8: set_flag(FLAG_D, 0); cpu.cycles += 2; break;
        case 0x58: set_flag(FLAG_I, 0); cpu.cycles += 2; break;
        case 0xB8: set_flag(FLAG_V, 0); cpu.cycles += 2; break;
        case 0x38: set_flag(FLAG_C, 1); cpu.cycles += 2; break;
        case 0xF8: set_flag(FLAG_D, 1); cpu.cycles += 2; break;
        case 0x78: set_flag(FLAG_I, 1); cpu.cycles += 2; break;

        // NOP
        case 0xEA: cpu.cycles += 2; break;

        // BRK
        case 0x00:
            cpu.PC++; // Skip next byte
            push16(cpu.PC);
            push8(cpu.P | FLAG_B | FLAG_U);
            set_flag(FLAG_I, 1);
            cpu.PC = read16_vector(0xFFFE);
            cpu.cycles += 7;
            return 1; // Stop execution

        default:
            printf("Unknown opcode: %02X at %04X\n", opcode, cpu.PC - 1);
            return -1;
    }
    
    return 0;
}*/
static uint16_t get_operand_address(uint8_t opcode) {
    uint8_t base;
    uint16_t addr;
    
    switch (opcode) {
        // Immediate
        case 0x09: case 0x0A: case 0x29: case 0x49: case 0x69: 
        case 0xA0: case 0xA2: case 0xA9: case 0xC0: case 0xC9: 
        case 0xE0: case 0xE9:
        case 0x80: // STY immediate (undocumented)
            return cpu.PC++;
       
        // Zero Page
        case 0x05: case 0x06: case 0x24: case 0x25: case 0x26: 
        case 0x45: case 0x65: case 0x84: case 0x85: case 0x86: 
        case 0xA4: case 0xA5: case 0xA6: case 0xC4: case 0xC5: 
        case 0xE4: case 0xE5:
        case 0x04: case 0x44: case 0x64: // NOP zero page (undocumented)
        case 0x14: case 0x34: case 0x54: case 0x74: case 0xD4: case 0xF4: // NOP zero page,x (undocumented)
            return read8(cpu.PC++);
       
        // Zero Page,X
        case 0x15: case 0x16: case 0x35: case 0x36: case 0x55: 
        case 0x56: case 0x75: case 0x76: case 0x94: case 0x95: 
        case 0xB4: case 0xB5: case 0xD5: case 0xD6: case 0xF5: 
        case 0xF6:
            return (read8(cpu.PC++) + cpu.X) & 0xFF;
       
        // Zero Page,Y
        case 0x96: case 0xB6:
            return (read8(cpu.PC++) + cpu.Y) & 0xFF;
       
        // Absolute
        case 0x0C: case 0x0D: case 0x0E: case 0x20: case 0x2C: 
        case 0x2D: case 0x2E: case 0x4C: case 0x4D: case 0x4E: 
        case 0x6D: case 0x6E: case 0x8C: case 0x8D: case 0x8E: 
        case 0xAC: case 0xAD: case 0xAE: case 0xCC: case 0xCD: 
        case 0xCE: case 0xEC: case 0xED: case 0xEE:
        case 0x0F: case 0x2F: case 0x4F: case 0x6F: case 0x8F: case 0xAF: case 0xCF: case 0xEF: // Undocumented
            cpu.PC += 2;
            return read8(cpu.PC - 2) | (read8(cpu.PC - 1) << 8);
       
        // Absolute,X
        case 0x1D: case 0x1E: case 0x3C: case 0x3D: case 0x3E: 
        case 0x5D: case 0x5E: case 0x7D: case 0x7E: case 0x9D: 
        case 0xBC: case 0xBD: case 0xDD: case 0xDE: case 0xFD: 
        case 0xFE:
        case 0x1F: case 0x3F: case 0x5F: case 0x7F: case 0x9F: case 0xBF: case 0xDF: case 0xFF: // Undocumented
            cpu.PC += 2;
            return (read8(cpu.PC - 2) | (read8(cpu.PC - 1) << 8)) + cpu.X;
       
        // Absolute,Y
        case 0x19: case 0x39: case 0x59: case 0x79: case 0x99: 
        case 0xB9: case 0xBE: case 0xD9: case 0xF9:
        case 0x1B: case 0x3B: case 0x5B: case 0x7B: case 0x9B: case 0xBB: case 0xDB: case 0xFB: // Undocumented
            cpu.PC += 2;
            return (read8(cpu.PC - 2) | (read8(cpu.PC - 1) << 8)) + cpu.Y;
       
        // Indirect
        case 0x6C:
            addr = read8(cpu.PC) | (read8(cpu.PC + 1) << 8);
            cpu.PC += 2;
            return read8(addr) | (read8((addr & 0xFF00) | ((addr + 1) & 0xFF)) << 8);
       
        // Indexed Indirect (X)
        case 0x01: case 0x21: case 0x41: case 0x61: case 0x81: 
        case 0xA1: case 0xC1: case 0xE1:
            base = read8(cpu.PC++);
            addr = read8((base + cpu.X) & 0xFF) | (read8((base + cpu.X + 1) & 0xFF) << 8);
            return addr;
       
        // Indirect Indexed (Y)
        case 0x11: case 0x31: case 0x51: case 0x71: case 0x91: 
        case 0xB1: case 0xD1: case 0xF1:
            base = read8(cpu.PC++);
            addr = read8(base) | (read8((base + 1) & 0xFF) << 8);
            return addr + cpu.Y;
       
        // Relative (for branch instructions)
        case 0x10: case 0x30: case 0x50: case 0x70: case 0x90: 
        case 0xB0: case 0xD0: case 0xF0:
            return cpu.PC++;
       
        // Implied/Accumulator (no operand)
        default:
            return cpu.PC;
    }
}

int cpu_step(void) {
    system("clear");
    printf("PC=%04X A=%02X X=%02X Y=%02X SP=%02X P=%02X Cyc=%lu\n",
    cpu.PC, cpu.A, cpu.X, cpu.Y, cpu.SP, cpu.P, cpu.cycles);
    uint8_t opcode = read8(cpu.PC++);
    uint16_t addr;
    uint8_t value;
    uint16_t temp;
    uint8_t old_value;

    switch (opcode) {
        // LDA - Load Accumulator
        case 0xA9: case 0xA5: case 0xB5: case 0xAD: case 0xBD: case 0xB9: case 0xA1: case 0xB1:
            addr = get_operand_address(opcode);
            cpu.A = read8(addr);
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // LDX - Load X Register
        case 0xA2: case 0xA6: case 0xB6: case 0xAE: case 0xBE:
            addr = get_operand_address(opcode);
            cpu.X = read8(addr);
            update_zn_flags(cpu.X);
            cpu.cycles += 2;
            break;

        // LDY - Load Y Register  
        case 0xA0: case 0xA4: case 0xB4: case 0xAC: case 0xBC:
            addr = get_operand_address(opcode);
            cpu.Y = read8(addr);
            update_zn_flags(cpu.Y);
            cpu.cycles += 2;
            break;

        // STA - Store Accumulator
        case 0x85: case 0x95: case 0x8D: case 0x9D: case 0x99: case 0x81: case 0x91:
            addr = get_operand_address(opcode);
            write8(addr, cpu.A);
            cpu.cycles += 3;
            break;

        // STX - Store X Register
        case 0x86: case 0x96: case 0x8E:
            addr = get_operand_address(opcode);
            write8(addr, cpu.X);
            cpu.cycles += 3;
            break;

        // STY - Store Y Register
        case 0x84: case 0x94: case 0x8C:
            addr = get_operand_address(opcode);
            write8(addr, cpu.Y);
            cpu.cycles += 3;
            break;

        // TAX, TAY, TXA, TYA - Transfer registers
        case 0xAA: cpu.X = cpu.A; update_zn_flags(cpu.X); cpu.cycles += 2; break;
        case 0xA8: cpu.Y = cpu.A; update_zn_flags(cpu.Y); cpu.cycles += 2; break;
        case 0x8A: cpu.A = cpu.X; update_zn_flags(cpu.A); cpu.cycles += 2; break;
        case 0x98: cpu.A = cpu.Y; update_zn_flags(cpu.A); cpu.cycles += 2; break;

        // TSX, TXS - Stack transfers
        case 0xBA: cpu.X = cpu.SP; update_zn_flags(cpu.X); cpu.cycles += 2; break;
        case 0x9A: cpu.SP = cpu.X; cpu.cycles += 2; break;

        // PHA, PHP, PLA, PLP - Stack operations
        case 0x48: push8(cpu.A); cpu.cycles += 3; break;
        case 0x08: push8(cpu.P | FLAG_B | FLAG_U); cpu.cycles += 3; break;
        case 0x68: cpu.A = pull8(); update_zn_flags(cpu.A); cpu.cycles += 4; break;
        case 0x28: cpu.P = pull8(); cpu.P |= FLAG_U; cpu.cycles += 4; break;

        // AND - Logical AND
        case 0x29: case 0x25: case 0x35: case 0x2D: case 0x3D: case 0x39: case 0x21: case 0x31:
            addr = get_operand_address(opcode);
            cpu.A &= read8(addr);
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // ORA - Logical OR
        case 0x09: case 0x05: case 0x15: case 0x0D: case 0x1D: case 0x19: case 0x01: case 0x11:
            addr = get_operand_address(opcode);
            cpu.A |= read8(addr);
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // EOR - Exclusive OR
        case 0x49: case 0x45: case 0x55: case 0x4D: case 0x5D: case 0x59: case 0x41: case 0x51:
            addr = get_operand_address(opcode);
            cpu.A ^= read8(addr);
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // ADC - Add with Carry
        case 0x69: case 0x65: case 0x75: case 0x6D: case 0x7D: case 0x79: case 0x61: case 0x71:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = cpu.A + value + get_flag(FLAG_C);
            set_flag(FLAG_C, temp > 0xFF);
            set_flag(FLAG_V, (~(cpu.A ^ value) & (cpu.A ^ temp)) & 0x80);
            cpu.A = temp & 0xFF;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // SBC - Subtract with Carry
        case 0xE9: case 0xE5: case 0xF5: case 0xED: case 0xFD: case 0xF9: case 0xE1: case 0xF1:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = cpu.A - value - (1 - get_flag(FLAG_C));
            set_flag(FLAG_C, temp < 0x100);
            set_flag(FLAG_V, ((cpu.A ^ value) & (cpu.A ^ temp)) & 0x80);
            cpu.A = temp & 0xFF;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // INC, DEC - Increment/Decrement memory
        case 0xE6: case 0xF6: case 0xEE: case 0xFE: // INC
            addr = get_operand_address(opcode);
            value = read8(addr) + 1;
            write8(addr, value);
            update_zn_flags(value);
            cpu.cycles += 5;
            break;
        case 0xC6: case 0xD6: case 0xCE: case 0xDE: // DEC
            addr = get_operand_address(opcode);
            value = read8(addr) - 1;
            write8(addr, value);
            update_zn_flags(value);
            cpu.cycles += 5;
            break;

        // INX, DEX, INY, DEY - Increment/Decrement registers
        case 0xE8: cpu.X++; update_zn_flags(cpu.X); cpu.cycles += 2; break;
        case 0xCA: cpu.X--; update_zn_flags(cpu.X); cpu.cycles += 2; break;
        case 0xC8: cpu.Y++; update_zn_flags(cpu.Y); cpu.cycles += 2; break;
        case 0x88: cpu.Y--; update_zn_flags(cpu.Y); cpu.cycles += 2; break;

        // ASL - Arithmetic Shift Left
        case 0x0A:
            set_flag(FLAG_C, cpu.A & 0x80);
            cpu.A <<= 1;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;
        case 0x06: case 0x16: case 0x0E: case 0x1E: // ASL memory
            addr = get_operand_address(opcode);
            value = read8(addr);
            set_flag(FLAG_C, value & 0x80);
            value <<= 1;
            write8(addr, value);
            update_zn_flags(value);
            cpu.cycles += 5;
            break;

        // LSR - Logical Shift Right
        case 0x4A:
            set_flag(FLAG_C, cpu.A & 0x01);
            cpu.A >>= 1;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;
        case 0x46: case 0x56: case 0x4E: case 0x5E: // LSR memory
            addr = get_operand_address(opcode);
            value = read8(addr);
            set_flag(FLAG_C, value & 0x01);
            value >>= 1;
            write8(addr, value);
            update_zn_flags(value);
            cpu.cycles += 5;
            break;

        // ROL - Rotate Left
        case 0x2A:
            temp = (cpu.A << 1) | get_flag(FLAG_C);
            set_flag(FLAG_C, temp & 0x100);
            cpu.A = temp & 0xff;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;
        case 0x26: case 0x36: case 0x2E: case 0x3E: // ROL memory
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = (value << 1) | get_flag(FLAG_C);
            set_flag(FLAG_C, temp & 0x100);
            value = temp & 0xFF;
            write8(addr, value);
            update_zn_flags(value);
            cpu.cycles += 5;
            break;

        // ROR - Rotate Right
        case 0x6A:
            temp = (cpu.A >> 1) | (get_flag(FLAG_C) << 7);
            set_flag(FLAG_C, cpu.A & 0x01);
            cpu.A = temp & 0xFF;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;
        case 0x66: case 0x76: case 0x6E: case 0x7E: // ROR memory
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = (value >> 1) | (get_flag(FLAG_C) << 7);
            set_flag(FLAG_C, value & 0x01);
            value = temp & 0xFF;
            write8(addr, value);
            update_zn_flags(value);
            cpu.cycles += 5;
            break;

        // CMP - Compare Accumulator
        case 0xC9: case 0xC5: case 0xD5: case 0xCD: case 0xDD: case 0xD9: case 0xC1: case 0xD1:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = cpu.A - value;
            set_flag(FLAG_C, cpu.A >= value);
            update_zn_flags(temp & 0xFF);
            cpu.cycles += 2;
            break;

        // CPX - Compare X Register
        case 0xE0: case 0xE4: case 0xEC:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = cpu.X - value;
            set_flag(FLAG_C, cpu.X >= value);
            update_zn_flags(temp & 0xFF);
            cpu.cycles += 2;
            break;

        // CPY - Compare Y Register
        case 0xC0: case 0xC4: case 0xCC:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = cpu.Y - value;
            set_flag(FLAG_C, cpu.Y >= value);
            update_zn_flags(temp & 0xFF);
            cpu.cycles += 2;
            break;

        // BIT - Bit Test
        case 0x24: case 0x2C:
            addr = get_operand_address(opcode);
            value = read8(addr);
            set_flag(FLAG_Z, (cpu.A & value) == 0);
            set_flag(FLAG_N, value & 0x80);
            set_flag(FLAG_V, value & 0x40);
            cpu.cycles += (opcode == 0x24) ? 3 : 4;
            break;

        // JMP - Jump
        case 0x4C: // Absolute
            cpu.PC = read8(cpu.PC) | (read8(cpu.PC + 1) << 8);
            cpu.cycles += 3;
            break;
        case 0x6C: // Indirect
            addr = read8(cpu.PC) | (read8(cpu.PC + 1) << 8);
            cpu.PC += 2;
            cpu.PC = read8(addr) | (read8((addr & 0xFF00) | ((addr + 1) & 0xFF)) << 8);
            cpu.cycles += 5;
            break;

        // JSR - Jump to Subroutine
        case 0x20:
            addr = read8(cpu.PC) | (read8(cpu.PC + 1) << 8);
            cpu.PC += 2;
            push16(cpu.PC - 1);
            cpu.PC = addr;
            cpu.cycles += 6;
            break;

        // RTS - Return from Subroutine
        case 0x60:
            addr = pull16();
            cpu.PC = addr + 1;
            cpu.cycles += 6;
            break;

        // RTI - Return from Interrupt
        case 0x40:
            cpu.P = pull8();
            cpu.P |= FLAG_U;
            cpu.PC = pull16();
            cpu.cycles += 6;
            break;

        // Branch instructions
        case 0x10: // BPL
            if (!get_flag(FLAG_N)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0x30: // BMI
            if (get_flag(FLAG_N)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0x50: // BVC
            if (!get_flag(FLAG_V)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0x70: // BVS
            if (get_flag(FLAG_V)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0x90: // BCC
            if (!get_flag(FLAG_C)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0xB0: // BCS
            if (get_flag(FLAG_C)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0xD0: // BNE
            if (!get_flag(FLAG_Z)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;
        case 0xF0: // BEQ
            if (get_flag(FLAG_Z)) {
                int8_t offset = read8(cpu.PC++);
                cpu.PC += offset;
                cpu.cycles += 3;
            } else {
                cpu.PC++;
                cpu.cycles += 2;
            }
            break;

        // Flag instructions
        case 0x18: set_flag(FLAG_C, 0); cpu.cycles += 2; break; // CLC
        case 0xD8: set_flag(FLAG_D, 0); cpu.cycles += 2; break; // CLD
        case 0x58: set_flag(FLAG_I, 0); cpu.cycles += 2; break; // CLI
        case 0xB8: set_flag(FLAG_V, 0); cpu.cycles += 2; break; // CLV
        case 0x38: set_flag(FLAG_C, 1); cpu.cycles += 2; break; // SEC
        case 0xF8: set_flag(FLAG_D, 1); cpu.cycles += 2; break; // SED
        case 0x78: set_flag(FLAG_I, 1); cpu.cycles += 2; break; // SEI

        // NOP
        case 0xEA: cpu.cycles += 2; break;
        // Undocumented NOPs
        case 0x04: case 0x44: case 0x64: case 0x14: case 0x34: case 0x54: 
        case 0x74: case 0xD4: case 0xF4: case 0x0C: case 0x1C: case 0x3C: 
        case 0x5C: case 0x7C: case 0xDC: case 0xFC: case 0x80: case 0x82: 
        case 0x89: case 0xC2: case 0xE2: case 0x1A: case 0x3A: case 0x5A: 
        case 0x7A: case 0xDA: case 0xFA:
            get_operand_address(opcode); // Read and discard operand
            cpu.cycles += 2;
            break;

        // BRK
        case 0x00:
            cpu.PC++; // Skip next byte
            push16(cpu.PC);
            push8(cpu.P | FLAG_B | FLAG_U);
            set_flag(FLAG_I, 1);
            cpu.PC = read8(0xFFFE) | (read8(0xFFFF) << 8);
            cpu.cycles += 7;
            return 1; // Stop execution

        // Undocumented/Illegal instructions
        // These are typically implemented as NOPs or have unpredictable behavior
        // For completeness, we'll implement some common ones
        
        // SLO - ASL then ORA (undocumented)
        case 0x03: case 0x07: case 0x0F: case 0x13: case 0x17: case 0x1B: case 0x1F:
            addr = get_operand_address(opcode);
            value = read8(addr);
            set_flag(FLAG_C, value & 0x80);
            value <<= 1;
            write8(addr, value);
            cpu.A |= value;
            update_zn_flags(cpu.A);
            cpu.cycles += 5;
            break;

        // RLA - ROL then AND (undocumented)
        case 0x23: case 0x27: case 0x2F: case 0x33: case 0x37: case 0x3B: case 0x3F:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = (value << 1) | get_flag(FLAG_C);
            set_flag(FLAG_C, temp & 0x100);
            value = temp & 0xFF;
            write8(addr, value);
            cpu.A &= value;
            update_zn_flags(cpu.A);
            cpu.cycles += 5;
            break;

        // SRE - LSR then EOR (undocumented)
        case 0x43: case 0x47: case 0x4F: case 0x53: case 0x57: case 0x5B: case 0x5F:
            addr = get_operand_address(opcode);
            value = read8(addr);
            set_flag(FLAG_C, value & 0x01);
            value >>= 1;
            write8(addr, value);
            cpu.A ^= value;
            update_zn_flags(cpu.A);
            cpu.cycles += 5;
            break;

        // RRA - ROR then ADC (undocumented)
        case 0x63: case 0x67: case 0x6F: case 0x73: case 0x77: case 0x7B: case 0x7F:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = (value >> 1) | (get_flag(FLAG_C) << 7);
            set_flag(FLAG_C, value & 0x01);
            value = temp & 0xFF;
            write8(addr, value);
            // ADC with the rotated value
            temp = cpu.A + value + get_flag(FLAG_C);
            set_flag(FLAG_C, temp > 0xFF);
            set_flag(FLAG_V, (~(cpu.A ^ value) & (cpu.A ^ temp)) & 0x80);
            cpu.A = temp & 0xFF;
            update_zn_flags(cpu.A);
            cpu.cycles += 5;
            break;

        // SAX - STA then STX (undocumented)
        case 0x83: case 0x87: case 0x8F: case 0x97:
            addr = get_operand_address(opcode);
            write8(addr, cpu.A & cpu.X);
            cpu.cycles += 3;
            break;

        // LAX - LDA then LDX (undocumented)
        case 0xA3: case 0xA7: case 0xAF: case 0xB3: case 0xB7: case 0xBF:
            addr = get_operand_address(opcode);
            cpu.A = read8(addr);
            cpu.X = cpu.A;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // DCP - DEC then CMP (undocumented)
        case 0xC3: case 0xC7: case 0xCF: case 0xD3: case 0xD7: case 0xDB: case 0xDF:
            addr = get_operand_address(opcode);
            value = read8(addr) - 1;
            write8(addr, value);
            temp = cpu.A - value;
            set_flag(FLAG_C, cpu.A >= value);
            update_zn_flags(temp & 0xFF);
            cpu.cycles += 5;
            break;

        // ISC - INC then SBC (undocumented)
        case 0xE3: case 0xE7: case 0xEF: case 0xF3: case 0xF7: case 0xFB: case 0xFF:
            addr = get_operand_address(opcode);
            value = read8(addr) + 1;
            write8(addr, value);
            // SBC with the incremented value
            temp = cpu.A - value - (1 - get_flag(FLAG_C));
            set_flag(FLAG_C, temp < 0x100);
            set_flag(FLAG_V, ((cpu.A ^ value) & (cpu.A ^ temp)) & 0x80);
            cpu.A = temp & 0xFF;
            update_zn_flags(cpu.A);
            cpu.cycles += 5;
            break;

        // ANC - AND then set C to N (undocumented)
        case 0x0B: case 0x2B:
            addr = get_operand_address(opcode);
            cpu.A &= read8(addr);
            update_zn_flags(cpu.A);
            set_flag(FLAG_C, get_flag(FLAG_N));
            cpu.cycles += 2;
            break;

        // ALR - AND then LSR (undocumented)
        case 0x4B:
            addr = get_operand_address(opcode);
            cpu.A &= read8(addr);
            set_flag(FLAG_C, cpu.A & 0x01);
            cpu.A >>= 1;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // ARR - AND then ROR (undocumented)
        case 0x6B:
            addr = get_operand_address(opcode);
            cpu.A &= read8(addr);
            temp = (cpu.A >> 1) | (get_flag(FLAG_C) << 7);
            set_flag(FLAG_C, cpu.A & 0x01);
            // Special flag handling for ARR
            set_flag(FLAG_V, (temp ^ (temp << 1)) & 0x40);
            cpu.A = temp & 0xFF;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // XAA - TXA then AND (undocumented, unstable)
        case 0x8B:
            cpu.A = cpu.X;
            addr = get_operand_address(opcode);
            cpu.A &= read8(addr);
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        // AXS - CMP and DEX combined (undocumented)
        case 0xCB:
            addr = get_operand_address(opcode);
            value = read8(addr);
            temp = (cpu.A & cpu.X) - value;
            set_flag(FLAG_C, (cpu.A & cpu.X) >= value);
            cpu.X = temp & 0xFF;
            update_zn_flags(cpu.X);
            cpu.cycles += 2;
            break;

        // AHX - Store A & X & H (undocumented, unstable)
        case 0x93: case 0x9F:
            addr = get_operand_address(opcode);
            write8(addr, cpu.A & cpu.X & ((addr >> 8) + 1));
            cpu.cycles += 3;
            break;

        // SHY - Store Y & H (undocumented)
        case 0x9C:
            addr = get_operand_address(opcode);
            write8(addr, cpu.Y & ((addr >> 8) + 1));
            cpu.cycles += 3;
            break;

        // SHX - Store X & H (undocumented)
        case 0x9E:
            addr = get_operand_address(opcode);
            write8(addr, cpu.X & ((addr >> 8) + 1));
            cpu.cycles += 3;
            break;

        // TAS - TXS then AND with high byte (undocumented)
        case 0x9B:
            cpu.SP = cpu.X;
            addr = get_operand_address(opcode);
            value = cpu.A & cpu.X & ((addr >> 8) + 1);
            write8(addr, value);
            cpu.cycles += 3;
            break;

        // LAS - LDA/TSX combined (undocumented)
        case 0xBB:
            addr = get_operand_address(opcode);
            value = read8(addr);
            cpu.A = value & cpu.SP;
            cpu.X = cpu.A;
            cpu.SP = cpu.A;
            update_zn_flags(cpu.A);
            cpu.cycles += 2;
            break;

        default:
            printf("Unknown opcode: %02X at %04X\n", opcode, cpu.PC - 1);
            return -1;
    }
    
    return 0;
}
void cpu_run(uint64_t max_cycles) {
    while (1) {
        if (cpu_step() != 0) {
            break;
        }
    }
}

uint64_t cpu_get_cycles(void) {
    return cpu.cycles;
}

CPU* cpu_get_state(void) {
    return &cpu;
}

void cpu_print_state(void) {
    printf("PC=%04X A=%02X X=%02X Y=%02X SP=%02X P=%02X Cyc=%lu\n",
           cpu.PC, cpu.A, cpu.X, cpu.Y, cpu.SP, cpu.P, cpu.cycles);
}

void cpu_irq(void) {
    if (!get_flag(FLAG_I)) {
        push16(cpu.PC);
        push8(cpu.P & ~FLAG_B);
        set_flag(FLAG_I, 1);
        cpu.PC = read16_vector(0xFFFE);
        cpu.cycles += 7;
    }
}

void cpu_nmi(void) {
    push16(cpu.PC);
    push8(cpu.P & ~FLAG_B);
    set_flag(FLAG_I, 1);
    cpu.PC = read16_vector(0xFFFA);
    cpu.cycles += 7;
}