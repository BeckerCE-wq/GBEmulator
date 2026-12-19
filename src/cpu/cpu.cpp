#include "cpu.h"
#include "bus/bus.h"
#include <cstdint>
#include <iostream>

class Bus;

// Constructor: Estado inicial de la Game Boy al encender
CPU::CPU(Bus* bus){
    this->bus = bus;
    // Al encender la GB (después de la BIOS), los registros arrancan con estos valores:
    a = 0x01;
    f = 0xB0; // Banderas: Z=1, N=0, H=1, C=1
    b = 0x00; c = 0x13;
    d = 0x00; e = 0xD8;
    h = 0x01; l = 0x4D;

    sp = 0xFFFE; // La pila empieza al final de la RAM
    pc = 0x0100; // La ROM del juego empieza en la dirección 0x0100 (salteando el logo de Nintendo)

    ime = false;
    ei_delay = 0;
    halted = false;
    stopped = false;
}

uint8_t CPU::read_byte(uint16_t address){
    return bus->read_byte(address); // La CPU le pide el byte al Bus
}

void CPU::write_byte(uint16_t address, uint8_t value){
    bus->write_byte(address, value);
}

// Flags

void CPU::set_flag_z(bool val){
    if(val) f |= (1 << 7);
    else f &= ~(1 << 7);
}

void CPU::set_flag_n(bool val){
    if(val) f|= (1 << 6);
    else f &= ~(1 << 6);
}

void CPU::set_flag_h(bool val){
    if(val) f|= (1 << 5);
    else f &= ~(1 << 5);
}

void CPU::set_flag_c(bool val){
    if(val) f|= (1 << 4);
    else f &= ~(1 << 4);
}

bool CPU::get_flag_z() const {  return (f & (1 << 7)) != 0;}
bool CPU::get_flag_n() const {  return (f & (1 << 6)) != 0;}
bool CPU::get_flag_h() const {  return (f & (1 << 5)) != 0;}
bool CPU::get_flag_c() const {  return (f & (1 << 4)) != 0;}

// Fetch

uint8_t CPU::fetch(){
    uint8_t data = read_byte(pc);
    pc++;
    return data;
}

uint16_t CPU::fetch_16(){
    uint8_t low = fetch();
    uint8_t high = fetch();

    return (high << 8) | low;
}

//----------------------------------------------HELPERS---------------------------------------------------------------------------

uint8_t CPU::get_reg_value(uint code){
    switch (code)
    {
        case 0: return b;
        case 1: return c;
        case 2: return d;
        case 3: return e;
        case 4: return h;
        case 5: return l;
        case 6: return read_byte(get_hl());
        case 7: return a;
        default: return 0;
    }
}

void CPU::set_reg_value(uint8_t code, uint8_t value){
    switch (code){
        case 0: b = value; break;
        case 1: c = value; break;
        case 2: d = value; break;
        case 3: e = value; break;
        case 4: h = value; break;
        case 5: l = value; break;
        case 6: write_byte(get_hl(),value); break;
        case 7: a = value; break;
    }
}

// Instrucciones...

void CPU::op_nop(){}

//----------------------------------------BLOQUE LD--------------------------------------------------------------------------------
void CPU::op_ld_r8_imm8(uint8_t& reg){reg = fetch();} // LD X, n8.
void CPU::op_ld_r8_r16mem(uint8_t& reg, uint16_t address){ reg = read_byte(address);} // LD X, [XX].

void CPU::op_ld_r16_imm16(uint8_t& reg_high, uint8_t& reg_low){ reg_low = fetch(); reg_high = fetch();} // LD XX, n16.
void CPU::op_ld_r16mem_r8(uint16_t address, uint8_t& reg){ write_byte(address, reg);} // LD [XX], X.
void CPU::op_ld_r16mem_imm8(uint16_t address){ uint8_t value = fetch(); write_byte(address, value);} // LD [XX], n8

void CPU::op_ld_imm16mem_sp(){ // LD [n16], SP
    uint16_t addr = fetch_16();

    write_byte(addr, sp & 0xFF);
    write_byte(addr + 1, sp >> 8);
}

void CPU::op_ld_hl_inc_a(){ write_byte(get_hl(),a); set_hl(get_hl() + 1);} // LD [HL+], a
void CPU::op_ld_a_hl_inc(){ a = read_byte(get_hl()); set_hl(get_hl() + 1);} // LD a, [HL+]

void CPU::op_ld_hl_dec_a(){ write_byte(get_hl(),a); set_hl(get_hl() - 1);} // LD [HL-], a
void CPU::op_ld_a_hl_dec(){ a = read_byte(get_hl()); set_hl(get_hl() - 1);} // LD a, [HL-]

void CPU::op_ldh_n16_amem(uint8_t value){write_byte(value + 0xFF00, a);} // LDH [XX], A

void CPU::op_ldh_amem_n16(uint8_t value){ a = read_byte(value + 0xFF00);} // LDH A, [XX]

void CPU::op_ld_hl_sp_e8(){
    uint8_t value = fetch();
    int8_t offset = static_cast<int8_t>(value);

    bool carry = (sp & 0xFF) + (value & 0xFF) > 0xFF;
    bool half_carry = (sp & 0x0F) + (value & 0x0F) > 0x0F;

    set_hl(sp + offset);

    set_flag_z(false);
    set_flag_n(false);
    set_flag_h(half_carry);
    set_flag_c(carry);
}

void CPU::op_ld_sp_hl(){ sp = get_hl();}
// ----------------------------------------BLOQUE INC y DEC----------------------------------------
void CPU::op_inc_r8(uint8_t& reg){ // INC r8
    bool half_carry = (reg & 0x0F) == 0x0F;

    reg++;
    set_flag_z(reg == 0);
    set_flag_n(false);
    set_flag_h(half_carry);
}

void CPU::op_dec_r8(uint8_t& reg){ // DEC r8
    bool half_carry = (reg & 0x0F) == 0x00;
    reg--;

    set_flag_z(reg == 0);
    set_flag_n(true);
    set_flag_h(half_carry);
}

void CPU::op_inc_r16(uint8_t& reg_high, uint8_t& reg_low){ // INC XX. NOTA: PARA SP USAR SP++ EN EL SWITCH, NO ESTE MÉTODO.
    uint16_t val = (reg_high << 8) | reg_low;
    val++;
    reg_high = val >> 8;
    reg_low = val & 0xFF;
}

void CPU::op_dec_r16(uint8_t& reg_high, uint8_t& reg_low){ // DEC XX. TAMBIEN USAR SP--
    uint16_t val = (reg_high << 8) | reg_low;
    val--;
    reg_high = val >> 8;
    reg_low = val & 0xFF;
}

void CPU::op_inc_r16mem(uint16_t address){
    uint8_t val = read_byte(address);
    bool half_carry = (val & 0x0F) == 0x0F;

    val++;
    write_byte(address, val);

    set_flag_z(val == 0);
    set_flag_n(false);
    set_flag_h(half_carry);
}

void CPU::op_dec_r16mem(uint16_t address){
    uint8_t val = read_byte(address);
    bool half_carry = (val & 0x0F) == 0x00;

    val--;
    write_byte(address, val);

    set_flag_z(val == 0);
    set_flag_n(true);
    set_flag_h(half_carry);
}

// ----------------------------------------BLOQUE LÓGICO----------------------------------------

void CPU::op_or(uint8_t reg){
    a |= reg;

    set_flag_z(a == 0);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(false);
}

void CPU::op_and(uint8_t reg){
    a &= reg;

    set_flag_z(a == 0);
    set_flag_n(false);
    set_flag_h(true);
    set_flag_c(false);
}

void CPU::op_xor(uint8_t reg){
    a ^= reg;

    set_flag_z(a == 0);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(false);
}

// ----------------------------------------BLOQUE ARITMETICO----------------------------------------

void CPU::op_add(uint8_t reg){ // ADD A, X
    int result = a + reg;

    bool half_carry = ((a & 0x0F) + (reg & 0x0F)) > 0x0F;
    bool carry = result > 0xFF;

    a = static_cast<uint8_t>(result);

    set_flag_z(a == 0);
    set_flag_n(false);
    set_flag_h(half_carry);
    set_flag_c(carry);
}

void CPU::op_sub(uint8_t reg){ // SUB A, X
    int result = a - reg;

    bool carry = reg > a;
    bool half_carry = (reg & 0x0F) > (a & 0x0F);

    a = static_cast<uint8_t>(result);

    set_flag_z(a == 0);
    set_flag_n(true);
    set_flag_h(half_carry);
    set_flag_c(carry);
}

void CPU::op_addc(uint8_t reg){ // ADC A, X
    uint8_t carry_in = get_flag_c() ? 1 : 0;

    int result = a + reg + carry_in;

    bool half_carry = ((a & 0x0F) + (reg & 0x0F) + carry_in) > 0x0F;
    bool carry = result > 0xFF;

    a = static_cast<uint8_t>(result);

    set_flag_z(a == 0);
    set_flag_n(false);
    set_flag_h(half_carry);
    set_flag_c(carry);
}

void CPU::op_sbc(uint8_t reg){
    uint8_t carry_in = get_flag_c() ? 1 : 0;

    int result = a - reg - carry_in;

    bool half_carry = (static_cast<int>(a & 0x0F) - static_cast<int>(reg & 0x0F) - carry_in) < 0;

    bool carry = result < 0;

    a = static_cast<uint8_t>(result);

    set_flag_z(a == 0);
    set_flag_n(true);
    set_flag_h(half_carry);
    set_flag_c(carry);
}

void CPU::op_cp(uint8_t reg){
    uint8_t result = a - reg;

    bool carry = reg > a;
    bool half_carry = (reg & 0x0F) > (a & 0x0F);

    set_flag_z(result == 0);
    set_flag_n(true);
    set_flag_h(half_carry);
    set_flag_c(carry);
}

void CPU::op_add_r16(uint16_t reg){
    uint16_t hl_val = get_hl();

    int result = hl_val + reg;

    bool half_carry = ((hl_val & 0x0FFF) + (reg & 0x0FFF)) > 0x0FFF;

    bool carry = result > 0xFFFF;

    set_hl(static_cast<uint16_t>(result));

    set_flag_n(false);
    set_flag_h(half_carry);
    set_flag_c(carry);
}

void CPU::op_add_sp_e8() {
    uint8_t value = fetch();
    int8_t offset = static_cast<int8_t>(value);

    bool half_carry = ((sp & 0x0F) + (value & 0x0F)) > 0x0F;
    bool carry = ((sp & 0xFF) + (value & 0xFF)) > 0xFF;

    sp += offset;

    set_flag_z(false);
    set_flag_n(false);
    set_flag_h(half_carry);
    set_flag_c(carry);
}

void CPU::op_daa() {
    uint8_t adjust = 0;
    bool carry = get_flag_c();

    if (!get_flag_n()) {    // VIENE DE UNA SUMA (N == 0)

        if (get_flag_h() || (a & 0x0F) > 0x09) { adjust |= 0x06;}

        if (carry || a > 0x99) {
            adjust |= 0x60;
            carry = true;
        }
        a += adjust;

    } else {    // VIENE DE UNA RESTA (N == 1)
        if (get_flag_h()) { adjust |= 0x06; }

        if (carry) { adjust |= 0x60; }

        a -= adjust;
    }


    set_flag_z(a == 0);
    set_flag_h(false);
    set_flag_c(carry);
}

void CPU::op_scf(){
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(true);
}

void CPU::op_ccf(){
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(!get_flag_c());
}

void CPU::op_cpl(){
    a = ~a;
    set_flag_n(true);
    set_flag_h(true);
}

// ----------------------------------------BLOQUE POP/PUSH----------------------------------------

void CPU::op_pop_r16(uint8_t& reg_high, uint8_t& reg_low){
    op_ld_r8_r16mem(reg_low, sp);
    sp++;
    op_ld_r8_r16mem(reg_high, sp);
    sp++;

    if (&reg_low == &f) f &= 0xF0;
}

void CPU::op_push_r16(uint8_t& reg_high, uint8_t& reg_low){
    uint8_t low_val = (&reg_low == &f) ? (reg_low & 0xF0) : reg_low;

    sp--;
    op_ld_r16mem_r8(sp, reg_high);

    sp--;
    op_ld_r16mem_r8(sp, low_val);
}

// ----------------------------------------INTERRUPCIONES---------------------------------------

void CPU::op_halt(){ halted = true;}

void CPU::op_stop() { fetch(); stopped = true;}

void CPU::op_di(){ ime = false; ei_delay = 0;}

void CPU::op_ei(){ ei_delay = 2;}

// ----------------------------------------     ROTACIONES      ----------------------------------------

void CPU::op_rlca(){
    bool bit7 = (a & 0x80) != 0;

    a = (a << 1) | (bit7 ? 1 : 0);

    set_flag_z(false);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit7);
}

void CPU::op_rla(){
    bool bit7 = (a & 0x80) != 0;
    bool old_carry = get_flag_c();

    a = (a << 1) | (old_carry ? 1 : 0);

    set_flag_z(false);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit7);
}

void CPU::op_rrca(){
    bool bit0 = (a & 0x01) != 0;

    a = (a >> 1) | (bit0 ? 0x80 : 0);

    set_flag_z(false);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit0);
}

void CPU::op_rra(){
    bool bit0 = (a & 0x01) != 0;
    bool old_carry = get_flag_c();

    a = (a >> 1) | (old_carry ? 0x80 : 0);

    set_flag_z(false);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit0);
}

// ----------------------------------------     SALTOS      ----------------------------------------

bool CPU::op_jr_condition_e8(bool condition){
    int8_t offset = static_cast<int8_t>(fetch());

    if (condition){ pc += offset; return true;}
    return false;
}

bool CPU::op_jp_condition_n16(bool condition){
    uint16_t addr = fetch_16();

    if (condition){ pc = addr; return true;}
    return false;
}

void CPU::op_jp_hl(){ pc = get_hl();}

bool CPU::op_call_condition_n16(bool condition){
    uint16_t address = fetch_16();

    if (condition)
    {
        sp--;
        write_byte(sp, static_cast<uint8_t>(pc >> 8));

        sp--;
        write_byte(sp, static_cast<uint8_t>(pc & 0xFF));

        pc = address;
        return true;
    }
    return false;
}

bool CPU::op_ret_condition(bool condition){
    if (condition)
    {
        uint8_t low = read_byte(sp);
        sp++;

        uint8_t high = read_byte(sp);
        sp++;

        pc = (static_cast<uint16_t>(high) << 8) | low;
        return true;
    }
    return false;
}

void CPU::op_reti(){
    op_ret_condition(true);
    ime = true;
}

void CPU::op_rst(uint16_t vector){
    sp--;
    write_byte(sp, static_cast<uint8_t>(pc >> 8));

    sp--;
    write_byte(sp, static_cast<uint8_t>(pc & 0xFF));

    pc = vector;
}

// -------------------------------------- PREFIX --------------------------------------------------

void CPU::op_rlc_r8(uint8_t& reg){
    bool bit7 = (reg & 0x80) != 0;

    reg = (reg << 1) | (bit7 ? 1 : 0);

    set_flag_z(reg == 0);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit7);
}

void CPU::op_rlc_hl(){
    uint8_t val = read_byte(get_hl());
    op_rlc_r8(val);
    write_byte(get_hl(), val);
}

void CPU::op_rl_r8(uint8_t& reg){
    bool bit7 = (reg & 0x80) != 0;
    bool old_carry = get_flag_c();

    reg = (reg << 1) | (old_carry ? 1 : 0);

    set_flag_z(reg == 0);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit7);
}

void CPU::op_rl_hl(){
    uint8_t val = read_byte(get_hl());
    op_rl_r8(val);
    write_byte(get_hl(), val);
}

void CPU::op_rrc_r8(uint8_t& reg){
    bool bit0 = (reg & 0x01) != 0;

    reg = (reg >> 1) | (bit0 ? 0x80 : 0);

    set_flag_z(reg == 0);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit0);
}

void CPU::op_rrc_hl(){
    uint8_t val = read_byte(get_hl());
    op_rrc_r8(val);
    write_byte(get_hl(), val);
}

void CPU::op_rr_r8(uint8_t& reg){
    bool bit0 = (reg & 0x01) != 0;
    bool old_carry = get_flag_c();

    reg = (reg >> 1) | (old_carry ? 0x80 : 0);

    set_flag_z(reg == 0);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit0);
}

void CPU::op_rr_hl(){
    uint8_t val = read_byte(get_hl());
    op_rr_r8(val);
    write_byte(get_hl(), val);
}

void CPU::op_bit_b_r8(uint8_t bit, uint8_t reg){
    bool is_set = (reg & (1 << bit)) != 0;

    set_flag_z(!is_set);
    set_flag_n(false);
    set_flag_h(true);
}

void CPU::op_bit_b_hl(uint8_t bit) {
    uint8_t val = read_byte(get_hl());
    op_bit_b_r8(bit, val);
}

void CPU::op_set_r8(uint8_t bit, uint8_t& reg){
    reg |= (1 << bit);
}

void CPU::op_res_r8(uint8_t bit, uint8_t& reg){
    reg &= ~(1 << bit);
}

void CPU::op_set_hl(uint8_t bit){
    uint8_t val = read_byte(get_hl());
    op_set_r8(bit, val);
    write_byte(get_hl(), val);
}

void CPU::op_res_hl(uint8_t bit){
    uint8_t val = read_byte(get_hl());
    op_res_r8(bit, val);
    write_byte(get_hl(), val);
}

void CPU::op_swap_r8(uint8_t& reg){
    uint8_t low = (reg & 0x0F) << 4;
    uint8_t high = reg >> 4;

    reg = low | high;

    set_flag_z(reg == 0);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(false);
}

void CPU::op_swap_hl(){
    uint8_t val = read_byte(get_hl());
    op_swap_r8(val);
    write_byte(get_hl(), val);
}

void CPU::op_sla_r8(uint8_t& reg){
    bool bit7 = (reg & 0x80) != 0;

    reg = reg << 1;

    set_flag_z(reg == 0);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit7);
}

void CPU::op_sla_hl(){
    uint8_t val = read_byte(get_hl());
    op_sla_r8(val);
    write_byte(get_hl(), val);
}

void CPU::op_sra_r8(uint8_t& reg){
    bool bit0 = (reg & 0x01) != 0;
    uint8_t bit7 = (reg & 0x80);

    reg = bit7 | (reg >> 1);

    set_flag_z(reg == 0);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit0);
}

void CPU::op_sra_hl(){
    uint8_t val = read_byte(get_hl());
    op_sra_r8(val);
    write_byte(get_hl(), val);
}

void CPU::op_srl_r8(uint8_t& reg){
    bool bit0 = (reg & 0x01) != 0;
    reg >>= 1;

    set_flag_z(reg == 0);
    set_flag_n(false);
    set_flag_h(false);
    set_flag_c(bit0);
}

void CPU::op_srl_hl(){
    uint8_t val = read_byte(get_hl());
    op_srl_r8(val);
    write_byte(get_hl(), val);
}

// ---------------------------------- DECODE AND EXECUTE ----------------------------------------------

uint8_t CPU::execute_ld_r8_r8(uint8_t opcode){
    uint8_t src = opcode & 0x07;        // Bits 0-2 (Origen)
    uint8_t dst = (opcode >> 3) & 0x07; // Bits 3-5 (Destino)

    set_reg_value(dst, get_reg_value(src));

    // Si involucra a [HL] (código 6), consume 2 M-Cycles. Si no, 1.
    return (src == 6 || dst == 6) ? 2 : 1;
}

uint8_t CPU::execute_logic(uint8_t opcode){
    uint8_t reg_code = opcode & 0x07;
    uint8_t val = get_reg_value(reg_code);
    uint8_t op = (opcode >> 3) & 0x07;

    switch (op){
        case 0: op_add(val); break;
        case 1: op_addc(val); break;
        case 2: op_sub(val); break;
        case 3: op_sbc(val); break;
        case 4: op_and(val); break;
        case 5: op_xor(val); break;
        case 6: op_or(val); break;
        case 7: op_cp(val); break;
    }

    return (reg_code == 6) ? 2 : 1;
}

uint8_t CPU::decode_and_execute(uint8_t opcode){
    switch (opcode){
        case 0x00: op_nop(); return 1;
        case 0x01: op_ld_r16_imm16(b, c); return 3;
        case 0x02: op_ld_r16mem_r8(get_bc(), a); return 2;
        case 0x03: op_inc_r16(b, c); return 2;
        case 0x04: op_inc_r8(b); return 1;
        case 0x05: op_dec_r8(b); return 1;
        case 0x06: op_ld_r8_imm8(b); return 2;
        case 0x07: op_rlca(); return 1;
        case 0x08: op_ld_imm16mem_sp(); return 5;
        case 0x09: op_add_r16(get_bc()); return 2;
        case 0x0A: op_ld_r8_r16mem(a, get_bc()); return 2;
        case 0x0B: op_dec_r16(b, c); return 2;
        case 0x0C: op_inc_r8(c); return 1;
        case 0x0D: op_dec_r8(c); return 1;
        case 0x0E: op_ld_r8_imm8(c); return 2;
        case 0x0F: op_rrca(); return 1;

        case 0x10: op_stop(); return 2;
        case 0x11: op_ld_r16_imm16(d,e); return 3;
        case 0x12: op_ld_r16mem_r8(get_de(), a); return 2;
        case 0x13: op_inc_r16(d,e); return 2;
        case 0x14: op_inc_r8(d); return 1;
        case 0x15: op_dec_r8(d); return 1;
        case 0x16: op_ld_r8_imm8(d); return 2;
        case 0x17: op_rla(); return 1;
        case 0x18: op_jr_condition_e8(true); return 3;
        case 0x19: op_add_r16(get_de()); return 2;
        case 0x1A: op_ld_r8_r16mem(a, get_de()); return 2;
        case 0x1B: op_dec_r16(d,e); return 2;
        case 0x1C: op_inc_r8(e); return 1;
        case 0x1D: op_dec_r8(e); return 1;
        case 0x1E: op_ld_r8_imm8(e); return 2;
        case 0x1F: op_rra(); return 1;

        case 0x20: return (op_jr_condition_e8(!get_flag_z())) ? 3 : 2;
        case 0x21: op_ld_r16_imm16(h,l); return 3;
        case 0x22: op_ld_hl_inc_a(); return 2;
        case 0x23: op_inc_r16(h,l); return 2;
        case 0x24: op_inc_r8(h); return 1;
        case 0x25: op_dec_r8(h); return 1;
        case 0x26: op_ld_r8_imm8(h); return 2;
        case 0x27: op_daa(); return 1;
        case 0x28: return (op_jr_condition_e8((get_flag_z()))) ? 3 : 2;
        case 0x29: op_add_r16(get_hl()); return 2;
        case 0x2A: op_ld_a_hl_inc(); return 2;
        case 0x2B: op_dec_r16(h,l); return 2;
        case 0x2C: op_inc_r8(l); return 1;
        case 0x2D: op_dec_r8(l); return 1;
        case 0x2E: op_ld_r8_imm8(l); return 2;
        case 0x2F: op_cpl(); return 1;

        case 0x30: return (op_jr_condition_e8(!get_flag_c())) ? 3 : 2;
        case 0x31: sp = fetch_16(); return 3;
        case 0x32: op_ld_hl_dec_a(); return 2;
        case 0x33: sp++; return 2;
        case 0x34: op_inc_r16mem(get_hl()); return 3;
        case 0x35: op_dec_r16mem(get_hl()); return 3;
        case 0x36: op_ld_r16mem_imm8(get_hl()); return 3;
        case 0x37: op_scf(); return 1;
        case 0x38: return(op_jr_condition_e8(get_flag_c())) ? 3 : 2;
        case 0x39: op_add_r16(sp); return 2;
        case 0x3A: op_ld_a_hl_dec(); return 2;
        case 0x3B: sp--; return 2;
        case 0x3C: op_inc_r8(a); return 1;
        case 0x3D: op_dec_r8(a); return 1;
        case 0x3E: op_ld_r8_imm8(a); return 2;
        case 0x3F: op_ccf(); return 1;

        case 0x40 ... 0x75: return execute_ld_r8_r8(opcode);
        case 0x76: op_halt(); return 1;
        case 0x77 ... 0x7F: return execute_ld_r8_r8(opcode);

        case 0x80 ... 0xBF: return execute_logic(opcode);

        case 0xC0: return(op_ret_condition(!get_flag_z())) ? 5 : 2;
        case 0xC1: op_pop_r16(b, c); return 3;
        case 0xC2: return(op_jp_condition_n16(!get_flag_z())) ? 4 : 3;
        case 0xC3: op_jp_condition_n16(true); return 4;
        case 0xC4: return(op_call_condition_n16(!get_flag_z())) ? 6 : 3;
        case 0xC5: op_push_r16(b, c); return 4;
        case 0xC6: op_add(fetch()); return 2;
        case 0xC7: op_rst(0x00); return 4;
        case 0xC8: return(op_ret_condition(get_flag_z())) ? 5 : 2;
        case 0xC9: op_ret_condition(true); return 4;
        case 0xCA: return(op_jp_condition_n16(get_flag_z())) ? 4 : 3;

        case 0xCB: return decode_and_execute_prefix(fetch());

        case 0xCC: return(op_call_condition_n16(get_flag_z())) ? 6 : 3;
        case 0xCD: op_call_condition_n16(true); return 6;
        case 0xCE: op_addc(fetch()); return 2;
        case 0xCF: op_rst(0x08); return 4;

        case 0xD0: return(op_ret_condition(!get_flag_c())) ? 5 : 2;
        case 0xD1: op_pop_r16(d, e); return 3;
        case 0xD2: return(op_jp_condition_n16(!get_flag_c())) ? 4 : 3;

        // NO HAY OPCODE D3

        case 0xD4: return(op_call_condition_n16(!get_flag_c())) ? 6 : 3;
        case 0xD5: op_push_r16(d, e); return 4;
        case 0xD6: op_sub(fetch()); return 2;
        case 0xD7: op_rst(0x10); return 4;
        case 0xD8: return(op_ret_condition(get_flag_c())) ? 5 : 2;
        case 0xD9: op_reti(); return 4;
        case 0xDA: return(op_jp_condition_n16(get_flag_c())) ? 4 : 3;

        // NO HAY OPCODE DB

        case 0xDC: return(op_call_condition_n16(get_flag_c())) ? 6 : 3;

        // NO HAY OPCODE DD

        case 0xDE: op_sbc(fetch()); return 2;
        case 0xDF: op_rst(0x18); return 4;

        case 0xE0: op_ldh_n16_amem(fetch()); return 3;
        case 0xE1: op_pop_r16(h, l); return 3;
        case 0xE2: op_ldh_n16_amem(c); return 2;

        // NO HAY OPCODE E3 NI E4

        case 0xE5: op_push_r16(h, l); return 4;
        case 0xE6: op_and(fetch()); return 2;
        case 0xE7: op_rst(0x20); return 4;
        case 0xE8: op_add_sp_e8(); return 4;
        case 0xE9: op_jp_hl(); return 1;
        case 0xEA: op_ld_r16mem_r8(fetch_16(), a); return 4;

        // NO HAY OPCODES EB, EC y ED

        case 0xEE: op_xor(fetch()); return 2;
        case 0xEF: op_rst(0x28); return 4;

        case 0xF0: op_ldh_amem_n16(fetch()); return 3;
        case 0xF1: op_pop_r16(a, f); return 3;
        case 0xF2: op_ldh_amem_n16(c); return 2;
        case 0xF3: op_di(); return 1;

        // NO HAY OPCODE F4

        case 0xF5: op_push_r16(a, f); return 4;
        case 0xF6: op_or(fetch()); return 2;
        case 0xF7: op_rst(0x30); return 4;
        case 0xF8: op_ld_hl_sp_e8(); return 3;
        case 0xF9: op_ld_sp_hl(); return 2;
        case 0xFA: op_ld_r8_r16mem(a, fetch_16()); return 4;
        case 0xFB: op_ei(); return 1;

        // NO HAY OPCODES FC y FD

        case 0xFE: op_cp(fetch()); return 2;
        case 0xFF: op_rst(0x38); return 4;

        default:
            std::cerr << "Opcode invalido 0x" << std::hex << +opcode
                      << " en PC=0x" << (pc - 1) << std::endl;
            return 1;
    }
}

uint8_t CPU::decode_and_execute_prefix(uint8_t opcode){

    uint8_t group = opcode >> 6;
    uint8_t bit_or_op = (opcode >> 3) & 0x07;
    uint8_t reg_code = opcode & 0x07;

    bool is_hl = (reg_code == 6);

    uint8_t value = get_reg_value(reg_code);

    switch (group) {
        case 0: // Este es el grupo de rotaciones y shifts
            switch (bit_or_op) {
                case 0: op_rlc_r8(value); break;
                case 1: op_rrc_r8(value); break;
                case 2: op_rl_r8(value); break;
                case 3: op_rr_r8(value); break;
                case 4: op_sla_r8(value); break;
                case 5: op_sra_r8(value); break;
                case 6: op_swap_r8(value); break;
                case 7: op_srl_r8(value); break;
            }

        set_reg_value(reg_code, value);
        return is_hl ? 4 : 2;

        case 1: // Este grupo es el de la operación BIT
            op_bit_b_r8(bit_or_op, value);
            return is_hl ? 3 : 2;

        case 2: // Este grupo es de RES
            op_res_r8(bit_or_op, value);
            set_reg_value(reg_code, value);
            return is_hl ? 4 : 2;

        default: // Este grupo es de SET, sería el case 3.
            op_set_r8(bit_or_op, value);
            set_reg_value(reg_code, value);
            return is_hl ? 4 : 2;
    }
}

uint8_t CPU::step(){

    // 1. ¿Hay interrupciones pendientes? (habilitadas en IE y solicitadas en IF)
    uint8_t pending = read_byte(0xFFFF) & read_byte(0xFF0F) & 0x1F;

    if (pending) {
        halted = false;                       // una interrupción pendiente despierta a HALT, aunque IME esté apagado

        if (ime) {
            ime = false;                      // al atender una interrupción, IME se apaga
            for (uint8_t i = 0; i < 5; i++) { // prioridad: VBlank, STAT, Timer, Serial, Joypad (bit 0 al 4)
                if (pending & (1 << i)) {
                    write_byte(0xFF0F, read_byte(0xFF0F) & ~(1 << i)); // limpia el pedido
                    op_rst(0x40 + i * 8);     // apila PC y salta al vector
                    return 5;
                }
            }
        }
    }

    // 2. Con HALT y sin nada pendiente, la CPU no ejecuta, pero el tiempo pasa
    if (halted) return 1;

    // 3. Ciclo normal
    uint8_t cycles = decode_and_execute(fetch());

    // 4. EI activa IME recién después de la instrucción siguiente
    if (ei_delay > 0) {
        ei_delay--;
        if (ei_delay == 0) ime = true;
    }

    return cycles;
}
