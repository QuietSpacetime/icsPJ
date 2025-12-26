#include "cpu.h"
#include <iostream>
#include <sstream>
#include <string>
#include <algorithm>
#include <iomanip>
#include <iterator>
#include <cmath>
#include <set>
#include <cstdint>
#include <cctype>

Simulator::Simulator() 
    : PC(0), stat(STAT_AOK), opcode(0), ifun(0), 
      rA(REG_NONE), rB(REG_NONE), valC(0), 
      valA(0), valB(0), valE(0), valM(0), nextPC(0), currentInstrAddr(0) {
    for (int i = 0; i < REG_NONE; ++i) {
        regs[(Register)i] = 0;
    }
    
    cc.OF = false;
    cc.SF = false;
    cc.ZF = true;
}

bool Simulator::isValidAddress(uint64_t addr) {
    return addr <= 0x7FFFFFFFFFFFFFFFULL;
}

void Simulator::loadProgram() {
    std::string line;
    while (std::getline(std::cin, line)) {
        size_t commentPos = line.find('|');
        if (commentPos != std::string::npos) {
            line = line.substr(0, commentPos);
        }
        line.erase(remove_if(line.begin(), line.end(), isspace), line.end());
        if (line.empty()) continue;

        size_t colonPos = line.find(':');
        if (colonPos == std::string::npos) continue;
        
        uint64_t addr = std::stoull(line.substr(0, colonPos), nullptr, 16);
        std::string bytes = line.substr(colonPos + 1);
        for (size_t i = 0; i < bytes.size(); i += 2) {
            if (i + 1 >= bytes.size()) break;
            std::string byteStr = bytes.substr(i, 2);
            uint8_t byte = std::stoul(byteStr, nullptr, 16);
            mem[addr++] = byte;
        }
    }
}

uint8_t Simulator::fetch() {
    if (stat != STAT_AOK) return 0;
    
    currentInstrAddr = PC;
    
    if (!mem.count(PC)) {
        stat = STAT_ADR;
        return 0;
    }
    
    return mem[PC];
}

Register Simulator::decodeReg(uint8_t regCode) {
    regCode = regCode & 0xF;
    switch (regCode) {
        case 0: return REG_RAX;
        case 1: return REG_RCX;
        case 2: return REG_RDX;
        case 3: return REG_RBX;
        case 4: return REG_RSP;
        case 5: return REG_RBP;
        case 6: return REG_RSI;
        case 7: return REG_RDI;
        case 8: return REG_R8;
        case 9: return REG_R9;
        case 10: return REG_R10;
        case 11: return REG_R11;
        case 12: return REG_R12;
        case 13: return REG_R13;
        case 14: return REG_R14;
        default: return REG_NONE;
    }
}

bool Simulator::checkCondition() {
    switch (ifun) { // le e ge l ne g
        case 0: return true;
        case 1: return cc.ZF || (cc.SF != cc.OF);
        case 2: return cc.SF != cc.OF;
        case 3: return cc.ZF;
        case 4: return !cc.ZF;
        case 5: return cc.SF == cc.OF;
        case 6: return !cc.ZF && (cc.SF == cc.OF);
        default: return false;
    }
}

void Simulator::decode() {
    if (stat != STAT_AOK) return;
    
    rA = rB = REG_NONE;
    valC = valA = valB = 0;
    ifun = opcode & 0x0F;
    nextPC = PC + 1;

    switch (opcode) {
        case 0x00: break; // halt
        case 0x10: break; // nop
        case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: // rrmovq cmovle cmovl cmove cmovne cmovge cmovg
        {
            if (!mem.count(PC + 1)) { stat = STAT_ADR; return; }
            uint8_t regByte = mem[PC + 1];
            rA = decodeReg(regByte >> 4);
            rB = decodeReg(regByte & 0x0F);
            valA = regs[rA];
            nextPC = PC + 2;
            break;
        }
        case 0x30: // irmovq
        {
            if (!mem.count(PC + 1)) { stat = STAT_ADR; return; }
            uint8_t regByte = mem[PC + 1];
            rB = decodeReg(regByte & 0x0F);
            
            valC = 0;
            for (int i = 0; i < 8; ++i) {
                if (!mem.count(PC + 2 + i)) { stat = STAT_ADR; return; }
                valC |= (int64_t)(uint64_t)mem[PC + 2 + i] << (8 * i);
            }
            nextPC = PC + 10;
            break;
        }
        case 0x40: // rmmovq
        {
            if (!mem.count(PC + 1)) { stat = STAT_ADR; return; }
            uint8_t regByte = mem[PC + 1];
            rA = decodeReg(regByte >> 4);
            rB = decodeReg(regByte & 0x0F);
            valA = regs[rA];
            valB = regs[rB];
            
            valC = 0;
            for (int i = 0; i < 8; ++i) {
                if (!mem.count(PC + 2 + i)) { stat = STAT_ADR; return; }
                valC |= (int64_t)(uint64_t)mem[PC + 2 + i] << (8 * i);
            }
            nextPC = PC + 10;
            break;
        }
        case 0x50: // mrmovq
        {
            if (!mem.count(PC + 1)) { stat = STAT_ADR; return; }
            uint8_t regByte = mem[PC + 1];
            rA = decodeReg(regByte >> 4);
            rB = decodeReg(regByte & 0x0F);
            valB = regs[rB];
            
            valC = 0;
            for (int i = 0; i < 8; ++i) {
                if (!mem.count(PC + 2 + i)) { stat = STAT_ADR; return; }
                valC |= (int64_t)(uint64_t)mem[PC + 2 + i] << (8 * i);
            }
            nextPC = PC + 10;
            break;
        }
        case 0x60: case 0x61: case 0x62: case 0x63: // addq subq andq xorq
        {
            if (!mem.count(PC + 1)) { stat = STAT_ADR; return; }
            uint8_t regByte = mem[PC + 1];
            rA = decodeReg(regByte >> 4);
            rB = decodeReg(regByte & 0x0F);
            valA = regs[rA];
            valB = regs[rB];
            nextPC = PC + 2;
            break;
        }
        case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: // jmp jle jl je jne jge jg
        {
            valC = 0;
            for (int i = 0; i < 8; ++i) {
                if (!mem.count(PC + 1 + i)) { stat = STAT_ADR; return; }
                valC |= (int64_t)(uint64_t)mem[PC + 1 + i] << (8 * i);
            }
            nextPC = PC + 9;
            break;
        }
        case 0x80: // call
        {
            valC = 0;
            for (int i = 0; i < 8; ++i) {
                if (!mem.count(PC + 1 + i)) { stat = STAT_ADR; return; }
                valC |= (int64_t)(uint64_t)mem[PC + 1 + i] << (8 * i);
            }
            nextPC = PC + 9;
            valA = nextPC;
            valB = regs[REG_RSP];
            break;
        }
        case 0x90: // ret
            valB = regs[REG_RSP];
            break;
        case 0xA0: // pushq
        {
            if (!mem.count(PC + 1)) { stat = STAT_ADR; return; }
            uint8_t regByte = mem[PC + 1];
            rA = decodeReg(regByte >> 4);
            valA = regs[rA];
            valB = regs[REG_RSP];
            nextPC = PC + 2;
            break;
        }
        case 0xB0: // popq
        {
            if (!mem.count(PC + 1)) { stat = STAT_ADR; return; }
            uint8_t regByte = mem[PC + 1];
            rA = decodeReg(regByte >> 4);
            valB = regs[REG_RSP];
            nextPC = PC + 2;
            break;
        }
        default:
            stat = STAT_INS;
            break;
    }
}

void Simulator::execute() {
    if (stat != STAT_AOK) return;

    switch (opcode) {
        case 0x00: stat = STAT_HLT; break; // halt
        case 0x10: break; // nop
        case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: // rrmovq, cmovle, cmovl, cmove, cmovne, cmovge, cmovg
            if (checkCondition()) {
                valE = valA;
            } else {
                valE = 0;
            }
            break;
        case 0x30: valE = valC; break; // irmovq
        case 0x40: valE = valB + valC; break; // rmmovq
        case 0x50: valE = valB + valC; break; // mrmovq
        case 0x60: // addq
        {
            int64_t a = valA;
            int64_t b = valB;
            valE = b + a;
            cc.ZF = (valE == 0);
            cc.SF = (valE < 0);
            cc.OF = ((a > 0 && b > 0 && valE < 0) || (a < 0 && b < 0 && valE > 0));
            break;
        }
        case 0x61: // subq
        {
            int64_t a = valA;
            int64_t b = valB;
            valE = b - a;
            cc.ZF = (valE == 0);
            cc.SF = (valE < 0);
            cc.OF = ((a < 0 && b > 0 && valE < 0) || (a > 0 && b < 0 && valE > 0));
            break;
        }
        case 0x62: // andq
        {
            valE = valB & valA;
            cc.ZF = (valE == 0);
            cc.SF = (valE < 0);
            cc.OF = false;
            break;
        }
        case 0x63: // xorq
        {
            valE = valB ^ valA;
            cc.ZF = (valE == 0);
            cc.SF = (valE < 0);
            cc.OF = false;
            break;
        }
        case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: // jmp, jle, jl, je, jne, jge, jg
            break;
        case 0x80: valE = valB - 8; break; // call
        case 0x90: valE = valB + 8; break; // ret
        case 0xA0: valE = valB - 8; break; // pushq
        case 0xB0: valE = valB + 8; break; // popq
        default: break;
    }
}

void Simulator::memoryAccess() {
    if (stat != STAT_AOK) return;

    bool addrError = false;
    
    switch (opcode) {
        case 0x40: // rmmovq
            if (!isValidAddress(valE)) {
                addrError = true;
            } else {
                writeMemory(valE, valA);
            }
            break;
        case 0x50: // mrmovq
            if (!isValidAddress(valE)) {
                addrError = true;
                valM = 0;
            } else {
                valM = readMemory(valE);
            }
            break;
        case 0x80: // call
            if (!isValidAddress(valE)) {
                addrError = true;
            } else {
                writeMemory(valE, valA);
            }
            break;
        case 0x90: // ret
            if (!isValidAddress(valB)) {
                addrError = true;
                valM = 0;
            } else {
                valM = readMemory(valB);
            }
            break;
        case 0xA0: // pushq
            if (!isValidAddress(valE)) {
                addrError = true;
            } else {
                writeMemory(valE, valA);
            }
            break;
        case 0xB0: // popq
            if (!isValidAddress(valB)) {
                addrError = true;
                valM = 0;
            } else {
                valM = readMemory(valB);
            }
            break;
        default:
            break;
    }
    
    if (addrError) {
        stat = STAT_ADR;
    }
}

void Simulator::writeBack() {
    // 即使stat不是AOK，对于某些指令，寄存器更新也应该执行
    switch (opcode) {
        case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: // rrmovq, cmovle, cmovl, cmove, cmovne, cmovge, cmovg
            if (stat == STAT_AOK && checkCondition()) {
                regs[rB] = valE;
            }
            break;
        case 0x30: // irmovq
            if (stat == STAT_AOK) {
                regs[rB] = valE;
            }
            break;
        case 0x50: // mrmovq
            if (stat == STAT_AOK) {
                regs[rA] = valM;
            }
            break;
        case 0x60: case 0x61: case 0x62: case 0x63: // addq, subq, andq, xorq
            if (stat == STAT_AOK) {
                regs[rB] = valE;
            }
            break;
        case 0x80: // call
            regs[REG_RSP] = valE;
            break;
        case 0x90: // ret
            if (stat == STAT_AOK) {
                regs[REG_RSP] = valE;
            }
            break;
        case 0xA0: // pushq 即使地址错误，pushq的rsp更新应该执行
            regs[REG_RSP] = valE;
            break;
        case 0xB0: // popq
            if (stat == STAT_AOK) {
                regs[REG_RSP] = valE;
                regs[rA] = valM;
            }
            break;
        default:
            break;
    }
}

void Simulator::updatePC() {
    if (stat != STAT_AOK) return;
    
    switch (opcode) {
        case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: // jmp, jle, jl, je, jne, jge, jg
            if (checkCondition()) {
                PC = valC;
            } else {
                PC = nextPC;
            }
            break;
        case 0x80: // call
            PC = valC;
            break;
        case 0x90: // ret
            PC = valM;
            break;
        default:
            PC = nextPC;
            break;
    }
}

int64_t Simulator::readMemory(uint64_t addr) {
    int64_t val = 0;
    for (int i = 0; i < 8; ++i) {
        if (mem.count(addr + i)) {
            val |= (int64_t)(uint64_t)mem[addr + i] << (8 * i);
        }
    }
    return val;
}

void Simulator::writeMemory(uint64_t addr, int64_t value) {
    if (!isValidAddress(addr)) {
        return;
    }
    
    for (int i = 0; i < 8; ++i) {
        mem[addr + i] = (value >> (8 * i)) & 0xFF;
    }
}

std::string Simulator::getRegName(Register reg) {
    switch (reg) {
        case REG_RAX: return "rax";
        case REG_RCX: return "rcx";
        case REG_RDX: return "rdx";
        case REG_RBX: return "rbx";
        case REG_RSP: return "rsp";
        case REG_RBP: return "rbp";
        case REG_RSI: return "rsi";
        case REG_RDI: return "rdi";
        case REG_R8:  return "r8";
        case REG_R9:  return "r9";
        case REG_R10: return "r10";
        case REG_R11: return "r11";
        case REG_R12: return "r12";
        case REG_R13: return "r13";
        case REG_R14: return "r14";
        default: return "";
    }
}

void Simulator::logState() {
    InstructionState state;
    state.cc = cc;
    state.stat = stat;
    
    if (stat == STAT_ADR || stat == STAT_INS) {
        state.pc = currentInstrAddr;
    } else if (opcode == 0x00) { // halt
        state.pc = currentInstrAddr;
    } else {
        switch (opcode) {
            case 0x90: // ret
                state.pc = valM;
                break;
            case 0x70: case 0x71: case 0x72: case 0x73: 
            case 0x74: case 0x75: case 0x76: // jmp, jle, jl, je, jne, jge, jg
                if (checkCondition()) {
                    state.pc = valC;
                } else {
                    state.pc = nextPC;
                }
                break;
            case 0x80: // call
                state.pc = valC;
                break;
            default:
                state.pc = nextPC;
                break;
        }
    }
    
    state.regs = regs;

    std::unordered_map<uint64_t, int64_t> nonZeroMem;
    std::set<uint64_t> alignedAddrs;
    
    for (auto& [addr, byte] : mem) {
        uint64_t alignedAddr = addr - (addr % 8);
        alignedAddrs.insert(alignedAddr);
    }
    
    for (uint64_t addr : alignedAddrs) {
        int64_t val = readMemory(addr);
        if (val != 0) {
            nonZeroMem[addr] = val;
        }
    }
    state.mem = nonZeroMem;

    log.push_back(state);
}

std::string Simulator::stateToJson(const InstructionState& state) {
    std::ostringstream oss;

    oss << "{";
    oss << "\"CC\": {";
    oss << "\"OF\": " << state.cc.OF << ",";
    oss << "\"SF\": " << state.cc.SF << ",";
    oss << "\"ZF\": " << state.cc.ZF;
    oss << "},";

    oss << "\"MEM\": {";
    bool firstMem = true;
    std::vector<uint64_t> sortedAddrs;
    for (auto& [addr, val] : state.mem) {
        sortedAddrs.push_back(addr);
    }
    std::sort(sortedAddrs.begin(), sortedAddrs.end());
    for (uint64_t addr : sortedAddrs) {
        if (!firstMem) oss << ",";
        oss << "\"" << addr << "\": " << state.mem.at(addr);
        firstMem = false;
    }
    oss << "},";

    oss << "\"PC\": " << state.pc << ",";

    oss << "\"REG\": {";
    bool firstReg = true;
    Register regList[] = {
        REG_R10, REG_R11, REG_R12, REG_R13, REG_R14,
        REG_R8, REG_R9, REG_RAX, REG_RBP, REG_RBX,
        REG_RCX, REG_RDI, REG_RDX, REG_RSI, REG_RSP
    };
    for (Register reg : regList) {
        std::string regName = getRegName(reg);
        if (regName.empty()) continue;
        if (!firstReg) oss << ",";
        oss << "\"" << regName << "\": " << state.regs.at(reg);
        firstReg = false;
    }
    oss << "},";

    oss << "\"STAT\": " << state.stat;
    oss << "}";

    return oss.str();
}

std::string Simulator::generateFinalJson() {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < log.size(); ++i) {
        if (i > 0) oss << ",";
        oss << stateToJson(log[i]);
    }
    oss << "]";
    return oss.str();
}

void Simulator::run() {
    loadProgram();
    
    while (true) {
        opcode = fetch();
        if (stat != STAT_AOK) {
            logState();
            break;
        }
        
        decode();
        if (stat != STAT_AOK) {
            logState();
            break;
        }
        
        execute();
        
        memoryAccess();
        
        writeBack();
        
        logState();
        
        updatePC();
        
        if (stat == STAT_HLT || stat == STAT_ADR || stat == STAT_INS) {
            break;
        }
    }
    
    std::cout << generateFinalJson() << std::endl;
}

int main() {
    Simulator sim;
    sim.run();
    return 0;
}
